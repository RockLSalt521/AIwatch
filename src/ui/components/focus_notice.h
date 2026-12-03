#ifndef AIWATCH_FOCUS_NOTICE_H
#define AIWATCH_FOCUS_NOTICE_H

#include <stdbool.h>
#include <stdint.h>
#include <lvgl/lvgl.h>

struct focus_notice {
    lv_obj_t *panel;
    uint32_t shown_at_ms;
    bool visible;
};

void focus_notice_create(struct focus_notice *notice, lv_obj_t *top_layer);
void focus_notice_show(struct focus_notice *notice);
void focus_notice_update(struct focus_notice *notice);

#endif