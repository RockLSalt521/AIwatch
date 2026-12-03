#include "timer_screen.h"
#include "services/timer/timer_service.h"

#include <stdint.h>
#include <stdio.h>

static void update_time_label(struct timer_view *view)
{
    unsigned int seconds = timer_service_remaining_seconds(view->timer);
    char text[16];
    snprintf(text, sizeof text, "%02u:%02u", seconds / 60U, seconds % 60U);
    lv_label_set_text(view->time_label, text);
}

static const char *action_text(enum timer_service_state state)
{
    if (state == TIMER_SERVICE_RUNNING) {
        return "Pause";
    }
    if (state == TIMER_SERVICE_PAUSED) {
        return "Resume";
    }
    return "Start";
}

static void toggle_countdown(lv_event_t *event)
{
    struct timer_view *view = lv_event_get_user_data(event);
    unsigned int previous_seconds = timer_service_remaining_seconds(view->timer);

    timer_service_toggle(view->timer, lv_tick_get());

    if (timer_service_remaining_seconds(view->timer) != previous_seconds) {
        update_time_label(view);
    }
    lv_label_set_text(view->action_label, action_text(view->timer->state));
}

static void reset_countdown(lv_event_t *event)
{
    struct timer_view *view = lv_event_get_user_data(event);

    timer_service_reset(view->timer);
    update_time_label(view);
    lv_label_set_text(view->action_label, action_text(view->timer->state));
}

static lv_obj_t *add_countdown_button(lv_obj_t *parent, const char *text,
                                      int32_t x, lv_event_cb_t callback,
                                      struct timer_view *view)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 96, 44);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, x, 150);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, view);
    return label;
}

lv_obj_t *timer_screen_create(struct timer_view *view)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Timer");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 18);

    view->time_label = lv_label_create(screen);
    lv_obj_set_style_text_font(view->time_label, &lv_font_montserrat_42, 0);
    lv_obj_set_style_text_color(view->time_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->time_label, LV_ALIGN_CENTER, 0, -32);

    /* 页面按服务已有的状态显示读数和按钮文字。 */
    update_time_label(view);
    view->action_label =
        add_countdown_button(screen, action_text(view->timer->state), 16,
                             toggle_countdown, view);
    add_countdown_button(screen, "Reset", 128, reset_countdown, view);

    return screen;
}

void timer_screen_update(struct timer_view *view)
{
    /* 触摸不可用时未创建 Timer 页面，服务处于停止状态。 */
    if (view->timer->state != TIMER_SERVICE_RUNNING) {
        return;
    }

    unsigned int previous_seconds = timer_service_remaining_seconds(view->timer);
    timer_service_tick(view->timer, lv_tick_get());

    if (view->timer->state == TIMER_SERVICE_STOPPED) {
        lv_label_set_text(view->action_label, action_text(view->timer->state));
    }

    /* 整秒读数变化时才重绘标签。 */
    if (timer_service_remaining_seconds(view->timer) != previous_seconds) {
        update_time_label(view);
    }
}