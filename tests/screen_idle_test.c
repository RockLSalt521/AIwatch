/* 使用真实 LVGL、虚拟时钟和模拟 LCD，不访问触摸芯片、传感器或数据库。 */
#include "app/display_port.h"
#include "app/screen_idle.h"
#include "lcd.h"
#include "services/time/time_service.h"
#include "ui/screens/watchface.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)

static uint32_t tick = 1;
static unsigned reads, writes, at_light;
static bool lit;
static struct screen_idle idle = { .timeout_seconds = 15 };
static struct watchface_view watch;
static lv_display_t *display;
static lv_obj_t *home;

static uint32_t now(void) { return tick; }

bool time_service_read_local(struct tm *local)
{
    ++reads;
    unsigned t = tick / 1000;
    *local = (struct tm){ .tm_year = 126, .tm_mon = 11, .tm_mday = 30,
                          .tm_hour = 8, .tm_min = (int)(t / 60), .tm_sec = (int)(t % 60) };
    return true;
}

int lcd_write_rgb565(int fd, int x1, int y1, int x2, int y2, const uint8_t *src, size_t stride)
{
    (void)fd;
    CHECK(src && x1 >= 0 && x1 <= x2 && x2 < LCD_WIDTH && stride >= (size_t)(x2 - x1 + 1) * 2);
    CHECK(y1 >= 0 && y1 <= y2 && y2 < LCD_HEIGHT);
    ++writes;
    return 0;
}

void lcd_set_backlight(int enabled)
{
    lit = enabled != 0;
    if (lit) at_light = writes;
}

static void step(unsigned ms, bool touch)
{
    tick += ms;
    watchface_set_visible(&watch, screen_idle_visible(&idle) && lv_screen_active() == home);
    screen_idle_finish_wake(&idle, display);
    lv_timer_handler();
    screen_idle_update(&idle, display, touch);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(now);
    struct display_port port = { .lcd_fd = -1 };
    display = display_port_create(&port);
    CHECK(display);
    home = lv_screen_active();
    CHECK(watchface_create(home, &watch));
    watchface_refresh(&watch);
    lv_refr_now(display);
    screen_idle_start(&idle, display);
    CHECK(lit && writes > 0 && !port.failed);
    step(15001, true);
    CHECK(!lit && !lv_display_is_invalidation_enabled(display));
    unsigned old_writes = writes, old_reads = reads;
    for (int i = 0; i < 1800; ++i) {
        lv_obj_invalidate(home);
        step(50, true);
    }
    CHECK(!lit && writes == old_writes && reads == old_reads);
    CHECK(!screen_idle_accept_press(&idle, display));
    CHECK(!screen_idle_accept_press(&idle, display));
    CHECK(!lit && idle.wake_pending);
    step(1, true);
    CHECK(lit && at_light > old_writes && !idle.wake_pending);
    CHECK(!strcmp(lv_label_get_text(watch.time_label), "08:01"));
    CHECK(!screen_idle_accept_press(&idle, display));
    screen_idle_touch_released(&idle);
    CHECK(screen_idle_accept_press(&idle, display));

    lv_obj_t *other = lv_obj_create(NULL);
    lv_screen_load(other);
    old_reads = reads;
    step(1001, true);
    CHECK(reads == old_reads);
    lv_screen_load(home);
    CHECK(reads > old_reads);

    /* 反复熄屏与唤醒，检查 LVGL 的失效计数保持配对。 */
    for (int i = 0; i < 3; ++i) {
        step(15001, true);
        CHECK(!lit && !lv_display_is_invalidation_enabled(display));
        screen_idle_request_wake(&idle, display);
        screen_idle_request_wake(&idle, display);
        step(1, true);
        CHECK(lit && lv_display_is_invalidation_enabled(display));
    }
    step(15001, true);
    CHECK(!lit);
    screen_idle_set_keep_awake(&idle, display, true);
    step(1, true);
    step(16000, true);
    CHECK(lit);
    screen_idle_set_keep_awake(&idle, display, false);
    step(16000, false);
    CHECK(lit);
    step(1, true);
    CHECK(!lit);
    screen_idle_request_wake(&idle, display);
    port.failed = true;
    step(1, true);
    CHECK(!lit);
    screen_idle_stop(&idle);
    lv_deinit();
    puts("[PASS] Screen idle: no hidden writes, clock sync, touch guard, wake, keep-awake");
    return 0;
}
