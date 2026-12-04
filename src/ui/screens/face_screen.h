#ifndef AIWATCH_FACE_SCREEN_H
#define AIWATCH_FACE_SCREEN_H

#include "ui/components/face_view.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct face_screen_view {
    lv_obj_t *screen;
    struct face_view face;
    uint32_t changed_at_ms;
    size_t expression_index;
    lv_color_t background_from;
    lv_color_t background_to;
    bool playing;
};

void face_screen_connect(lv_obj_t *home, struct face_screen_view *view);

/* Face 在前台时更新表情，并返回 true 供应用层开启常亮。 */
bool face_screen_update(struct face_screen_view *view, lv_display_t *display);

#endif