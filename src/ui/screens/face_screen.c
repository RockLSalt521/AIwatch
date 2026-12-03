#include "face_screen.h"

enum { FACE_EXPRESSION_INTERVAL_MS = 2000 };

static const enum face_expression playback_expressions[] = {
    FACE_EXPRESSION_IDLE,
    FACE_EXPRESSION_FOCUSED,
    FACE_EXPRESSION_PAUSED,
    FACE_EXPRESSION_CELEBRATING,
};

static void switch_screen(lv_event_t *event)
{
    lv_obj_t *destination = lv_event_get_user_data(event);
    lv_screen_load(destination);
}

static void handle_home_gesture(lv_event_t *event)
{
    lv_indev_t *input = lv_event_get_param(event);
    if (input == NULL) {
        return;
    }

    lv_dir_t direction = lv_indev_get_gesture_dir(input);

    /* 已识别的滑动等到松手，防止抬手再触发轻点。 */
    lv_indev_wait_release(input);
    if (direction == LV_DIR_BOTTOM) {
        switch_screen(event);
    }
}

void face_screen_connect(lv_obj_t *home, struct face_screen_view *view)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_clickable(screen, true);

    lv_obj_t *face = face_view_create(screen, 224, &view->face);
    lv_obj_center(face);
    view->screen = screen;

    /* 封面接收手势，全屏播放页接收轻点返回。 */
    lv_obj_set_scrollable(home, false);
    lv_obj_set_gesture_bubble(home, false);
    lv_obj_add_event_cb(home, handle_home_gesture, LV_EVENT_GESTURE, screen);
    lv_obj_add_event_cb(screen, switch_screen, LV_EVENT_SHORT_CLICKED, home);
}

bool face_screen_update(struct face_screen_view *view, lv_display_t *display)
{
    if (view->screen == NULL ||
        lv_display_get_screen_active(display) != view->screen) {
        view->playing = false;
        return false;
    }

    uint32_t now_ms = lv_tick_get();
    if (view->playing &&
        now_ms - view->changed_at_ms < FACE_EXPRESSION_INTERVAL_MS) {
        return true;
    }

    if (view->playing) {
        size_t count = sizeof playback_expressions /
                       sizeof playback_expressions[0];
        view->expression_index = (view->expression_index + 1U) % count;
    } else {
        /* 每次打开播放页，都从第一张表情开始。 */
        view->expression_index = 0;
        view->playing = true;
    }

    view->changed_at_ms = now_ms;
    face_view_set_expression(&view->face,
                             playback_expressions[view->expression_index]);
    return true;
}