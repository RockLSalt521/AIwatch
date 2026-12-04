#ifndef AIWATCH_SETTINGS_SCREEN_H
#define AIWATCH_SETTINGS_SCREEN_H

#include <lvgl/lvgl.h>

enum { SETTINGS_TIMEOUT_OPTION_COUNT = 3 };

struct screen_idle;
struct settings_view;

struct settings_timeout_option {
    struct settings_view *view;
    unsigned int seconds;
};

struct settings_view {
    struct screen_idle *idle;
    const char *volume_device;
    lv_obj_t *timeout_label;
    lv_obj_t *volume_label;
    struct settings_timeout_option options[SETTINGS_TIMEOUT_OPTION_COUNT];
};

lv_obj_t *settings_screen_create(struct settings_view *view);

#endif