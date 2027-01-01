#ifndef AIWATCH_HEART_RATE_SCREEN_H
#define AIWATCH_HEART_RATE_SCREEN_H

#include "ui/components/health_history.h"
#include <lvgl/lvgl.h>

struct data_manager;
struct health_readout;

struct heart_rate_screen_view {
    struct data_manager *storage;
    lv_obj_t *screen, *menu, *title, *clock;
    lv_obj_t *live, *heart, *status, *bpm, *spo2, *records;
    struct health_history_view history;
    uint32_t polled_at;
    unsigned shown_bpm, shown_spo2;
    int shown_status;
    bool in_history, dirty, pulsing;
};

lv_obj_t *heart_rate_screen_create(struct heart_rate_screen_view *view);
void heart_rate_screen_update(struct heart_rate_screen_view *view,
                              const struct health_readout *reading, bool moving, bool visible);

#endif
