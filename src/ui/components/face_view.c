#include "face_view.h"

static lv_obj_t *create_rounded_part(lv_obj_t *parent, lv_color_t color)
{
    lv_obj_t *part = lv_obj_create(parent);
    lv_obj_remove_style_all(part);
    lv_obj_set_style_radius(part, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(part, color, 0);
    lv_obj_set_style_bg_opa(part, LV_OPA_COVER, 0);

    /* 小脸只负责绘制，触摸由外层按钮接收。 */
    lv_obj_set_clickable(part, false);
    lv_obj_set_scrollable(part, false);
    return part;
}

static void render_expression(struct face_view *view,
                              enum face_expression expression)
{
    int32_t size = view->size;
    int32_t eye_width = size / 8;
    int32_t eye_height = size / 6;
    int32_t mouth_width = size / 4;
    int32_t mouth_height = size / 10;
    uint32_t background = 0x244E75;

    /* 五官尺寸按脸的大小计算，小脸和全屏大脸可以使用同一套画法。 */
    switch (expression) {
    case FACE_EXPRESSION_FOCUSED:
        background = 0x175D59;
        eye_width = size / 10;
        eye_height = size / 5;
        mouth_height = size / 20;
        break;

    case FACE_EXPRESSION_PAUSED:
        background = 0x654C83;
        eye_width = size / 5;
        eye_height = size / 20;
        mouth_width = size / 7;
        break;

    case FACE_EXPRESSION_CELEBRATING:
        background = 0xB86C25;
        eye_width = size / 6;
        eye_height = size / 5;
        mouth_width = size / 3;
        mouth_height = size / 8;
        break;

    case FACE_EXPRESSION_IDLE:
        break;
    }

    lv_obj_set_style_bg_color(view->head, lv_color_hex(background), 0);

    lv_obj_set_size(view->left_eye, eye_width, eye_height);
    lv_obj_align(view->left_eye, LV_ALIGN_CENTER, -size / 6, -size / 10);

    lv_obj_set_size(view->right_eye, eye_width, eye_height);
    lv_obj_align(view->right_eye, LV_ALIGN_CENTER, size / 6, -size / 10);

    lv_obj_set_size(view->mouth, mouth_width, mouth_height);
    lv_obj_align(view->mouth, LV_ALIGN_CENTER, 0, size / 7);

    view->expression = expression;
}

lv_obj_t *face_view_create(lv_obj_t *parent, int32_t size,
                           struct face_view *view)
{
    struct face_view face = {
        .head = create_rounded_part(parent, lv_color_hex(0x244E75)),
        .size = size,
    };
    lv_obj_set_size(face.head, size, size);

    lv_color_t eye_color = lv_color_hex(0xF3F4F6);
    face.left_eye = create_rounded_part(face.head, eye_color);
    face.right_eye = create_rounded_part(face.head, eye_color);
    face.mouth = create_rounded_part(face.head, lv_color_hex(0x8DEBD8));
    render_expression(&face, FACE_EXPRESSION_IDLE);

    if (view != NULL) {
        /* 闭眼时压扁眼睛，睁开后恢复当前表情的眼睛高度。 */
        int32_t closed_eye_height = 1 + size / 40;
        lv_obj_set_style_height(face.left_eye, closed_eye_height,
                                LV_STATE_USER_1);
        lv_obj_set_style_height(face.right_eye, closed_eye_height,
                                LV_STATE_USER_1);
        *view = face;
    }

    return face.head;
}

void face_view_set_expression(struct face_view *view,
                               enum face_expression expression)
{
    /* 页面尚未创建，或者表情相同，都无需更新 LVGL 控件。 */
    if (view->head == NULL || view->expression == expression) {
        return;
    }

    render_expression(view, expression);
}

void face_view_set_eyes_closed(struct face_view *view, bool closed)
{
    if (view->head == NULL) {
        return;
    }

    lv_obj_set_state(view->left_eye, LV_STATE_USER_1, closed);
    lv_obj_set_state(view->right_eye, LV_STATE_USER_1, closed);
}