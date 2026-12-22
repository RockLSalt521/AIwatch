#define _POSIX_C_SOURCE 200809L

#include "stopwatch_service.h"

#include <time.h>

static uint64_t monotonic_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * 1000U + (uint64_t)now.tv_nsec / 1000000U;
}

uint64_t stopwatch_elapsed_ms(const struct stopwatch_service *watch)
{
    /* 按时间戳差计算，离页、熄屏和绘制延迟均不影响走时。 */
    if (watch->state != STOPWATCH_RUNNING) {
        return watch->accumulated_ms;
    }
    uint64_t now = monotonic_ms();
    return watch->accumulated_ms + (now > watch->started_ms ? now - watch->started_ms : 0);
}

void stopwatch_toggle(struct stopwatch_service *watch)
{
    if (watch->state == STOPWATCH_RUNNING) {
        watch->accumulated_ms = stopwatch_elapsed_ms(watch);
        watch->state = STOPWATCH_PAUSED;
    } else {
        watch->started_ms = monotonic_ms();
        watch->state = STOPWATCH_RUNNING;
    }
}

void stopwatch_lap(struct stopwatch_service *watch)
{
    if (watch->state != STOPWATCH_RUNNING) {
        return;
    }
    uint64_t elapsed = stopwatch_elapsed_ms(watch);
    if (elapsed <= watch->last_lap_ms) {
        return;
    }
    watch->laps[watch->lap_count % STOPWATCH_LAP_LIMIT] = elapsed - watch->last_lap_ms;
    watch->last_lap_ms = elapsed;
    ++watch->lap_count;
}

void stopwatch_reset(struct stopwatch_service *watch)
{
    if (watch->state != STOPWATCH_RUNNING) {
        *watch = (struct stopwatch_service){0};
    }
}
