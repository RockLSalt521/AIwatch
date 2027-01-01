#ifndef AIWATCH_APPS_SCREEN_H
#define AIWATCH_APPS_SCREEN_H

#include <lvgl/lvgl.h>

struct apps_config {
    unsigned initial_layout;
    void (*on_layout)(void *context, unsigned layout);
    void *context;
    unsigned preview_count; /* 仅独立预览构建接收 15 / 30 */
};

/* 菜单复制配置，回调上下文由应用持有。 */
lv_obj_t *apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                              lv_obj_t *settings, lv_obj_t *clock_page,
                              lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                              lv_obj_t *stats, const struct apps_config *config);
#endif
