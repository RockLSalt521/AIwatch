#define _POSIX_C_SOURCE 200809L

#include "lvgl_loop.h"
#include "display_profile.h"
#include "screen_idle.h"

#include <stdint.h>
#include <time.h>

void lvgl_loop_step(lv_display_t *display, struct screen_idle *idle,
                    bool touch_available, bool on_watchface)
{
#ifdef AIWATCH_PROFILE
    uint64_t start = profile_now_us();
#endif
    uint32_t wait_ms = lv_timer_handler();
#ifdef AIWATCH_PROFILE
    profile_handler(start);
#endif

    screen_idle_update(idle, display, touch_available);

    /* 触摸回调刚请求唤醒，立即回主循环更新数据，不额外等待一轮。 */
    if (idle->wake_pending) return;

    if (!idle->backlight_on) {
        /* 暗屏继续处理输入和定时器。传感器采样由独立线程负责。 */
        wait_ms = 50U;
    } else {
        bool resting = on_watchface && !idle->keep_awake &&
                       lv_display_get_inactive_time(display) >= 1000U;
        uint32_t limit = resting ? LV_DEF_REFR_PERIOD : 10U;
        if (wait_ms == 0U) wait_ms = 1U;
        if (wait_ms > limit) wait_ms = limit;
    }

    const struct timespec pause = {
        .tv_nsec = (long)wait_ms * 1000000L,
    };
    nanosleep(&pause, NULL);
}