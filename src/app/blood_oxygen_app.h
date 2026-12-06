#ifndef AIWATCH_BLOOD_OXYGEN_APP_H
#define AIWATCH_BLOOD_OXYGEN_APP_H

#include <lvgl/lvgl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

enum blood_oxygen_app_state {
    BLOOD_OXYGEN_APP_IDLE,
    BLOOD_OXYGEN_APP_STARTING,
    BLOOD_OXYGEN_APP_WAIT_FINGER,
    BLOOD_OXYGEN_APP_MEASURING,
    BLOOD_OXYGEN_APP_VALID,
    BLOOD_OXYGEN_APP_NO_CONTACT,
    BLOOD_OXYGEN_APP_UNSTABLE,
    BLOOD_OXYGEN_APP_ERROR,
};

struct blood_oxygen_app {
    lv_obj_t *screen;
    lv_obj_t *status_label;
    lv_obj_t *start_button;
    pthread_t thread;
    atomic_bool stop_requested;
    atomic_int state;
    bool thread_joinable;
    bool start_requested;
    enum blood_oxygen_app_state shown_state;
    double ratio;
};

void blood_oxygen_app_init(struct blood_oxygen_app *app);
lv_obj_t *blood_oxygen_app_create_screen(struct blood_oxygen_app *app);

/* 页面可见且正在等待或测量时返回 true，用于保持亮屏。 */
bool blood_oxygen_app_update(struct blood_oxygen_app *app, bool sensor_available);

void blood_oxygen_app_deinit(struct blood_oxygen_app *app);

#endif