#ifndef AIWATCH_HEART_RATE_SCREEN_H
#define AIWATCH_HEART_RATE_SCREEN_H

#include <lvgl/lvgl.h>

lv_obj_t *heart_rate_screen_create(
    lv_obj_t **heart_rate_label, lv_obj_t **blood_oxygen_label,
    lv_obj_t **motion_hint, lv_obj_t **history_label);

#endif
