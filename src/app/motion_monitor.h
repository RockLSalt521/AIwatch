#ifndef AIWATCH_MOTION_MONITOR_H
#define AIWATCH_MOTION_MONITOR_H

#include "services/motion/motion_service.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

struct data_manager;

struct motion_monitor {
    struct data_manager *storage;
    pthread_t thread;
    pthread_mutex_t mutex;
    atomic_bool stop_requested;
    atomic_bool io_error;
    bool started;
    struct motion_service service;
    uint64_t wrist_pending_until_ms;
};

/* 调用方将 monitor 初始化为 {0}，并在同一应用线程中调用这些入口。 */
int motion_monitor_start(struct motion_monitor *monitor,
                         struct motion_wrist_config wrist);
bool motion_monitor_configure_wrist(struct motion_monitor *monitor,
                                    struct motion_wrist_config wrist);
void motion_monitor_stop(struct motion_monitor *monitor);
bool motion_monitor_read(struct motion_monitor *monitor, struct motion_snapshot *snapshot);
void motion_monitor_reset_steps(struct motion_monitor *monitor);

#endif
