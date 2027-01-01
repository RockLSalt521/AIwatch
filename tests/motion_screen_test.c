/* 真实 LVGL、虚拟时钟、模拟输入，独立于传感器、LCD 和正式数据库。 */
#include "app/data_manager.h"
#include "services/time/time_service.h"
#include "ui/screens/motion_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)
#define TEXT(obj, str) CHECK(!strcmp(lv_label_get_text(obj), str))

static struct motion_screen_view v;
static struct storage_snapshot saved = { .records = 0, .today = 6420 };
static struct motion_snapshot sample = {
    .ready = true, .moving = true, .steps = 826,
    .accel_g = { .1f, -.3f, -.9f }, .gyro_dps = { 1, -5, 3 },
    .pitch_deg = 12, .roll_deg = -8
};
static unsigned resets, reads, flushes;
static uint32_t tick = 1;
static int day = 1;
static lv_indev_data_t input;

struct storage_snapshot data_manager_read(struct data_manager *storage)
{
    (void)storage;
    ++reads;
    return saved;
}

bool time_service_read_local(struct tm *local)
{
    *local = (struct tm){ .tm_year = 127, .tm_mon = 0, .tm_mday = day, .tm_hour = 10, .tm_min = 9 };
    return day != 0;
}

static void reset(void *context)
{
    CHECK(context == &sample);
    ++resets;
    sample.steps = 0;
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
    data->point = input.point;
    data->state = input.state;
}

static void advance(unsigned ms)
{
    while (ms--) {
        ++tick;
        lv_timer_handler();
    }
}

static void tap(int x, int y)
{
    input.point = (lv_point_t){x, y};
    input.state = LV_INDEV_STATE_PRESSED;
    advance(80);
    input.state = LV_INDEV_STATE_RELEASED;
    advance(90);
}

static void update(void) { motion_screen_update(&v, &sample, 12); }

static void check_overview(lv_obj_t *screen)
{
    lv_screen_load(screen);
    update();
    advance(110);
    CHECK(lv_arc_get_value(v.ring) > 0 && lv_arc_get_value(v.ring) < 144);
    update();
    advance(250);
    CHECK(lv_arc_get_value(v.ring) == 144);
    TEXT(v.today, "6,420");
    TEXT(v.minutes, "32");
    TEXT(v.session, "826");
    CHECK(lv_obj_get_style_text_font(v.session, LV_PART_MAIN) == &lv_font_montserrat_20);
    TEXT(v.clock, "10:09");
    TEXT(v.goal, "8,000");
    unsigned before = flushes;
    for (int i = 0; i < 10; ++i) {
        sample.accel_g[0] += 0.01f;
        update();
        advance(100);
    }
    CHECK(before == flushes); /* 概览不随原始三轴数据重绘。 */
    sample.accel_g[0] = 0.1f;
    update();
}

static void check_details(lv_obj_t *screen)
{
    unsigned before = reads;
    tap(120, 245);
    CHECK(v.in_details && !v.armed && lv_screen_active() == screen);
    CHECK(!lv_obj_is_hidden(v.details) && lv_obj_is_hidden(v.overview));
    TEXT(v.wakes, "12");
    TEXT(v.accel[0], "+0.10");
    TEXT(v.gyro[1], "-5");
    TEXT(v.detail_steps, "826");
    tap(120, 245);
    CHECK(v.armed && resets == 0);
    tap(120, 245);
    CHECK(resets == 0);
    advance(3000);
    update();
    CHECK(!v.armed);
    tap(120, 245);
    motion_screen_suspend(&v);
    CHECK(!v.armed);
    tap(120, 245);
    motion_screen_update(&v, NULL, 12);
    CHECK(!v.armed && !lv_obj_is_clickable(v.reset));
    TEXT(v.accel[1], "--");
    TEXT(v.detail_steps, "--");
    tap(120, 245);
    CHECK(!resets);
    sample.ready = false;
    update();
    CHECK(!lv_obj_is_clickable(v.reset));
    sample.ready = true;
    update();
    tap(120, 245);
    CHECK(v.armed);
    advance(500);
    tap(120, 245);
    CHECK(resets == 1 && !v.armed && !lv_obj_is_clickable(v.reset));
    TEXT(v.detail_steps, "0");
    CHECK(before == reads);
    tap(29, 28);
    CHECK(!v.in_details && lv_screen_active() == screen);
    TEXT(v.session, "0");
    TEXT(v.today, "6,420");
    TEXT(v.minutes, "32");
    tap(29, 28);
    CHECK(lv_screen_active() == v.menu);
}

static void check_limits(lv_obj_t *screen)
{
    lv_screen_load(screen);
    advance(100);
    motion_screen_suspend(&v);
    CHECK(lv_arc_get_value(v.ring) == 144);
    advance(350);
    CHECK(lv_arc_get_value(v.ring) == 144);
    struct stats_day *today = &saved.week[STATS_TODAY];
    today->goal = 5000;
    update();
    TEXT(v.goal, "5,000");
    CHECK(lv_arc_get_value(v.ring) == 180);
    today->steps = saved.today = INT64_MAX;
    sample.steps = UINT32_MAX;
    update();
    TEXT(v.today, "99999+");
    TEXT(v.session, "99999+");
    CHECK(lv_obj_get_style_text_font(v.session, LV_PART_MAIN) == LV_FONT_DEFAULT);
    CHECK(lv_arc_get_value(v.ring) == 180);
    today->goal = 0;
    update();
    TEXT(v.goal, "--");
    CHECK(lv_arc_get_value(v.ring) == 0);
    today->steps = saved.today = 0;
    today->active_ms = 0;
    today->goal = 8000;
    update();
    TEXT(v.today, "0");
    TEXT(v.minutes, "0");
    day = 2;
    update();
    TEXT(v.today, "--");
    TEXT(v.minutes, "--");
    day = 0;
    update();
    TEXT(v.clock, "--:--");
    day = 1;
    saved.today = -1;
    update();
    TEXT(v.today, "--");
    saved.records = -1;
    motion_screen_update(&v, NULL, 12);
    TEXT(v.session, "--");
    CHECK(lv_obj_get_style_text_font(v.session, LV_PART_MAIN) == &lv_font_montserrat_20);
    TEXT(v.goal, "--");
    CHECK(lv_arc_get_value(v.ring) == 0);
    saved.today = today->steps = 4000;
    saved.records = 0;
    update();
    CHECK(lv_arc_get_value(v.ring) == 90);
    tap(29, 28);
    lv_screen_load(screen);
    update();
    tap(120, 245);
    CHECK(v.in_details && lv_arc_get_value(v.ring) == 90);
    tap(120, 245);
    CHECK(v.armed);
    lv_screen_load(v.menu);
    CHECK(!v.armed);
    lv_screen_load(screen);
    CHECK(!v.in_details);
    lv_screen_load(v.menu);
    advance(350);
    CHECK(lv_arc_get_value(v.ring) == 90);
}

int main(void)
{
    saved.week[STATS_TODAY] = (struct stats_day){
        .date = "2027-01-01", .steps = 6420, .goal = 8000, .active_ms = 32 * 60000
    };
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
    v.menu = lv_screen_active();
    lv_obj_t *screen = motion_screen_create(&v, reset, &sample);
    check_overview(screen);
    check_details(screen);
    check_limits(screen);
    lv_deinit();
    puts("[PASS] Motion: arc, steps, quiet overview, sensor details, reset guard and navigation");
    return 0;
}
