#ifndef AIWATCH_APPS_SCREEN_H
#define AIWATCH_APPS_SCREEN_H

#include <lvgl/lvgl.h>

/* 创建星轨菜单，连接各应用的导航并返回菜单屏幕，分配失败时返回 NULL。 */
lv_obj_t *apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                              lv_obj_t *settings, lv_obj_t *clock_page,
                              lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                              lv_obj_t *stats);
#endif
