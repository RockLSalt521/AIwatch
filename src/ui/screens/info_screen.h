#ifndef AIWATCH_INFO_SCREEN_H
#define AIWATCH_INFO_SCREEN_H

#include "services/system/system_metrics.h"
#include <lvgl/lvgl.h>
#include <stdbool.h>

struct info_screen_view {
    lv_obj_t *screen, *about, *system;
    lv_obj_t *about_tab, *system_tab;
    lv_obj_t *cpu, *app, *ram, *rss, *motion, *health;
    bool show_system;
};

lv_obj_t *info_screen_create(struct info_screen_view *view);
void info_screen_update(struct info_screen_view *view, const struct system_metrics *metrics,
                        const char *motion, const char *health);

#endif
