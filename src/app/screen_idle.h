#ifndef AIWATCH_SCREEN_IDLE_H
#define AIWATCH_SCREEN_IDLE_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

struct screen_idle {
    unsigned int timeout_seconds;
    bool backlight_on;
    bool wake_pending;
    bool wake_touch_active;
    bool keep_awake;
};

void screen_idle_start(struct screen_idle *idle, lv_display_t *display);
void screen_idle_stop(struct screen_idle *idle);

/* 唤醒请求可来自触摸回调。页面先同步数据，主循环在回调外完成写屏和点亮。 */
bool screen_idle_visible(const struct screen_idle *idle);
void screen_idle_request_wake(struct screen_idle *idle, lv_display_t *display);
void screen_idle_finish_wake(struct screen_idle *idle, lv_display_t *display);
void screen_idle_update(struct screen_idle *idle, lv_display_t *display,
                        bool touch_available);
void screen_idle_set_keep_awake(struct screen_idle *idle,
                                lv_display_t *display, bool keep_awake);
void screen_idle_set_timeout(struct screen_idle *idle, lv_display_t *display,
                             unsigned int seconds);
void screen_idle_touch_released(struct screen_idle *idle);

/* 返回 true 时，触摸回调可将这次按下交给 LVGL。 */
bool screen_idle_accept_press(struct screen_idle *idle, lv_display_t *display);

#endif