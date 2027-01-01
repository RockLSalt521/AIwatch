#ifndef AIWATCH_MOTION_SCREEN_H
#define AIWATCH_MOTION_SCREEN_H

#include "services/motion/motion_service.h"
#include <lvgl/lvgl.h>

struct data_manager;

struct motion_screen_view {
    struct data_manager *storage;
    lv_obj_t *menu; /* 菜单创建后绑定，保留布局和滚动位置。 */
    lv_obj_t *title, *clock, *overview, *details;
    lv_obj_t *ring, *caption, *today, *goal, *minutes, *session;
    lv_obj_t *status, *wakes, *accel[3], *gyro[3], *angles, *detail_steps;
    lv_obj_t *reset, *reset_text;
    void (*reset_session)(void *context);
    void *reset_context;
    struct motion_snapshot sample;
    uint32_t wrist_wakes, armed_at;
    int progress;
    bool available, in_details, armed;
};

lv_obj_t *motion_screen_create(struct motion_screen_view *view,
                               void (*reset_session)(void *), void *context);

/* 只在页面可见时传入已有样本，NULL 表示传感器离线。 */
void motion_screen_update(struct motion_screen_view *view,
                          const struct motion_snapshot *snapshot, uint32_t wrist_wakes);
void motion_screen_suspend(struct motion_screen_view *view);

#endif
