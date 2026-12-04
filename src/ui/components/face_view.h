#ifndef AIWATCH_FACE_VIEW_H
#define AIWATCH_FACE_VIEW_H

#include <stdbool.h>
#include <stdint.h>
#include <lvgl/lvgl.h>

enum face_expression {
    FACE_EXPRESSION_IDLE,
    FACE_EXPRESSION_FOCUSED,
    FACE_EXPRESSION_PAUSED,
    FACE_EXPRESSION_CELEBRATING,
};

struct face_view {
    lv_obj_t *head;
    lv_obj_t *left_eye;
    lv_obj_t *right_eye;
    lv_obj_t *mouth;
    int32_t size;
    enum face_expression expression;
};

/* 传入 view 可保存控件地址，使用 NULL 可创建静态小脸。 */
lv_obj_t *face_view_create(lv_obj_t *parent, int32_t size,
                           struct face_view *view);
void face_view_set_expression(struct face_view *view,
                               enum face_expression expression);
void face_view_set_eyes_closed(struct face_view *view, bool closed);

#endif