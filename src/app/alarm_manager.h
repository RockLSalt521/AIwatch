#ifndef AIWATCH_ALARM_MANAGER_H
#define AIWATCH_ALARM_MANAGER_H

#include "ui/screens/alarm_screen.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

struct voice_round;

struct alarm_manager {
    struct alarm_service alarm;
    struct alarm_screen_view view;
    uint32_t polled_at;
    uint32_t ringing_at;
    uint32_t last_start;
    const char *device;
    pthread_t worker;
    bool worker_active;
    atomic_bool stop;
    atomic_bool playing;
    atomic_bool finished;
};

/* 由主线程持有零初始化的 manager，退出时在释放 LVGL 前停止音频。 */
lv_obj_t *alarm_manager_create(struct alarm_manager *manager, lv_display_t *display,
                               const char *device);
bool alarm_manager_update(struct alarm_manager *manager, lv_display_t *display,
                          struct voice_round *voice);
void alarm_manager_stop(struct alarm_manager *manager);

#endif
