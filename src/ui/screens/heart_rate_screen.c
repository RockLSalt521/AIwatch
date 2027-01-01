#define _POSIX_C_SOURCE 200809L
#include "heart_rate_screen.h"

#include "app/data_manager.h"
#include "app/health_readout.h"
#include "services/time/time_service.h"
#include "ui/components/p6_controls.h"

#include <inttypes.h>
#include <stdio.h>
#include <time.h>

enum {
    WHITE = 0xffffff, DIM = 0xb5bec9, ROSE = 0xff5979, BLUE = 0x54cbff,
    MINT = 0x48e3c4, AMBER = 0xffba63, PANEL = 0x121416, POLL_MS = 250
};

static void scale_heart(void *image, int32_t scale)
{
    lv_image_set_scale(image, scale);
}

/* 仅表示传感器正在工作。固定节奏与测得的心率无关。 */
static void pulse(struct heart_rate_screen_view *v, bool enabled)
{
    if (enabled == v->pulsing) return;
    if (!enabled) {
        lv_anim_delete(v->heart, scale_heart);
        scale_heart(v->heart, LV_SCALE_NONE);
        v->pulsing = false;
        return;
    }
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, v->heart);
    lv_anim_set_exec_cb(&anim, scale_heart);
    lv_anim_set_values(&anim, LV_SCALE_NONE, 286);
    lv_anim_set_duration(&anim, 110);
    lv_anim_set_reverse_duration(&anim, 170);
    lv_anim_set_repeat_delay(&anim, 820);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
    v->pulsing = lv_anim_start(&anim) != NULL;
}

static enum p6_icon caption(const struct health_readout *r, bool moving)
{
    if (r->holding) return P6_H_LAST;
    if (r->state == HEART_RATE_ROUND_ERROR) return P6_M_ERROR;
    if (r->state == HEART_RATE_ROUND_NO_CONTACT) return P6_H_FINGER;
    if (!r->contact) return P6_H_START;
    if (moving) return P6_H_STILL;
    if (r->state == HEART_RATE_ROUND_UNSTABLE ||
        r->oxygen == BLOOD_OXYGEN_ROUND_UNSTABLE) return P6_H_UNSTABLE;
    if (r->oxygen == BLOOD_OXYGEN_ROUND_VALID && !r->spo2) return P6_H_NONE;
    return r->bpm && r->spo2 ? P6_H_DONE : P6_H_MEASURING;
}

static void set_number(lv_obj_t *obj, unsigned *shown, unsigned value)
{
    if (value == *shown) return;
    *shown = value;
    if (value) lv_label_set_text_fmt(obj, "%u", value);
    else lv_label_set_text_static(obj, "--");
}

static void render_reading(struct heart_rate_screen_view *v, const struct health_readout *r,
                           bool moving)
{
    enum p6_icon status = caption(r, moving);
    if ((int)status != v->shown_status) {
        uint32_t color = status == P6_H_DONE ? MINT :
                         status == P6_H_MEASURING ? BLUE :
                         status == P6_H_STILL || status == P6_H_UNSTABLE ||
                         status == P6_H_NONE || status == P6_M_ERROR ? AMBER : DIM;
        p6_set_image(v->status, status);
        lv_obj_set_style_image_recolor(v->status, lv_color_hex(color), 0);
        v->shown_status = (int)status;
    }
    set_number(v->bpm, &v->shown_bpm, r->bpm);
    set_number(v->spo2, &v->shown_spo2, r->spo2);
    pulse(v, r->contact && !moving && (status == P6_H_MEASURING || status == P6_H_DONE));
}

static void show_page_button(lv_obj_t *button, bool enabled)
{
    if (lv_obj_is_clickable(button) == enabled) return;
    lv_obj_set_clickable(button, enabled);
    lv_obj_set_style_text_color(button, lv_color_hex(enabled ? WHITE : 0x626970), 0);
}

static void render_history(struct heart_rate_screen_view *v, int64_t count)
{
    const int64_t pages = count > 0 ? 1 + (count - 1) / HISTORY_PAGE_SIZE : 0;
    if (count >= 0 && v->index >= pages) v->index = pages ? pages - 1 : 0;

    struct health_page page = {0};
    const bool ready = count > 0 && data_manager_history(v->storage, v->index, &page);
    const bool filled = ready && !page.unavailable && page.count;
    /* 明确区分等待异步读取、查询失败、无记录和存储离线。换页立即清除上一页。 */
    if (!filled) {
        enum p6_icon message = count < 0 ? P6_M_STORAGE : !count ? P6_H_EMPTY :
                               !ready ? P6_H_LOADING : page.unavailable ? P6_H_RETRY : P6_H_EMPTY;
        p6_set_image(v->message, message);
    }
    lv_obj_set_hidden(v->message, filled);
    v->more = filled && page.more;
    show_page_button(v->prev, count > 0 && v->index > 0);
    show_page_button(v->next, v->more);
    char text[64];
    snprintf(text, sizeof text, "%" PRId64 " / %" PRId64, pages ? v->index + 1 : 0, pages);
    p6_show(v->page_number, count < 0 ? "--" : text);

    for (unsigned i = 0; i < HISTORY_PAGE_SIZE; ++i) {
        const bool hide = !filled || i >= page.count;
        lv_obj_t *row_box = lv_obj_get_parent(v->time[i]);
        if (lv_obj_is_hidden(row_box) != hide) lv_obj_set_hidden(row_box, hide);
        if (hide) {
            p6_show(v->time[i], "");
            p6_show(v->pulse[i], "");
            p6_show(v->oxygen[i], "");
            continue;
        }
        const struct health_entry *row = &page.rows[i];
        const time_t stamp = (time_t)row->measured_at;
        struct tm local;
        if (stamp > 0 && localtime_r(&stamp, &local) &&
            strftime(text, sizeof text, "%y-%m-%d\n%H:%M", &local)) {
            p6_show(v->time[i], text);
        } else p6_show(v->time[i], "--:--");
        snprintf(text, sizeof text, "%u", row->bpm);
        p6_show(v->pulse[i], row->bpm ? text : "--");
        snprintf(text, sizeof text, "%u%%", row->spo2);
        p6_show(v->oxygen[i], row->spo2 ? text : "--");
    }
}

static void poll(struct heart_rate_screen_view *v)
{
    if (!v->dirty && lv_tick_elaps(v->polled_at) < POLL_MS) return;
    v->dirty = false;
    v->polled_at = lv_tick_get();
    struct tm local;
    char text[32];
    bool timed = time_service_read_local(&local) && strftime(text, sizeof text, "%H:%M", &local);
    p6_show(v->clock, timed ? text : "--:--");
    int64_t count = data_manager_read(v->storage).records;
    if (v->in_history) {
        render_history(v, count);
    } else {
        if (count > 9999) p6_show(v->records, "9999+");
        else {
            snprintf(text, sizeof text, "%" PRId64, count);
            p6_show(v->records, count >= 0 ? text : "--");
        }
    }
}

void heart_rate_screen_update(struct heart_rate_screen_view *v,
                              const struct health_readout *reading, bool moving, bool visible)
{
    if (!visible) {
        pulse(v, false);
        v->dirty = true;
        return;
    }
    if (!v->in_history) render_reading(v, reading, moving);
    poll(v);
}

static void select_page(struct heart_rate_screen_view *v, bool history)
{
    pulse(v, false);
    v->index = 0;
    v->in_history = history;
    v->dirty = true;
    lv_obj_set_hidden(v->live, history);
    lv_obj_set_hidden(v->history, !history);
    p6_set_image(v->title, history ? P6_H_HISTORY : P6_NAME_HEALTH);
    if (!history) render_reading(v, &(struct health_readout){0}, false);
    poll(v);
}

static void back(lv_event_t *event)
{
    struct heart_rate_screen_view *v = lv_event_get_user_data(event);
    if (v->in_history) select_page(v, false);
    else if (v->menu) lv_screen_load(v->menu);
}

static void open_history(lv_event_t *event)
{
    select_page(lv_event_get_user_data(event), true);
}

static void turn_page(lv_event_t *event)
{
    struct heart_rate_screen_view *v = lv_event_get_user_data(event);
    bool older = lv_event_get_current_target(event) == v->next;
    if (lv_event_get_code(event) == LV_EVENT_GESTURE) {
        lv_indev_t *input = lv_indev_active();
        if (!input) return;
        lv_dir_t dir = lv_indev_get_gesture_dir(input);
        if (dir != LV_DIR_TOP && dir != LV_DIR_BOTTOM) return;
        older = dir == LV_DIR_TOP;
        lv_indev_wait_release(input);
    }
    if ((older && v->more) || (!older && v->index > 0)) {
        v->index += older ? 1 : -1;
        v->dirty = true;
        poll(v);
    }
}

static void screen_event(lv_event_t *event)
{
    struct heart_rate_screen_view *v = lv_event_get_user_data(event);
    if (lv_event_get_code(event) == LV_EVENT_SCREEN_LOADED) select_page(v, false);
    else pulse(v, false);
}

static lv_obj_t *measurement(lv_obj_t *parent, int y, enum p6_icon icon, enum p6_icon name,
                             lv_obj_t **symbol)
{
    lv_obj_t *card = p6_panel(parent, 0, y, 212, 71, PANEL);
    lv_obj_set_style_radius(card, 19, 0);
    lv_obj_t *image = p6_image(card, icon);
    lv_obj_align(image, LV_ALIGN_CENTER, -72, 0);
    if (symbol) *symbol = image;
    p6_art(card, name, DIM, 0, 5);
    lv_obj_t *number = p6_label(card, "--", &lv_font_montserrat_42, WHITE, 0, 20);
    lv_obj_set_style_text_letter_space(number, -1, 0);
    if (icon == P6_H_HEART) p6_art(card, P6_H_UNIT, DIM, 67, 43);
    else p6_label(card, "%", &lv_font_montserrat_20, DIM, 62, 37);
    return number;
}

static void create_live(struct heart_rate_screen_view *v)
{
    v->live = p6_panel(v->screen, 0, 0, 240, 280, 0);
    v->status = p6_art(v->live, P6_H_START, DIM, 0, 46);
    v->shown_status = P6_H_START;
    v->bpm = measurement(v->live, 68, P6_H_HEART, P6_H_BPM, &v->heart);
    v->spo2 = measurement(v->live, 145, P6_H_DROP, P6_H_SPO2, NULL);
    lv_obj_t *button = p6_action(v->live, open_history, v);
    p6_art(button, P6_H_RECORDS, ROSE, -28, 12);
    v->records = p6_label(button, "--", LV_FONT_DEFAULT, WHITE, 33, 14);
    p6_art(button, P6_CHEVRON, ROSE, 69, 14);
}

static lv_obj_t *arrow(struct heart_rate_screen_view *v, int x, const char *glyph)
{
    lv_obj_t *button = p6_panel(v->history, x, 224, 60, 44, 0x1a1d21);
    lv_obj_set_style_radius(button, 19, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x383d42), LV_STATE_PRESSED);
    lv_obj_set_clickable(button, true);
    lv_obj_set_style_text_color(button, lv_color_hex(WHITE), 0);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text_static(label, glyph);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, turn_page, LV_EVENT_SHORT_CLICKED, v);
    return button;
}

static void create_history(struct heart_rate_screen_view *v)
{
    lv_obj_t *p = v->history = p6_panel(v->screen, 0, 0, 240, 280, 0);
    lv_obj_set_hidden(p, true);
    lv_obj_set_clickable(p, true);
    lv_obj_set_gesture_bubble(p, false);
    lv_obj_add_event_cb(p, turn_page, LV_EVENT_GESTURE, v);
    p6_art(p, P6_H_TIME, DIM, -68, 53);
    p6_art(p, P6_H_BPM, DIM, 3, 53);
    p6_art(p, P6_H_SPO2, DIM, 69, 53);
    for (int i = 0; i < HISTORY_PAGE_SIZE; ++i) {
        lv_obj_t *row = p6_panel(p, 0, 75 + i * 36, 216, 35, i % 2 ? 0 : PANEL);
        lv_obj_set_style_radius(row, 10, 0);
        v->time[i] = p6_label(row, "", LV_FONT_DEFAULT, WHITE, -68, 1);
        lv_obj_set_style_text_line_space(v->time[i], 0, 0);
        lv_obj_set_style_text_align(v->time[i], LV_TEXT_ALIGN_CENTER, 0);
        v->pulse[i] = p6_label(row, "", &lv_font_montserrat_20, ROSE, 3, 5);
        v->oxygen[i] = p6_label(row, "", &lv_font_montserrat_20, BLUE, 69, 5);
    }
    v->message = p6_art(p, P6_H_LOADING, DIM, 0, 133);
    v->prev = arrow(v, -74, LV_SYMBOL_UP);
    v->next = arrow(v, 74, LV_SYMBOL_DOWN);
    v->page_number = p6_label(p, "--", LV_FONT_DEFAULT, WHITE, 0, 238);
}

lv_obj_t *heart_rate_screen_create(struct heart_rate_screen_view *v)
{
    v->screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(v->screen, false);
    lv_obj_set_style_bg_color(v->screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(v->screen, LV_OPA_COVER, 0);
    create_live(v);
    create_history(v);
    p6_back_button(v->screen, back, v);
    v->title = p6_art(v->screen, P6_NAME_HEALTH, WHITE, 0, 16);
    v->clock = p6_label(v->screen, "--:--", LV_FONT_DEFAULT, 0xc4c7cd, 79, 20);
    lv_obj_add_event_cb(v->screen, screen_event, LV_EVENT_SCREEN_LOADED, v);
    lv_obj_add_event_cb(v->screen, screen_event, LV_EVENT_SCREEN_UNLOAD_START, v);
    return v->screen;
}
