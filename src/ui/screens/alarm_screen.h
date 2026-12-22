#ifndef AIWATCH_ALARM_SCREEN_H
#define AIWATCH_ALARM_SCREEN_H

#include "services/alarm/alarm_service.h"
#include "ui/components/clock_controls.h"

struct alarm_screen_view {
    struct alarm_service *alarm;
    lv_obj_t *screen;
    lv_obj_t *day;
    struct clock_picker picker;
    lv_obj_t *toggle;
    lv_obj_t *toggle_text;
    lv_obj_t *overlay;
    lv_obj_t *ring_time;
    lv_obj_t *ring_status;
};

lv_obj_t *alarm_screen_create(struct alarm_screen_view *view,
                              struct alarm_service *alarm, lv_obj_t *top_layer);
void alarm_screen_update_day(struct alarm_screen_view *view, time_t now);
void alarm_screen_show_alert(struct alarm_screen_view *view);
void alarm_screen_set_audio_missing(struct alarm_screen_view *view, bool missing);

#endif
