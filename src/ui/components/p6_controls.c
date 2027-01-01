#include "p6_controls.h"

#include <string.h>

/* 坐标以屏幕上边和水平中心为基准。中文用小型 A8 字图，数字直接用 LVGL 字体。 */
lv_obj_t *p6_art(lv_obj_t *parent, enum p6_icon icon, uint32_t color, int x, int y)
{
    lv_obj_t *obj = p6_image(parent, icon);
    lv_obj_set_style_image_recolor(obj, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(obj, LV_OPA_COVER, 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    return obj;
}

lv_obj_t *p6_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                       uint32_t color, int x, int y)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    return obj;
}

void p6_show(lv_obj_t *obj, const char *text)
{
    if (strcmp(lv_label_get_text(obj), text)) lv_label_set_text(obj, text);
}

lv_obj_t *p6_panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_size(obj, w, h);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

lv_obj_t *p6_action(lv_obj_t *parent, lv_event_cb_t callback, void *context)
{
    lv_obj_t *button = p6_panel(parent, 0, 224, 190, 44, 0x1a1d21);
    lv_obj_set_style_radius(button, 20, 0);
    lv_obj_set_clickable(button, true);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x383d42), LV_STATE_PRESSED);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, context);
    return button;
}

void p6_back_button(lv_obj_t *screen, lv_event_cb_t callback, void *context)
{
    lv_obj_t *back = p6_panel(screen, -91, 6, 44, 44, 0);
    lv_obj_set_clickable(back, true);
    lv_obj_t *arrow = p6_image(back, P6_BACK);
    lv_obj_center(arrow);
    lv_obj_set_style_opa(back, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_add_event_cb(back, callback, LV_EVENT_SHORT_CLICKED, context);
}

lv_obj_t *p6_step_arc(lv_obj_t *parent, int y, uint32_t color)
{
    lv_obj_t *ring = lv_arc_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 192, 192);
    lv_obj_align(ring, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_scrollable(ring, false);
    lv_obj_set_style_arc_width(ring, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, lv_color_hex(0x272b27), LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring, lv_color_hex(color), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(ring, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
    lv_obj_set_style_pad_all(ring, -3, LV_PART_KNOB);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(ring, lv_color_hex(0x111803), LV_PART_KNOB);
    lv_arc_set_rotation(ring, 180);
    lv_arc_set_bg_angles(ring, 0, 180);
    lv_arc_set_range(ring, 0, 180);
    lv_arc_set_value(ring, 0);
    return ring;
}
