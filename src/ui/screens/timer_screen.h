#ifndef AIWATCH_TIMER_SCREEN_H
#define AIWATCH_TIMER_SCREEN_H

#include "ui/components/clock_controls.h"
#include "ui/components/countdown_view.h"

struct timer_screen_view {
    struct countdown_view countdown;
    struct clock_picker picker;
    lv_obj_t *editor;
    lv_obj_t *readout;
    lv_obj_t *start;
    bool editing;
};

lv_obj_t *timer_screen_create(struct timer_screen_view *view);
void timer_screen_update(struct timer_screen_view *view);

#endif
