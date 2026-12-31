/* 虚拟时钟验证菜单导航、翻页吸附、分块和最终像素，不用于计算实机帧率。 */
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

static void release_for(unsigned ms)
{
    finger.state = LV_INDEV_STATE_RELEASED;
    advance(ms);
}

static void tap(int x, int y)
{
    press(x, y, 90);
    release_for(100);
}

/* The checksum tracks final visible pixels, including stale pixels left after a scroll. */
static unsigned image(void)
{
    unsigned value = 0;
    for (int y = 0; y < LCD_HEIGHT; ++y)
        for (int x = 0; x < LCD_WIDTH; ++x) value = value * 31u + panel[y][x];
    return value;
}

static unsigned check_opening(lv_obj_t *home, lv_obj_t *apps)
{
    /* 展开约 250 ms。中心图标在展开期间也不能响应短按。 */
    tap(118, 130);
    CHECK(lv_screen_active() == apps);
    unsigned opening = image();
    press(120, 155, 65);
    release_for(350);
    CHECK(lv_screen_active() == apps && image() != opening);
    unsigned settled = image();
    pixels = 0;
    advance(400);
    CHECK(!pixels && !open_chunks);

    /* 再次从表盘展开。在动画中按下，展开结束后才松手。 */
    tap(29, 28);
    CHECK(lv_screen_active() == home);
    tap(118, 130);
    CHECK(lv_screen_active() == apps && image() != settled);
    press(120, 155, 230);
    release_for(150);
    CHECK(lv_screen_active() == apps && image() == settled);

    /* 空白、长按、滑离后回到按下点，都不应打开应用。 */
    tap(10, 270);
    CHECK(lv_screen_active() == apps);
    press(120, 155, 800);
    release_for(100);
    CHECK(lv_screen_active() == apps);
    press(120, 155, 65);
    press(142, 155, 65);
    press(120, 155, 65);
    release_for(100);
    CHECK(lv_screen_active() == apps && image() == settled);
    return settled;
}

static void swipe_stats(int dir, int page)
{
    frames = chunks = pixels = 0;
    CHECK(open_chunks == 0);
    for (int i = 0; i <= 10; ++i) press(120 + dir * (80 - 16 * i), 128, 35);
    /* 立即松手，让惯性参与吸附，验证双向快滑都不会跨页。 */
    release_for(900);
    printf("Stats page=%d x=%d frames=%u chunks=%u px=%u image=%08x\n",
           page, (int)lv_obj_get_scroll_x(stats.pager),
           frames, chunks, pixels, image());
    CHECK(lv_screen_active() == stats.screen && lv_obj_get_scroll_x(stats.pager) == page * LCD_WIDTH);
    CHECK(frames >= 2 && chunks > 0 && pixels > 0 && !open_chunks);
    const char *name[] = { "Today", "7 days", "History" };
    CHECK(stats.page == page && !strcmp(lv_label_get_text(stats.title), name[page]));
    if (page == 2) CHECK(!strcmp(lv_label_get_text(stats.bpm[0]), "77"));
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
    lv_obj_t *home = lv_screen_active();
    lv_obj_t *info = lv_obj_create(NULL), *settings = lv_obj_create(NULL);
    lv_obj_t *clock_page = lv_obj_create(NULL), *voice = lv_obj_create(NULL);
    lv_obj_t *health = lv_obj_create(NULL), *motion = lv_obj_create(NULL);
    stats_screen_create(&stats, lv_display_get_layer_top(display));
    lv_obj_t *apps = apps_screen_connect(home, info, settings, clock_page, voice,
                                         health, motion, stats.screen);
    CHECK(apps && apps != home && apps != stats.screen);
    advance(150);
    CHECK(pixels == LCD_WIDTH * LCD_HEIGHT);
    pixels = chunks = 0;
    lv_obj_invalidate(home);
    advance(100);
    CHECK(!pixels && !chunks && !open_chunks);
    unsigned menu = check_opening(home, apps);
    const struct { int x, y; lv_obj_t *screen; } entries[] = {
        {120, 155, motion}, {120, 73, clock_page}, {191, 114, health},
        {191, 196, voice},  {120, 237, settings},  {49, 196, info},
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; ++i) {
        tap(entries[i].x, entries[i].y);
        CHECK(lv_screen_active() == entries[i].screen);
        tap(120, 234);
        /* 从应用返回后，100 ms 内应已恢复完整菜单，不重播展开。 */
        CHECK(lv_screen_active() == apps && image() == menu);
    }
    tap(49, 114);
    CHECK(lv_screen_active() == stats.screen && stats.page == 0);
    unsigned today = image();
    swipe_stats(1, 1);
    unsigned week = image();
    press(30, 125, 85);
    release_for(900);
    CHECK(stats.selection == 0 && strstr(lv_label_get_text(stats.detail), "200 steps"));
    press(210, 125, 85);
    release_for(900);
    CHECK(stats.selection == STATS_TODAY && image() == week);
    swipe_stats(1, 2);
    swipe_stats(-1, 1);
    CHECK(image() == week);
    swipe_stats(-1, 0);
    CHECK(image() == today);
    /* 模拟快速连续翻页，松手到下一划的间隔仅 260 ms。 */
    const int pages[] = { 1, 2, 1, 0 };
    lv_timer_set_period(lv_indev_get_read_timer(pointer), 20);
    for (int j = 0; j < 4; ++j) {
        int dir = j < 2 ? 1 : -1;
        for (int i = 0; i <= 10; ++i) press(120 + dir * (80 - 16 * i), 128, 20);
        release_for(260);
        CHECK(stats.page == pages[j] && lv_obj_get_scroll_x(stats.pager) == pages[j] * LCD_WIDTH);
    }
    CHECK(image() == today);
    tap(48, 26);
    CHECK(lv_screen_active() == apps && image() == menu);
    tap(29, 28);
    CHECK(lv_screen_active() == home);
    lv_deinit();
    puts("[PASS] Apps opening, touch guards, seven routes and back, Stats swipes, snap, labels and pixels");
    return 0;
}
