#include "timer_service.h"

void timer_service_init(struct timer_service *timer, uint32_t duration_ms)
{
    timer->duration_ms = duration_ms;
    timer_service_reset(timer);
}

void timer_service_reset(struct timer_service *timer)
{
    /* 恢复设定时长，等待下一次 Start。 */
    timer->remaining_ms = timer->duration_ms;
    timer->last_tick_ms = 0U;
    timer->state = TIMER_SERVICE_STOPPED;
    timer->completion_pending = false;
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
        timer->completion_pending = true;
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

    /* 归零后恢复该实例的初始时长，暂停后继续使用剩余时间。 */
    if (timer->remaining_ms == 0U) {
        timer->remaining_ms = timer->duration_ms;
    }

    timer->last_tick_ms = now_ms;
    timer->state = TIMER_SERVICE_RUNNING;
}

unsigned int timer_service_remaining_seconds(const struct timer_service *timer)
{
    /* 剩余时间不足一秒时仍显示 00:01，到期才显示 00:00。 */
    uint32_t remaining_ms = timer->remaining_ms;
    return remaining_ms / 1000U + (remaining_ms % 1000U != 0U ? 1U : 0U);
}

bool timer_service_take_completion(struct timer_service *timer)
{
    bool pending = timer->completion_pending;
    timer->completion_pending = false;
    return pending;
}