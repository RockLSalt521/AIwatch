#include "info_screen.h"
#include "aiwatch_version.h"

#include <stdint.h>

static void add_info_label(lv_obj_t *screen, const char *text, int32_t y, uint32_t color)
{
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text_static(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(label, 2, 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
}

lv_obj_t *info_screen_create(void)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    /* 底部从 y=212 起留给 Apps 统一添加的 Back 按钮。 */
    add_info_label(screen, "AIWatch", 12, 0xF3F4F6);
    add_info_label(screen, "Orange Pi 3B\nLCD 240 x 280\nTouch: I2C2", 42, 0xCBD5E1);
    add_info_label(screen, "Git " AIWATCH_GIT_VERSION, 125, 0x5EEAD4);
    add_info_label(screen, AIWATCH_BUILD_DATE "\n" AIWATCH_BUILD_TIME, 153, 0xF3F4F6);

    return screen;
}
