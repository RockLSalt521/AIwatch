#ifndef AIWATCH_STATS_SCREEN_H
#define AIWATCH_STATS_SCREEN_H

#include "app/data_manager.h"
#include <lvgl/lvgl.h>

struct stats_screen_view {
    struct data_manager *storage;
    lv_obj_t *screen, *title, *pager, *dots[3], *message;
    lv_obj_t *today, *ring, *steps, *percent, *goal, *active;
    lv_obj_t *editor, *roller, *editor_status;
    lv_obj_t *week, *total, *average, *bar[STATS_DAYS], *column[STATS_DAYS];
    lv_obj_t *weekday[STATS_DAYS], *detail, *target;
    lv_obj_t *history, *date[HISTORY_PAGE_SIZE], *bpm[HISTORY_PAGE_SIZE];
    lv_obj_t *spo2[HISTORY_PAGE_SIZE], *prev, *next, *page_number, *empty;
    lv_obj_t *notice;
    uint32_t last_poll, notice_at, last_notice_poll;
    int page, selection, shown_selection;
    int64_t history_index;
    bool more, dirty, notice_visible;
    struct storage_snapshot shown;
    struct health_page loaded;
};

lv_obj_t *stats_screen_create(struct stats_screen_view *view, lv_obj_t *top);
void stats_screen_update(struct stats_screen_view *view, bool visible, bool allow_notice);

#endif
