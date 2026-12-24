#include "motion_screen.h"
#include "services/motion/motion_service.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static lv_obj_t *create_label(lv_obj_t *screen, const char *text,
                              int32_t y, uint32_t color)
{
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
    return label;
}

static void update_label(lv_obj_t *label, const char *text)
{
    /* 数值显示相同时，避免让 LCD 重刷标签区域。 */
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}

lv_obj_t *motion_screen_create(struct motion_screen_view *view,
                               lv_event_cb_t reset_callback,
                               void *reset_context)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *title = create_label(screen, "Motion", 6, 0xF3F4F6);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    view->today_label = create_label(screen, "Today: --", 33, 0x68E5BA);
    view->steps_label = create_label(screen, "Session: 0", 55, 0xF3F4F6);
    view->status_label = create_label(screen, "Waiting for samples", 78, 0xAFC0CC);
    view->accel_label = create_label(screen, "Accel (g): --", 101, 0xAFC0CC);
    view->gyro_label = create_label(screen, "Gyro (dps): --", 123, 0xAFC0CC);
    view->angle_label = create_label(screen, "Pitch / Roll: --", 145, 0xAFC0CC);

    lv_obj_t *reset_button = lv_button_create(screen);
    lv_obj_set_size(reset_button, 158, 34);
    lv_obj_align(reset_button, LV_ALIGN_TOP_MID, 0, 173);

    lv_obj_t *reset_label = lv_label_create(reset_button);
    lv_label_set_text(reset_label, "Reset session");
    lv_obj_center(reset_label);
    lv_obj_add_event_cb(reset_button, reset_callback, LV_EVENT_SHORT_CLICKED,
                        reset_context);

    return screen;
}

void motion_screen_update(struct motion_screen_view *view,
                          const struct motion_snapshot *snapshot,
                          uint32_t wrist_wakes, int64_t today, bool clock_pending)
{
    char text[96];
    if (today < 0) {
        update_label(view->today_label, clock_pending ? "Waiting for time" : "Storage offline");
    } else {
        snprintf(text, sizeof text, "Today: %" PRId64, today);
        update_label(view->today_label, text);
    }
    if (snapshot == NULL) {
        update_label(view->steps_label, "Session: --");
    } else {
        snprintf(text, sizeof text, "Session: %" PRIu32, snapshot->steps);
        update_label(view->steps_label, text);
    }

    if (snapshot == NULL || !snapshot->ready) {
        update_label(view->status_label, snapshot == NULL
                     ? "Sensor unavailable" : "Waiting for samples");
        update_label(view->accel_label, "Accel (g): --");
        update_label(view->gyro_label, "Gyro (dps): --");
        update_label(view->angle_label, "Pitch / Roll: --");
        return;
    }

    snprintf(text, sizeof text, "%s    Wakes: %" PRIu32,
             snapshot->moving ? "Moving" : "Still", wrist_wakes);
    update_label(view->status_label, text);

    snprintf(text, sizeof text, "g: X%+.2f Y%+.2f Z%+.2f",
             snapshot->accel_g[0], snapshot->accel_g[1], snapshot->accel_g[2]);
    update_label(view->accel_label, text);

    snprintf(text, sizeof text, "dps: X%+.0f Y%+.0f Z%+.0f",
             snapshot->gyro_dps[0], snapshot->gyro_dps[1], snapshot->gyro_dps[2]);
    update_label(view->gyro_label, text);

    snprintf(text, sizeof text, "Pitch %+.0f  Roll %+.0f deg",
             snapshot->pitch_deg, snapshot->roll_deg);
    update_label(view->angle_label, text);
}
