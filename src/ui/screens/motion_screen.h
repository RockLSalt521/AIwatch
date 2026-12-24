#ifndef AIWATCH_MOTION_SCREEN_H
#define AIWATCH_MOTION_SCREEN_H

#include <lvgl/lvgl.h>
#include <stdint.h>
#include <stdbool.h>

struct motion_snapshot;

struct motion_screen_view {
    lv_obj_t *today_label;
    lv_obj_t *steps_label;
    lv_obj_t *status_label;
    lv_obj_t *accel_label;
    lv_obj_t *gyro_label;
    lv_obj_t *angle_label;
};

lv_obj_t *motion_screen_create(struct motion_screen_view *view,
                               lv_event_cb_t reset_callback,
                               void *reset_context);

/* 传入 NULL 时显示传感器不可用。 */
void motion_screen_update(struct motion_screen_view *view,
                          const struct motion_snapshot *snapshot,
                          uint32_t wrist_wakes, int64_t today, bool clock_pending);

#endif
