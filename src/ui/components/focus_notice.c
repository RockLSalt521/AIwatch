#include "focus_notice.h"
#include "face_view.h"

enum { FOCUS_NOTICE_DURATION_MS = 2500 };

void focus_notice_create(struct focus_notice *notice, lv_obj_t *top_layer)
{
    lv_obj_t *panel = lv_obj_create(top_layer);
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, 200, 154);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x203146), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(panel, 14, 0);
    lv_obj_set_clickable(panel, false);
    lv_obj_set_scrollable(panel, false);

    struct face_view face;
    lv_obj_t *head = face_view_create(panel, 64, &face);
    lv_obj_align(head, LV_ALIGN_TOP_MID, 0, 18);
    face_view_set_expression(&face, FACE_EXPRESSION_CELEBRATING);

    lv_obj_t *label = lv_label_create(panel);
    lv_label_set_text(label, "Focus complete");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -22);

    /* 提示面板创建一次，平时隐藏，需要时再显示。 */
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    notice->panel = panel;
}

void focus_notice_show(struct focus_notice *notice)
{
    if (notice->panel == NULL) {
        return;
    }

    notice->shown_at_ms = lv_tick_get();
    notice->visible = true;
    lv_obj_remove_flag(notice->panel, LV_OBJ_FLAG_HIDDEN);
}

void focus_notice_update(struct focus_notice *notice)
{
    if (notice->visible &&
        lv_tick_elaps(notice->shown_at_ms) >= FOCUS_NOTICE_DURATION_MS) {
        lv_obj_add_flag(notice->panel, LV_OBJ_FLAG_HIDDEN);
        notice->visible = false;
    }
}