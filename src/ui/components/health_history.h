#ifndef AIWATCH_HEALTH_HISTORY_H
#define AIWATCH_HEALTH_HISTORY_H

#include "app/data_manager.h"
#include <lvgl/lvgl.h>

/* 健康与统计各自保存页码，底层共用按需加载的记录缓存。 */
struct health_history_view {
    struct data_manager *storage;
    lv_obj_t *container, *message, *prev, *next, *page_number;
    lv_obj_t *time[HISTORY_PAGE_SIZE], *pulse[HISTORY_PAGE_SIZE], *oxygen[HISTORY_PAGE_SIZE];
    int64_t index;
    bool more;
};

void health_history_create(struct health_history_view *view, lv_obj_t *parent,
                           struct data_manager *storage);
void health_history_update(struct health_history_view *view, int64_t count);

#endif
