#ifndef AIWATCH_CLOCK_SCREEN_H
#define AIWATCH_CLOCK_SCREEN_H

#include <lvgl/lvgl.h>
#include <stdbool.h>
#include <stdint.h>

struct clock_screen_view {
    const struct alarm_service *alarm;
    const struct timer_screen_view *timer;
    const struct timer_service *focus;
    const struct stopwatch_service *stopwatch;
    lv_obj_t *screen;
    lv_obj_t *alarm_value;
    lv_obj_t *timer_value;
    lv_obj_t *focus_value;
    lv_obj_t *stopwatch_value;
    bool visible;
    uint32_t drawn_at;
};

lv_obj_t *clock_screen_create(struct clock_screen_view *view, lv_obj_t *alarm,
                              lv_obj_t *timer, lv_obj_t *focus, lv_obj_t *stopwatch);
void clock_screen_update(struct clock_screen_view *view, bool visible);

#endif
