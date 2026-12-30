#ifndef AIWATCH_WATCHFACE_H
#define AIWATCH_WATCHFACE_H

#include <stdbool.h>
#include <stdint.h>
#include <lvgl/lvgl.h>

struct watchface_hand {
    lv_obj_t *line;
    lv_point_precise_t points[2];
    int32_t length;
};

struct watchface_view {
    lv_timer_t *clock_timer;
    lv_obj_t *date_label;
    lv_obj_t *time_label;
    struct watchface_hand hour_hand;
    struct watchface_hand minute_hand;
    struct watchface_hand second_hand;
};

/* 创建表盘控件，并注册每秒刷新一次的定时器。 */
bool watchface_create(lv_obj_t *screen, struct watchface_view *view);

/* 首次显示前可主动刷新一次日期和时间。 */
void watchface_refresh(struct watchface_view *view);

/* 熄屏或离开表盘时暂停秒针，重新可见时立即按系统时间校准。 */
void watchface_set_visible(struct watchface_view *view, bool visible);

#endif