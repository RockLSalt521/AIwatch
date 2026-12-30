#include "screen_idle.h"
#include "display_port.h"
#include "lcd.h"

static void set_backlight(struct screen_idle *idle, bool on)
{
    lcd_set_backlight(on);
    idle->backlight_on = on;
}

void screen_idle_start(struct screen_idle *idle, lv_display_t *display)
{
    set_backlight(idle, true);
    lv_display_trigger_activity(display);
}

bool screen_idle_visible(const struct screen_idle *idle)
{
    return idle->backlight_on || idle->wake_pending;
}

void screen_idle_request_wake(struct screen_idle *idle, lv_display_t *display)
{
    if (!idle->backlight_on) idle->wake_pending = true;
    lv_display_trigger_activity(display);
}

void screen_idle_finish_wake(struct screen_idle *idle, lv_display_t *display)
{
    if (!idle->wake_pending) return;
    idle->wake_pending = false;

    /* 与熄屏时的禁用严格配对。整页重绘后仍由显示端口只发送变化的像素。 */
    lv_display_enable_invalidation(display, true);
    lv_obj_invalidate(lv_display_get_screen_active(display));
    lv_refr_now(display);
    const struct display_port *port = lv_display_get_driver_data(display);
    if (!port->failed) screen_idle_start(idle, display);
}

void screen_idle_stop(struct screen_idle *idle)
{
    set_backlight(idle, false);
}

void screen_idle_update(struct screen_idle *idle, lv_display_t *display,
                        bool touch_available)
{
    /* 触摸可用时才自动熄屏，确保熄屏后可以用触摸唤醒。 */
    if (touch_available && idle->backlight_on && !idle->keep_awake &&
        lv_display_get_inactive_time(display) >= idle->timeout_seconds * 1000U) {
        set_backlight(idle, false);
        lv_display_enable_invalidation(display, false);
        lv_timer_pause(lv_display_get_refr_timer(display));
    }
}

void screen_idle_set_keep_awake(struct screen_idle *idle,
                                lv_display_t *display, bool keep_awake)
{
    if (idle->keep_awake == keep_awake) {
        return;
    }

    idle->keep_awake = keep_awake;

    /* 进入播放时确保亮屏，退出播放时从当前时刻重新计时。 */
    if (keep_awake) {
        screen_idle_request_wake(idle, display);
    } else {
        lv_display_trigger_activity(display);
    }
}


void screen_idle_set_timeout(struct screen_idle *idle, lv_display_t *display,
                             unsigned int seconds)
{
    idle->timeout_seconds = seconds;
    lv_display_trigger_activity(display);
}

void screen_idle_touch_released(struct screen_idle *idle)
{
    idle->wake_touch_active = false;
}

bool screen_idle_accept_press(struct screen_idle *idle, lv_display_t *display)
{
    if (!idle->backlight_on) {
        screen_idle_request_wake(idle, display);
        idle->wake_touch_active = true;
    }

    /* 唤醒用的触摸在松手以前一直被屏蔽。 */
    if (idle->wake_touch_active) {
        lv_display_trigger_activity(display);
        return false;
    }

    return true;
}