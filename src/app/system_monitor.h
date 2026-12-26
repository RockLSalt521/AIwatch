#ifndef AIWATCH_SYSTEM_MONITOR_H
#define AIWATCH_SYSTEM_MONITOR_H

#include "services/system/system_metrics.h"

#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdbool.h>

struct system_monitor {
    pthread_t thread;
    sem_t request;
    atomic_bool stop, ready;
    struct system_sample result;

    /* 以下字段仅由 UI 线程访问。 */
    struct system_sample previous;
    bool started, visible, pending, discard;
    uint32_t requested_at;
};

/* 从 {0} 开始。返回 true 时才需要更新标签。 */
bool system_monitor_poll(struct system_monitor *m, bool visible, uint32_t now_ms,
                         struct system_metrics *out);
void system_monitor_stop(struct system_monitor *m);

#endif
