#ifndef AIWATCH_TIMER_SCREEN_H
#define AIWATCH_TIMER_SCREEN_H

#include <lvgl/lvgl.h>

struct timer_service;

struct timer_view {
    struct timer_service *timer;
    lv_obj_t *time_label;
    lv_obj_t *action_label;
};

lv_obj_t *timer_screen_create(struct timer_view *view);
void timer_screen_update(struct timer_view *view);

#endif
