/* 表盘程序入口，负责显示、触摸、应用导航和倒计时。 */
#define _POSIX_C_SOURCE 200809L
#include "lcd.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <lvgl/lvgl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

/* 缓冲区可容纳 32 行全宽 RGB565 像素，用于分区刷新 LCD。 */
enum { DRAW_ROWS = 32 };

_Alignas(4) static uint8_t draw_buffer[LCD_WIDTH * DRAW_ROWS * 2];
static volatile sig_atomic_t running = 1;

/* 主循环、显示刷新和触摸回调共用这份表盘状态。 */
struct watchface {
    int lcd_fd;
    bool display_failed;
    bool backlight_on;
    bool wake_touch_active;
    unsigned int backlight_idle_seconds;
    lv_obj_t *date_label;
    lv_obj_t *time_label;
    lv_obj_t *backlight_idle_label;
};

/* 每个 Settings 回调通过选项记录取得目标表盘和对应秒数。 */
struct backlight_option {
    struct watchface *watch;
    unsigned int seconds;
};

/* 信号回调只通知主循环退出，资源由 main 统一释放。 */
static void stop_watchface(int signum)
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

/* 把 LVGL 绘制的矩形同步写入 LCD，再归还绘制缓冲区。 */
static void flush_display(lv_display_t *display, const lv_area_t *area,
                          uint8_t *pixels)
{
    struct watchface *watch = lv_display_get_user_data(display);
    /* stride 是内存中相邻两行像素起点之间的字节数。 */
    uint32_t stride = lv_draw_buf_width_to_stride(
        (uint32_t)lv_area_get_width(area), LV_COLOR_FORMAT_RGB565);

    if (!watch->display_failed &&
        lcd_write_rgb565(watch->lcd_fd, area->x1, area->y1,
                         area->x2, area->y2, pixels, stride) < 0) {
        perror("LCD write");
        watch->display_failed = true;
    }

    /* 写入失败时也结束本次刷新，让 LVGL 可以复用缓冲区。 */
    lv_display_flush_ready(display);
}

/* 每次读取系统时间，并按进程当前时区生成表盘日期和时刻。 */
static void update_clock(lv_timer_t *timer)
{
    struct watchface *watch = lv_timer_get_user_data(timer);
    time_t now = time(NULL);
    struct tm local;
    char date_text[16];
    char time_text[16];

    if (now == (time_t)-1 || localtime_r(&now, &local) == NULL ||
        strftime(date_text, sizeof date_text, "%Y-%m-%d", &local) == 0 ||
        strftime(time_text, sizeof time_text, "%H:%M:%S", &local) == 0) {
        return;
    }

    /* 日期变化时再更新标签，减少每秒刷新的绘制范围。 */
    if (strcmp(lv_label_get_text(watch->date_label), date_text) != 0) {
        lv_label_set_text(watch->date_label, date_text);
    }
    lv_label_set_text(watch->time_label, time_text);
}

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    const int *touch_fd = lv_indev_get_user_data(input);
    lv_display_t *display = lv_indev_get_display(input);
    struct watchface *watch = lv_display_get_user_data(display);
    uint8_t reg = 0x02;
    uint8_t sample[5];

    /* 在同一次 I2C 事务中先选寄存器，再读取触摸数据。 */
    struct i2c_msg messages[] = {
        { .addr = 0x15, .len = sizeof reg, .buf = &reg },
        { .addr = 0x15, .flags = I2C_M_RD,
          .len = sizeof sample, .buf = sample },
    };
    struct i2c_rdwr_ioctl_data transfer = {
        .msgs = messages,
        .nmsgs = 2,
    };

    /* 默认上报松手，只有通过坐标和唤醒检查的单指触摸才上报按下。 */
    data->state = LV_INDEV_STATE_RELEASED;
    if (ioctl(*touch_fd, I2C_RDWR, &transfer) != 2) {
        return;
    }

    /* 采样首字节是触点数。读到零触点后解除唤醒触摸的屏蔽。 */
    if (sample[0] == 0) {
        watch->wake_touch_active = false;
        return;
    }
    if (sample[0] != 1) {
        return;
    }

    /* 每个坐标的高 4 位取自第一个字节的低 4 位，低 8 位取自第二个字节。 */
    int x = ((sample[1] & 0x0f) << 8) | sample[2];
    int y = ((sample[3] & 0x0f) << 8) | sample[4];
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) {
        return;
    }

    if (!watch->backlight_on) {
        lcd_set_backlight(1);
        watch->backlight_on = true;
        watch->wake_touch_active = true;
    }

    /* 熄屏后的首次触摸只唤醒背光，探测到松手后再恢复点击。 */
    if (watch->wake_touch_active) {
        lv_display_trigger_activity(display);
        return;
    }

    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
}
/* 按钮携带目标页面，切换时保留已创建的页面对象。 */
static void switch_screen(lv_event_t *event)
{
    lv_obj_t *destination = lv_event_get_user_data(event);
    lv_screen_load(destination);
}

/* 表盘的 Apps 按钮与各页的 Back 按钮共用底部布局。 */
static void add_navigation_button(lv_obj_t *parent, const char *text,
                                  lv_obj_t *destination)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 128, 44);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, switch_screen, LV_EVENT_CLICKED, destination);
}

enum { APPS_PAGE_HEIGHT = 144 };

/* 每个子页占一个屏宽，横滑交给父容器，由父容器按页吸附。 */
static lv_obj_t *create_apps_page(lv_obj_t *pager, int32_t x)
{
    lv_obj_t *page = lv_obj_create(pager);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, LCD_WIDTH, APPS_PAGE_HEIGHT);
    lv_obj_set_pos(page, x, 0);
    lv_obj_set_scrollable(page, false);
    lv_obj_set_scroll_chain_hor(page, true);
    lv_obj_set_snappable(page, true);
    return page;
}

static void update_apps_page_indicator(lv_event_t *event)
{
    lv_obj_t *pager = lv_event_get_current_target(event);
    lv_obj_t *indicator = lv_event_get_user_data(event);
    /* 越过半个屏宽时切换页码，文字变化时才更新标签。 */
    const char *text = lv_obj_get_scroll_x(pager) < LCD_WIDTH / 2
                           ? "1 / 2"
                           : "2 / 2";

    if (strcmp(lv_label_get_text(indicator), text) != 0) {
        lv_label_set_text(indicator, text);
    }
}

/* 应用入口用较大的点击区承载小圆图标，短按打开应用。 */
static void add_app_button(lv_obj_t *parent, const char *glyph,
                           const char *text, int32_t x, lv_obj_t *destination)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, 96, 64);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, x, 4);
    lv_obj_set_scrollable(button, false);
    lv_obj_set_scroll_chain_hor(button, true);
    lv_obj_add_event_cb(button, switch_screen, LV_EVENT_SHORT_CLICKED,
                        destination);

    lv_obj_t *icon_bg = lv_obj_create(button);
    lv_obj_remove_style_all(icon_bg);
    lv_obj_set_size(icon_bg, 34, 34);
    lv_obj_set_style_radius(icon_bg, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(icon_bg, lv_color_hex(0x244E75), 0);
    lv_obj_set_style_bg_opa(icon_bg, LV_OPA_COVER, 0);
    /* 圆底负责显示，外层按钮负责接收触摸。 */
    lv_obj_set_clickable(icon_bg, false);
    lv_obj_set_scrollable(icon_bg, false);
    lv_obj_align(icon_bg, LV_ALIGN_CENTER, 0, -11);

    lv_obj_t *icon = lv_label_create(icon_bg);
    lv_label_set_text(icon, glyph);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xF3F4F6), 0);
    lv_obj_center(icon);

    lv_obj_t *caption = lv_label_create(button);
    lv_label_set_text(caption, text);
    lv_obj_set_style_text_color(caption, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(caption, LV_ALIGN_CENTER, 0, 18);
}

static void update_backlight_idle_label(struct watchface *watch)
{
    char text[32];
    snprintf(text, sizeof text, "Screen off: %u s",
             watch->backlight_idle_seconds);
    lv_label_set_text(watch->backlight_idle_label, text);
}

/* 选中档位后立即更新显示，并从这次操作重新计算空闲时间。 */
static void select_backlight_idle(lv_event_t *event)
{
    const struct backlight_option *option = lv_event_get_user_data(event);
    struct watchface *watch = option->watch;

    watch->backlight_idle_seconds = option->seconds;
    update_backlight_idle_label(watch);
    lv_display_trigger_activity(lv_obj_get_display(watch->backlight_idle_label));
}

enum { COUNTDOWN_DURATION_MS = 60000 };

/* 计时状态由 main 持有，切出 Timer 页面后仍能更新。 */
struct countdown {
    uint32_t remaining_ms;
    uint32_t last_tick_ms;
    bool running;
    lv_obj_t *time_label;
    lv_obj_t *action_label;
};

/* 显示秒数向上取整，最后不足一秒时仍显示 00:01。 */
static unsigned int countdown_seconds(uint32_t remaining_ms)
{
    return (remaining_ms + 999U) / 1000U;
}

static void update_countdown_label(struct countdown *countdown)
{
    unsigned int seconds = countdown_seconds(countdown->remaining_ms);
    char text[16];
    snprintf(text, sizeof text, "%02u:%02u", seconds / 60U, seconds % 60U);
    lv_label_set_text(countdown->time_label, text);
}

static void update_countdown(struct countdown *countdown)
{
    if (!countdown->running) {
        return;
    }

    unsigned int previous_seconds = countdown_seconds(countdown->remaining_ms);
    uint32_t now_ms = monotonic_ms();
    /* 使用实际经过的毫秒数扣减，刷屏耗时也计入倒计时。 */
    uint32_t elapsed_ms = now_ms - countdown->last_tick_ms;
    countdown->last_tick_ms = now_ms;

    /* 到期后将剩余时间设为零，按钮恢复为 Start。 */
    if (elapsed_ms >= countdown->remaining_ms) {
        countdown->remaining_ms = 0U;
        countdown->running = false;
        lv_label_set_text(countdown->action_label, "Start");
    } else {
        countdown->remaining_ms -= elapsed_ms;
    }

    /* 只有读数的整秒值变化时才更新标签。 */
    if (countdown_seconds(countdown->remaining_ms) != previous_seconds) {
        update_countdown_label(countdown);
    }
}

static void toggle_countdown(lv_event_t *event)
{
    struct countdown *countdown = lv_event_get_user_data(event);

    /* 暂停前先结算到点击时刻，已经归零时直接进入结束状态。 */
    if (countdown->running) {
        update_countdown(countdown);
        if (countdown->running) {
            countdown->running = false;
            lv_label_set_text(countdown->action_label, "Resume");
        }
        return;
    }

    /* 归零后的 Start 重新装入一分钟，Resume 沿用暂停时的剩余时间。 */
    if (countdown->remaining_ms == 0U) {
        countdown->remaining_ms = COUNTDOWN_DURATION_MS;
        update_countdown_label(countdown);
    }

    /* 开始或继续时，以当前时刻作为本段计时的起点。 */
    countdown->last_tick_ms = monotonic_ms();
    countdown->running = true;
    lv_label_set_text(countdown->action_label, "Pause");
}

/* 重置后回到 01:00 的待启动状态。 */
static void reset_countdown(lv_event_t *event)
{
    struct countdown *countdown = lv_event_get_user_data(event);
    countdown->running = false;
    countdown->remaining_ms = COUNTDOWN_DURATION_MS;
    update_countdown_label(countdown);
    lv_label_set_text(countdown->action_label, "Start");
}

/* 返回按钮的标签，供主操作按钮切换 Start、Pause 和 Resume 文字。 */
static lv_obj_t *add_countdown_button(lv_obj_t *parent, const char *text,
                                      int32_t x, lv_event_cb_t callback,
                                      struct countdown *countdown)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 96, 44);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, x, 150);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, countdown);
    return label;
}

int main(void)
{
    struct watchface watch = {
        .lcd_fd = lcd_open(),
        .backlight_idle_seconds = 30U,
    };
    struct countdown countdown = {
        .remaining_ms = COUNTDOWN_DURATION_MS,
    };
    
    if (watch.lcd_fd < 0) {
        perror("LCD initialization");
        return EXIT_FAILURE;
    }

    /* 回调持有数组元素的地址，数组在整个 main 执行期间有效。 */
    struct backlight_option backlight_options[] = {
        { .watch = &watch, .seconds = 15U },
        { .watch = &watch, .seconds = 30U },
        { .watch = &watch, .seconds = 60U },
    };

    signal(SIGINT, stop_watchface);
    signal(SIGTERM, stop_watchface);

    lv_init();
    lv_tick_set_cb(monotonic_ms);

    lv_display_t *display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    if (display == NULL) {
        fputs("Could not create LVGL display\n", stderr);
        lv_deinit();
        close(watch.lcd_fd);
        return EXIT_FAILURE;
    }

    /* 把 watch 绑定到显示对象，供刷新和触摸回调取用。 */
    lv_display_set_user_data(display, &watch);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof draw_buffer,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);

    /* 使用 LVGL 的默认活动屏幕作为表盘。 */
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    watch.date_label = lv_label_create(screen);
    lv_label_set_text(watch.date_label, "---- -- --");
    lv_obj_set_style_text_font(watch.date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(watch.date_label, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(watch.date_label, LV_ALIGN_CENTER, 0, -44);

    watch.time_label = lv_label_create(screen);
    lv_label_set_text(watch.time_label, "--:--:--");
    lv_obj_set_style_text_font(watch.time_label, &lv_font_montserrat_42, 0);
    lv_obj_set_style_text_color(watch.time_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(watch.time_label, LV_ALIGN_CENTER, 0, 15);

    lv_timer_t *timer = lv_timer_create(update_clock, 1000, &watch);
    if (timer == NULL) {
        fputs("Could not create clock timer\n", stderr);
        lv_deinit();
        close(watch.lcd_fd);
        return EXIT_FAILURE;
    }

    /* 触摸初始化失败时仍显示表盘，应用入口和自动熄屏以可用的触摸输入为前提。 */
    int touch_fd = open("/dev/i2c-2", O_RDWR | O_CLOEXEC);
    if (touch_fd < 0) {
        perror("Touch initialization");
    } else {
        lv_indev_t *input = lv_indev_create();
        if (input == NULL) {
            fputs("Could not create LVGL touch input\n", stderr);
            close(touch_fd);
            touch_fd = -1;
        } else {
            lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
            lv_indev_set_display(input, display);
            lv_indev_set_user_data(input, &touch_fd);
            lv_indev_set_read_cb(input, read_touch);
        }
    }

    if (touch_fd >= 0) {
        lv_obj_t *apps_screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(apps_screen, lv_color_hex(0x111822), 0);
        lv_obj_set_style_bg_opa(apps_screen, LV_OPA_COVER, 0);

        lv_obj_t *apps_title = lv_label_create(apps_screen);
        lv_label_set_text(apps_title, "Apps");
        lv_obj_set_style_text_font(apps_title, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(apps_title, lv_color_hex(0xF3F4F6), 0);
        lv_obj_align(apps_title, LV_ALIGN_TOP_MID, 0, 16);

        lv_obj_t *info_screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(info_screen, lv_color_hex(0x111822), 0);
        lv_obj_set_style_bg_opa(info_screen, LV_OPA_COVER, 0);

        lv_obj_t *info_label = lv_label_create(info_screen);
        lv_label_set_text(info_label, "AIWatch\nOrange Pi 3B\nTouch: I2C2");
        lv_obj_set_style_text_font(info_label, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(info_label, lv_color_hex(0xF3F4F6), 0);
        lv_obj_set_style_text_align(info_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(info_label);

        lv_obj_t *settings_screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(settings_screen, lv_color_hex(0x111822), 0);
        lv_obj_set_style_bg_opa(settings_screen, LV_OPA_COVER, 0);

        watch.backlight_idle_label = lv_label_create(settings_screen);
        lv_obj_set_style_text_font(watch.backlight_idle_label,
                                   &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(watch.backlight_idle_label,
                                    lv_color_hex(0xF3F4F6), 0);
        update_backlight_idle_label(&watch);
        lv_obj_align(watch.backlight_idle_label, LV_ALIGN_TOP_MID, 0, 22);

        for (size_t i = 0; i < sizeof backlight_options / sizeof backlight_options[0]; ++i) {
            lv_obj_t *button = lv_button_create(settings_screen);
            lv_obj_set_size(button, 128, 38);
            lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 60 + (int32_t)i * 46);

            char text[16];
            snprintf(text, sizeof text, "%u s", backlight_options[i].seconds);
            lv_obj_t *label = lv_label_create(button);
            lv_label_set_text(label, text);
            lv_obj_center(label);

            lv_obj_add_event_cb(button, select_backlight_idle, LV_EVENT_CLICKED,
                                &backlight_options[i]);
        }

        lv_obj_set_scrollable(apps_screen, false);

        /* 只滚动图标区域，标题、页码和 Back 按钮留在外面。 */
        lv_obj_t *pager = lv_obj_create(apps_screen);
        lv_obj_remove_style_all(pager);
        lv_obj_set_size(pager, LCD_WIDTH, APPS_PAGE_HEIGHT);
        lv_obj_align(pager, LV_ALIGN_TOP_MID, 0, 48);
        lv_obj_set_scroll_dir(pager, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(pager, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_scroll_snap_x(pager, LV_SCROLL_SNAP_START);
        lv_obj_set_scroll_one(pager, true);
        lv_obj_set_scroll_elastic(pager, false);

        lv_obj_t *first_page = create_apps_page(pager, 0);
        lv_obj_t *second_page = create_apps_page(pager, LCD_WIDTH);

        lv_obj_t *page_indicator = lv_label_create(apps_screen);
        lv_label_set_text(page_indicator, "1 / 2");
        lv_obj_set_style_text_color(page_indicator, lv_color_hex(0xAFC0CC), 0);
        lv_obj_align(page_indicator, LV_ALIGN_BOTTOM_RIGHT, -12, -36);
        lv_obj_add_event_cb(pager, update_apps_page_indicator, LV_EVENT_SCROLL,
                            page_indicator);

        /* Timer 的读数和按钮绑定到同一份 countdown 状态。 */
        lv_obj_t *timer_screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(timer_screen, lv_color_hex(0x111822), 0);
        lv_obj_set_style_bg_opa(timer_screen, LV_OPA_COVER, 0);

        lv_obj_t *timer_title = lv_label_create(timer_screen);
        lv_label_set_text(timer_title, "Timer");
        lv_obj_set_style_text_font(timer_title, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(timer_title, lv_color_hex(0xF3F4F6), 0);
        lv_obj_align(timer_title, LV_ALIGN_TOP_MID, 0, 18);

        countdown.time_label = lv_label_create(timer_screen);
        lv_obj_set_style_text_font(countdown.time_label,
                                   &lv_font_montserrat_42, 0);
        lv_obj_set_style_text_color(countdown.time_label,
                                    lv_color_hex(0xF3F4F6), 0);
        update_countdown_label(&countdown);
        lv_obj_align(countdown.time_label, LV_ALIGN_CENTER, 0, -32);

        countdown.action_label =
            add_countdown_button(timer_screen, "Start", 16,
                                 toggle_countdown, &countdown);
        add_countdown_button(timer_screen, "Reset", 128,
                             reset_countdown, &countdown);

        add_app_button(first_page, "i", "Info", 16, info_screen);
        add_app_button(first_page, LV_SYMBOL_SETTINGS, "Settings", 128,
                       settings_screen);
        add_app_button(second_page, LV_SYMBOL_PLAY, "Timer", 16, timer_screen);

        /* 每个应用的 Back 都指向同一个 Apps 页面，返回时保留原页。 */
        add_navigation_button(screen, "Apps", apps_screen);
        add_navigation_button(apps_screen, "Back", screen);
        add_navigation_button(info_screen, "Back", apps_screen);
        add_navigation_button(settings_screen, "Back", apps_screen);
        add_navigation_button(timer_screen, "Back", apps_screen);
    }
    /* 主动更新日期和时刻，首帧写入成功后再点亮背光。 */
    update_clock(timer);
    lv_refr_now(display);

    watch.backlight_on = !watch.display_failed;
    if (watch.backlight_on) {
        lcd_set_backlight(1);
        lv_display_trigger_activity(display);
    }

    /* 主循环持续更新倒计时，空闲超时只关闭 LCD 背光。 */
    while (running && !watch.display_failed) {
        update_countdown(&countdown);
        uint32_t wait_ms = lv_timer_handler();

        /* LVGL 的空闲时间以毫秒计，将设置的秒数换算为毫秒再比较。 */
        if (touch_fd >= 0 && watch.backlight_on &&
            lv_display_get_inactive_time(display) >=
                watch.backlight_idle_seconds * 1000U) {
            lcd_set_backlight(0);
            watch.backlight_on = false;
        }

        /* 按 LVGL 的下一次任务时间休眠，间隔保持在 1～10 ms。 */
        if (wait_ms == 0U) {
            wait_ms = 1U;
        } else if (wait_ms > 10U) {
            wait_ms = 10U;
        }

        const struct timespec pause = {
            .tv_nsec = (long)wait_ms * 1000000L,
        };
        nanosleep(&pause, NULL);
    }

    /* 先关闭背光，再释放 LVGL 和设备资源。 */
    lcd_set_backlight(0);
    lv_deinit();
    if (touch_fd >= 0) {
        close(touch_fd);
    }
    close(watch.lcd_fd);
    return watch.display_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}