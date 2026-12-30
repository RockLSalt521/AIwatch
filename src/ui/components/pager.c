#include "pager.h"

static void begin_scroll(lv_event_t *event)
{
    /* 手指直接拖动时参数为空。只缩短松手后的吸附，避免下一划打断上一页。 */
    lv_anim_t *anim = lv_event_get_param(event);
    if (anim) lv_anim_set_duration(anim, 160);
}

static void scroll(lv_event_t *event)
{
    /* 位置已变化，安排下一次刷新，不在事件内递归绘制。 */
    lv_obj_t *pager = lv_event_get_current_target(event);
    lv_timer_ready(lv_display_get_refr_timer(lv_obj_get_display(pager)));
}

void pager_configure(lv_obj_t *pager)
{
    lv_obj_set_scrollable(pager, true);
    lv_obj_set_scroll_dir(pager, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(pager, LV_SCROLLBAR_MODE_OFF);
    /* LVGL 9.6 的中心吸附会排除当前页，避免惯性越过相邻的吸附点。 */
    lv_obj_set_scroll_snap_x(pager, LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scroll_one(pager, true);
    lv_obj_set_scroll_elastic(pager, false);
    lv_obj_add_event_cb(pager, begin_scroll, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_add_event_cb(pager, scroll, LV_EVENT_SCROLL, NULL);
}
