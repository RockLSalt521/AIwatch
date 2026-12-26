#ifndef AIWATCH_APPS_SCREEN_H
#define AIWATCH_APPS_SCREEN_H

#include <lvgl/lvgl.h>

/* 创建 Apps 菜单，并接好表盘入口和各应用的返回路径。 */
void apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                         lv_obj_t *settings, lv_obj_t *clock_page,
                         lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                         lv_obj_t *stats);
#endif
