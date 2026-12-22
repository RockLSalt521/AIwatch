#include "clock_controls.h"

lv_obj_t *clock_page(void)
{
    lv_obj_t *page = lv_obj_create(NULL);
    lv_obj_set_scrollable(page, false);
    lv_obj_set_style_bg_color(page, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
    return page;
}

lv_obj_t *clock_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      uint32_t color, int32_t x, int32_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, x, y);
    return label;
}

lv_obj_t *clock_button(lv_obj_t *parent, int32_t width, int32_t height,
                       int32_t x, int32_t y, uint32_t color)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_align(button, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_style_radius(button, 14, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(color), 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    return button;
}

lv_obj_t *clock_button_text(lv_obj_t *button, const char *text)
{
    lv_obj_t *label = clock_label(button, text, LV_FONT_DEFAULT, 0xF3F6FA, 0, 0);
    lv_obj_center(label);
    return label;
}

static lv_obj_t *wheel(lv_obj_t *parent, int32_t x, unsigned int count,
                       unsigned int selected, lv_event_cb_t changed, void *context)
{
    /* LVGL 会复制选项。整列使用一个滚轮，保留相邻两行供点选微调。 */
    char options[60 * 3];
    for (unsigned int i = 0; i < count; ++i) {
        options[3 * i] = (char)('0' + i / 10);
        options[3 * i + 1] = (char)('0' + i % 10);
        options[3 * i + 2] = (i + 1 == count) ? '\0' : '\n';
    }
    lv_obj_t *roller = lv_roller_create(parent);
    lv_obj_remove_style_all(roller);
    lv_obj_set_style_bg_color(roller, lv_color_hex(0x1B293A), 0);
    lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(roller, 16, 0);
    lv_obj_set_style_text_align(roller, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(roller, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_line_space(roller, 14, 0);
    lv_obj_set_style_text_color(roller, lv_color_hex(0x8A9DB3), 0);
    lv_obj_set_style_bg_color(roller, lv_color_hex(0x19524F), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_text_color(roller, lv_color_hex(0xA2FFDF), LV_PART_SELECTED);
    lv_obj_set_style_anim_duration(roller, 130, 0);
    lv_roller_set_options(roller, options, LV_ROLLER_MODE_INFINITE);
    lv_obj_set_size(roller, 88, 112);
    lv_obj_align(roller, LV_ALIGN_TOP_MID, x, 39);
    lv_roller_set_selected(roller, selected, LV_ANIM_OFF);
    lv_obj_add_event_cb(roller, changed, LV_EVENT_VALUE_CHANGED, context);
    return roller;
}

void clock_picker_create(struct clock_picker *picker, lv_obj_t *parent, bool hours,
                         unsigned int left, unsigned int right,
                         lv_event_cb_t changed, void *context)
{
    picker->left = wheel(parent, -55, hours ? 24 : 60, left, changed, context);
    picker->right = wheel(parent, 55, 60, right, changed, context);
    clock_label(parent, ":", &lv_font_montserrat_20, 0xA2FFDF, 0, 82);
}

void clock_picker_snap(const struct clock_picker *picker)
{
    /* 快速滑动后立即确认时，停止吸附动画并锁定最终选项。 */
    lv_roller_set_selected(picker->left, lv_roller_get_selected(picker->left), LV_ANIM_OFF);
    lv_roller_set_selected(picker->right, lv_roller_get_selected(picker->right), LV_ANIM_OFF);
}
