#ifndef AIWATCH_P6_CONTROLS_H
#define AIWATCH_P6_CONTROLS_H

#include "p6_art.h"

/* 坐标以屏幕上边和水平中心为基准。中文用小型 A8 字图，数字直接用 LVGL 字体。 */
lv_obj_t *p6_art(lv_obj_t *parent, enum p6_icon icon, uint32_t color, int x, int y);

lv_obj_t *p6_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                       uint32_t color, int x, int y);

void p6_show(lv_obj_t *obj, const char *text);

lv_obj_t *p6_panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color);

lv_obj_t *p6_action(lv_obj_t *parent, lv_event_cb_t callback, void *context);

void p6_back_button(lv_obj_t *screen, lv_event_cb_t callback, void *context);

lv_obj_t *p6_step_arc(lv_obj_t *parent, int y, uint32_t color);

#endif
