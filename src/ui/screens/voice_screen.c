#include "voice_screen.h"

#if LV_USE_FREETYPE
#include <stdio.h>

static void delete_transcript_font(lv_event_t *event)
{
    lv_freetype_font_delete(lv_event_get_user_data(event));
}

static lv_obj_t *create_transcript_label(lv_obj_t *screen)
{
    const char *font_path = "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc";
    lv_font_t *font = lv_freetype_font_create(
        font_path, LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 18,
        LV_FREETYPE_FONT_STYLE_NORMAL);
    if (font == NULL) {
        fprintf(stderr, "Could not load Voice transcript font: %s\n", font_path);
        return NULL;
    }

    lv_obj_t *label = lv_label_create(screen);
    lv_obj_set_size(label, 208, 48);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(label, "");
    lv_obj_set_hidden(label, true);

    /* 标签销毁时释放它独占的字体。 */
    lv_obj_add_event_cb(label, delete_transcript_font, LV_EVENT_DELETE, font);
    return label;
}
#endif

static lv_obj_t *add_voice_button(lv_obj_t *screen, const char *text,
                                   int32_t width, int32_t x,
                                   lv_event_cb_t callback, void *user_data)
{
    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, width, 44);
    lv_obj_align(button, LV_ALIGN_CENTER, x, 22);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, user_data);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return button;
}

lv_obj_t *voice_screen_create(struct voice_screen_view *view,
                              lv_event_cb_t start_callback,
                              lv_event_cb_t finish_callback,
                              lv_event_cb_t cancel_callback, void *user_data)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Voice");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

    view->status = lv_label_create(screen);
    lv_obj_set_style_text_color(view->status, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->status, LV_ALIGN_CENTER, 0, -33);
    view->transcript = NULL;
#if LV_USE_FREETYPE
    view->transcript = create_transcript_label(screen);
#endif

    view->start_button =
        add_voice_button(screen, "Start", 128, 0, start_callback, user_data);
    view->finish_button =
        add_voice_button(screen, "Finish", 92, -50, finish_callback, user_data);
    view->cancel_button =
        add_voice_button(screen, "Cancel", 92, 50, cancel_callback, user_data);

    voice_screen_set_status(view, "Ready", false);
    return screen;
}

void voice_screen_set_status(struct voice_screen_view *view,
                             const char *text, bool busy)
{
    lv_label_set_text(view->status, text);
    lv_obj_set_hidden(view->start_button, false);
    lv_obj_set_disabled(view->start_button, busy);
    lv_obj_set_hidden(view->finish_button, true);
    lv_obj_set_hidden(view->cancel_button, true);
}

void voice_screen_set_transcript(struct voice_screen_view *view, const char *text)
{
    if (view->transcript == NULL) {
        return;
    }

    lv_label_set_text(view->transcript, text);
    lv_obj_set_hidden(view->transcript, text[0] == '\0');
}

void voice_screen_show_recording(struct voice_screen_view *view)
{
    /* 开始新一轮录音时清掉上一轮的文字。 */
    voice_screen_set_transcript(view, "");
    lv_label_set_text(view->status, "Recording...");
    lv_obj_set_hidden(view->start_button, true);
    lv_obj_set_hidden(view->finish_button, false);
    lv_obj_set_hidden(view->cancel_button, false);
}