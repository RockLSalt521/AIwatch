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
        health_history_update(&v->history, count);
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
    v->history.index = 0;
    v->in_history = history;
    v->dirty = true;
    lv_obj_set_hidden(v->live, history);
    lv_obj_set_hidden(v->history.container, !history);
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

lv_obj_t *heart_rate_screen_create(struct heart_rate_screen_view *v)
{
    v->screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(v->screen, false);
    lv_obj_set_style_bg_color(v->screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(v->screen, LV_OPA_COVER, 0);
    create_live(v);
    lv_obj_t *history = p6_panel(v->screen, 0, 48, 240, 214, 0);
    lv_obj_set_hidden(history, true);
    health_history_create(&v->history, history, v->storage);
    p6_back_button(v->screen, back, v);
    v->title = p6_art(v->screen, P6_NAME_HEALTH, WHITE, 0, 16);
    v->clock = p6_label(v->screen, "--:--", LV_FONT_DEFAULT, 0xc4c7cd, 79, 20);
    lv_obj_add_event_cb(v->screen, screen_event, LV_EVENT_SCREEN_LOADED, v);
    lv_obj_add_event_cb(v->screen, screen_event, LV_EVENT_SCREEN_UNLOAD_START, v);
    return v->screen;
}
