#define _POSIX_C_SOURCE 200809L
#include "stats_screen.h"
#include "ui/components/pager.h"
#include "ui/components/clock_controls.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    WIDTH = 240, HEIGHT = 202, TODAY = 0, WEEK = 1, HISTORY = 2,
    WHITE = 0xF2F6FC, MUTED = 0xA6B9CF, TRACK = 0x24374B,
    BLUE = 0x61BDFF, GREEN = 0x64EBBE, PANEL = 0x1B2B3C
};

static lv_obj_t *box(lv_obj_t *parent, int w, int h, int x, int y)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_scroll_chain_hor(obj, true);
    lv_obj_set_clickable(obj, false);
    return obj;
}

static void fill(lv_obj_t *obj, uint32_t color, int radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, uint32_t color, int x, int y)
{
    return clock_label(parent, text, LV_FONT_DEFAULT, color, x, y);
}

static void open_goal(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    struct storage_snapshot saved = data_manager_read(v->storage);
    unsigned goal = saved.week[STATS_TODAY].goal;
    if (saved.today < 0 || !statistics_valid_goal(goal)) {
        return;
    }
    lv_roller_set_selected(v->roller, goal / GOAL_INTERVAL - 1, LV_ANIM_OFF);
    lv_label_set_text(v->editor_status, "Steps per day");
    lv_screen_load(v->editor);
}

static void cancel_goal(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    lv_screen_load(v->screen);
}

static void save_goal(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    unsigned index = lv_roller_get_selected(v->roller);
    lv_roller_set_selected(v->roller, index, LV_ANIM_OFF);
    if (data_manager_goal(v->storage, (index + 1) * GOAL_INTERVAL)) {
        lv_screen_load(v->screen);
    } else {
        lv_label_set_text(v->editor_status, "Cannot save. Retry");
    }
}

static void create_editor(struct stats_screen_view *v)
{
    v->editor = clock_page();
    clock_label(v->editor, "Daily goal", &lv_font_montserrat_20, WHITE, 0, 16);
    char options[6 * (GOAL_LIMIT / GOAL_INTERVAL)];
    size_t used = 0;
    for (unsigned n = GOAL_INTERVAL; n <= GOAL_LIMIT; n += GOAL_INTERVAL) {
        used += (size_t)snprintf(options + used, sizeof options - used,
                                 "%s%u", used ? "\n" : "", n);
    }
    v->roller = lv_roller_create(v->editor);
    lv_obj_remove_style_all(v->roller);
    fill(v->roller, PANEL, 18);
    lv_obj_set_style_text_font(v->roller, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(v->roller, lv_color_hex(MUTED), 0);
    lv_obj_set_style_text_align(v->roller, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(v->roller, 15, 0);
    lv_obj_set_style_bg_color(v->roller, lv_color_hex(0x155551), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(v->roller, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_text_color(v->roller, lv_color_hex(GREEN), LV_PART_SELECTED);
    lv_roller_set_options(v->roller, options, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_size(v->roller, 164, 123);
    lv_obj_align(v->roller, LV_ALIGN_TOP_MID, 0, 51);
    v->editor_status = label(v->editor, "", MUTED, 0, 182);
    lv_obj_t *cancel = clock_button(v->editor, 92, 45, -51, 211, TRACK);
    lv_obj_t *save = clock_button(v->editor, 92, 45, 51, 211, 0x166D63);
    clock_button_text(cancel, "Cancel");
    clock_button_text(save, "Save");
    lv_obj_add_event_cb(cancel, cancel_goal, LV_EVENT_CLICKED, v);
    lv_obj_add_event_cb(save, save_goal, LV_EVENT_CLICKED, v);
}

static void create_today(struct stats_screen_view *v)
{
    /* 进度弧只绘图，整块区域响应短按，横向滑动仍交给分页容器。 */
    lv_obj_t *tap = box(v->today, 192, 168, 0, 0);
    lv_obj_set_clickable(tap, true);
    lv_obj_add_event_cb(tap, open_goal, LV_EVENT_SHORT_CLICKED, v);
    v->ring = lv_arc_create(tap);
    lv_obj_remove_style_all(v->ring);
    lv_obj_set_size(v->ring, 134, 134);
    lv_obj_align(v->ring, LV_ALIGN_TOP_MID, 0, 2);
    lv_obj_set_clickable(v->ring, false);
    lv_obj_set_scrollable(v->ring, false);
    lv_obj_set_style_arc_width(v->ring, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_width(v->ring, 10, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(v->ring, lv_color_hex(TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(v->ring, true, LV_PART_INDICATOR);
    lv_arc_set_rotation(v->ring, 270);
    lv_arc_set_bg_angles(v->ring, 0, 360);
    lv_arc_set_range(v->ring, 0, 1000);
    lv_arc_set_value(v->ring, 0);
    label(tap, "STEPS", MUTED, 0, 30);
    v->steps = clock_label(tap, "", &lv_font_montserrat_20, WHITE, 0, 56);
    v->percent = label(tap, "", BLUE, 0, 90);
    v->goal = label(tap, "", BLUE, 0, 145);
    lv_obj_t *activity = box(v->today, 186, 30, 0, 171);
    fill(activity, PANEL, 12);
    v->active = label(activity, "", GREEN, 0, 6);
}

static void render_today(struct stats_screen_view *v, const struct stats_day *day)
{
    char text[64];
    bool reached = day->steps >= day->goal;
    lv_color_t accent = lv_color_hex(reached ? GREEN : BLUE);
    lv_obj_set_style_arc_color(v->ring, accent, LV_PART_INDICATOR);
    lv_arc_set_value(v->ring, reached ? 1000 : (int32_t)(day->steps * 1000 / day->goal));
    snprintf(text, sizeof text, "%" PRId64, day->steps);
    lv_label_set_text(v->steps, text);
    if (reached) {
        lv_label_set_text(v->percent, LV_SYMBOL_OK " Done");
    } else {
        snprintf(text, sizeof text, "%" PRId64 "%%", day->steps * 100 / day->goal);
        lv_label_set_text(v->percent, text);
    }
    lv_obj_set_style_text_color(v->percent, accent, 0);
    snprintf(text, sizeof text, "Goal  %u   " LV_SYMBOL_RIGHT, day->goal);
    lv_label_set_text(v->goal, text);
    int64_t seconds = day->active_ms / 1000;
    snprintf(text, sizeof text, "Active   %" PRId64 "m %02" PRId64 "s",
             seconds / 60, seconds % 60);
    lv_label_set_text(v->active, text);
}

static void pick_day(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    for (int i = 0; i < STATS_DAYS; ++i) {
        if (v->column[i] == lv_event_get_current_target(event)) {
            v->selection = i;
            v->dirty = true;
            break;
        }
    }
}

static void create_week(struct stats_screen_view *v)
{
    v->total = clock_label(v->week, "", &lv_font_montserrat_20, WHITE, 0, 1);
    v->average = label(v->week, "", MUTED, 0, 28);
    for (int i = 0; i < STATS_DAYS; ++i) {
        lv_obj_t *col = box(v->week, 29, 101, (i - 3) * 30, 49);
        v->column[i] = col;
        lv_obj_set_clickable(col, true);
        lv_obj_add_event_cb(col, pick_day, LV_EVENT_SHORT_CLICKED, v);
        v->bar[i] = box(col, 15, 2, 0, 0);
        lv_obj_align(v->bar[i], LV_ALIGN_BOTTOM_MID, 0, -26);
        v->weekday[i] = label(col, "", MUTED, 0, 79);
    }
    v->detail = label(v->week, "", WHITE, 0, 157);
    v->target = label(v->week, "", MUTED, 0, 179);
}

static void render_week(struct stats_screen_view *v, const struct stats_day *week)
{
    static const char *const names[] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };
    struct stats_summary sum = statistics_summarize(week);
    char text[64];
    snprintf(text, sizeof text, "%" PRId64 " steps", sum.total);
    lv_label_set_text(v->total, text);
    snprintf(text, sizeof text, "Avg %" PRId64 "   /   %u days logged", sum.average, sum.days);
    lv_label_set_text(v->average, text);
    for (int i = 0; i < STATS_DAYS; ++i) {
        const struct stats_day *day = week + i;
        uint32_t color = day->steps < 0 ? 0x526578 :
                         (day->goal && day->steps >= day->goal) ? GREEN :
                         i == STATS_TODAY ? BLUE : 0x6594CC;
        fill(v->column[i], i == v->selection ? TRACK : 0x111822, 10);
        fill(v->bar[i], color, 7);
        int h = day->steps > 0 ? 6 + (int)(day->steps * 62 / sum.peak) :
                day->steps == 0 ? 4 : 1;
        lv_obj_set_height(v->bar[i], h);
        lv_label_set_text(v->weekday[i], names[day->weekday]);
        lv_obj_set_style_text_color(v->weekday[i],
                                    lv_color_hex(i == STATS_TODAY ? BLUE : WHITE), 0);
    }
    const struct stats_day *day = week + v->selection;
    if (day->steps < 0) {
        lv_label_set_text(v->detail, day->date);
        lv_label_set_text(v->target, "No record");
    } else {
        snprintf(text, sizeof text, "%s    %" PRId64 " steps", day->date, day->steps);
        lv_label_set_text(v->detail, text);
        if (day->goal) {
            snprintf(text, sizeof text, "Goal %u   /   %" PRId64 " min", day->goal,
                     day->active_ms / 60000);
            lv_label_set_text(v->target, text);
        } else {
            lv_label_set_text(v->target, "Goal --   /   Active --");
        }
    }
}

static void turn_history(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    bool older = lv_event_get_current_target(event) == v->next;
    if (lv_event_get_code(event) == LV_EVENT_GESTURE) {
        lv_indev_t *input = lv_indev_active();
        if (!input) {
            return;
        }
        lv_dir_t dir = lv_indev_get_gesture_dir(input);
        if (dir != LV_DIR_TOP && dir != LV_DIR_BOTTOM) {
            return;
        }
        older = dir == LV_DIR_TOP;
        lv_indev_wait_release(input);
    }
    if ((older && v->more) || (!older && v->history_index > 0)) {
        v->history_index += older ? 1 : -1;
        v->more = false;
        v->dirty = true;
    }
}

static void create_history(struct stats_screen_view *v)
{
    lv_obj_t *list = v->history;
    lv_obj_set_clickable(list, true);
    lv_obj_set_gesture_bubble(list, false);
    lv_obj_add_event_cb(list, turn_history, LV_EVENT_GESTURE, v);
    label(list, "Measured", MUTED, -69, 1);
    label(list, "BPM", MUTED, 7, 1);
    label(list, "Est. SpO2", MUTED, 73, 1);
    for (int i = 0; i < HISTORY_PAGE_SIZE; ++i) {
        lv_obj_t *row = box(list, 222, 34, 0, 20 + 35 * i);
        if (i % 2 == 0) {
            fill(row, PANEL, 9);
        }
        v->date[i] = label(row, "", WHITE, -69, 0);
        lv_obj_set_style_text_align(v->date[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(v->date[i], 0, 0);
        v->bpm[i] = clock_label(row, "", &lv_font_montserrat_20, 0xFF9C9C, 7, 5);
        v->spo2[i] = label(row, "", BLUE, 73, 9);
    }
    v->empty = label(list, "", MUTED, 0, 79);
    v->prev = clock_button(list, 56, 38, -74, 163, TRACK);
    v->next = clock_button(list, 56, 38, 74, 163, TRACK);
    clock_button_text(v->prev, LV_SYMBOL_UP);
    clock_button_text(v->next, LV_SYMBOL_DOWN);
    v->page_number = label(list, "", WHITE, 0, 173);
    lv_obj_add_event_cb(v->prev, turn_history, LV_EVENT_SHORT_CLICKED, v);
    lv_obj_add_event_cb(v->next, turn_history, LV_EVENT_SHORT_CLICKED, v);
}

static void render_history(struct stats_screen_view *v, const struct health_page *page,
                           int64_t count)
{
    char text[48];
    v->more = page && page->more;
    lv_obj_set_disabled(v->prev, !v->history_index);
    lv_obj_set_disabled(v->next, !v->more);
    lv_label_set_text(v->empty, !page ? "Loading..." :
                      page->unavailable ? "Retrying..." : page->count ? "" : "No measurements");
    snprintf(text, sizeof text, "%" PRId64 " / %" PRId64,
             count ? v->history_index + 1 : 0, (count + HISTORY_PAGE_SIZE - 1) / HISTORY_PAGE_SIZE);
    lv_label_set_text(v->page_number, text);
    for (unsigned i = 0; i < HISTORY_PAGE_SIZE; ++i) {
        if (!page || i >= page->count) {
            lv_label_set_text(v->date[i], "");
            lv_label_set_text(v->bpm[i], "");
            lv_label_set_text(v->spo2[i], "");
            continue;
        }
        const struct health_entry *r = &page->rows[i];
        struct tm tm;
        time_t t = (time_t)r->measured_at;
        if (t > 0 && localtime_r(&t, &tm) && strftime(text, sizeof text, "%y-%m-%d\n%H:%M", &tm)) {
            lv_label_set_text(v->date[i], text);
        } else {
            lv_label_set_text(v->date[i], "Pending");
        }
        snprintf(text, sizeof text, "%u", r->bpm);
        lv_label_set_text(v->bpm[i], r->bpm ? text : "--");
        snprintf(text, sizeof text, "%u%%", r->spo2);
        lv_label_set_text(v->spo2[i], r->spo2 ? text : "--");
    }
}

static void select_page(struct stats_screen_view *v, int index)
{
    static const char *const titles[] = { "Today", "7 days", "History" };
    v->page = index;
    v->dirty = true;
    lv_label_set_text(v->title, titles[index]);
    for (int i = 0; i < 3; ++i) {
        fill(v->dots[i], i == index ? GREEN : 0x41546B, 4);
        lv_obj_set_width(v->dots[i], i == index ? 16 : 6);
    }
}

static void on_scroll(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    int index = (lv_obj_get_scroll_x(v->pager) + WIDTH / 2) / WIDTH;
    if (index >= TODAY && index <= HISTORY && v->page != index) {
        select_page(v, index);
    }
}

static void on_enter(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    v->selection = STATS_TODAY;
    v->history_index = 0;
    lv_obj_scroll_to_x(v->pager, 0, LV_ANIM_OFF);
    select_page(v, TODAY);
}

lv_obj_t *stats_screen_create(struct stats_screen_view *v, lv_obj_t *top)
{
    v->screen = clock_page();
    v->title = clock_label(v->screen, "Today", &lv_font_montserrat_20, WHITE, 21, 15);
    v->selection = STATS_TODAY;
    v->loaded.index = -1;
    v->shown_selection = -1;
    v->pager = box(v->screen, WIDTH, HEIGHT, 0, 48);
    lv_obj_set_clickable(v->pager, true);
    pager_configure(v->pager);

    /* 固定三页的宽度，未校时或存储离线时只隐藏内容，仍可滑向历史。 */
    lv_obj_t *body[3];
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *page = box(v->pager, WIDTH, HEIGHT, WIDTH * i, 0);
        lv_obj_set_clickable(page, true);
        lv_obj_set_snappable(page, true);
        body[i] = box(page, WIDTH, HEIGHT, 0, 0);
        v->dots[i] = box(v->screen, 6, 6, (i - 1) * 19, 259);
    }
    v->today = body[TODAY];
    v->week = body[WEEK];
    v->history = body[HISTORY];
    v->message = label(v->screen, "", MUTED, 0, 128);
    create_today(v);
    create_editor(v);
    create_week(v);
    create_history(v);
    lv_obj_add_event_cb(v->pager, on_scroll, LV_EVENT_SCROLL, v);
    lv_obj_add_event_cb(v->screen, on_enter, LV_EVENT_SCREEN_LOADED, v);
    v->notice = box(top, 196, 45, 0, 14);
    fill(v->notice, 0x115349, 15);
    label(v->notice, LV_SYMBOL_OK "  Daily goal reached", GREEN, 0, 14);
    lv_obj_set_hidden(v->notice, true);
    return v->screen;
}

static void poll_notice(struct stats_screen_view *v, bool allowed)
{
    if (v->notice_visible && (!allowed || lv_tick_elaps(v->notice_at) >= 2500u)) {
        v->notice_visible = false;
        lv_obj_set_hidden(v->notice, true);
    }
    if (allowed && !v->notice_visible && lv_tick_elaps(v->last_notice_poll) >= 500u) {
        v->last_notice_poll = lv_tick_get();
        if (data_manager_take_goal(v->storage)) {
            v->notice_at = v->last_notice_poll;
            v->notice_visible = true;
            lv_obj_set_hidden(v->notice, false);
        }
    }
}

void stats_screen_update(struct stats_screen_view *v, bool visible, bool allow_notice)
{
    if (!v->screen) {
        return;
    }
    poll_notice(v, allow_notice);
    if (!visible || (!v->dirty && lv_tick_elaps(v->last_poll) < 250u)) {
        return;
    }
    v->last_poll = lv_tick_get();
    struct storage_snapshot saved = data_manager_read(v->storage);
    bool offline = saved.records < 0;
    bool refresh = v->dirty || offline != (v->shown.records < 0) ||
                   (saved.today < 0) != (v->shown.today < 0);
    if (refresh) {
        lv_obj_set_hidden(v->today, saved.today < 0);
        lv_obj_set_hidden(v->week, saved.today < 0);
        lv_obj_set_hidden(v->history, offline);
        lv_label_set_text(v->message, offline ? "Storage offline" :
                          saved.today < 0 && v->page != HISTORY ? "Waiting for time" : "");
    }
    /* 翻页需要更新标题和历史状态，不必把没变化的圆环和七根柱子重新绘制。 */
    if (saved.today >= 0) {
        bool changed = v->shown_selection < 0 || v->shown.today < 0 ||
                       memcmp(saved.week, v->shown.week, sizeof saved.week) != 0;
        if (changed) render_today(v, &saved.week[STATS_TODAY]);
        if (changed || v->selection != v->shown_selection) {
            render_week(v, saved.week);
            v->shown_selection = v->selection;
        }
    }
    if (v->page == HISTORY && !offline) {
        struct health_page page;
        bool ready = data_manager_history(v->storage, v->history_index, &page);
        if (ready) {
            if (refresh || saved.records != v->shown.records ||
                memcmp(&page, &v->loaded, sizeof page) != 0) {
                render_history(v, &page, saved.records);
                v->loaded = page;
            }
        } else if (refresh || v->loaded.index >= 0) {
            v->loaded.index = -1;
            render_history(v, NULL, saved.records);
        }
    }
    v->shown = saved;
    v->dirty = false;
}
