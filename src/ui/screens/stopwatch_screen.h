#ifndef AIWATCH_STOPWATCH_SCREEN_H
#define AIWATCH_STOPWATCH_SCREEN_H

#include "services/stopwatch/stopwatch_service.h"
#include <lvgl/lvgl.h>

struct stopwatch_screen_view {
    struct stopwatch_service watch;
    lv_obj_t *screen;
    lv_obj_t *time;
    lv_obj_t *history;
    lv_obj_t *laps;
    lv_obj_t *action;
    lv_obj_t *secondary;
    lv_obj_t *secondary_text;
    bool compact;
    bool visible;
    uint32_t last_draw;
};

lv_obj_t *stopwatch_screen_create(struct stopwatch_screen_view *view);
void stopwatch_screen_update(struct stopwatch_screen_view *view, bool visible);

#endif
