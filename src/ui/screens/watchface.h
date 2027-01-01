#ifndef AIWATCH_WATCHFACE_H
#define AIWATCH_WATCHFACE_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

struct data_manager;

struct watchface_view {
    lv_timer_t *clock_timer;
    struct data_manager *storage;
    lv_obj_t *digits[4];
    lv_obj_t *month, *day, *weekday;
    lv_obj_t *steps, *minutes, *marker;
    int marker_target_x;
    bool wrist_pending;
    int shown_minute;
    char shown_date[16];
};

bool watchface_create(lv_obj_t *screen, struct watchface_view *view);
void watchface_refresh(struct watchface_view *view);

/* 仅由应用层确认表盘抬腕唤醒后调用，在同一轮 set_visible(true) 时消费。 */
void watchface_wrist_wake(struct watchface_view *view);

/* 熄屏、离页时暂停，唤醒首帧同步本地时间和今日统计。 */
void watchface_set_visible(struct watchface_view *view, bool visible);

#endif
