#include "settings_screen.h"
#include "app/data_manager.h"
#include "app/motion_monitor.h"
#include "app/screen_idle.h"
#include "services/audio/audio_volume.h"
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

static void save_preferences(struct settings_view *view)
{
    data_manager_settings(view->storage, (struct watch_preferences){
        .timeout_seconds = view->idle->timeout_seconds,
        .volume_percent = view->volume_percent,
        .wrist = view->wrist,
        .menu_layout = view->menu_layout,
    });
}

void settings_screen_set_layout(void *context, unsigned layout)
{
    struct settings_view *view = context;
    if (view->menu_layout == layout) return;
    view->menu_layout = layout;
    save_preferences(view);
}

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
    save_preferences(view);
}

enum { VOLUME_STEP_PERCENT = 5 };

static void read_volume(struct settings_view *view, bool remember)
{
    unsigned int percent;
    if (audio_volume_get_percent(view->volume_device, &percent) < 0 || percent > 100) {
        view->volume_ready = false;
        lv_label_set_text(view->volume_label, "No audio");
        return;
    }

    view->volume_ready = true;
    if ((remember || view->volume_percent < 0) && (int)percent != view->volume_percent) {
        view->volume_percent = (int)percent;
        save_preferences(view);
    }
    char text[32];
    snprintf(text, sizeof text, "Volume: %u%%", percent);
    lv_label_set_text(view->volume_label, text);
}

void settings_screen_poll_audio(struct settings_view *view)
{
    /* hw:Device 热插拔时仅恢复一次。声卡不在时保留已保存的音量。 */
    if (access("/proc/asound/Device", F_OK) != 0) {
        if (view->volume_ready) {
            view->volume_ready = false;
            lv_label_set_text(view->volume_label, "No audio");
        }
        return;
    }
    if (view->volume_ready) {
        return;
    }
    if (view->volume_percent >= 0 &&
        audio_volume_set_percent(view->volume_device, (unsigned)view->volume_percent) < 0) {
        lv_label_set_text(view->volume_label, "Volume error");
        return;
    }
    read_volume(view, false);
}

static void refresh_volume(lv_event_t *event)
{
    struct settings_view *view = lv_event_get_user_data(event);
    if (view->volume_ready) {
        read_volume(view, false);
    } else {
        settings_screen_poll_audio(view);
    }
}

static void change_volume(struct settings_view *view, int step)
{
    if (!view->volume_ready) {
        settings_screen_poll_audio(view);
        if (!view->volume_ready) {
            return;
        }
    }
    unsigned int current;
    if (audio_volume_get_percent(view->volume_device, &current) < 0) {
        view->volume_ready = false;
        lv_label_set_text(view->volume_label, "No audio");
        return;
    }

    int target = (int)current + step;
    if (target < 0) {
        target = 0;
    } else if (target > 100) {
        target = 100;
    }

    if (audio_volume_set_percent(view->volume_device, (unsigned int)target) < 0) {
        lv_label_set_text(view->volume_label, "Volume error");
        return;
    }

    /* 显示声卡实际设置的音量。 */
    read_volume(view, true);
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
    lv_obj_set_size(button, 44, 36);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_align(button, LV_ALIGN_TOP_MID, x, 78);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, view);
}

static void refresh_wrist(struct settings_view *view)
{
    static const char *const axes[] = {
        [MOTION_AXIS_POS_X] = "+X", [MOTION_AXIS_NEG_X] = "-X",
        [MOTION_AXIS_POS_Y] = "+Y", [MOTION_AXIS_NEG_Y] = "-Y",
        [MOTION_AXIS_POS_Z] = "+Z", [MOTION_AXIS_NEG_Z] = "-Z",
    };

    if (view->motion == NULL) {
        lv_label_set_text(view->wake_value, "N/A");
        lv_label_set_text(view->axis_value, "--");
        return;
    }
    const bool enabled = view->wrist.enabled;
    lv_label_set_text(view->wake_value, enabled ? "ON" : "OFF");
    lv_obj_set_style_text_color(view->wake_value,
                                lv_color_hex(enabled ? 0x68E5BA : 0xAFC0CC), 0);
    lv_label_set_text_fmt(view->axis_value, "%s  " LV_SYMBOL_REFRESH,
                          axes[view->wrist.watch_normal]);
}

static void apply_wrist(struct settings_view *view, struct motion_wrist_config next)
{
    if (view->motion != NULL && motion_monitor_configure_wrist(view->motion, next)) {
        view->wrist = next;
        save_preferences(view);
    }
    refresh_wrist(view);
}

static void toggle_wake(lv_event_t *event)
{
    struct settings_view *view = lv_event_get_user_data(event);
    struct motion_wrist_config next = view->wrist;
    next.enabled = !next.enabled;
    apply_wrist(view, next);
}

static void cycle_axis(lv_event_t *event)
{
    struct settings_view *view = lv_event_get_user_data(event);
    struct motion_wrist_config next = view->wrist;
    /* 同一轴的正负方向相邻，翻面安装只需点一次。 */
    next.watch_normal = next.watch_normal == MOTION_AXIS_NEG_Z
        ? MOTION_AXIS_POS_X : (enum motion_axis)(next.watch_normal + 1);
    apply_wrist(view, next);
}

static lv_obj_t *add_wrist_row(lv_obj_t *screen, struct settings_view *view,
                               const char *name, int32_t y, lv_event_cb_t callback)
{
    lv_obj_t *row = lv_button_create(screen);
    lv_obj_set_size(row, 208, 38);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x243447), 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_radius(row, 12, 0);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_add_event_cb(row, callback, LV_EVENT_SHORT_CLICKED, view);

    lv_obj_t *title = lv_label_create(row);
    lv_label_set_text(title, name);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_t *value = lv_label_create(row);
    lv_obj_set_style_text_color(value, lv_color_hex(0x86CBFF), 0);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, -12, 0);
    return value;
}

lv_obj_t *settings_screen_create(struct settings_view *view)
{
    static const unsigned int timeout_seconds[SETTINGS_TIMEOUT_OPTION_COUNT] = {
        15U, 30U, 60U,
    };

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_set_scrollable(screen, false);
    view->timeout_label = lv_label_create(screen);
    lv_obj_set_style_text_font(view->timeout_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->timeout_label, lv_color_hex(0xF3F4F6), 0);
    update_timeout_label(view);
    lv_obj_align(view->timeout_label, LV_ALIGN_TOP_MID, 0, 7);

    for (size_t i = 0; i < SETTINGS_TIMEOUT_OPTION_COUNT; ++i) {
        /* 选项保存在 view 内，按钮回调在页面运行期间可以访问它。 */
        struct settings_timeout_option *option = &view->options[i];
        *option = (struct settings_timeout_option){
            .view = view,
            .seconds = timeout_seconds[i],
        };

        lv_obj_t *button = lv_button_create(screen);
        lv_obj_set_size(button, 64, 36);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_align(button, LV_ALIGN_TOP_MID, ((int32_t)i - 1) * 72, 35);

        char text[16];
        snprintf(text, sizeof text, "%u s", option->seconds);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_center(label);

        lv_obj_add_event_cb(button, select_timeout, LV_EVENT_CLICKED, option);
    }

    view->volume_label = lv_label_create(screen);
    lv_label_set_text(view->volume_label, "No audio");
    lv_obj_set_style_text_color(view->volume_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->volume_label, LV_ALIGN_TOP_MID, 0, 87);

    add_volume_button(screen, view, "-", -82, lower_volume);
    add_volume_button(screen, view, "+", 82, raise_volume);
    lv_obj_add_event_cb(screen, refresh_volume, LV_EVENT_SCREEN_LOADED, view);

    view->wake_value = add_wrist_row(screen, view, "Raise to wake", 121, toggle_wake);
    view->axis_value = add_wrist_row(screen, view, "Screen axis", 165, cycle_axis);
    refresh_wrist(view);
    settings_screen_poll_audio(view);
    return screen;
}
