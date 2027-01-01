/* 只使用虚拟时钟和输入，不启动采样线程、不读取真实健康记录。 */
#include "app/data_manager.h"
#include "app/health_readout.h"
#include "services/time/time_service.h"
#include "ui/components/p6_art.h"
#include "ui/screens/heart_rate_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)
#define TEXT(obj, str) CHECK(!strcmp(lv_label_get_text(obj), str))

static struct heart_rate_screen_view v;
static struct heart_rate_round sensor;
static struct health_readout reading;
static uint32_t tick = 1;
static unsigned flushes, reads;
static lv_indev_data_t input;
static int64_t records;
static bool pending, unavailable;
static unsigned recent_bpm = 76;

struct storage_snapshot data_manager_read(struct data_manager *storage)
{
    (void)storage;
    ++reads;
    return (struct storage_snapshot){ .records = records, .today = -1 };
}

bool data_manager_history(struct data_manager *storage, int64_t index, struct health_page *page)
{
    (void)storage;
    CHECK(v.in_history && records > 0 && index >= 0 && index <= 1);
    if (pending) return false;
    *page = (struct health_page){
        .index = index, .count = index ? 1 : 4, .more = !index, .unavailable = unavailable,
        .rows = { { 1798798140, recent_bpm, 98 }, { 1798794540, 82, 0 },
                  { 1798790940, 0, 97 }, { 0, 75, 96 } }
    };
    if (index) page->rows[0] = (struct health_entry){ 1798787340, 103, 95 };
    return true;
}

bool time_service_read_local(struct tm *local)
{
    *local = (struct tm){ .tm_year = 127, .tm_mday = 1, .tm_hour = 10, .tm_min = 9 };
    return true;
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

static void update(enum heart_rate_round_state state, bool moving)
{
    health_readout_update(&reading, &sensor, state, tick);
    heart_rate_screen_update(&v, &reading, moving, true);
}

static void oxygen(enum blood_oxygen_round_state state, unsigned value)
{
    atomic_store(&sensor.blood_oxygen_state, state);
    atomic_store(&sensor.blood_oxygen_spo2_percent, value);
    atomic_fetch_add(&sensor.blood_oxygen_revision, 1u);
}

static void check_live(void)
{
    lv_screen_load(v.screen);
    update(HEART_RATE_ROUND_STARTING, false);
    CHECK(v.shown_status == P6_H_START);
    update(HEART_RATE_ROUND_NO_CONTACT, false);
    CHECK(!reading.contact && !reading.holding && !v.pulsing && v.shown_status == P6_H_FINGER);
    TEXT(v.bpm, "--");
    TEXT(v.spo2, "--");
    TEXT(v.clock, "10:09");
    TEXT(v.records, "0");
    advance(300);
    unsigned before = flushes;
    for (int i = 0; i < 10; ++i) {
        update(HEART_RATE_ROUND_NO_CONTACT, false);
        advance(100);
    }
    CHECK(flushes == before);
    oxygen(BLOOD_OXYGEN_ROUND_MEASURING, 0);
    update(HEART_RATE_ROUND_MEASURING, false);
    CHECK(v.pulsing && v.shown_status == P6_H_MEASURING && reading.contact);
    advance(90);
    CHECK(lv_image_get_scale(v.heart) > LV_SCALE_NONE);
    atomic_store(&sensor.bpm, 72);
    update(HEART_RATE_ROUND_VALID, false);
    TEXT(v.bpm, "72");
    TEXT(v.spo2, "--");
    atomic_store(&sensor.bpm, 76);
    update(HEART_RATE_ROUND_VALID, false);
    TEXT(v.bpm, "72"); /* 第二个心率等待配对刷新。 */
    records = 5;
    advance(300);
    oxygen(BLOOD_OXYGEN_ROUND_VALID, 98);
    update(HEART_RATE_ROUND_VALID, false);
    CHECK(v.shown_status == P6_H_DONE);
    TEXT(v.bpm, "76");
    TEXT(v.spo2, "98");
    TEXT(v.records, "5");
    update(HEART_RATE_ROUND_VALID, true);
    CHECK(!v.pulsing && v.shown_status == P6_H_STILL);
    TEXT(v.bpm, "76");
    TEXT(v.spo2, "98");
    oxygen(BLOOD_OXYGEN_ROUND_VALID, 0);
    update(HEART_RATE_ROUND_VALID, false);
    CHECK(v.shown_status == P6_H_NONE);
    TEXT(v.spo2, "--");
    oxygen(BLOOD_OXYGEN_ROUND_UNSTABLE, 98);
    update(HEART_RATE_ROUND_UNSTABLE, false);
    CHECK(v.shown_status == P6_H_UNSTABLE && !v.pulsing);
    TEXT(v.bpm, "--");
    TEXT(v.spo2, "--");
    update(HEART_RATE_ROUND_NO_CONTACT, false);
    CHECK(reading.holding && !reading.contact && v.shown_status == P6_H_LAST);
    TEXT(v.bpm, "76");
    TEXT(v.spo2, "98");
    advance(3999);
    update(HEART_RATE_ROUND_NO_CONTACT, false);
    CHECK(reading.holding);
    advance(1);
    update(HEART_RATE_ROUND_NO_CONTACT, false);
    CHECK(!reading.holding && v.shown_status == P6_H_FINGER);
    TEXT(v.bpm, "--");
    TEXT(v.spo2, "--");

    oxygen(BLOOD_OXYGEN_ROUND_MEASURING, 0);
    update(HEART_RATE_ROUND_VALID, false);
    update(HEART_RATE_ROUND_NO_CONTACT, false);
    TEXT(v.bpm, "76");
    TEXT(v.spo2, "--");
    CHECK(reading.holding);
    update(HEART_RATE_ROUND_MEASURING, false);
    CHECK(!reading.holding && reading.contact);
    TEXT(v.bpm, "--");
    update(HEART_RATE_ROUND_ERROR, false);
    CHECK(v.shown_status == P6_M_ERROR && !reading.contact && !v.pulsing);
    update(HEART_RATE_ROUND_MEASURING, false);
    CHECK(v.pulsing);
    unsigned previous = reads;
    heart_rate_screen_update(&v, &reading, false, false);
    advance(500);
    CHECK(reads == previous && !v.pulsing);
    update(HEART_RATE_ROUND_MEASURING, false);
    CHECK(v.pulsing);
}

static void check_history(void)
{
    tap(120, 246);
    CHECK(v.in_history && !v.pulsing && lv_screen_active() == v.screen);
    update(HEART_RATE_ROUND_IDLE, false);
    CHECK(!reading.contact && !reading.holding && v.history.more && v.history.index == 0);
    TEXT(v.history.page_number, "1 / 2");
    TEXT(v.history.pulse[0], "76");
    TEXT(v.history.oxygen[0], "98%");
    TEXT(v.history.oxygen[1], "--");
    TEXT(v.history.pulse[2], "--");
    TEXT(v.history.time[3], "--:--");
    recent_bpm = 79; /* 条数未变，同一条记录被更新。 */
    advance(300);
    update(HEART_RATE_ROUND_IDLE, false);
    TEXT(v.history.pulse[0], "79");
    pending = true;
    tap(194, 245);
    CHECK(v.history.index == 1 && !v.history.more && !lv_obj_is_hidden(v.history.message));
    TEXT(v.history.pulse[0], "");
    pending = false;
    advance(300);
    update(HEART_RATE_ROUND_IDLE, false);
    CHECK(lv_obj_is_hidden(v.history.message) && !v.history.more);
    TEXT(v.history.page_number, "2 / 2");
    TEXT(v.history.pulse[0], "103");
    TEXT(v.history.pulse[1], "");
    tap(194, 245);
    CHECK(v.history.index == 1);
    tap(46, 245);
    CHECK(!v.history.index && v.history.more);
    for (int i = 0; i < 7; ++i) {
        input.point = (lv_point_t){120, 201 - i * 20};
        input.state = LV_INDEV_STATE_PRESSED;
        advance(36);
    }
    input.state = LV_INDEV_STATE_RELEASED;
    advance(100);
    CHECK(v.history.index == 1);
    unavailable = true;
    advance(300);
    update(HEART_RATE_ROUND_IDLE, false);
    CHECK(!lv_obj_is_hidden(v.history.message));
    TEXT(v.history.pulse[0], "");
    records = 0;
    advance(300);
    update(HEART_RATE_ROUND_IDLE, false);
    TEXT(v.history.page_number, "0 / 0");
    CHECK(lv_obj_is_hidden(lv_obj_get_parent(v.history.time[0])));
    CHECK(!v.history.index && !v.history.more);
    records = -1;
    advance(300);
    update(HEART_RATE_ROUND_IDLE, false);
    TEXT(v.history.page_number, "--");
    tap(29, 28);
    CHECK(!v.in_history && lv_screen_active() == v.screen);
    TEXT(v.records, "--");
    TEXT(v.bpm, "--");
    TEXT(v.spo2, "--");
    update(HEART_RATE_ROUND_MEASURING, false);
    tap(29, 28);
    CHECK(!v.pulsing && lv_screen_active() == v.menu);
    lv_screen_load(v.screen);
    CHECK(!v.in_history && v.shown_status == P6_H_START);
    TEXT(v.bpm, "--");
}

int main(void)
{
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
    heart_rate_screen_create(&v);
    check_live();
    check_history();
    lv_deinit();
    puts("[PASS] Health: paired readings, hand motion, four-second hold, history, navigation");
    return 0;
}
