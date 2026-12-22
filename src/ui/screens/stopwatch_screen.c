#include "stopwatch_screen.h"
#include "ui/components/clock_controls.h"

#include <stdio.h>

static void format_time(char *text, size_t size, uint64_t ms)
{
    unsigned int minutes = (unsigned int)(ms / 60000U % 60);
    unsigned int seconds = (unsigned int)(ms / 1000U % 60);
    unsigned int fraction = (unsigned int)(ms / 10U % 100);
    if (ms < 3600000U) {
        snprintf(text, size, "%02u:%02u.%02u", minutes, seconds, fraction);
    } else {
        snprintf(text, size, "%llu:%02u:%02u.%02u",
                 (unsigned long long)(ms / 3600000U), minutes, seconds, fraction);
    }
}

static void draw_time(struct stopwatch_screen_view *view)
{
    uint64_t ms = stopwatch_elapsed_ms(&view->watch);
    bool compact = ms >= 3600000U;
    if (compact != view->compact) {
        view->compact = compact;
        lv_obj_set_style_text_font(view->time,
            compact ? &lv_font_montserrat_20 : &lv_font_montserrat_42, 0);
        lv_obj_align(view->time, LV_ALIGN_TOP_MID, 0, compact ? 51 : 38);
    }
    char text[32];
    format_time(text, sizeof text, ms);
    lv_label_set_text(view->time, text);
    view->last_draw = lv_tick_get();
}

static void draw_laps(struct stopwatch_screen_view *view)
{
    /* 新的一段排在最上面，滑动列表可回看此前各段的独立用时。 */
    const struct stopwatch_service *watch = &view->watch;
    unsigned int count = watch->lap_count;
    char rows[STOPWATCH_LAP_LIMIT * 48] = {0};
    size_t used = 0;
    for (unsigned int i = 0; i < count && i < STOPWATCH_LAP_LIMIT; ++i) {
        unsigned int number = count - i;
        char split[32];
        format_time(split, sizeof split, watch->laps[(number - 1) % STOPWATCH_LAP_LIMIT]);
        int n = snprintf(rows + used, sizeof rows - used, "%sLap %02u      %s",
                         i == 0 ? "" : "\n", number, split);
        if (n < 0 || (size_t)n >= sizeof rows - used) {
            break;
        }
        used += (size_t)n;
    }
    lv_label_set_text(view->laps, count ? rows : "No laps yet");
    lv_obj_align(view->laps, LV_ALIGN_TOP_MID, 0, count ? 3 : 18);
    lv_obj_scroll_to_y(view->history, 0, LV_ANIM_OFF);
}

static void update_buttons(struct stopwatch_screen_view *view)
{
    enum stopwatch_state state = view->watch.state;
    bool running = state == STOPWATCH_RUNNING;
    lv_label_set_text(view->action, running ? "Pause" :
                      state == STOPWATCH_PAUSED ? "Resume" : "Start");
    lv_label_set_text(view->secondary_text, running ? "Lap" : "Reset");
    lv_obj_set_disabled(view->secondary, state == STOPWATCH_IDLE);
}

static void toggle(lv_event_t *event)
{
    struct stopwatch_screen_view *view = lv_event_get_user_data(event);
    stopwatch_toggle(&view->watch);
    draw_time(view);
    update_buttons(view);
}

static void split_or_reset(lv_event_t *event)
{
    struct stopwatch_screen_view *view = lv_event_get_user_data(event);
    if (view->watch.state == STOPWATCH_RUNNING) {
        stopwatch_lap(&view->watch);
    } else {
        stopwatch_reset(&view->watch);
        update_buttons(view);
    }
    draw_time(view);
    draw_laps(view);
}

lv_obj_t *stopwatch_screen_create(struct stopwatch_screen_view *view)
{
    lv_obj_t *page = clock_page();
    view->screen = page;
    clock_label(page, "Stopwatch", &lv_font_montserrat_20, 0xF3F4F6, 0, 9);
    view->time = clock_label(page, "", &lv_font_montserrat_42, 0xF3F4F6, 0, 38);

    lv_obj_t *history = lv_obj_create(page);
    view->history = history;
    lv_obj_remove_style_all(history);
    lv_obj_set_size(history, 204, 56);
    lv_obj_align(history, LV_ALIGN_TOP_MID, 0, 95);
    lv_obj_set_style_bg_color(history, lv_color_hex(0x1B293A), 0);
    lv_obj_set_style_bg_opa(history, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(history, 12, 0);
    lv_obj_set_scroll_dir(history, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(history, LV_SCROLLBAR_MODE_AUTO);
    view->laps = clock_label(history, "", LV_FONT_DEFAULT, 0xA6D3F2, 0, 0);
    lv_obj_set_style_text_line_space(view->laps, 10, 0);
    lv_obj_set_style_text_align(view->laps, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *action = clock_button(page, 96, 44, -54, 160, 0x176B60);
    view->action = clock_button_text(action, "");
    lv_obj_add_event_cb(action, toggle, LV_EVENT_CLICKED, view);
    view->secondary = clock_button(page, 96, 44, 54, 160, 0x2B435C);
    view->secondary_text = clock_button_text(view->secondary, "");
    lv_obj_add_event_cb(view->secondary, split_or_reset, LV_EVENT_CLICKED, view);
    draw_time(view);
    draw_laps(view);
    update_buttons(view);
    return page;
}

void stopwatch_screen_update(struct stopwatch_screen_view *view, bool visible)
{
    /* 后台只保留时间戳，重新进入或亮屏时立即同步读数。 */
    if (visible && view->watch.state == STOPWATCH_RUNNING &&
        (!view->visible || lv_tick_elaps(view->last_draw) >= 50U)) {
        draw_time(view);
    }
    view->visible = visible;
}
