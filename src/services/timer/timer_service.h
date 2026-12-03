#ifndef AIWATCH_TIMER_SERVICE_H
#define AIWATCH_TIMER_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

enum timer_service_state {
    TIMER_SERVICE_STOPPED,
    TIMER_SERVICE_RUNNING,
    TIMER_SERVICE_PAUSED,
};

struct timer_service {
    uint32_t duration_ms;
    uint32_t remaining_ms;
    uint32_t last_tick_ms;
    enum timer_service_state state;
    bool completion_pending;
};

/* 首次使用时传入大于零的毫秒时长。 */
void timer_service_init(struct timer_service *timer, uint32_t duration_ms);
void timer_service_reset(struct timer_service *timer);
void timer_service_tick(struct timer_service *timer, uint32_t now_ms);
void timer_service_toggle(struct timer_service *timer, uint32_t now_ms);
unsigned int timer_service_remaining_seconds(const struct timer_service *timer);

/* 取走一次自然到期事件，后续读取返回 false。 */
bool timer_service_take_completion(struct timer_service *timer);

#endif