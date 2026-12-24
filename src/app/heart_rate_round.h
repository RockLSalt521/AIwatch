#ifndef AIWATCH_HEART_RATE_ROUND_H
#define AIWATCH_HEART_RATE_ROUND_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

enum heart_rate_round_state {
    HEART_RATE_ROUND_IDLE,
    HEART_RATE_ROUND_STARTING,
    HEART_RATE_ROUND_NO_CONTACT,
    HEART_RATE_ROUND_MEASURING,
    HEART_RATE_ROUND_VALID,
    HEART_RATE_ROUND_UNSTABLE,
    HEART_RATE_ROUND_ERROR,
};

enum blood_oxygen_round_state {
    BLOOD_OXYGEN_ROUND_IDLE,
    BLOOD_OXYGEN_ROUND_MEASURING,
    BLOOD_OXYGEN_ROUND_VALID,
    BLOOD_OXYGEN_ROUND_UNSTABLE,
};


struct data_manager;

struct heart_rate_round {
    struct data_manager *storage;
    uint64_t contact_id;
    pthread_t thread;
    atomic_bool stop_requested;
    atomic_int state;
    atomic_uint bpm;
    atomic_int blood_oxygen_state;
    atomic_uint blood_oxygen_spo2_percent;
    atomic_uint blood_oxygen_revision;
    bool thread_joinable;
    bool started_for_visit;
};

void heart_rate_round_init(struct heart_rate_round *round);
enum heart_rate_round_state heart_rate_round_update(
    struct heart_rate_round *round, bool page_visible);
void heart_rate_round_deinit(struct heart_rate_round *round);

#endif
