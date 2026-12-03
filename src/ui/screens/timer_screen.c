#include "timer_screen.h"
#include "ui/components/countdown_view.h"

lv_obj_t *timer_screen_create(struct countdown_view *view)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Timer");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 18);

    countdown_view_create(screen, view, -32, 150);
    return screen;
}