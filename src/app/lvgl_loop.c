#define _POSIX_C_SOURCE 200809L

#include "lvgl_loop.h"
#include "display_profile.h"
#include "screen_idle.h"

#include <stdint.h>
#include <time.h>

void lvgl_loop_step(lv_display_t *display, struct screen_idle *idle,
                    bool touch_available)
{
#ifdef AIWATCH_PROFILE
    uint64_t start = profile_now_us();
#endif
    uint32_t wait_ms = lv_timer_handler();
#ifdef AIWATCH_PROFILE
    profile_handler(start);
#endif

    screen_idle_update(idle, display, touch_available);

    /* 按 LVGL 的下一次任务时间休眠，间隔保持在 1～10 ms。 */
    if (wait_ms == 0U) {
        wait_ms = 1U;
    } else if (wait_ms > 10U) {
        wait_ms = 10U;
    }

    const struct timespec pause = {
        .tv_nsec = (long)wait_ms * 1000000L,
    };
    nanosleep(&pause, NULL);
}