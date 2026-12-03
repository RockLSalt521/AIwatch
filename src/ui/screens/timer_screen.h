#ifndef AIWATCH_TIMER_SCREEN_H
#define AIWATCH_TIMER_SCREEN_H

#include <lvgl/lvgl.h>

struct countdown_view;

lv_obj_t *timer_screen_create(struct countdown_view *view);

#endif