/* 虚拟时钟验证菜单导航、翻页吸附、分块和最终像素，不用于计算实机帧率。 */
#include "app/display_port.h"
#include "lcd.h"
#include "services/time/time_service.h"
#include "ui/components/p6_art.h"
#include "ui/screens/apps_screen.h"
#include "ui/screens/motion_screen.h"
#include "ui/screens/heart_rate_screen.h"
#include "ui/screens/stats_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (tick=%u)\n", \
    __LINE__, #x, tick); exit(1); } } while (0)

static uint32_t tick = 1;
static lv_indev_data_t finger;
static struct stats_screen_view stats;
static struct motion_screen_view motion_view;
static struct heart_rate_screen_view health_view;
static lv_obj_t *motion;
static lv_display_t *display;
static lv_obj_t *title_ref;
static uint16_t panel[LCD_HEIGHT][LCD_WIDTH];
static unsigned frames, chunks, pixels, open_chunks;
static struct { unsigned current, calls; } layouts;

static void layout_changed(void *context, unsigned layout)
{
    CHECK(context == &layouts);
    CHECK(layout == (layouts.current + 1) % 3);
    layouts.current = layout;
    ++layouts.calls;
}

/* 与下面的七天样本同步，保证每次进运动页都会绘制有进度的圆弧。 */
bool time_service_read_local(struct tm *local)
{
    *local = (struct tm){ .tm_year = 126, .tm_mon = 11, .tm_mday = 26, .tm_hour = 10 };
    return true;
}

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

/* 用隐藏的参照图取资源地址，不修改待测菜单的标题和布局。 */
static void check_title(lv_obj_t *apps, enum p6_icon name)
{
    CHECK(lv_screen_active() == apps);
    p6_set_image(title_ref, name);
    lv_obj_t *title = lv_obj_get_child(apps, 0);
    CHECK(title && lv_image_get_src(title) == lv_image_get_src(title_ref));
}

/* 图标独占的黑底方框。单看整屏校验值无法区分标题替换和图标缩小。 */
static unsigned icon_pixels(int cx, int cy, int half)
{
    unsigned count = 0;
    for (int y = cy - half; y < cy + half; ++y)
        for (int x = cx - half; x < cx + half; ++x) count += panel[y][x] != 0;
    return count;
}

static void press_icon(lv_obj_t *apps, int x, int y, enum p6_icon name)
{
    check_title(apps, P6_TITLE);
    int half = name == P6_NAME_RUN ? 29 : name == P6_NAME_BACK ? 17 : 23;
    unsigned normal = icon_pixels(x, y, half);
    press(x, y, 110);
    check_title(apps, name);
    unsigned pressed = icon_pixels(x, y, half);
    CHECK(pressed > 0 && pressed < normal);
}

static void cancel_press(lv_obj_t *apps, int x, int y, enum p6_icon name, unsigned menu)
{
    press_icon(apps, x, y, name);
    /* 仍在同一命中圈内，超过 14 px 就应在松手前还原。滑回来也不能重新激活。 */
    press(x + 15, y, 100);
    check_title(apps, P6_TITLE);
    CHECK(image() == menu);
    press(x, y, 65);
    release_for(300);
    CHECK(lv_screen_active() == apps && image() == menu);
}

static void close_menu(lv_obj_t *home, lv_obj_t *apps)
{
    press_icon(apps, 29, 28, P6_NAME_BACK);
    unsigned expanded = icon_pixels(49, 114, 23);
    bool folded = false;
    finger.state = LV_INDEV_STATE_RELEASED;
    for (int i = 0; i < 30; ++i) {
        advance(10);
        if (lv_screen_active() == apps && icon_pixels(49, 114, 23) < expanded) folded = true;
    }
    CHECK(folded && lv_screen_active() == home);
}

/* Info 的内容在本屏内短距离移动。允许不同的刷新相位，不依赖某一帧的坐标。 */
static void release_info(lv_obj_t *info, lv_obj_t *target)
{
    lv_obj_t *back = lv_obj_get_child(info, -1);
    CHECK(back);
    bool shifted = false;
    finger.state = LV_INDEV_STATE_RELEASED;
    for (int i = 0; i < 30; ++i) {
        advance(10);
        if (lv_screen_active() == info && lv_obj_get_style_translate_x(back, LV_PART_MAIN) > 0)
            shifted = true;
    }
    CHECK(shifted && lv_screen_active() == target);
    if (target == info) CHECK(lv_obj_get_style_translate_x(back, LV_PART_MAIN) == 0);
}

static unsigned check_opening(lv_obj_t *home, lv_obj_t *apps)
{
    /* 展开期间，中心图标也不能响应短按或切换标题。 */
    tap(118, 130);
    check_title(apps, P6_TITLE);
    unsigned opening = image();
    press(120, 155, 65);
    check_title(apps, P6_TITLE);
    release_for(350);
    CHECK(lv_screen_active() == apps && image() != opening);
    unsigned settled = image();
    pixels = 0;
    advance(400);
    CHECK(!pixels && !open_chunks);

    /* 再次从表盘展开。在动画中按下，展开结束后才松手。 */
    close_menu(home, apps);
    tap(118, 130);
    CHECK(lv_screen_active() == apps && image() != settled);
    press(120, 155, 230);
    release_for(150);
    CHECK(lv_screen_active() == apps && image() == settled);

    /* 空白、长按、拖离均应恢复静态菜单。 */
    tap(10, 270);
    CHECK(lv_screen_active() == apps && image() == settled);
    press_icon(apps, 120, 155, P6_NAME_RUN);
    advance(700);
    release_for(200);
    check_title(apps, P6_TITLE);
    CHECK(image() == settled);
    cancel_press(apps, 120, 155, P6_NAME_RUN, settled);
    cancel_press(apps, 29, 28, P6_NAME_BACK, settled);
    return settled;
}

/* 等动作结束后，菜单静置不应再触发 LVGL 刷新或写屏。 */
static unsigned still_menu(lv_obj_t *apps)
{
    advance(300);
    CHECK(lv_screen_active() == apps && !open_chunks);
    unsigned before = frames;
    advance(400);
    CHECK(frames == before && !open_chunks);
    return image();
}

static void next_layout(lv_obj_t *apps)
{
    unsigned calls = layouts.calls;
    press(211, 28, 70);
    CHECK(layouts.calls == calls);
    release_for(60);
    CHECK(lv_screen_active() == apps && layouts.calls == calls + 1);
}

static void drag_menu(lv_obj_t *apps, int x, int y, int end_x, int end_y)
{
    unsigned calls = layouts.calls;
    for (int i = 0; i <= 10; ++i) {
        press(x + (end_x - x) * i / 10, y + (end_y - y) * i / 10, 25);
    }
    release_for(600);
    CHECK(lv_screen_active() == apps && layouts.calls == calls);
}

static void check_picker(lv_obj_t *apps, unsigned ring)
{
    CHECK(!layouts.calls);
    press(211, 28, 800);
    release_for(200);
    CHECK(!layouts.calls && image() == ring);
    press(211, 28, 80);
    press(172, 28, 80);
    press(211, 28, 80);
    release_for(200);
    CHECK(!layouts.calls && image() == ring);
    /* 不等前一次过渡结束就继续点，仍应逐次切换，无需选择页。 */
    for (int i = 0; i < 3; ++i) next_layout(apps);
    CHECK(still_menu(apps) == ring && layouts.current == 0);
}

static void check_route(lv_obj_t *apps, int x, int y, lv_obj_t *target)
{
    unsigned before = image();
    press(x, y, 90);
    release_for(300);
    CHECK(lv_screen_active() == target);
    if (target == motion || target == health_view.screen || target == stats.screen) tap(29, 28);
    else tap(120, 234);
    advance(220);
    CHECK(lv_screen_active() == apps && image() == before);
}

static void check_layouts(lv_obj_t *apps, lv_obj_t *const routes[7], unsigned ring)
{
    check_picker(apps, ring);
    next_layout(apps);
    unsigned honey = still_menu(apps);
    CHECK(honey != ring);
    /* 对照列表顺序，逐个确认蜂窝 2、3、2 排布的实际去向。 */
    const lv_point_t centers[] = {
        {120, 159}, {156, 96}, {192, 159}, {156, 222},
        {84, 222}, {48, 159}, {84, 96},
    };
    for (int i = 0; i < 7; ++i)
        check_route(apps, centers[i].x, centers[i].y, routes[i]);
    drag_menu(apps, 120, 159, 120, 72);
    CHECK(image() == honey);

    next_layout(apps);
    unsigned top = still_menu(apps);
    CHECK(top != honey && top != ring);
    for (int i = 0; i < 4; ++i) check_route(apps, 120, 84 + 54 * i, routes[i]);
    drag_menu(apps, 120, 138, 205, 138);
    CHECK(image() == top);
    drag_menu(apps, 120, 246, 120, 58);
    unsigned bottom = still_menu(apps);
    CHECK(bottom != top);
    for (int i = 4; i < 7; ++i) check_route(apps, 120, 84 + 54 * i - 162, routes[i]);
    next_layout(apps);
    CHECK(still_menu(apps) == ring);
    next_layout(apps);
    CHECK(still_menu(apps) == honey);
    next_layout(apps);
    CHECK(still_menu(apps) == bottom);
    drag_menu(apps, 120, 84, 120, 266);
    CHECK(still_menu(apps) == top);
    next_layout(apps);
    CHECK(still_menu(apps) == ring && layouts.calls == 9);
}

/* 不读取菜单内部的页码、滚动偏移或预览编号。由实际显示和返回位置验证末项。 */
static unsigned preview(lv_obj_t *apps, lv_obj_t *home, int x, int y)
{
    unsigned menu = image();
    press(x, y, 90);
    release_for(300);
    lv_obj_t *screen = lv_screen_active();
    CHECK(screen != apps && screen != home && screen != stats.screen);
    unsigned detail = image();
    CHECK(detail != menu);
    tap(120, 234);
    CHECK(still_menu(apps) == menu);
    return detail;
}

static unsigned scroll_bottom(lv_obj_t *apps)
{
    unsigned top = image(), last = top;
    /* 最长为 30 行列表，允许惯性和边界回弹，连续两次画面相同时检查末项。 */
    for (int i = 0; i < 12; ++i) {
        drag_menu(apps, 120, 246, 120, 58);
        unsigned current = image();
        if (current == last) break;
        last = current;
    }
    CHECK(last != top && still_menu(apps) == last);
    return last;
}

static void check_extended(lv_obj_t *home, lv_obj_t *apps, int count)
{
    tap(118, 130);
    unsigned ring[5] = { still_menu(apps) };
    int last = (count - 1) / 7;
    for (int i = 1; i <= last; ++i) {
        drag_menu(apps, 190, 114, 30, 114);
        ring[i] = image();
        for (int j = 0; j < i; ++j) CHECK(ring[i] != ring[j]);
    }
    drag_menu(apps, 190, 114, 30, 114);
    CHECK(image() == ring[last]);
    unsigned detail = preview(apps, home, 120, count == 15 ? 140 : 76);
    next_layout(apps);
    still_menu(apps);
    unsigned honey = scroll_bottom(apps);
    CHECK(preview(apps, home, 192, 246) == detail);
    next_layout(apps);
    still_menu(apps);
    unsigned list = scroll_bottom(apps);
    CHECK(preview(apps, home, 120, 246) == detail);

    next_layout(apps);
    CHECK(still_menu(apps) == ring[last]);
    for (int i = last - 1; i >= 0; --i) {
        drag_menu(apps, 50, 114, 210, 114);
        CHECK(image() == ring[i]);
    }
    next_layout(apps);
    CHECK(still_menu(apps) == honey);
    next_layout(apps);
    CHECK(still_menu(apps) == list && layouts.calls == 5);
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
    const enum p6_icon name[] = { P6_S_TODAY, P6_S_WEEK, P6_H_HISTORY };
    p6_set_image(title_ref, name[page]);
    CHECK(stats.page == page && lv_image_get_src(stats.title) == lv_image_get_src(title_ref));
    if (page == 2) CHECK(!strcmp(lv_label_get_text(stats.history.pulse[0]), "77"));
}

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "7") &&
                     strcmp(argv[1], "15") && strcmp(argv[1], "30"))) {
        fprintf(stderr, "Usage: %s [7|15|30]\n", argv[0]);
        return 2;
    }
    int count = argc == 2 ? atoi(argv[1]) : 7;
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
    title_ref = p6_image(home, P6_TITLE);
    lv_obj_set_hidden(title_ref, true);
    lv_obj_t *info = lv_obj_create(NULL), *settings = lv_obj_create(NULL);
    lv_obj_t *clock_page = lv_obj_create(NULL), *voice = lv_obj_create(NULL);
    lv_obj_t *health = heart_rate_screen_create(&health_view);
    motion = motion_screen_create(&motion_view, NULL, NULL);
    stats_screen_create(&stats, lv_display_get_layer_top(display));
    lv_obj_t *apps = apps_screen_connect(home, info, settings, clock_page, voice,
                                         health, motion, stats.screen, &(struct apps_config){
        .initial_layout = 0, .on_layout = layout_changed, .context = &layouts,
        .preview_count = (unsigned)count,
    });
    CHECK(apps && apps != home && apps != stats.screen);
    motion_view.menu = apps;
    health_view.menu = apps;
    advance(150);
    CHECK(pixels == LCD_WIDTH * LCD_HEIGHT);
    pixels = chunks = 0;
    lv_obj_invalidate(home);
    advance(100);
    CHECK(!pixels && !chunks && !open_chunks);
    if (count != 7) {
        lv_timer_set_period(lv_indev_get_read_timer(pointer), 20);
        check_extended(home, apps, count);
        lv_deinit();
        printf("[PASS] %d apps, ring pages, scroll bounds, last preview, layout memory\n", count);
        return 0;
    }
    unsigned menu = check_opening(home, apps);
    const struct { int x, y; enum p6_icon name; lv_obj_t *screen; } entries[] = {
        {120, 155, P6_NAME_RUN, motion}, {120, 73, P6_NAME_CLOCK, clock_page},
        {191, 114, P6_NAME_HEALTH, health}, {191, 196, P6_NAME_VOICE, voice},
        {120, 237, P6_NAME_SETTINGS, settings},
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; ++i) {
        press_icon(apps, entries[i].x, entries[i].y, entries[i].name);
        release_for(100);
        CHECK(lv_screen_active() == entries[i].screen);
        if (entries[i].screen == motion) {
            tap(120, 244);
            CHECK(lv_screen_active() == motion && motion_view.in_details);
            tap(29, 28);
            CHECK(lv_screen_active() == motion && !motion_view.in_details);
            tap(29, 28);
        } else if (entries[i].screen == health) {
            tap(120, 244);
            CHECK(lv_screen_active() == health && health_view.in_history);
            tap(29, 28);
            CHECK(lv_screen_active() == health && !health_view.in_history);
            tap(29, 28);
        } else tap(120, 234);
        /* 从应用返回后，100 ms 内应已恢复完整菜单，不重播展开。 */
        CHECK(lv_screen_active() == apps && image() == menu);
    }
    press_icon(apps, 49, 196, P6_NAME_INFO);
    release_info(info, info);
    press(120, 234, 90);
    release_info(info, apps);
    CHECK(image() == menu);
    press_icon(apps, 49, 114, P6_NAME_STATS);
    release_for(100);
    CHECK(lv_screen_active() == stats.screen && stats.page == 0);
    unsigned today = image();
    swipe_stats(1, 1);
    unsigned week = image();
    press(30, 125, 85);
    release_for(900);
    CHECK(stats.selection == 0 && !strcmp(lv_label_get_text(stats.detail), "200"));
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
    tap(29, 28);
    CHECK(lv_screen_active() == apps && image() == menu);
    lv_obj_t *routes[] = { motion, clock_page, health, voice, settings, info, stats.screen };
    check_layouts(apps, routes, menu);
    close_menu(home, apps);
    lv_deinit();
    puts("[PASS] Three layouts, seven routes, layout memory, touch guards, Info slide, fold and Stats swipes");
    return 0;
}
