#define _POSIX_C_SOURCE 200809L

#include "display_port.h"
#include "lvgl_loop.h"
#include "screen_idle.h"
#include "touch_port.h"
#include "lcd.h"
#include "services/timer/timer_service.h"
#include "ui/components/countdown_view.h"
#include "ui/components/focus_notice.h"
#include "ui/screens/apps_screen.h"
#include "ui/screens/face_screen.h"
#include "ui/screens/focus_screen.h"
#include "ui/screens/info_screen.h"
#include "ui/screens/settings_screen.h"
#include "ui/screens/timer_screen.h"
#include "ui/screens/watchface.h"

#include <lvgl/lvgl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t running = 1;

/* 信号回调只通知主循环退出，资源由正常退出流程释放。 */
static void stop_app(int signum)
{
    (void)signum;
    running = 0;
}

/* LVGL 和倒计时共用单调时钟，用于计算实际经过的时间。 */
static uint32_t monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }

    return (uint32_t)((uint64_t)now.tv_sec * 1000u +
                      (uint64_t)now.tv_nsec / 1000000u);
}

static int run_ui(int lcd_fd)
{
    /* 应用持有运行期间的状态，页面和设备回调只借用其地址。 */
    struct watchface_view watch = {0};
    struct screen_idle idle = {
        .timeout_seconds = 30U,
    };
    struct timer_service countdown;
    timer_service_init(&countdown, 60U * 1000U);
    struct countdown_view timer_view = {
        .timer = &countdown,
    };

    struct timer_service focus_timer;
    timer_service_init(&focus_timer, FOCUS_DEFAULT_DURATION_MS);
    struct focus_screen_view focus_view = {
        .countdown = { .timer = &focus_timer },
    };
    struct focus_notice completion_notice = {0};
    struct face_screen_view face_playback = {0};
    struct settings_view settings = {
        .idle = &idle,
    };

    lv_init();
    lv_tick_set_cb(monotonic_ms);

    struct display_port display_state = {
        .lcd_fd = lcd_fd,
    };
    lv_display_t *display = display_port_create(&display_state);
    if (display == NULL) {
        fputs("Could not create LVGL display\n", stderr);
        lv_deinit();
        return EXIT_FAILURE;
    }

    /* 使用 LVGL 的默认活动屏幕作为表盘。 */
    lv_obj_t *screen = lv_screen_active();
    if (!watchface_create(screen, &watch)) {
        fputs("Could not create clock timer\n", stderr);
        lv_deinit();
        return EXIT_FAILURE;
    }

    /* 触摸可用时才创建 Apps 入口并启用自动熄屏。 */
    struct touch_port touch;
    bool touch_available = touch_port_start(&touch, display, &idle);
    if (touch_available) {
        lv_obj_t *info_screen = info_screen_create();
        lv_obj_t *settings_screen = settings_screen_create(&settings);
        lv_obj_t *timer_screen = timer_screen_create(&timer_view);
        lv_obj_t *focus_screen = focus_screen_create(&focus_view);
        apps_screen_connect(screen, info_screen, settings_screen, timer_screen,
                            focus_screen);

        face_screen_connect(screen, &face_playback);
        focus_notice_create(&completion_notice, lv_display_get_layer_top(display));
    }

    /* 主动更新日期和时间，首帧写入成功后再点亮背光。 */
    watchface_refresh(&watch);
    lv_refr_now(display);

    if (!display_state.failed) {
        screen_idle_start(&idle, display);
    }

    /* 每轮先更新倒计时，再处理 LVGL 任务和熄屏检查。 */
    while (running && !display_state.failed) {
        countdown_view_update(&timer_view);
        focus_screen_update(&focus_view);

        if (timer_service_take_completion(&focus_timer)) {
            /* 自动唤醒屏幕，并从这次提示重新计算空闲时间。 */
            screen_idle_start(&idle, display);
            focus_notice_show(&completion_notice);
        }
        focus_notice_update(&completion_notice);

        bool face_playing = face_screen_update(&face_playback, display);
        screen_idle_set_keep_awake(&idle, display, face_playing);

        lvgl_loop_step(display, &idle, touch_available);
    }

    /* LVGL 释放输入设备后，再关闭它使用的 I²C 描述符。 */
    screen_idle_stop(&idle);
    lv_deinit();
    touch_port_stop(&touch);
    return display_state.failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

int main(void)
{
    int lcd_fd = lcd_open();
    if (lcd_fd < 0) {
        perror("LCD initialization");
        return EXIT_FAILURE;
    }

    signal(SIGINT, stop_app);
    signal(SIGTERM, stop_app);

    /* 界面释放 LVGL 和触摸资源后，应用入口再关闭 LCD。 */
    int result = run_ui(lcd_fd);
    close(lcd_fd);
    return result;
}