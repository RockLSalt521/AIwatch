#ifndef AIWATCH_TIMER_SERVICE_H
#define AIWATCH_TIMER_SERVICE_H

#include <stdint.h>

enum timer_service_state {
    TIMER_SERVICE_STOPPED,
    TIMER_SERVICE_RUNNING,
    TIMER_SERVICE_PAUSED,
};

struct timer_service {
    uint32_t remaining_ms;
    uint32_t last_tick_ms;
    enum timer_service_state state;
};

void timer_service_reset(struct timer_service *timer);
void timer_service_tick(struct timer_service *timer, uint32_t now_ms);
void timer_service_toggle(struct timer_service *timer, uint32_t now_ms);
unsigned int timer_service_remaining_seconds(const struct timer_service *timer);

#endif