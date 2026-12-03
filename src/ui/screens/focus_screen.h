#ifndef AIWATCH_FOCUS_SCREEN_H
#define AIWATCH_FOCUS_SCREEN_H

#include "ui/components/countdown_view.h"
#include "ui/components/face_view.h"

#include <stdbool.h>

enum {
    FOCUS_PRESET_COUNT = 4,
    FOCUS_DEFAULT_DURATION_MS = 25U * 60U * 1000U,
};

struct focus_screen_view {
    struct countdown_view countdown;
    struct face_view face;
    lv_obj_t *preset_buttons[FOCUS_PRESET_COUNT];
    bool presets_locked;
};

lv_obj_t *focus_screen_create(struct focus_screen_view *view);
void focus_screen_update(struct focus_screen_view *view);

#endif