/* 使用真实 LVGL、虚拟时钟和模拟 LCD，不访问触摸芯片、传感器或数据库。 */
#include "app/data_manager.h"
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
static unsigned reads, writes, at_light, snapshots;
static struct storage_snapshot saved = { .today = -1 };

struct storage_snapshot data_manager_read(struct data_manager *storage)
{
    (void)storage;
    ++snapshots;
    return saved;
}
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
                          .tm_wday = 3, .tm_hour = 8, .tm_min = (int)(t / 60), .tm_sec = (int)(t % 60) };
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

static int marker_left(void)
{
    lv_obj_update_layout(home);
    return lv_obj_get_x(watch.marker);
}

static void wrist_wake(void)
{
    step(15001, true);
    step(50, true);
    CHECK(!lit && lv_timer_get_paused(watch.clock_timer));
    screen_idle_request_wake(&idle, display);
    watchface_wrist_wake(&watch);
    step(1, true);
    CHECK(lit && !idle.wake_pending && !watch.wrist_pending);
}

static void check_wrist_light(lv_obj_t *other)
{
    struct stats_day *day = &saved.week[STATS_TODAY];
    day->goal = 8000;
    /* 跨分钟抬腕，时间与统计先就绪，只有光点尚在起点。 */
    step(15001, true);
    step(60001, true);
    CHECK(!lit);
    unsigned old_reads = reads, old_snapshots = snapshots;
    screen_idle_request_wake(&idle, display);
    watchface_wrist_wake(&watch);
    watchface_wrist_wake(&watch); /* 同一轮多次通知仍只消费一次。 */
    step(1, true);
    CHECK(lit && watch.shown_minute == 480 + (int)(tick / 60000));
    CHECK(!strcmp(lv_label_get_text(watch.steps), "6,420"));
    CHECK(marker_left() == 3 && lv_anim_get(watch.marker, NULL));
    step(150, true);
    CHECK(marker_left() > 90 && marker_left() < 178); /* ease-out，中途已过半。 */
    step(190, true);
    CHECK(marker_left() == 178 && !lv_anim_get(watch.marker, NULL));
    CHECK(reads == old_reads + 1 && snapshots == old_snapshots + 1);
    lv_refr_now(display);
    unsigned old_writes = writes;
    step(400, true);
    lv_refr_now(display);
    CHECK(writes == old_writes);

    /* 达标截断，按下即到终点，离页或数据失效时也要立刻取消。 */
    day->goal = 6000;
    wrist_wake();
    CHECK(marker_left() == 3);
    step(80, true);
    lv_obj_send_event(home, LV_EVENT_PRESSED, NULL);
    CHECK(marker_left() == 222 && !lv_anim_get(watch.marker, NULL));
    lv_obj_send_event(home, LV_EVENT_RELEASED, NULL);
    wrist_wake();
    CHECK(lv_anim_get(watch.marker, NULL));
    lv_screen_load(other);
    CHECK(!lv_anim_get(watch.marker, NULL));
    lv_screen_load(home);
    CHECK(marker_left() == 222 && !lv_anim_get(watch.marker, NULL));

    wrist_wake();
    day->date[9] = '1';
    watchface_refresh(&watch);
    CHECK(lv_obj_is_hidden(watch.marker) && !lv_anim_get(watch.marker, NULL));
    wrist_wake();
    CHECK(lv_obj_is_hidden(watch.marker) && !lv_anim_get(watch.marker, NULL));
    day->date[9] = '0';
    watchface_refresh(&watch);
    CHECK(marker_left() == 222 && !lv_anim_get(watch.marker, NULL));
    day->goal = 0;
    wrist_wake();
    CHECK(lv_obj_is_hidden(watch.marker) && !lv_anim_get(watch.marker, NULL));
    day->goal = 8000;
    saved.today = day->steps = 0;
    wrist_wake();
    CHECK(!lv_obj_is_hidden(watch.marker) && marker_left() == 3);
    CHECK(!lv_anim_get(watch.marker, NULL));

    /* 熄屏中止动画。恢复可见但没有抬腕请求时直接显示真实进度。 */
    saved.today = day->steps = 6420;
    wrist_wake();
    CHECK(lv_anim_get(watch.marker, NULL));
    watchface_set_visible(&watch, false);
    CHECK(!lv_anim_get(watch.marker, NULL));
    watchface_set_visible(&watch, true);
    CHECK(marker_left() == 178 && !lv_anim_get(watch.marker, NULL));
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
    CHECK(!strcmp(lv_label_get_text(watch.steps), "--"));
    CHECK(lv_obj_is_hidden(watch.marker));
    saved.today = 6420;
    saved.week[STATS_TODAY] = (struct stats_day){
        .date = "2026-12-30", .steps = 6420, .goal = 8000, .active_ms = 1920000
    };
    watchface_refresh(&watch);
    CHECK(!strcmp(lv_label_get_text(watch.steps), "6,420"));
    CHECK(!strcmp(lv_label_get_text(watch.minutes), "32"));
    CHECK(!lv_obj_is_hidden(watch.marker));
    CHECK(watch.shown_minute == 480);
    lv_refr_now(display);
    const void *digit_before = lv_image_get_src(watch.digits[3]);
    CHECK(lv_obj_get_x(watch.marker) == 178);
    unsigned before = writes;
    step(1100, true);
    lv_refr_now(display);
    CHECK(writes == before);
    saved.today = saved.week[STATS_TODAY].steps = 100000;
    saved.week[STATS_TODAY].active_ms = 86340000;
    watchface_refresh(&watch);
    CHECK(!strcmp(lv_label_get_text(watch.steps), "99999+"));
    CHECK(!strcmp(lv_label_get_text(watch.minutes), "1439"));
    saved.today = saved.week[STATS_TODAY].steps = 6420;
    saved.week[STATS_TODAY].active_ms = 1920000;
    watchface_refresh(&watch);
    screen_idle_start(&idle, display);
    CHECK(lit && writes > 0 && !port.failed);
    step(15001, true);
    CHECK(!lit && !lv_display_is_invalidation_enabled(display));
    unsigned old_writes = writes, old_reads = reads, old_snapshots = snapshots;
    for (int i = 0; i < 1800; ++i) {
        lv_obj_invalidate(home);
        step(50, true);
    }
    CHECK(!lit && writes == old_writes && reads == old_reads && snapshots == old_snapshots);
    saved.week[STATS_TODAY].goal = 6000;
    CHECK(!screen_idle_accept_press(&idle, display));
    CHECK(!screen_idle_accept_press(&idle, display));
    CHECK(!lit && idle.wake_pending);
    step(1, true);
    CHECK(lit && at_light > old_writes && !idle.wake_pending);
    CHECK(watch.shown_minute == 481 && lv_image_get_src(watch.digits[3]) != digit_before);
    CHECK(lv_obj_get_x(watch.marker) == 222);
    saved.week[STATS_TODAY].date[9] = '1'; /* 跨日时旧缓存不得冒充今日。 */
    watchface_refresh(&watch);
    CHECK(lv_obj_is_hidden(watch.marker));
    CHECK(!strcmp(lv_label_get_text(watch.steps), "--"));
    saved.week[STATS_TODAY].date[9] = '0';
    saved.week[STATS_TODAY].goal = 0;
    watchface_refresh(&watch);
    CHECK(lv_obj_is_hidden(watch.marker));
    CHECK(!strcmp(lv_label_get_text(watch.steps), "6,420"));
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
    check_wrist_light(other);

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
    puts("[PASS] Screen idle: no hidden writes, clock sync, touch guard, wake, keep-awake, wrist light");
    return 0;
}
