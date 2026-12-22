#ifndef AIWATCH_CLOCK_CONTROLS_H
#define AIWATCH_CLOCK_CONTROLS_H

#include <lvgl/lvgl.h>
#include <stdint.h>

struct clock_picker {
    lv_obj_t *left;
    lv_obj_t *right;
};

lv_obj_t *clock_page(void);
lv_obj_t *clock_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      uint32_t color, int32_t x, int32_t y);
lv_obj_t *clock_button(lv_obj_t *parent, int32_t width, int32_t height,
                       int32_t x, int32_t y, uint32_t color);
lv_obj_t *clock_button_text(lv_obj_t *button, const char *text);

/* 左列为小时或分钟，右列为分钟或秒。 */
void clock_picker_create(struct clock_picker *picker, lv_obj_t *parent, bool hours,
                         unsigned int left, unsigned int right,
                         lv_event_cb_t changed, void *context);
void clock_picker_snap(const struct clock_picker *picker);

#endif
