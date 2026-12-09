#ifndef AIWATCH_MOTION_MONITOR_H
#define AIWATCH_MOTION_MONITOR_H

#include "services/motion/motion_service.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

struct motion_monitor {
    pthread_t thread;
    pthread_mutex_t mutex;
    atomic_bool stop_requested;
    bool started;
    bool available;
    bool reset_requested;
    bool wrist_pending;
    struct motion_snapshot snapshot;
};

/* 调用方将 monitor 初始化为 {0}，并在同一应用线程中调用这些入口。 */
int motion_monitor_start(struct motion_monitor *monitor);
void motion_monitor_stop(struct motion_monitor *monitor);
bool motion_monitor_read(struct motion_monitor *monitor, struct motion_snapshot *snapshot);
void motion_monitor_reset_steps(struct motion_monitor *monitor);

#endif
