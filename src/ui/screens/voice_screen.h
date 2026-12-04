#ifndef AIWATCH_VOICE_SCREEN_H
#define AIWATCH_VOICE_SCREEN_H

#include <lvgl/lvgl.h>
#include <stdbool.h>

struct voice_screen_view {
    lv_obj_t *status;
    lv_obj_t *transcript;
    lv_obj_t *start_button;
    lv_obj_t *finish_button;
    lv_obj_t *cancel_button;
};

lv_obj_t *voice_screen_create(struct voice_screen_view *view,
                              lv_event_cb_t start_callback,
                              lv_event_cb_t finish_callback,
                              lv_event_cb_t cancel_callback, void *user_data);
void voice_screen_set_status(struct voice_screen_view *view,
                             const char *text, bool busy);
void voice_screen_show_recording(struct voice_screen_view *view);
void voice_screen_set_transcript(struct voice_screen_view *view, const char *text);

#endif