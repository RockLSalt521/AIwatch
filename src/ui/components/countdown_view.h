#ifndef AIWATCH_COUNTDOWN_VIEW_H
#define AIWATCH_COUNTDOWN_VIEW_H

#include <stdint.h>
#include <lvgl/lvgl.h>

struct timer_service;

struct countdown_view {
    struct timer_service *timer;
    lv_obj_t *time_label;
    lv_obj_t *action_label;
};

/* 页面决定读数和按钮的位置，组件负责显示与按钮行为。 */
void countdown_view_create(lv_obj_t *screen, struct countdown_view *view,
                           int32_t time_offset_y, int32_t buttons_y);
void countdown_view_update(struct countdown_view *view);
void countdown_view_refresh(struct countdown_view *view);

#endif