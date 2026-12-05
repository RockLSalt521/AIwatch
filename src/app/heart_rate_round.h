#ifndef AIWATCH_HEART_RATE_ROUND_H
#define AIWATCH_HEART_RATE_ROUND_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

enum heart_rate_round_state {
    HEART_RATE_ROUND_IDLE,
    HEART_RATE_ROUND_STARTING,
    HEART_RATE_ROUND_NO_CONTACT,
    HEART_RATE_ROUND_MEASURING,
    HEART_RATE_ROUND_VALID,
    HEART_RATE_ROUND_UNSTABLE,
    HEART_RATE_ROUND_ERROR,
};

struct heart_rate_round {
    pthread_t thread;
    atomic_bool stop_requested;
    atomic_int state;
    atomic_uint bpm;
    bool thread_joinable;
    bool started_for_visit;
};

void heart_rate_round_init(struct heart_rate_round *round);
enum heart_rate_round_state heart_rate_round_update(
    struct heart_rate_round *round, bool page_visible);
void heart_rate_round_deinit(struct heart_rate_round *round);

#endif