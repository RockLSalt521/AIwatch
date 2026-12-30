#define _GNU_SOURCE
#include "system_monitor.h"

#include <errno.h>
#include <stdio.h>

static void *sample_system(void *arg)
{
    (void)pthread_setname_np(pthread_self(), "aw-system");
    struct system_monitor *m = arg;
    for (;;) {
        /* 没有可见页面时无限期休眠，线程不操作 LVGL 或 I2C。 */
        if (sem_wait(&m->request) != 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("System monitor wait");
            break;
        }
        if (atomic_load(&m->stop)) {
            break;
        }
        m->result = system_metrics_read();
        atomic_store(&m->ready, true);
    }
    return NULL;
}

static bool start(struct system_monitor *m)
{
    if (sem_init(&m->request, 0, 0) != 0) {
        perror("System monitor init");
        return false;
    }
    atomic_init(&m->stop, false);
    atomic_init(&m->ready, false);
    int rc = pthread_create(&m->thread, NULL, sample_system, m);
    if (rc != 0) {
        fprintf(stderr, "System monitor start failed: %d\n", rc);
        sem_destroy(&m->request);
        return false;
    }
    m->started = true;
    return true;
}

bool system_monitor_poll(struct system_monitor *m, bool visible, uint32_t now_ms,
                         struct system_metrics *out)
{
    if (!visible) {
        if (m->visible) {
            m->visible = false;
            m->discard = m->pending;
            m->previous = (struct system_sample){0};
        }
        return false;
    }

    bool first = !m->visible;
    m->visible = true;
    if (first) {
        *out = (struct system_metrics){ -1, -1, -1, -1 };
        if (!m->started && !start(m)) {
            return true;
        }
    }
    if (!m->started) {
        return false;
    }

    /* 至多一个请求在途。读完快照后才允许工作线程写下一份。 */
    bool changed = first;
    bool request = first || (uint32_t)(now_ms - m->requested_at) >= 1000U;
    if (m->pending && atomic_load(&m->ready)) {
        m->pending = false;
        atomic_store(&m->ready, false);
        if (m->discard) {
            m->discard = false;
            request = true;
        } else {
            *out = system_metrics_between(m->previous, m->result);
            m->previous = m->result;
            changed = true;
        }
    }
    if (request && !m->pending) {
        m->requested_at = now_ms;
        m->pending = sem_post(&m->request) == 0;
    }
    return changed;
}

void system_monitor_stop(struct system_monitor *m)
{
    if (m->started) {
        atomic_store(&m->stop, true);
        sem_post(&m->request);
        pthread_join(m->thread, NULL);
        sem_destroy(&m->request);
        m->started = false;
    }
}
