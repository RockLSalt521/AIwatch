#include "timer_screen.h"
#include "services/timer/timer_service.h"

static unsigned int selected_seconds(const struct timer_screen_view *view)
{
    return 60U * lv_roller_get_selected(view->picker.left) +
           lv_roller_get_selected(view->picker.right);
}

static void duration_changed(lv_event_t *event)
{
    struct timer_screen_view *view = lv_event_get_user_data(event);
    lv_obj_set_disabled(view->start, selected_seconds(view) == 0);
}

static void start_timer(lv_event_t *event)
{
    struct timer_screen_view *view = lv_event_get_user_data(event);
    clock_picker_snap(&view->picker);
    unsigned int seconds = selected_seconds(view);
    if (seconds == 0) {
        return;
    }
    struct timer_service *timer = view->countdown.timer;
    timer_service_init(timer, seconds * 1000U);
    timer_service_toggle(timer, lv_tick_get());
    countdown_view_refresh(&view->countdown);
    timer_screen_update(view);
}

static lv_obj_t *content_area(lv_obj_t *screen)
{
    lv_obj_t *area = lv_obj_create(screen);
    lv_obj_remove_style_all(area);
    lv_obj_set_size(area, LV_PCT(100), 206);
    lv_obj_set_scrollable(area, false);
    lv_obj_set_clickable(area, false);
    lv_obj_align(area, LV_ALIGN_TOP_MID, 0, 0);
    return area;
}

lv_obj_t *timer_screen_create(struct timer_screen_view *view)
{
    lv_obj_t *screen = clock_page();
    struct timer_service *timer = view->countdown.timer;
    unsigned int seconds = timer->duration_ms / 1000U;
    view->editor = content_area(screen);
    clock_label(view->editor, "Timer", &lv_font_montserrat_20, 0xF3F4F6, -48, 9);
    clock_label(view->editor, "min : sec", LV_FONT_DEFAULT, 0x8DEBD8, 46, 13);
    view->start = clock_button(view->editor, 198, 44, 0, 160, 0x176B60);
    clock_button_text(view->start, "Start");
    lv_obj_add_event_cb(view->start, start_timer, LV_EVENT_CLICKED, view);
    clock_picker_create(&view->picker, view->editor, false, seconds / 60, seconds % 60,
                        duration_changed, view);

    view->readout = content_area(screen);
    clock_label(view->readout, "Timer", &lv_font_montserrat_20, 0xF3F4F6, 0, 14);
    countdown_view_create(view->readout, &view->countdown, -8, 160);
    lv_obj_set_hidden(view->readout, true);
    view->editing = true;
    return screen;
}

void timer_screen_update(struct timer_screen_view *view)
{
    if (view->editor == NULL) {
        return;
    }
    countdown_view_update(&view->countdown);
    const struct timer_service *timer = view->countdown.timer;
    /* 到期保留 00:00，可一键再来一轮。Reset 返回滚轮并保留原设定。 */
    bool editing = timer->state == TIMER_SERVICE_STOPPED && timer->remaining_ms != 0;
    if (view->editing != editing) {
        view->editing = editing;
        lv_obj_set_hidden(view->editor, !editing);
        lv_obj_set_hidden(view->readout, editing);
    }
}
