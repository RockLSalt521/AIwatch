#define _POSIX_C_SOURCE 200809L
#include "health_history.h"
#include "p6_controls.h"

#include <inttypes.h>
#include <stdio.h>
#include <time.h>

enum {
    WHITE = 0xffffff, DIM = 0xb5bec9, ROSE = 0xff5979, BLUE = 0x54cbff, PANEL = 0x121416
};

static void show_page_button(lv_obj_t *button, bool enabled)
{
    if (lv_obj_is_clickable(button) == enabled) return;
    lv_obj_set_clickable(button, enabled);
    lv_obj_set_style_text_color(button, lv_color_hex(enabled ? WHITE : 0x626970), 0);
}

void health_history_update(struct health_history_view *v, int64_t count)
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

static void turn_page(lv_event_t *event)
{
    struct health_history_view *v = lv_event_get_user_data(event);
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
        health_history_update(v, data_manager_read(v->storage).records);
    }
}

static lv_obj_t *arrow(struct health_history_view *v, int x, const char *glyph)
{
    lv_obj_t *button = p6_panel(v->container, x, 169, 60, 44, 0x1a1d21);
    lv_obj_set_style_radius(button, 19, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x383d42), LV_STATE_PRESSED);
    lv_obj_set_clickable(button, true);
    lv_obj_set_scroll_chain_hor(button, true);
    lv_obj_set_style_text_color(button, lv_color_hex(WHITE), 0);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text_static(label, glyph);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, turn_page, LV_EVENT_SHORT_CLICKED, v);
    return button;
}

void health_history_create(struct health_history_view *v, lv_obj_t *p, struct data_manager *storage)
{
    v->storage = storage;
    v->container = p;
    lv_obj_set_scroll_chain_hor(p, true);
    lv_obj_set_clickable(p, true);
    lv_obj_set_gesture_bubble(p, false);
    lv_obj_add_event_cb(p, turn_page, LV_EVENT_GESTURE, v);
    p6_art(p, P6_H_TIME, DIM, -68, 5);
    p6_art(p, P6_H_BPM, DIM, 3, 5);
    p6_art(p, P6_H_SPO2, DIM, 69, 5);
    for (int i = 0; i < HISTORY_PAGE_SIZE; ++i) {
        lv_obj_t *row = p6_panel(p, 0, 26 + i * 35, 216, 35, i % 2 ? 0 : PANEL);
        lv_obj_set_style_radius(row, 10, 0);
        v->time[i] = p6_label(row, "", LV_FONT_DEFAULT, WHITE, -68, 1);
        lv_obj_set_style_text_line_space(v->time[i], 0, 0);
        lv_obj_set_style_text_align(v->time[i], LV_TEXT_ALIGN_CENTER, 0);
        v->pulse[i] = p6_label(row, "", &lv_font_montserrat_20, ROSE, 3, 5);
        v->oxygen[i] = p6_label(row, "", &lv_font_montserrat_20, BLUE, 69, 5);
    }
    v->message = p6_art(p, P6_H_LOADING, DIM, 0, 88);
    v->prev = arrow(v, -74, LV_SYMBOL_UP);
    v->next = arrow(v, 74, LV_SYMBOL_DOWN);
    v->page_number = p6_label(p, "--", LV_FONT_DEFAULT, WHITE, 0, 183);
}
