#ifndef AIWATCH_PAGER_H
#define AIWATCH_PAGER_H

#include <lvgl/lvgl.h>

/* 每个子页与容器等宽，支持一次横滑切换到相邻页。 */
void pager_configure(lv_obj_t *pager);

#endif
