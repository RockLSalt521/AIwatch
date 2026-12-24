#include "heart_rate_screen.h"

lv_obj_t *heart_rate_screen_create(
    lv_obj_t **heart_rate_label, lv_obj_t **blood_oxygen_label,
    lv_obj_t **motion_hint, lv_obj_t **history_label)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Health");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);

    lv_obj_t *heart_title = lv_label_create(screen);
    lv_label_set_text(heart_title, "Heart Rate");
    lv_obj_set_style_text_color(heart_title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(heart_title, LV_ALIGN_TOP_MID, 0, 52);

    lv_obj_t *heart_value = lv_label_create(screen);
    lv_label_set_text(heart_value, "No measurement");
    lv_obj_set_style_text_color(heart_value, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(heart_value, LV_ALIGN_TOP_MID, 0, 74);

    lv_obj_t *oxygen_title = lv_label_create(screen);
    lv_label_set_text(oxygen_title, "Est. SpO2");
    lv_obj_set_style_text_color(oxygen_title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(oxygen_title, LV_ALIGN_TOP_MID, 0, 107);

    lv_obj_t *oxygen_value = lv_label_create(screen);
    lv_label_set_text(oxygen_value, "--");
    lv_obj_set_style_text_color(oxygen_value, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(oxygen_value, LV_ALIGN_TOP_MID, 0, 129);

    if (heart_rate_label != NULL) {
        *heart_rate_label = heart_value;
    }
    if (blood_oxygen_label != NULL) {
        *blood_oxygen_label = oxygen_value;
    }
    if (motion_hint != NULL) {
        lv_obj_t *hint = lv_label_create(screen);
        lv_label_set_text(hint, "Hold still");
        lv_obj_set_style_text_color(hint, lv_color_hex(0xF0BC67), 0);
        lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 158);
        lv_obj_set_hidden(hint, true);
        *motion_hint = hint;
    }
    if (history_label != NULL) {
        lv_obj_t *history = lv_label_create(screen);
        lv_label_set_text(history, "Saved: --");
        lv_obj_set_style_text_color(history, lv_color_hex(0x68E5BA), 0);
        lv_obj_align(history, LV_ALIGN_TOP_MID, 0, 184);
        *history_label = history;
    }
    return screen;
}
