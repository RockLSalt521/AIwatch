#include "stats_screen.h"

#include "services/time/time_service.h"
#include "ui/components/p6_controls.h"
#include "ui/components/pager.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    WIDTH = 240, HEIGHT = 214, TODAY = 0, WEEK = 1, HISTORY = 2,
    WHITE = 0xffffff, DIM = 0xb5bec9, PANEL = 0x14171a, MINT = 0x48e3c4,
    TRACK = 0x263035, DEEP = 0x1a655e, AMBER = 0xffba63
};

static lv_obj_t *box(lv_obj_t *parent, int w, int h, int x, int y)
{
    lv_obj_t *obj = p6_panel(parent, x, y, w, h, 0);
    lv_obj_set_scroll_chain_hor(obj, true);
    return obj;
}

static void fill(lv_obj_t *obj, uint32_t color, int radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

static lv_obj_t *small(lv_obj_t *p, int x, int y, uint32_t color)
{
    return p6_label(p, "--", LV_FONT_DEFAULT, color, x, y);
}

static void count_label(lv_obj_t *label, int64_t number)
{
    char text[32];
    if (number < 0) p6_show(label, "--");
    else {
        if (number >= 1000 && number < 1000000)
            snprintf(text, sizeof text, "%" PRId64 ",%03" PRId64, number / 1000, number % 1000);
        else snprintf(text, sizeof text, "%" PRId64, number);
        p6_show(label, text);
    }
}

static void open_goal(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    const struct storage_snapshot saved = data_manager_read(v->storage);
    const unsigned goal = saved.week[STATS_TODAY].goal;
    if (!v->valid || v->page != TODAY || saved.today < 0 || !statistics_valid_goal(goal)) return;
    lv_roller_set_selected(v->roller, goal / GOAL_INTERVAL - 1, LV_ANIM_OFF);
    lv_obj_set_hidden(v->editor_status, true);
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
    if (data_manager_goal(v->storage, (index + 1) * GOAL_INTERVAL)) lv_screen_load(v->screen);
    else lv_obj_set_hidden(v->editor_status, false);
}

static lv_obj_t *black_screen(void)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    return screen;
}

static void create_editor(struct stats_screen_view *v)
{
    v->editor = black_screen();
    p6_art(v->editor, P6_S_GOAL, WHITE, 0, 17);
    p6_back_button(v->editor, cancel_goal, v);
    char options[6 * (GOAL_LIMIT / GOAL_INTERVAL)];
    size_t used = 0;
    for (unsigned n = GOAL_INTERVAL; n <= GOAL_LIMIT; n += GOAL_INTERVAL) {
        used += (size_t)snprintf(options + used, sizeof options - used,
                                 "%s%u", used ? "\n" : "", n);
    }
    v->roller = lv_roller_create(v->editor);
    lv_obj_remove_style_all(v->roller);
    fill(v->roller, PANEL, 20);
    lv_obj_set_style_text_font(v->roller, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(v->roller, lv_color_hex(DIM), 0);
    lv_obj_set_style_text_align(v->roller, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(v->roller, 14, 0);
    lv_obj_set_style_bg_color(v->roller, lv_color_hex(0x123934), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(v->roller, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_text_color(v->roller, lv_color_hex(MINT), LV_PART_SELECTED);
    lv_roller_set_options(v->roller, options, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_width(v->roller, 190);
    lv_roller_set_visible_row_count(v->roller, 3);
    lv_obj_align(v->roller, LV_ALIGN_TOP_MID, 0, 64);
    v->editor_status = p6_art(v->editor, P6_S_FAILED, AMBER, 0, 194);
    lv_obj_t *cancel = p6_action(v->editor, cancel_goal, v);
    lv_obj_set_width(cancel, 90);
    lv_obj_set_x(cancel, -50);
    p6_art(cancel, P6_S_CANCEL, WHITE, 0, 12);
    lv_obj_t *save = p6_action(v->editor, save_goal, v);
    lv_obj_set_width(save, 90);
    lv_obj_set_x(save, 50);
    fill(save, MINT, 20);
    lv_obj_set_style_bg_color(save, lv_color_hex(0x27b598), LV_STATE_PRESSED);
    p6_art(save, P6_S_SAVE, 0x03211b, 0, 12);
}

static void open_history(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    v->history.index = 0;
    v->dirty = true;
    lv_obj_scroll_to_x(v->pager, HISTORY * WIDTH, LV_ANIM_OFF);
}

static void create_today(struct stats_screen_view *v)
{
    lv_obj_t *p = v->today;
    /* 圆弧上半部与目标整块可点，拖动仍交给横向分页容器。 */
    lv_obj_t *tap = box(p, 222, 128, 0, 0);
    lv_obj_set_clickable(tap, true);
    lv_obj_add_event_cb(tap, open_goal, LV_EVENT_SHORT_CLICKED, v);
    v->ring = p6_step_arc(tap, 4, MINT);
    p6_art(tap, P6_M_TODAY, MINT, 0, 30);
    v->steps = p6_label(tap, "--", &lv_font_montserrat_42, WHITE, 0, 49);
    lv_obj_set_style_text_letter_space(v->steps, -1, 0);
    p6_art(tap, P6_M_GOAL, DIM, -48, 103);
    v->goal = small(tap, -3, 103, WHITE);
    p6_art(tap, P6_M_STEPS, DIM, 36, 103);
    p6_art(tap, P6_CHEVRON, MINT, 55, 103);

    p6_art(p, P6_M_ACTIVE, DIM, -94, 139);
    v->minutes = small(p, -58, 139, MINT);
    p6_art(p, P6_M_MIN, DIM, -29, 139);
    v->seconds = small(p, -7, 139, MINT);
    p6_art(p, P6_S_SEC, DIM, 14, 139);
    p6_panel(p, 32, 138, 1, 18, TRACK);
    p6_art(p, P6_S_RATE, DIM, 56, 139);
    v->percent = small(p, 92, 139, MINT);

    lv_obj_t *history = p6_action(p, open_history, v);
    lv_obj_set_y(history, 168);
    lv_obj_set_scroll_chain_hor(history, true);
    p6_art(history, P6_H_HISTORY, MINT, -10, 12);
    p6_art(history, P6_CHEVRON, MINT, 43, 14);
}

static void render_today(struct stats_screen_view *v, const struct stats_day *d)
{
    bool reached = d->goal && d->steps >= d->goal;
    int angle = !d->goal ? 0 : reached ? 180 : (int)(d->steps * 180 / d->goal);
    if (!v->valid || lv_arc_get_value(v->ring) != angle) {
        lv_arc_set_value(v->ring, angle);
        lv_obj_set_style_bg_opa(v->ring, angle ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_KNOB);
    }
    bool compact = d->steps >= 100000;
    const lv_font_t *font = compact ? &lv_font_montserrat_20 : &lv_font_montserrat_42;
    if (lv_obj_get_style_text_font(v->steps, LV_PART_MAIN) != font) {
        lv_obj_set_style_text_font(v->steps, font, 0);
        lv_obj_set_y(v->steps, compact ? 62 : 49);
    }
    count_label(v->steps, d->steps);
    count_label(v->goal, d->goal ? (int64_t)d->goal : -1);
    char text[32];
    if (d->goal) {
        unsigned percent = reached ? 100u : (unsigned)(d->steps * 100 / d->goal);
        snprintf(text, sizeof text, "%u%%", percent);
        p6_show(v->percent, text);
    } else p6_show(v->percent, "--");
    if (d->active_ms >= 0) {
        snprintf(text, sizeof text, "%" PRId64, d->active_ms / 60000);
        p6_show(v->minutes, text);
        snprintf(text, sizeof text, "%02" PRId64, d->active_ms / 1000 % 60);
        p6_show(v->seconds, text);
    } else {
        p6_show(v->minutes, "--");
        p6_show(v->seconds, "--");
    }
}

static void pick_day(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    for (int i = 0; i < STATS_DAYS; ++i) {
        if (lv_event_get_current_target(event) == v->column[i] && i != v->selection) {
            v->selection = i;
            v->dirty = true;
            break;
        }
    }
}

static void create_week(struct stats_screen_view *v)
{
    lv_obj_t *p = v->week;
    p6_art(p, P6_S_TOTAL, DIM, -55, 2);
    v->total = p6_label(p, "--", &lv_font_montserrat_20, WHITE, -55, 21);
    p6_panel(p, 0, 6, 1, 35, TRACK);
    v->days = small(p, 30, 3, MINT);
    p6_art(p, P6_S_DAYS, DIM, 43, 3);
    p6_art(p, P6_S_AVG, DIM, 70, 3);
    v->average = p6_label(p, "--", &lv_font_montserrat_20, WHITE, 55, 21);

    for (int i = 0; i < STATS_DAYS; ++i) {
        lv_obj_t *column = box(p, 30, 96, (i - 3) * 31, 50);
        v->column[i] = column;
        lv_obj_set_clickable(column, true);
        lv_obj_add_event_cb(column, pick_day, LV_EVENT_SHORT_CLICKED, v);
        v->bar[i] = box(column, 14, 1, 0, 0);
        lv_obj_align(v->bar[i], LV_ALIGN_BOTTOM_MID, 0, -25);
        v->weekday[i] = p6_art(column, P6_DAY, DIM, 0, 75);
    }

    lv_obj_t *card = box(p, 218, 59, 0, 153);
    fill(card, PANEL, 16);
    v->date = small(card, -50, 9, WHITE);
    v->detail = p6_label(card, "--", &lv_font_montserrat_20, MINT, 43, 5);
    v->unit = p6_art(card, P6_M_STEPS, MINT, 89, 9);
    v->empty = p6_art(card, P6_H_EMPTY, DIM, 53, 8);
    p6_art(card, P6_M_GOAL, DIM, -77, 34);
    v->target = small(card, -31, 34, WHITE);
    p6_art(card, P6_M_ACTIVE, DIM, 24, 34);
    v->active = small(card, 62, 34, WHITE);
    p6_art(card, P6_M_MIN, DIM, 89, 34);
}

static void render_week(struct stats_screen_view *v, const struct stats_day *week, bool changed)
{
    struct stats_summary sum = statistics_summarize(week);
    if (changed) {
        count_label(v->days, sum.days);
        count_label(v->total, sum.total);
        count_label(v->average, sum.average);
    }
    for (int i = 0; i < STATS_DAYS; ++i) {
        const bool selected = i == v->selection;
        if (!changed && !selected && i != v->shown_selection) continue;
        const struct stats_day *d = &week[i];
        const bool reached = d->goal && d->steps >= d->goal;
        /* 一条灰线代表缺失，短柱代表零步。正数按七天最高值缩放。 */
        int h = d->steps < 0 ? 2 : !d->steps ? 4 : 7 + (int)(56.0 * d->steps / sum.peak);
        fill(v->column[i], selected ? 0x143c37 : 0, 13);
        lv_obj_set_height(v->bar[i], h);
        fill(v->bar[i], d->steps < 0 ? 0x64707a : selected ? MINT : reached ? 0x33bfa9 : DEEP, 7);
        p6_set_image(v->weekday[i], P6_DAY + d->weekday % 7);
        lv_obj_set_style_image_recolor(v->weekday[i], lv_color_hex(selected ? MINT : DIM), 0);
    }

    const struct stats_day *day = &week[v->selection];
    bool missing = day->steps < 0;
    p6_show(v->date, day->date);
    lv_obj_set_hidden(v->empty, !missing);
    lv_obj_set_hidden(v->detail, missing);
    lv_obj_set_hidden(v->unit, missing);
    lv_obj_set_style_text_font(v->detail, day->steps >= 100000 ? LV_FONT_DEFAULT :
                               &lv_font_montserrat_20, 0);
    count_label(v->detail, day->steps);
    count_label(v->target, !missing && day->goal ? (int64_t)day->goal : -1);
    count_label(v->active, missing || day->active_ms < 0 ? -1 : day->active_ms / 60000);
}

static void select_page(struct stats_screen_view *v, int index)
{
    static const enum p6_icon titles[] = { P6_S_TODAY, P6_S_WEEK, P6_H_HISTORY };
    v->page = index;
    v->dirty = true;
    p6_set_image(v->title, titles[index]);
    for (int i = 0; i < 3; ++i) {
        fill(v->dots[i], i == index ? MINT : 0x465057, 4);
        lv_obj_set_width(v->dots[i], i == index ? 16 : 6);
    }
}

static void on_scroll(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    int index = (lv_obj_get_scroll_x(v->pager) + WIDTH / 2) / WIDTH;
    if (index >= TODAY && index <= HISTORY && v->page != index) select_page(v, index);
}

static void refresh(struct stats_screen_view *v);

static void on_enter(lv_event_t *event)
{
    struct stats_screen_view *v = lv_event_get_user_data(event);
    v->selection = STATS_TODAY;
    v->history.index = 0;
    lv_obj_scroll_to_x(v->pager, 0, LV_ANIM_OFF);
    select_page(v, TODAY);
    refresh(v);
}

lv_obj_t *stats_screen_create(struct stats_screen_view *v, lv_obj_t *top)
{
    v->screen = black_screen();
    v->title = p6_art(v->screen, P6_S_TODAY, WHITE, 0, 16);
    v->clock = small(v->screen, 79, 20, DIM);
    v->selection = STATS_TODAY;
    v->shown_selection = -1;
    v->pager = box(v->screen, WIDTH, HEIGHT, 0, 48);
    lv_obj_set_clickable(v->pager, true);
    pager_configure(v->pager);

    /* 只隐藏内容，保留固定宽度的三页，未校时也能滑到健康记录。 */
    lv_obj_t *body[3];
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *page = box(v->pager, WIDTH, HEIGHT, WIDTH * i, 0);
        lv_obj_set_clickable(page, true);
        lv_obj_set_snappable(page, true);
        body[i] = box(page, WIDTH, HEIGHT, 0, 0);
        v->dots[i] = box(v->screen, 6, 6, (i - 1) * 19, 269);
    }
    v->today = body[TODAY];
    v->week = body[WEEK];
    v->message = p6_art(v->screen, P6_M_TIME, DIM, 0, 130);
    create_today(v);
    create_editor(v);
    create_week(v);
    health_history_create(&v->history, body[HISTORY], v->storage);
    lv_obj_add_event_cb(v->pager, on_scroll, LV_EVENT_SCROLL, v);
    lv_obj_add_event_cb(v->screen, on_enter, LV_EVENT_SCREEN_LOADED, v);
    v->notice = box(top, 196, 45, 0, 14);
    fill(v->notice, 0x115349, 15);
    p6_art(v->notice, P6_S_REACHED, MINT, 0, 12);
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

static void refresh(struct stats_screen_view *v)
{
    v->last_poll = lv_tick_get();
    const struct storage_snapshot saved = data_manager_read(v->storage);
    struct tm local;
    char clock[8] = "--:--", date[16] = "";
    if (time_service_read_local(&local)) {
        strftime(clock, sizeof clock, "%H:%M", &local);
        strftime(date, sizeof date, "%Y-%m-%d", &local);
    }
    p6_show(v->clock, clock);

    /* 跨日时等新快照，不把昨天的数字显示在今日页。 */
    const struct stats_day *today = &saved.week[STATS_TODAY];
    bool valid = saved.records >= 0 && saved.today >= 0 && today->steps >= 0 &&
                 date[0] && !strcmp(today->date, date);
    if (v->dirty || v->valid != valid) {
        lv_obj_set_hidden(v->today, !valid);
        lv_obj_set_hidden(v->week, !valid);
        lv_obj_set_hidden(v->message, valid || v->page == HISTORY);
    }
    if (!valid) p6_set_image(v->message, saved.records < 0 ? P6_M_STORAGE : P6_M_TIME);
    if (valid) {
        bool changed = !v->valid || memcmp(saved.week, v->shown, sizeof saved.week) != 0;
        if (changed) render_today(v, today);
        if (changed || v->selection != v->shown_selection) {
            render_week(v, saved.week, changed);
            v->shown_selection = v->selection;
        }
        if (changed) memcpy(v->shown, saved.week, sizeof saved.week);
    }
    if (v->page == HISTORY) health_history_update(&v->history, saved.records);
    v->valid = valid;
    v->dirty = false;
}

void stats_screen_update(struct stats_screen_view *v, bool visible, bool allow_notice)
{
    if (!v->screen) return;
    poll_notice(v, allow_notice);
    if (!visible) v->dirty = true;
    else if (v->dirty || lv_tick_elaps(v->last_poll) >= 250u) refresh(v);
}
