#include "heart_rate_screen.h"

lv_obj_t *heart_rate_screen_create(lv_obj_t **status_label)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Heart Rate");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 16, 14);

    lv_obj_t *status = lv_label_create(screen);
    lv_label_set_text(status, "No measurement");
    lv_obj_set_style_text_color(status, lv_color_hex(0xAFC0CC), 0);
    lv_obj_center(status);
    if (status_label != NULL) {
        *status_label = status;
    }

    return screen;
}