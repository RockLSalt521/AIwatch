#include "settings_screen.h"
#include "app/screen_idle.h"
#include "services/audio/audio_volume.h"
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

enum { VOLUME_STEP_PERCENT = 5 };

static void update_volume_label(struct settings_view *view)
{
    unsigned int percent;
    if (audio_volume_get_percent(view->volume_device, &percent) < 0) {
        lv_label_set_text(view->volume_label, "Volume unavailable");
        return;
    }

    char text[32];
    snprintf(text, sizeof text, "Volume: %u%%", percent);
    lv_label_set_text(view->volume_label, text);
}

static void refresh_volume(lv_event_t *event)
{
    update_volume_label(lv_event_get_user_data(event));
}

static void change_volume(struct settings_view *view, int step)
{
    unsigned int current;
    if (audio_volume_get_percent(view->volume_device, &current) < 0) {
        lv_label_set_text(view->volume_label, "Volume unavailable");
        return;
    }

    int target = (int)current + step;
    if (target < 0) {
        target = 0;
    } else if (target > 100) {
        target = 100;
    }

    if (audio_volume_set_percent(view->volume_device, (unsigned int)target) < 0) {
        lv_label_set_text(view->volume_label, "Volume change failed");
        return;
    }

    /* 显示声卡实际设置的音量。 */
    update_volume_label(view);
}

static void lower_volume(lv_event_t *event)
{
    change_volume(lv_event_get_user_data(event), -VOLUME_STEP_PERCENT);
}

static void raise_volume(lv_event_t *event)
{
    change_volume(lv_event_get_user_data(event), VOLUME_STEP_PERCENT);
}

static void add_volume_button(lv_obj_t *screen, struct settings_view *view,
                              const char *text, int32_t x, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 64, 38);
    lv_obj_align(button, LV_ALIGN_TOP_MID, x, 153);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, view);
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
        lv_obj_set_size(button, 64, 38);
        lv_obj_align(button, LV_ALIGN_TOP_MID, ((int32_t)i - 1) * 72, 60);

        char text[16];
        snprintf(text, sizeof text, "%u s", option->seconds);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_center(label);

        lv_obj_add_event_cb(button, select_timeout, LV_EVENT_CLICKED, option);
    }

    view->volume_label = lv_label_create(screen);
    lv_label_set_text(view->volume_label, "Volume");
    lv_obj_set_style_text_font(view->volume_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->volume_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->volume_label, LV_ALIGN_TOP_MID, 0, 116);

    add_volume_button(screen, view, "-", -40, lower_volume);
    add_volume_button(screen, view, "+", 40, raise_volume);
    lv_obj_add_event_cb(screen, refresh_volume, LV_EVENT_SCREEN_LOADED, view);

    return screen;
}