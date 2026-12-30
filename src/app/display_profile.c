#define _POSIX_C_SOURCE 200809L
#include "display_profile.h"
#include "lcd.h"

#include <inttypes.h>
#include <stdio.h>
#include <time.h>

/* 一次刷新常有多块，只有最后一块成功写完才记为一帧。避免逐帧打印干扰计时。 */
enum scene { HOME, APPS, STATS, OTHER };
struct frame {
    enum scene scene;
    unsigned gesture;
    uint64_t end, total, draw, lcd, spi;
    unsigned writes, pixels, flushes;
    int x;
    uint64_t press, move, nav;
};

static struct frame frames[4096], current;
static unsigned used, dropped, errors, loops, gesture;
static uint64_t handler_sum, handler_max, refresh_at, render_at;
static lv_obj_t *home_screen, *pagers[2], *pressed_screen;
static uint64_t down_at, moved_at, up_at;
static bool down, scrolling, pending_scroll;
static int last_x[2];

uint64_t profile_now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000u;
}

void profile_touch(bool pressed)
{
    if (down == pressed) return;
    down = pressed;
    if (pressed) {
        ++gesture;
        pressed_screen = lv_screen_active();
        down_at = profile_now_us();
        moved_at = up_at = 0;
        scrolling = pending_scroll = false;
    } else {
        up_at = profile_now_us();
    }
}

static void on_scroll(lv_event_t *e)
{
    lv_obj_t *pager = lv_event_get_current_target(e);
    int i = pager == pagers[0] ? 0 : 1;
    int x = lv_obj_get_scroll_x(pager);
    if (x == last_x[i]) return;
    last_x[i] = x;
    /* 排除进页自动复位，保留松手后的吸附动画。 */
    if (lv_obj_get_screen(pager) != pressed_screen || (!down && !scrolling)) return;
    if (!scrolling) moved_at = profile_now_us();
    scrolling = pending_scroll = true;
}

static void on_refresh(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_REFR_START) {
        refresh_at = profile_now_us();
        render_at = 0;
        current = (struct frame){ .x = -1 };
        lcd_profile_reset();
        return;
    }
    render_at = profile_now_us();
    lv_obj_t *screen = lv_screen_active();
    current.scene = screen == home_screen ? HOME : OTHER;
    current.gesture = gesture;
    for (int i = 0; i < 2; ++i) {
        if (screen != lv_obj_get_screen(pagers[i])) continue;
        current.scene = i == 0 ? APPS : STATS;
        if (screen == pressed_screen && pending_scroll) {
            current.x = last_x[i];
            pending_scroll = false;
        }
    }
}

void profile_attach(lv_obj_t *home, lv_obj_t *apps_pager, lv_obj_t *stats_pager)
{
    home_screen = home;
    pagers[0] = apps_pager;
    pagers[1] = stats_pager;
    for (int i = 0; i < 2; ++i) {
        lv_obj_add_event_cb(pagers[i], on_scroll, LV_EVENT_SCROLL, NULL);
    }
    lv_display_t *display = lv_obj_get_display(home);
    lv_display_add_event_cb(display, on_refresh, LV_EVENT_REFR_START, NULL);
    lv_display_add_event_cb(display, on_refresh, LV_EVENT_RENDER_START, NULL);
}

void profile_flush(uint64_t start, unsigned pixels, bool last, bool ok)
{
    if (!ok || !home_screen) {
        if (!ok) ++errors;
        return;
    }
    uint64_t end = profile_now_us();
    current.lcd += end - start;
    ++current.flushes;
    current.pixels += pixels;
    if (!last) return;
    if (!render_at || render_at < refresh_at || end - render_at < current.lcd) {
        ++errors;
        return;
    }
    current.end = end;
    current.total = end - refresh_at;
    current.draw = end - render_at - current.lcd;
    current.writes = lcd_profile_writes();
    current.spi = lcd_profile_us();
    if (current.pixels && current.x >= 0 && moved_at) {
        current.press = end - down_at;
        current.move = end - moved_at;
        moved_at = 0;
    }
    if (current.pixels && pressed_screen && pressed_screen != lv_screen_active()) {
        if (!scrolling && up_at && render_at >= up_at && render_at - up_at <= 500000u)
            current.nav = end - up_at;
        pressed_screen = NULL;
        scrolling = pending_scroll = false;
        moved_at = 0;
    }
    if (used < sizeof frames / sizeof frames[0]) frames[used++] = current;
    else ++dropped;
}

void profile_handler(uint64_t start)
{
    uint64_t us = profile_now_us() - start;
    ++loops;
    handler_sum += us;
    if (us > handler_max) handler_max = us;
}

void profile_finish(void)
{
    static const char *const names[] = { "home", "apps", "stats", "other" };
    for (unsigned i = 0; i < used; ++i) {
        const struct frame *f = &frames[i];
        printf("P52,%s,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
               ",%" PRIu64 ",%u,%u,%u,%d,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
               names[f->scene], f->gesture, f->end, f->total, f->draw, f->lcd,
               f->spi, f->writes, f->pixels, f->flushes, f->x, f->press, f->move, f->nav);
    }
    printf("P52_END,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 "\n",
           used, dropped, errors, loops, handler_sum, handler_max);
}
