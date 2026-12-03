#include "settings_screen.h"
#include "app/screen_idle.h"

#include <stdint.h>
#include <stdio.h>

static void update_timeout_label(struct settings_view *view)
{
    char text[32];
    snprintf(text, sizeof text, "Screen off: %u s",
             view->idle->timeout_seconds);
    lv_label_set_text(view->timeout_label, text);
}

static void select_timeout(lv_event_t *event)
{
    const struct settings_timeout_option *option = lv_event_get_user_data(event);
    struct settings_view *view = option->view;

    /* 生效后从本次操作重新计时，并更新页面读数。 */
    screen_idle_set_timeout(view->idle,
                            lv_obj_get_display(view->timeout_label),
                            option->seconds);
    update_timeout_label(view);
}

lv_obj_t *settings_screen_create(struct settings_view *view)
{
    static const unsigned int timeout_seconds[SETTINGS_TIMEOUT_OPTION_COUNT] = {
        15U, 30U, 60U,
    };

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    view->timeout_label = lv_label_create(screen);
    lv_obj_set_style_text_font(view->timeout_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->timeout_label, lv_color_hex(0xF3F4F6), 0);
    update_timeout_label(view);
    lv_obj_align(view->timeout_label, LV_ALIGN_TOP_MID, 0, 22);

    for (size_t i = 0; i < SETTINGS_TIMEOUT_OPTION_COUNT; ++i) {
        /* 选项保存在 view 内，按钮回调在页面运行期间可以访问它。 */
        struct settings_timeout_option *option = &view->options[i];
        *option = (struct settings_timeout_option){
            .view = view,
            .seconds = timeout_seconds[i],
        };

        lv_obj_t *button = lv_button_create(screen);
        lv_obj_set_size(button, 128, 38);
        lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 60 + (int32_t)i * 46);

        char text[16];
        snprintf(text, sizeof text, "%u s", option->seconds);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_center(label);

        lv_obj_add_event_cb(button, select_timeout, LV_EVENT_CLICKED, option);
    }

    return screen;
}