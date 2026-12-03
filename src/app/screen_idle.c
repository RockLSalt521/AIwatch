#include "screen_idle.h"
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

void screen_idle_stop(struct screen_idle *idle)
{
    set_backlight(idle, false);
}

void screen_idle_update(struct screen_idle *idle, lv_display_t *display,
                        bool touch_available)
{
    /* 触摸可用时才自动熄屏，确保熄屏后可以用触摸唤醒。 */
    if (touch_available && idle->backlight_on &&
        lv_display_get_inactive_time(display) >= idle->timeout_seconds * 1000U) {
        set_backlight(idle, false);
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
        set_backlight(idle, true);
        idle->wake_touch_active = true;
    }

    /* 唤醒用的触摸在松手以前一直被屏蔽。 */
    if (idle->wake_touch_active) {
        lv_display_trigger_activity(display);
        return false;
    }

    return true;
}