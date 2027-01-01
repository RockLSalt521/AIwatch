/* 真正的 LVGL 分页与输入，时间、统计快照和历史记录均由内存提供。 */
#include "app/data_manager.h"
#include "services/time/time_service.h"
#include "ui/screens/stats_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)
#define TEXT(obj, str) CHECK(!strcmp(lv_label_get_text(obj), str))

static struct stats_screen_view v;
static struct storage_snapshot saved = { .today = 6420, .records = 5 };
static uint32_t tick = 1;
static unsigned flushes, reads, saves;
static int day = 26;
static bool reject, pending, notice;
static lv_indev_data_t input;

static void seed(void)
{
    static const unsigned steps[] = {5280, 7140, 0, 9200, 5760, 7380, 6420};
    static const unsigned minutes[] = {25, 36, 0, 47, 28, 38, 32};
    for (unsigned i = 0; i < STATS_DAYS; ++i) {
        struct stats_day *d = &saved.week[i];
        *d = (struct stats_day){ .weekday = i, .steps = steps[i], .goal = 8000,
                                 .active_ms = minutes[i] * 60000 };
        snprintf(d->date, sizeof d->date, "2026-12-%u", 20 + i);
    }
}

struct storage_snapshot data_manager_read(struct data_manager *storage)
{
    (void)storage;
    ++reads;
    return saved;
}

bool data_manager_goal(struct data_manager *storage, unsigned goal)
{
    (void)storage;
    CHECK(statistics_valid_goal(goal));
    ++saves;
    if (reject) return false;
    saved.week[STATS_TODAY].goal = goal;
    return true;
}

bool data_manager_take_goal(struct data_manager *storage)
{
    (void)storage;
    bool result = notice;
    notice = false;
    return result;
}

bool data_manager_history(struct data_manager *storage, int64_t index, struct health_page *page)
{
    (void)storage;
    CHECK(v.page == 2 && saved.records > 0 && index >= 0 && index < 2);
    if (pending) return false;
    *page = (struct health_page){
        .index = index, .count = index ? 1 : 4, .more = !index,
        .rows = { { 1798200000, 76, 98 }, { 1798113600, 75, 97 },
                  { 1798027200, 74, 98 }, { 1797940800, 73, 97 } }
    };
    if (index) page->rows[0] = (struct health_entry){ 1797854400, 72, 98 };
    return true;
}

bool time_service_read_local(struct tm *local)
{
    *local = (struct tm){ .tm_year = 126, .tm_mon = 11, .tm_mday = day,
                          .tm_wday = 6, .tm_hour = 10, .tm_min = 9 };
    return day != 0;
}

static uint32_t now(void) { return tick; }

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)data;
    CHECK(area->x1 >= 0 && area->x2 < 240 && area->y1 >= 0 && area->y2 < 280);
    ++flushes;
    lv_display_flush_ready(display);
}

static void pointer(lv_indev_t *device, lv_indev_data_t *data)
{
    (void)device;
    *data = input;
}

static void advance(unsigned ms)
{
    while (ms--) {
        ++tick;
        stats_screen_update(&v, lv_screen_active() == v.screen, false);
        lv_timer_handler();
    }
}

static void press(int x, int y, unsigned ms)
{
    input.point = (lv_point_t){x, y};
    input.state = LV_INDEV_STATE_PRESSED;
    advance(ms);
}

static void release(unsigned ms)
{
    input.state = LV_INDEV_STATE_RELEASED;
    advance(ms);
}

static void tap(int x, int y)
{
    press(x, y, 80);
    release(90);
}

static void swipe(int dir, int page)
{
    for (int i = 0; i <= 10; ++i) press(120 + dir * (80 - 16 * i), 128, 35);
    release(900);
    CHECK(lv_screen_active() == v.screen && v.page == page);
    CHECK(lv_obj_get_scroll_x(v.pager) == page * 240);
}

static void check_today(void)
{
    CHECK(v.valid && !v.page && lv_obj_is_hidden(v.message));
    TEXT(v.clock, "10:09");
    TEXT(v.steps, "6,420");
    TEXT(v.goal, "8,000");
    TEXT(v.minutes, "32");
    TEXT(v.seconds, "00");
    TEXT(v.percent, "80%");
    CHECK(lv_arc_get_value(v.ring) == 144);
    unsigned before = flushes;
    advance(1000);
    CHECK(before == flushes);
}

static void check_week(void)
{
    static const char *const values[] = {"5,280", "7,140", "0", "9,200", "5,760", "7,380", "6,420"};
    swipe(1, 1);
    TEXT(v.total, "41,180");
    TEXT(v.average, "5,883");
    TEXT(v.days, "7");
    TEXT(v.date, "2026-12-26");
    for (int i = 0; i < STATS_DAYS; ++i) {
        tap(120 + (i - 3) * 31, 125);
        CHECK(v.selection == i && lv_obj_is_hidden(v.empty));
        TEXT(v.detail, values[i]);
        TEXT(v.date, saved.week[i].date);
    }
    tap(89, 125);
    TEXT(v.detail, "0");
    TEXT(v.active, "0");
    const struct stats_day zero = saved.week[2];
    saved.week[2].steps = -1;
    advance(300);
    CHECK(!lv_obj_is_hidden(v.empty) && lv_obj_is_hidden(v.detail));
    TEXT(v.days, "6");
    TEXT(v.average, "6,863");
    saved.week[2] = zero;
    saved.week[3].goal = 0;
    saved.week[3].active_ms = -1;
    tap(120, 125);
    TEXT(v.detail, "9,200");
    TEXT(v.target, "--");
    TEXT(v.active, "--");
    seed();
    advance(300);
    TEXT(v.target, "8,000");
    swipe(1, 2);
    swipe(-1, 1);
    swipe(-1, 0);
}

static void check_goal(void)
{
    tap(120, 120);
    CHECK(lv_screen_active() == v.editor && lv_roller_get_selected(v.roller) == 15);
    unsigned before = reads;
    advance(600);
    CHECK(before == reads);
    for (int i = 0; i <= 6; ++i) press(120, 152 - i * 10, 35);
    release(600);
    CHECK(lv_roller_get_selected(v.roller) > 15);
    tap(70, 246);
    CHECK(lv_screen_active() == v.screen && !saves);
    TEXT(v.goal, "8,000");
    tap(120, 120);
    CHECK(lv_roller_get_selected(v.roller) == 15);
    lv_roller_set_selected(v.roller, 11, LV_ANIM_OFF);
    reject = true;
    tap(170, 246);
    CHECK(lv_screen_active() == v.editor && !lv_obj_is_hidden(v.editor_status));
    CHECK(saves == 1 && saved.week[STATS_TODAY].goal == 8000);
    reject = false;
    tap(170, 246);
    CHECK(lv_screen_active() == v.screen && saves == 2);
    TEXT(v.goal, "6,000");
    TEXT(v.percent, "100%");
    CHECK(lv_arc_get_value(v.ring) == 180);
    notice = true;
    advance(600);
    CHECK(notice && !v.notice_visible);
    stats_screen_update(&v, true, true);
    CHECK(!notice && v.notice_visible && !lv_obj_is_hidden(v.notice));
    advance(100);
    CHECK(!v.notice_visible && lv_obj_is_hidden(v.notice));
}

static void check_history(void)
{
    tap(120, 236);
    CHECK(v.page == 2 && v.history.more && v.history.index == 0);
    TEXT(v.history.page_number, "1 / 2");
    TEXT(v.history.pulse[0], "76");
    TEXT(v.history.oxygen[0], "98%");
    advance(300);
    unsigned before = flushes;
    advance(1000);
    CHECK(flushes == before);
    pending = true;
    tap(194, 238);
    CHECK(v.history.index == 1 && !lv_obj_is_hidden(v.history.message));
    TEXT(v.history.pulse[0], "");
    pending = false;
    advance(300);
    TEXT(v.history.page_number, "2 / 2");
    TEXT(v.history.pulse[0], "72");
    TEXT(v.history.pulse[1], "");
    CHECK(!v.history.more);
    tap(46, 238);
    CHECK(v.history.index == 0 && v.history.more);
    for (int i = 0; i < 7; ++i) press(120, 201 - 20 * i, 36);
    release(300);
    CHECK(v.page == 2 && v.history.index == 1);
    for (int i = 0; i < 7; ++i) press(120, 81 + 20 * i, 36);
    release(300);
    CHECK(v.page == 2 && v.history.index == 0);
    swipe(-1, 1);
    swipe(-1, 0);
}

static void check_unavailable(void)
{
    saved.records = -1;
    advance(300);
    CHECK(!v.valid && !lv_obj_is_hidden(v.message));
    swipe(1, 1);
    swipe(1, 2);
    CHECK(lv_obj_is_hidden(v.message));
    TEXT(v.history.page_number, "--");
    saved.records = 5;
    day = 0;
    advance(300);
    TEXT(v.history.pulse[0], "76");
    swipe(-1, 1);
    swipe(-1, 0);
    CHECK(!v.valid && !lv_obj_is_hidden(v.message));
    TEXT(v.clock, "--:--");
    day = 27;
    advance(300);
    CHECK(!v.valid); /* 午夜后不显示上一日的数据。 */
    day = 26;
    advance(300);
    CHECK(v.valid && lv_obj_is_hidden(v.message));
    for (int i = 0; i < STATS_DAYS; ++i) saved.week[i].steps = 0;
    saved.today = 0;
    advance(300);
    TEXT(v.steps, "0");
    CHECK(lv_arc_get_value(v.ring) == 0);
    TEXT(v.average, "0");
    TEXT(v.total, "0");
    saved.today = saved.week[STATS_TODAY].steps = 100000;
    advance(300);
    TEXT(v.steps, "100,000");
    TEXT(v.percent, "100%");
    CHECK(lv_arc_get_value(v.ring) == 180);
}

int main(void)
{
    seed();
    lv_init();
    lv_tick_set_cb(now);
    lv_display_t *display = lv_display_create(240, 280);
    static uint16_t pixels[240 * 28];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, pixels, NULL, sizeof pixels, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(device, pointer);
    stats_screen_create(&v, lv_display_get_layer_top(display));
    lv_screen_load(v.screen);
    advance(300);
    check_today();
    check_week();
    check_goal();
    check_history();
    check_unavailable();
    lv_deinit();
    puts("[PASS] Stats: today, weekly selection, goal editor, history, offline and rollover");
    return 0;
}
