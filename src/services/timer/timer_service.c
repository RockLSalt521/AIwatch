#include "timer_service.h"

enum { TIMER_DURATION_MS = 60000 };

void timer_service_reset(struct timer_service *timer)
{
    *timer = (struct timer_service){
        .remaining_ms = TIMER_DURATION_MS,
        .state = TIMER_SERVICE_STOPPED,
    };
}

void timer_service_tick(struct timer_service *timer, uint32_t now_ms)
{
    if (timer->state != TIMER_SERVICE_RUNNING) {
        return;
    }

    /* 使用无符号差值，毫秒计数回绕时也能计算本次经过的时间。 */
    uint32_t elapsed_ms = now_ms - timer->last_tick_ms;
    timer->last_tick_ms = now_ms;

    if (elapsed_ms >= timer->remaining_ms) {
        timer->remaining_ms = 0U;
        timer->state = TIMER_SERVICE_STOPPED;
    } else {
        timer->remaining_ms -= elapsed_ms;
    }
}

void timer_service_toggle(struct timer_service *timer, uint32_t now_ms)
{
    if (timer->state == TIMER_SERVICE_RUNNING) {
        /* 暂停前先结算到点击时刻，若已归零就保持停止。 */
        timer_service_tick(timer, now_ms);
        if (timer->state == TIMER_SERVICE_RUNNING) {
            timer->state = TIMER_SERVICE_PAUSED;
        }
        return;
    }

    /* 归零后重新装入一分钟，暂停后继续使用已有剩余时间。 */
    if (timer->remaining_ms == 0U) {
        timer->remaining_ms = TIMER_DURATION_MS;
    }

    timer->last_tick_ms = now_ms;
    timer->state = TIMER_SERVICE_RUNNING;
}

unsigned int timer_service_remaining_seconds(const struct timer_service *timer)
{
    /* 剩余时间不足一秒时仍显示 00:01，到期才显示 00:00。 */
    return (timer->remaining_ms + 999U) / 1000U;
}