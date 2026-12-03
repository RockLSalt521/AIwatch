#include "focus_screen.h"
#include "services/timer/timer_service.h"

#include <stddef.h>
#include <stdint.h>

static const struct {
    const char *label;
    uint32_t duration_ms;
} focus_presets[FOCUS_PRESET_COUNT] = {
    { "10m", 10U * 60U * 1000U },
    { "25m", FOCUS_DEFAULT_DURATION_MS },
    { "30m", 30U * 60U * 1000U },
    { "1h",  60U * 60U * 1000U },
};

static void update_preset_selection(struct focus_screen_view *view)
{
    uint32_t duration_ms = view->countdown.timer->duration_ms;

    for (size_t i = 0; i < FOCUS_PRESET_COUNT; ++i) {
        lv_obj_set_state(view->preset_buttons[i], LV_STATE_CHECKED,
                         duration_ms == focus_presets[i].duration_ms);
    }
}

static void select_preset(lv_event_t *event)
{
    struct focus_screen_view *view = lv_event_get_user_data(event);
    struct timer_service *timer = view->countdown.timer;

    /* 运行和暂停期间保留本轮剩余时间。 */
    if (timer->state != TIMER_SERVICE_STOPPED) {
        return;
    }

    lv_obj_t *button = lv_event_get_current_target(event);
    for (size_t i = 0; i < FOCUS_PRESET_COUNT; ++i) {
        if (button == view->preset_buttons[i]) {
            timer_service_init(timer, focus_presets[i].duration_ms);
            countdown_view_refresh(&view->countdown);
            update_preset_selection(view);
            return;
        }
    }
}

static void create_preset_buttons(lv_obj_t *screen,
                                  struct focus_screen_view *view)
{
    for (size_t i = 0; i < FOCUS_PRESET_COUNT; ++i) {
        lv_obj_t *button = lv_button_create(screen);
        view->preset_buttons[i] = button;

        lv_obj_set_size(button, 52, 34);
        lv_obj_align(button, LV_ALIGN_TOP_LEFT, 7 + (int32_t)i * 58, 50);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x2B3F55), 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x237666),
                                   LV_STATE_CHECKED);
        lv_obj_set_style_opa(button, LV_OPA_60, LV_STATE_DISABLED);

        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, focus_presets[i].label);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, select_preset, LV_EVENT_CLICKED, view);
    }

    update_preset_selection(view);
}

lv_obj_t *focus_screen_create(struct focus_screen_view *view)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Focus");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 16, 14);

    lv_obj_t *face = face_view_create(screen, 30, &view->face);
    lv_obj_align(face, LV_ALIGN_TOP_MID, -36, 11);

    countdown_view_create(screen, &view->countdown, -20, 156);
    create_preset_buttons(screen, view);

    return screen;
}

void focus_screen_update(struct focus_screen_view *view)
{
    /* 触摸初始化失败时，Focus 页面尚未创建。 */
    if (view->preset_buttons[0] == NULL) {
        return;
    }

    countdown_view_update(&view->countdown);

    enum timer_service_state state = view->countdown.timer->state;
    enum face_expression expression = FACE_EXPRESSION_IDLE;

    if (state == TIMER_SERVICE_RUNNING) {
        expression = FACE_EXPRESSION_FOCUSED;
    } else if (state == TIMER_SERVICE_PAUSED) {
        expression = FACE_EXPRESSION_PAUSED;
    }
    face_view_set_expression(&view->face, expression);

    bool locked = state != TIMER_SERVICE_STOPPED;
    if (view->presets_locked != locked) {
        /* 仅在锁定状态变化时更新四个按钮。 */
        for (size_t i = 0; i < FOCUS_PRESET_COUNT; ++i) {
            lv_obj_set_state(view->preset_buttons[i], LV_STATE_DISABLED,
                             locked);
        }
        view->presets_locked = locked;
    }
}