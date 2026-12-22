#include "clock_screen.h"
#include "timer_screen.h"
#include "services/alarm/alarm_service.h"
#include "services/stopwatch/stopwatch_service.h"
#include "services/timer/timer_service.h"
#include "ui/components/clock_controls.h"

#include <stdio.h>
#include <string.h>

static void navigate(lv_event_t *event)
{
    lv_screen_load(lv_event_get_user_data(event));
}

static lv_obj_t *add_tool(lv_obj_t *page, lv_obj_t *tool, const char *name,
                          int32_t x, int32_t y, uint32_t background, uint32_t accent)
{
    lv_obj_t *card = clock_button(page, 104, 74, x, y, background);
    clock_label(card, name, LV_FONT_DEFAULT, accent, 0, 11);
    lv_obj_t *value = clock_label(card, "", &lv_font_montserrat_20, 0xF3F6FA, 0, 36);
    lv_obj_add_event_cb(card, navigate, LV_EVENT_CLICKED, tool);

    /* 子页只返回 Clock，页面对象和各自的计时状态保持不变。 */
    lv_obj_t *back = clock_button(tool, 128, 44, 0, 212, 0x26374B);
    clock_button_text(back, "Back");
    lv_obj_add_event_cb(back, navigate, LV_EVENT_CLICKED, page);
    return value;
}

static void set_value(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}

static void show_duration(lv_obj_t *label, unsigned int seconds, bool running, bool paused)
{
    char text[32];
    const char *icon = running ? LV_SYMBOL_PLAY " " : paused ? LV_SYMBOL_PAUSE " " : "";
    snprintf(text, sizeof text, "%s%02u:%02u", icon, seconds / 60U, seconds % 60U);
    set_value(label, text);
}

static void show_countdown(lv_obj_t *value, const struct timer_service *timer)
{
    show_duration(value, timer_service_remaining_seconds(timer),
                  timer->state == TIMER_SERVICE_RUNNING, timer->state == TIMER_SERVICE_PAUSED);
}

static void refresh(struct clock_screen_view *view)
{
    char text[32];
    const struct alarm_service *alarm = view->alarm;
    if (alarm->state == ALARM_DISABLED) {
        set_value(view->alarm_value, "Off");
    } else {
        snprintf(text, sizeof text, LV_SYMBOL_BELL " %02u:%02u", alarm->hour, alarm->minute);
        set_value(view->alarm_value, text);
    }

    if (view->timer->editing) {
        const struct clock_picker *picker = &view->timer->picker;
        unsigned int seconds = 60U * lv_roller_get_selected(picker->left) +
                               lv_roller_get_selected(picker->right);
        show_duration(view->timer_value, seconds, false, false);
    } else {
        show_countdown(view->timer_value, view->timer->countdown.timer);
    }
    show_countdown(view->focus_value, view->focus);

    uint64_t seconds = stopwatch_elapsed_ms(view->stopwatch) / 1000U;
    bool running = view->stopwatch->state == STOPWATCH_RUNNING;
    if (seconds < 3600U) {
        show_duration(view->stopwatch_value, (unsigned int)seconds, running,
                      view->stopwatch->state == STOPWATCH_PAUSED);
    } else {
        snprintf(text, sizeof text, "%s%lluh%02u", running ? LV_SYMBOL_PLAY " " :
                 LV_SYMBOL_PAUSE " ", (unsigned long long)(seconds / 3600U),
                 (unsigned int)(seconds / 60U % 60U));
        set_value(view->stopwatch_value, text);
    }
}

lv_obj_t *clock_screen_create(struct clock_screen_view *view, lv_obj_t *alarm,
                              lv_obj_t *timer, lv_obj_t *focus, lv_obj_t *stopwatch)
{
    lv_obj_t *page = clock_page();
    view->screen = page;
    clock_label(page, "Clock", &lv_font_montserrat_20, 0xF3F4F6, 0, 10);
    view->alarm_value = add_tool(page, alarm, "Alarm", -56, 42, 0x362B26, 0xFFC487);
    view->timer_value = add_tool(page, timer, "Timer", 56, 42, 0x193447, 0x89D4FF);
    view->focus_value = add_tool(page, focus, "Focus", -56, 125, 0x183730, 0x8DEBD8);
    view->stopwatch_value = add_tool(page, stopwatch, "Stopwatch", 56, 125, 0x302C47, 0xCEBBFF);
    refresh(view);
    return page;
}

void clock_screen_update(struct clock_screen_view *view, bool visible)
{
    /* 首页只显示整秒；返回时立即更新，其余时间只重绘发生变化的读数。 */
    if (visible && (!view->visible || lv_tick_elaps(view->drawn_at) >= 200U)) {
        refresh(view);
        view->drawn_at = lv_tick_get();
    }
    view->visible = visible;
}
