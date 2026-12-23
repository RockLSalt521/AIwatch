#ifndef AIWATCH_SETTINGS_SCREEN_H
#define AIWATCH_SETTINGS_SCREEN_H

#include "services/motion/motion_service.h"
#include <lvgl/lvgl.h>

enum { SETTINGS_TIMEOUT_OPTION_COUNT = 3 };

struct motion_monitor;
struct screen_idle;
struct settings_view;

struct settings_timeout_option {
    struct settings_view *view;
    unsigned int seconds;
};

struct settings_view {
    struct screen_idle *idle;
    struct motion_monitor *motion;
    struct motion_wrist_config wrist;
    lv_obj_t *wake_value;
    lv_obj_t *axis_value;
    const char *volume_device;
    lv_obj_t *timeout_label;
    lv_obj_t *volume_label;
    struct settings_timeout_option options[SETTINGS_TIMEOUT_OPTION_COUNT];
};

lv_obj_t *settings_screen_create(struct settings_view *view);

#endif
