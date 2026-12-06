#define _POSIX_C_SOURCE 200809L

#include "blood_oxygen_app.h"

#include "drivers/max30102/max30102_i2c.h"
#include "services/blood_oxygen/blood_oxygen_service.h"
#include "services/heart_rate/heart_rate_service.h"

#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double monotonic_seconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1.0;
    }
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static bool measurement_active(enum blood_oxygen_app_state state)
{
    return state == BLOOD_OXYGEN_APP_STARTING ||
        state == BLOOD_OXYGEN_APP_WAIT_FINGER ||
        state == BLOOD_OXYGEN_APP_MEASURING;
}

static enum blood_oxygen_app_state collect_measurement(
    struct blood_oxygen_app *app, int fd)
{
    enum { CONTACT_COUNT = 6, CONTACT_THRESHOLD = 30000 };
    uint32_t contact_ir[CONTACT_COUNT];
    uint32_t red[BLOOD_OXYGEN_MAX_SAMPLES];
    uint32_t ir[BLOOD_OXYGEN_MAX_SAMPLES];
    size_t contact_next = 0;
    size_t contact_count = 0;
    size_t count = 0;
    const struct timespec poll_wait = { .tv_nsec = 20000000L };
    const double waiting_at = monotonic_seconds();
    double contact_at = -1.0;

    if (waiting_at < 0.0) {
        return BLOOD_OXYGEN_APP_ERROR;
    }
    atomic_store(&app->state, BLOOD_OXYGEN_APP_WAIT_FINGER);

    while (!atomic_load(&app->stop_requested)) {
        const double now = monotonic_seconds();
        if (now < waiting_at) {
            return BLOOD_OXYGEN_APP_ERROR;
        }
        if (contact_at < 0.0 && now - waiting_at >= 15.0) {
            return BLOOD_OXYGEN_APP_NO_CONTACT;
        }
        if (contact_at >= 0.0 && now - contact_at >= 15.0) {
            return BLOOD_OXYGEN_APP_ERROR;
        }

        struct max30102_i2c_sample sample;
        const enum max30102_i2c_sample_result read_result =
            max30102_i2c_read_sample(fd, &sample);

        if (read_result == MAX30102_I2C_SAMPLE_EMPTY) {
            nanosleep(&poll_wait, NULL);
            continue;
        }
        if (read_result != MAX30102_I2C_SAMPLE_READY) {
            return BLOOD_OXYGEN_APP_ERROR;
        }

        contact_ir[contact_next] = sample.ir;
        contact_next = (contact_next + 1) % CONTACT_COUNT;
        if (contact_count < CONTACT_COUNT) {
            ++contact_count;
        }
        if (contact_count < CONTACT_COUNT) {
            continue;
        }
        if (!heart_rate_has_contact(contact_ir, CONTACT_COUNT, CONTACT_THRESHOLD)) {
            if (contact_at >= 0.0) {
                return BLOOD_OXYGEN_APP_NO_CONTACT;
            }
            continue;
        }

        if (contact_at < 0.0) {
            contact_at = now;
            atomic_store(&app->state, BLOOD_OXYGEN_APP_MEASURING);
        }

        /* 接触确认后先稳定 2 秒，再采集到第 12 秒。 */
        const double elapsed = now - contact_at;
        if (elapsed < 2.0) {
            continue;
        }
        if (elapsed >= 12.0) {
            struct blood_oxygen_result result;
            const enum blood_oxygen_status status =
                blood_oxygen_evaluate(red, ir, count, &result);
            if (status == BLOOD_OXYGEN_NO_CONTACT) {
                return BLOOD_OXYGEN_APP_NO_CONTACT;
            }
            if (status != BLOOD_OXYGEN_VALID || !result.has_beat_ratio) {
                return BLOOD_OXYGEN_APP_UNSTABLE;
            }
            app->ratio = result.beat_ratio;
            return BLOOD_OXYGEN_APP_VALID;
        }

        if (count == BLOOD_OXYGEN_MAX_SAMPLES) {
            return BLOOD_OXYGEN_APP_ERROR;
        }
        red[count] = sample.red;
        ir[count] = sample.ir;
        ++count;
    }

    return BLOOD_OXYGEN_APP_IDLE;
}

static void *run_measurement(void *context)
{
    struct blood_oxygen_app *app = context;
    enum blood_oxygen_app_state final_state = BLOOD_OXYGEN_APP_ERROR;
    const int fd = max30102_i2c_open();

    if (fd >= 0) {
        if (!atomic_load(&app->stop_requested) && max30102_i2c_start_sampling(fd)) {
            final_state = collect_measurement(app, fd);
        }

        const bool stopped = max30102_i2c_stop_sampling(fd);
        close(fd);
        if (!stopped) {
            final_state = BLOOD_OXYGEN_APP_ERROR;
        } else if (atomic_load(&app->stop_requested)) {
            final_state = BLOOD_OXYGEN_APP_IDLE;
        }
    }

    if (final_state == BLOOD_OXYGEN_APP_VALID) {
        fprintf(stderr, "Blood Oxygen: R_beat=%.3f\n", app->ratio);
    }

    /* 传感器关断并关闭描述符之后，才通知主线程回收。 */
    atomic_store(&app->state, final_state);
    return NULL;
}

static void request_start(lv_event_t *event)
{
    struct blood_oxygen_app *app = lv_event_get_user_data(event);
    if (!app->thread_joinable) {
        app->start_requested = true;
    }
}

void blood_oxygen_app_init(struct blood_oxygen_app *app)
{
    app->screen = NULL;
    app->status_label = NULL;
    app->start_button = NULL;
    app->thread_joinable = false;
    app->start_requested = false;
    app->shown_state = BLOOD_OXYGEN_APP_IDLE;
    app->ratio = 0.0;
    atomic_init(&app->stop_requested, false);
    atomic_init(&app->state, BLOOD_OXYGEN_APP_IDLE);
}

lv_obj_t *blood_oxygen_app_create_screen(struct blood_oxygen_app *app)
{
    app->screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(app->screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(app->screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(app->screen, false);

    lv_obj_t *title = lv_label_create(app->screen);
    lv_label_set_text(title, "Blood Oxygen");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);

    app->status_label = lv_label_create(app->screen);
    lv_label_set_text(app->status_label, "Press Start");
    lv_obj_set_style_text_color(app->status_label, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(app->status_label, LV_ALIGN_CENTER, 0, -20);

    app->start_button = lv_button_create(app->screen);
    lv_obj_set_size(app->start_button, 104, 40);
    lv_obj_align(app->start_button, LV_ALIGN_CENTER, 0, 24);
    lv_obj_add_event_cb(app->start_button, request_start, LV_EVENT_CLICKED, app);

    lv_obj_t *label = lv_label_create(app->start_button);
    lv_label_set_text(label, "Start");
    lv_obj_center(label);

    return app->screen;
}

bool blood_oxygen_app_update(struct blood_oxygen_app *app, bool sensor_available)
{
    const bool visible = app->screen != NULL &&
        lv_display_get_screen_active(lv_obj_get_display(app->screen)) == app->screen;

    if (!visible) {
        app->start_requested = false;
        atomic_store(&app->stop_requested, true);
    }

    enum blood_oxygen_app_state state = atomic_load(&app->state);
    if (app->thread_joinable && !measurement_active(state)) {
        pthread_join(app->thread, NULL);
        app->thread_joinable = false;
    }

    if (!visible) {
        if (!app->thread_joinable) {
            atomic_store(&app->state, BLOOD_OXYGEN_APP_IDLE);
        }
        return false;
    }

    if (app->start_requested && !app->thread_joinable) {
        state = BLOOD_OXYGEN_APP_STARTING;
        if (sensor_available) {
            app->start_requested = false;
            atomic_store(&app->stop_requested, false);
            atomic_store(&app->state, state);
            if (pthread_create(&app->thread, NULL, run_measurement, app) == 0) {
                app->thread_joinable = true;
            } else {
                state = BLOOD_OXYGEN_APP_ERROR;
                atomic_store(&app->state, state);
            }
        }
    }

    const bool active = measurement_active(state);
    if (state != app->shown_state) {
        static const char *const text[] = {
            [BLOOD_OXYGEN_APP_IDLE] = "Press Start",
            [BLOOD_OXYGEN_APP_STARTING] = "Starting sensor...",
            [BLOOD_OXYGEN_APP_WAIT_FINGER] = "Place finger",
            [BLOOD_OXYGEN_APP_MEASURING] = "Measuring... hold still",
            [BLOOD_OXYGEN_APP_NO_CONTACT] = "Place finger and retry",
            [BLOOD_OXYGEN_APP_UNSTABLE] = "Signal unstable. Retry",
            [BLOOD_OXYGEN_APP_ERROR] = "Sensor error",
        };

        if (state == BLOOD_OXYGEN_APP_VALID) {
            char ratio_text[32];
            snprintf(ratio_text, sizeof ratio_text, "R %.3f", app->ratio);
            lv_label_set_text(app->status_label, ratio_text);
        } else {
            lv_label_set_text(app->status_label, text[state]);
        }
        lv_obj_set_state(app->start_button, LV_STATE_DISABLED, active);
        app->shown_state = state;
    }

    return active;
}

void blood_oxygen_app_deinit(struct blood_oxygen_app *app)
{
    atomic_store(&app->stop_requested, true);
    if (app->thread_joinable) {
        pthread_join(app->thread, NULL);
        app->thread_joinable = false;
    }
}