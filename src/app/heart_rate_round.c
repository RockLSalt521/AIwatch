#define _POSIX_C_SOURCE 200809L

#include "heart_rate_round.h"

#include "drivers/max30102/max30102_i2c.h"
#include "services/heart_rate/heart_rate_service.h"

#include <limits.h>
#include <time.h>
#include <unistd.h>

enum { MEASUREMENT_SAMPLES = 150 };

static enum heart_rate_round_state estimate_measurement(
    struct heart_rate_round *round, const uint32_t *ir, double sample_rate)
{
    enum { WINDOW_START = 18, WINDOW_SIZE = 102 };
    double ac[MEASUREMENT_SAMPLES];
    size_t peaks[24];
    double bpm;

    /* 沿用终端实测通过的去基线、找峰和稳定性参数。 */
    heart_rate_remove_baseline(ir, MEASUREMENT_SAMPLES, ac);
    const size_t peak_count = heart_rate_find_peaks(
        ac + WINDOW_START, WINDOW_SIZE, 120.0, 6,
        peaks, sizeof peaks / sizeof peaks[0]);

    if (!heart_rate_peak_spacing_is_stable(peaks, peak_count, 0.25) ||
        !heart_rate_estimate_from_peaks(peaks, peak_count, sample_rate, &bpm) ||
        !(bpm >= 0.5 && bpm < (double)UINT_MAX)) {
        return HEART_RATE_ROUND_UNSTABLE;
    }

    /* 先写入 BPM，再由采样线程发布有效状态。 */
    atomic_store(&round->bpm, (unsigned int)(bpm + 0.5));
    return HEART_RATE_ROUND_VALID;
}

static enum heart_rate_round_state monitor_contact(struct heart_rate_round *round, int fd)
{
    enum { CONTACT_COUNT = 6, CONTACT_THRESHOLD = 30000 };
    uint32_t contact_ir[CONTACT_COUNT];
    uint32_t measurement_ir[MEASUREMENT_SAMPLES];
    size_t next = 0;
    size_t contact_count = 0;
    size_t measurement_count = 0;
    struct timespec started_at;
    const struct timespec idle_wait = { .tv_nsec = 50000000L };

    atomic_store(&round->state, HEART_RATE_ROUND_NO_CONTACT);
    while (!atomic_load(&round->stop_requested)) {
        struct max30102_i2c_sample sample;
        const enum max30102_i2c_sample_result result =
            max30102_i2c_read_sample(fd, &sample);

        if (result == MAX30102_I2C_SAMPLE_EMPTY) {
            if (nanosleep(&idle_wait, NULL) != 0) {
                return HEART_RATE_ROUND_ERROR;
            }
            continue;
        }
        if (result != MAX30102_I2C_SAMPLE_READY) {
            return HEART_RATE_ROUND_ERROR;
        }

        /* 用最近 6 组红外计数确认接触。 */
        contact_ir[next] = sample.ir;
        next = (next + 1) % CONTACT_COUNT;
        if (contact_count < CONTACT_COUNT) {
            ++contact_count;
        }
        if (contact_count < CONTACT_COUNT) {
            continue;
        }
        if (!heart_rate_has_contact(contact_ir, contact_count, CONTACT_THRESHOLD)) {
            measurement_count = 0;
            atomic_store(&round->state, HEART_RATE_ROUND_NO_CONTACT);
            continue;
        }

        /* 出结果后继续读取 FIFO，移开手指时清除本轮结果。 */
        if (measurement_count == MEASUREMENT_SAMPLES) {
            continue;
        }
        if (measurement_count == 0) {
            if (clock_gettime(CLOCK_MONOTONIC, &started_at) != 0) {
                return HEART_RATE_ROUND_ERROR;
            }
            atomic_store(&round->state, HEART_RATE_ROUND_MEASURING);
        }

        measurement_ir[measurement_count++] = sample.ir;
        if (measurement_count < MEASUREMENT_SAMPLES) {
            continue;
        }
        if (atomic_load(&round->stop_requested)) {
            break;
        }

        struct timespec ended_at;
        if (clock_gettime(CLOCK_MONOTONIC, &ended_at) != 0) {
            return HEART_RATE_ROUND_ERROR;
        }

        /* 150 个样本的首末时间之间有 149 个采样间隔。 */
        const double elapsed = (double)(ended_at.tv_sec - started_at.tv_sec) +
            (double)(ended_at.tv_nsec - started_at.tv_nsec) / 1e9;
        if (elapsed <= 0.0) {
            return HEART_RATE_ROUND_ERROR;
        }

        const double sample_rate = (MEASUREMENT_SAMPLES - 1) / elapsed;
        const enum heart_rate_round_state state =
            estimate_measurement(round, measurement_ir, sample_rate);
        atomic_store(&round->state, state);
    }

    return HEART_RATE_ROUND_IDLE;
}

static void *run_sensor(void *context)
{
    struct heart_rate_round *round = context;
    enum heart_rate_round_state final_state = HEART_RATE_ROUND_ERROR;
    const int fd = max30102_i2c_open();

    if (fd >= 0) {
        if (atomic_load(&round->stop_requested)) {
            final_state = HEART_RATE_ROUND_IDLE;
        } else if (max30102_i2c_start_sampling(fd)) {
            final_state = monitor_contact(round, fd);
        }

        if (!max30102_i2c_stop_sampling(fd)) {
            final_state = HEART_RATE_ROUND_ERROR;
        }
        close(fd);
    }

    /* 关闭设备后发布终止状态，主线程据此回收线程。 */
    atomic_store(&round->state, final_state);
    return NULL;
}

void heart_rate_round_init(struct heart_rate_round *round)
{
    atomic_init(&round->stop_requested, false);
    atomic_init(&round->state, HEART_RATE_ROUND_IDLE);
    atomic_init(&round->bpm, 0);
    round->thread_joinable = false;
    round->started_for_visit = false;
}

enum heart_rate_round_state heart_rate_round_update(
    struct heart_rate_round *round, bool page_visible)
{
    if (!page_visible) {
        atomic_store(&round->stop_requested, true);
        round->started_for_visit = false;
    }

    const enum heart_rate_round_state state = atomic_load(&round->state);
    if (round->thread_joinable &&
        (state == HEART_RATE_ROUND_IDLE || state == HEART_RATE_ROUND_ERROR)) {
        pthread_join(round->thread, NULL);
        round->thread_joinable = false;
    }

    if (!page_visible) {
        return HEART_RATE_ROUND_IDLE;
    }
    if (round->started_for_visit) {
        return state;
    }
    if (round->thread_joinable) {
        return HEART_RATE_ROUND_STARTING;
    }

    round->started_for_visit = true;
    atomic_store(&round->stop_requested, false);
    atomic_store(&round->state, HEART_RATE_ROUND_STARTING);
    if (pthread_create(&round->thread, NULL, run_sensor, round) != 0) {
        atomic_store(&round->state, HEART_RATE_ROUND_ERROR);
        return HEART_RATE_ROUND_ERROR;
    }

    round->thread_joinable = true;
    return HEART_RATE_ROUND_STARTING;
}

void heart_rate_round_deinit(struct heart_rate_round *round)
{
    atomic_store(&round->stop_requested, true);
    if (round->thread_joinable) {
        pthread_join(round->thread, NULL);
        round->thread_joinable = false;
    }
}