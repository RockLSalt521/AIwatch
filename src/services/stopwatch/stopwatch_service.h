#ifndef AIWATCH_STOPWATCH_SERVICE_H
#define AIWATCH_STOPWATCH_SERVICE_H

#include <stdint.h>

enum { STOPWATCH_LAP_LIMIT = 20 };
enum stopwatch_state { STOPWATCH_IDLE, STOPWATCH_RUNNING, STOPWATCH_PAUSED };

/* 零初始化即待机。分段按时间顺序循环写入，编号在清零前持续递增。 */
struct stopwatch_service {
    enum stopwatch_state state;
    uint64_t accumulated_ms;
    uint64_t started_ms;
    uint64_t last_lap_ms;
    uint64_t laps[STOPWATCH_LAP_LIMIT];
    unsigned int lap_count;
};

uint64_t stopwatch_elapsed_ms(const struct stopwatch_service *watch);
void stopwatch_toggle(struct stopwatch_service *watch);
void stopwatch_lap(struct stopwatch_service *watch);
void stopwatch_reset(struct stopwatch_service *watch);

#endif
