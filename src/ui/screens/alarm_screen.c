#include "alarm_screen.h"

#include <stdint.h>
#include <string.h>

void alarm_screen_update_day(struct alarm_screen_view *view, time_t now)
{
    bool today;
    const char *text = "Clock error";
    if (alarm_service_is_today(view->alarm, now, &today)) {
        text = today ? "Today" : "Tomorrow";
    }
    if (strcmp(lv_label_get_text(view->day), text) != 0) {
        lv_label_set_text(view->day, text);
    }
}

static void refresh(struct alarm_screen_view *view)
{
    bool armed = view->alarm->state == ALARM_ARMED;
    alarm_screen_update_day(view, time(NULL));
    lv_obj_set_disabled(view->picker.left, armed);
    lv_obj_set_disabled(view->picker.right, armed);
    lv_label_set_text(view->toggle_text, armed ? "Disable Alarm" : "Enable Alarm");
    lv_obj_set_style_bg_color(view->toggle,
                              lv_color_hex(armed ? 0x994631 : 0x176B60), 0);
}

static void read_picker(struct alarm_screen_view *view)
{
    alarm_service_set_time(view->alarm, lv_roller_get_selected(view->picker.left),
                           lv_roller_get_selected(view->picker.right));
}

static void adjust_time(lv_event_t *event)
{
    struct alarm_screen_view *view = lv_event_get_user_data(event);
    read_picker(view);
    alarm_screen_update_day(view, time(NULL));
}

static void toggle_alarm(lv_event_t *event)
{
    struct alarm_screen_view *view = lv_event_get_user_data(event);
    if (view->alarm->state == ALARM_ARMED) {
        alarm_service_disable(view->alarm);
    } else {
        clock_picker_snap(&view->picker);
        read_picker(view);
        if (!alarm_service_enable(view->alarm, time(NULL))) {
            lv_label_set_text(view->day, "Clock error");
            return;
        }
    }
    refresh(view);
}

static void stop_alarm(lv_event_t *event)
{
    struct alarm_screen_view *view = lv_event_get_user_data(event);
    alarm_service_disable(view->alarm);
    lv_obj_set_hidden(view->overlay, true);
    refresh(view);
}

static void create_overlay(struct alarm_screen_view *view, lv_obj_t *top_layer)
{
    /* 全屏拦截触摸，保留下方应用的活动页面、计时和采样状态。 */
    lv_obj_t *panel = lv_obj_create(top_layer);
    view->overlay = panel;
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, LV_PCT(100), LV_PCT(100));
    lv_obj_center(panel);
    lv_obj_set_scrollable(panel, false);
    lv_obj_set_clickable(panel, true);
    lv_obj_set_gesture_bubble(panel, false);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_hidden(panel, true);

    clock_label(panel, LV_SYMBOL_BELL "  ALARM", &lv_font_montserrat_20, 0xFFBC72, 0, 36);
    view->ring_time = clock_label(panel, "", &lv_font_montserrat_42, 0xF3F4F6, 0, 77);
    view->ring_status = clock_label(panel, "Wake up!", &lv_font_montserrat_20,
                                   0xCCDDE6, 0, 137);
    lv_obj_t *stop = clock_button(panel, 170, 58, 0, 183, 0xAD402D);
    lv_obj_t *label = clock_label(stop, "STOP", &lv_font_montserrat_20, 0xFFFFFF, 0, 0);
    lv_obj_center(label);
    lv_obj_add_event_cb(stop, stop_alarm, LV_EVENT_CLICKED, view);
}

lv_obj_t *alarm_screen_create(struct alarm_screen_view *view,
                              struct alarm_service *alarm, lv_obj_t *top_layer)
{
    view->alarm = alarm;
    lv_obj_t *screen = clock_page();
    view->screen = screen;
    clock_label(screen, "Alarm", &lv_font_montserrat_20, 0xF3F4F6, -47, 9);
    view->day = clock_label(screen, "", LV_FONT_DEFAULT, 0x8DEBD8, 48, 13);
    clock_picker_create(&view->picker, screen, true, alarm->hour, alarm->minute,
                        adjust_time, view);

    view->toggle = clock_button(screen, 198, 44, 0, 160, 0x176B60);
    view->toggle_text = clock_button_text(view->toggle, "");
    lv_obj_add_event_cb(view->toggle, toggle_alarm, LV_EVENT_CLICKED, view);
    create_overlay(view, top_layer);
    refresh(view);
    return screen;
}

void alarm_screen_show_alert(struct alarm_screen_view *view)
{
    /* 屏蔽响铃前已经按下的手指，防止松手时误操作。 */
    lv_display_t *display = lv_obj_get_display(view->overlay);
    for (lv_indev_t *in = lv_indev_get_next(NULL); in; in = lv_indev_get_next(in)) {
        if (lv_indev_get_display(in) == display &&
            lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED) {
            lv_indev_wait_release(in);
        }
    }
    lv_label_set_text_fmt(view->ring_time, "%02u:%02u",
                          view->alarm->hour, view->alarm->minute);
    alarm_screen_set_audio_missing(view, false);
    lv_obj_set_hidden(view->overlay, false);
}

void alarm_screen_set_audio_missing(struct alarm_screen_view *view, bool missing)
{
    const char *text = missing ? "Audio unavailable" : "Wake up!";
    if (strcmp(lv_label_get_text(view->ring_status), text) != 0) {
        lv_label_set_text(view->ring_status, text);
    }
}
