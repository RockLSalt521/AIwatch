/* 虚拟时钟只验证翻页、吸附、分块和最终像素，不用于计算实机帧率。 */
#include "app/display_port.h"
#include "lcd.h"
#include "ui/screens/apps_screen.h"
#include "ui/screens/stats_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)

static uint32_t tick = 1;
static lv_indev_data_t finger;
static struct stats_screen_view stats;
static lv_display_t *display;
static uint16_t panel[LCD_HEIGHT][LCD_WIDTH];
static unsigned frames, chunks, pixels, open_chunks;

struct storage_snapshot data_manager_read(struct data_manager *storage)
{
    (void)storage;
    struct storage_snapshot s = { .today = 1400, .records = 2 };
    for (int i = 0; i < STATS_DAYS; ++i) {
        s.week[i] = (struct stats_day){ .weekday = i, .goal = 6000,
                                         .steps = 200 * (i + 1), .active_ms = i * 60000 };
        snprintf(s.week[i].date, sizeof s.week[i].date, "2026-12-%d", 20 + i);
    }
    return s;
}

bool data_manager_history(struct data_manager *storage, int64_t page, struct health_page *out)
{
    (void)storage;
    CHECK(page == 0);
    *out = (struct health_page){ .count = 2, .rows = { { 0, 77, 98 }, { 0, 84, 96 } } };
    return true;
}

bool data_manager_goal(struct data_manager *p, unsigned goal) { (void)p; (void)goal; abort(); }
bool data_manager_take_goal(struct data_manager *p) { (void)p; return false; }

/* Mock the physical LCD. A frame can span many flushes, each with its own stride. */
int lcd_write_rgb565(int fd, int x1, int y1, int x2, int y2, const uint8_t *src, size_t stride)
{
    (void)fd;
    CHECK(x1 >= 0 && x1 <= x2 && x2 < LCD_WIDTH);
    CHECK(y1 >= 0 && y1 <= y2 && y2 < LCD_HEIGHT);
    size_t n = (size_t)(x2 - x1 + 1) * 2;
    CHECK(stride >= n);
    for (int y = y1; y <= y2; ++y) {
        memcpy(&panel[y][x1], src + (y - y1) * stride, n);
    }
    pixels += (x2 - x1 + 1) * (y2 - y1 + 1);
    ++chunks;
    return 0;
}

/* 一个 LVGL 分块可以产生零个或多个 LCD 窗口。按 LVGL 事件确定帧边界。 */
static void on_flush(lv_event_t *event)
{
    const lv_area_t *a = lv_event_get_param(event);
    lv_draw_buf_t *buf = lv_display_get_buf_active(display);
    for (int y = a->y1; y <= a->y2; ++y) {
        const void *src = lv_draw_buf_goto_xy(buf, 0, y - a->y1);
        CHECK(memcmp(&panel[y][a->x1], src, 2 * lv_area_get_width(a)) == 0);
    }
    ++open_chunks;
    if (lv_display_flush_is_last(display)) {
        ++frames;
        open_chunks = 0;
    }
}

static uint32_t now(void) { return tick; }

static void source(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = finger.point;
    data->state = finger.state;
}

static void advance(unsigned ms)
{
    while (ms--) {
        ++tick;
        stats_screen_update(&stats, lv_screen_active() == stats.screen, false);
        lv_timer_handler();
    }
}

static void press(int x, int y, unsigned ms)
{
    finger.state = LV_INDEV_STATE_PRESSED;
    finger.point = (lv_point_t){ x, y };
    advance(ms);
}

static void release(void)
{
    finger.state = LV_INDEV_STATE_RELEASED;
    advance(900);
}

/* The checksum tracks final visible pixels, including stale pixels left after a scroll. */
static unsigned image(void)
{
    unsigned value = 0;
    for (int y = 0; y < LCD_HEIGHT; ++y)
        for (int x = 0; x < LCD_WIDTH; ++x) value = value * 31u + panel[y][x];
    return value;
}

static void swipe(lv_obj_t *screen, lv_obj_t *pager, int dir, int page)
{
    bool app = screen != stats.screen;
    frames = chunks = pixels = 0;
    CHECK(open_chunks == 0);
    for (int i = 0; i <= 10; ++i) press(120 + dir * (80 - 16 * i), app ? 88 : 128, 35);
    /* 立即松手，让惯性参与吸附，验证双向快滑都不会跨页。 */
    release();
    printf("%s page=%d x=%d frames=%u chunks=%u px=%u image=%08x\n",
           app ? "Apps" : "Stats", page, (int)lv_obj_get_scroll_x(pager),
           frames, chunks, pixels, image());
    CHECK(lv_screen_active() == screen && lv_obj_get_scroll_x(pager) == page * LCD_WIDTH);
    CHECK(frames >= 2 && chunks > 0 && pixels > 0 && !open_chunks);
    if (app) {
        CHECK(strcmp(lv_label_get_text(lv_obj_get_child(screen, 2)), page ? "2 / 2" : "1 / 2") == 0);
    } else {
        const char *name[] = { "Today", "7 days", "History" };
        CHECK(stats.page == page && !strcmp(lv_label_get_text(stats.title), name[page]));
        if (page == 2) CHECK(!strcmp(lv_label_get_text(stats.bpm[0]), "77"));
    }
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(now);
    struct display_port port = { .lcd_fd = -1 };
    display = display_port_create(&port);
    CHECK(display != NULL);
    lv_display_add_event_cb(display, on_flush, LV_EVENT_FLUSH_FINISH, NULL);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(pointer, display);
    lv_indev_set_read_cb(pointer, source);
    lv_obj_t *home = lv_screen_active(), *screens[6];
    for (int i = 0; i < 6; ++i) screens[i] = lv_obj_create(NULL);
    stats_screen_create(&stats, lv_display_get_layer_top(display));
    lv_obj_t *pager = apps_screen_connect(home, screens[0], screens[1], screens[2], screens[3], screens[4],
                        screens[5], stats.screen);
    advance(150);
    CHECK(pixels == LCD_WIDTH * LCD_HEIGHT);
    pixels = chunks = 0;
    lv_obj_invalidate(home);
    advance(100);
    CHECK(!pixels && !chunks && !open_chunks);
    press(118, 130, 90);
    release();
    lv_obj_t *apps = lv_screen_active();
    CHECK(apps != home && apps != stats.screen);
    CHECK(pager != NULL);
    unsigned first = image();
    swipe(apps, pager, 1, 1);
    unsigned second = image();
    CHECK(first != second);
    swipe(apps, pager, -1, 0);
    CHECK(image() == first);
    swipe(apps, pager, 1, 1);
    CHECK(image() == second);
    press(120, 155, 90);
    release();
    CHECK(lv_screen_active() == stats.screen && stats.page == 0);
    unsigned today = image();
    swipe(stats.screen, stats.pager, 1, 1);
    unsigned week = image();
    press(30, 125, 85);
    release();
    CHECK(stats.selection == 0 && strstr(lv_label_get_text(stats.detail), "200 steps"));
    press(210, 125, 85);
    release();
    CHECK(stats.selection == STATS_TODAY && image() == week);
    swipe(stats.screen, stats.pager, 1, 2);
    swipe(stats.screen, stats.pager, -1, 1);
    CHECK(image() == week);
    swipe(stats.screen, stats.pager, -1, 0);
    CHECK(image() == today);
    /* 模拟快速连续翻页，松手到下一划的间隔仅 260 ms。 */
    const int pages[] = { 1, 2, 1, 0 };
    lv_timer_set_period(lv_indev_get_read_timer(pointer), 20);
    for (int j = 0; j < 4; ++j) {
        int dir = j < 2 ? 1 : -1;
        for (int i = 0; i <= 10; ++i) press(120 + dir * (80 - 16 * i), 128, 20);
        finger.state = LV_INDEV_STATE_RELEASED;
        advance(260);
        CHECK(stats.page == pages[j] && lv_obj_get_scroll_x(stats.pager) == pages[j] * LCD_WIDTH);
    }
    CHECK(image() == today);
    press(48, 26, 90);
    release();
    CHECK(lv_screen_active() == apps && image() == second);
    lv_deinit();
    puts("[PASS] Apps and Stats pointer swipes, snap, labels, frame boundaries, pixel round trips");
    return 0;
}
