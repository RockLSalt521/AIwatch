#ifndef AIWATCH_STATS_SCREEN_H
#define AIWATCH_STATS_SCREEN_H

#include "ui/components/health_history.h"

struct stats_screen_view {
    struct data_manager *storage;
    lv_obj_t *screen, *title, *clock, *pager, *dots[3], *message;
    lv_obj_t *today, *ring, *steps, *percent, *goal, *minutes, *seconds;
    lv_obj_t *editor, *roller, *editor_status;
    lv_obj_t *week, *total, *average, *days;
    lv_obj_t *bar[STATS_DAYS], *column[STATS_DAYS], *weekday[STATS_DAYS];
    lv_obj_t *date, *detail, *unit, *target, *active, *empty;
    struct health_history_view history;
    lv_obj_t *notice;
    uint32_t last_poll, notice_at, last_notice_poll;
    int page, selection, shown_selection;
    bool dirty, notice_visible, valid;
    struct stats_day shown[STATS_DAYS];
};

lv_obj_t *stats_screen_create(struct stats_screen_view *view, lv_obj_t *top);
void stats_screen_update(struct stats_screen_view *view, bool visible, bool allow_notice);

#endif
