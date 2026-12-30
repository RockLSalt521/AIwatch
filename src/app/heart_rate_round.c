#define _GNU_SOURCE

#include "heart_rate_round.h"
#include "data_manager.h"

#include "drivers/max30102/max30102_i2c.h"
#include "services/blood_oxygen/blood_oxygen_reference.h"
#include "services/blood_oxygen/blood_oxygen_service.h"
#include "services/heart_rate/heart_rate_service.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum {
    MEASUREMENT_SAMPLES = 150,
    FIRST_CHECK_SAMPLES = 78,
    CHECK_INTERVAL_SAMPLES = 6,
    LIVE_WINDOW_SAMPLES = 104,
};

static enum heart_rate_round_state estimate_measurement(
    struct heart_rate_round *round, const uint32_t *ir,
    size_t sample_count, double sample_rate, bool live)
{
    enum {
        FIRST_WINDOW_START = 18,
        FULL_WINDOW_SIZE = 102,
        BASELINE_RADIUS = 8,
        EARLY_MIN_PEAKS = 5,
    };
    const bool full_first_window = !live && sample_count == MEASUREMENT_SAMPLES;
    const size_t window_start = live ? BASELINE_RADIUS : FIRST_WINDOW_START;

    /* 保留原首值窗口，滚动估算则在两端留出去基线所需的样本。 */
    const size_t window_size = full_first_window
        ? FULL_WINDOW_SIZE
        : sample_count - window_start - BASELINE_RADIUS;
    double ac[MEASUREMENT_SAMPLES];
    size_t peaks[24];
    double bpm;

    heart_rate_remove_baseline(ir, sample_count, ac);
    const size_t peak_count = heart_rate_find_peaks(
        ac + window_start, window_size, 120.0, 6,
        peaks, sizeof peaks / sizeof peaks[0]);

    if ((!live && !full_first_window && peak_count < EARLY_MIN_PEAKS) ||
        !heart_rate_peak_spacing_is_stable(peaks, peak_count, 0.25) ||
        !heart_rate_estimate_from_peaks(peaks, peak_count, sample_rate, &bpm) ||
        !(bpm >= 0.5 && bpm < (double)UINT_MAX)) {
        return HEART_RATE_ROUND_UNSTABLE;
    }

    /* 先写入 BPM，再由采样线程发布有效状态。 */
    atomic_store(&round->bpm, (unsigned int)(bpm + 0.5));
    return HEART_RATE_ROUND_VALID;
}

struct blood_oxygen_window {
    uint32_t red[BLOOD_OXYGEN_MAX_SAMPLES];
    uint32_t ir[BLOOD_OXYGEN_MAX_SAMPLES];
    double sample_times[BLOOD_OXYGEN_MAX_SAMPLES];
    size_t count;
    double started_at;
    double last_result_at;
    bool early_checked;

    struct max30102_i2c_sample reference_samples[BLOOD_OXYGEN_REFERENCE_SAMPLES];
    size_t reference_count;
    size_t reference_next;
};

static void append_reference_sample(
    struct blood_oxygen_window *window, const struct max30102_i2c_sample *sample)
{
    window->reference_samples[window->reference_next] = *sample;
    window->reference_next =
        (window->reference_next + 1) % BLOOD_OXYGEN_REFERENCE_SAMPLES;
    if (window->reference_count < BLOOD_OXYGEN_REFERENCE_SAMPLES) {
        ++window->reference_count;
    }
}

static unsigned int estimate_reference_spo2(const struct blood_oxygen_window *window)
{
    if (window->reference_count < BLOOD_OXYGEN_REFERENCE_SAMPLES) {
        return 0;
    }

    uint32_t red[BLOOD_OXYGEN_REFERENCE_SAMPLES];
    uint32_t ir[BLOOD_OXYGEN_REFERENCE_SAMPLES];

    /* 缓冲区满时，下一个写入位置就是当前最旧的位置。 */
    for (size_t i = 0; i < BLOOD_OXYGEN_REFERENCE_SAMPLES; ++i) {
        const size_t index =
            (window->reference_next + i) % BLOOD_OXYGEN_REFERENCE_SAMPLES;
        red[i] = window->reference_samples[index].red;
        ir[i] = window->reference_samples[index].ir;
    }

    unsigned int spo2 = 0;
    if (!blood_oxygen_reference_estimate(
            red, ir, BLOOD_OXYGEN_REFERENCE_SAMPLES, &spo2)) {
        return 0;
    }
    return spo2;
}

static bool evaluate_early_blood_oxygen(
    const struct blood_oxygen_window *window, struct blood_oxygen_result *result)
{
    enum { EARLY_COMPARE_SAMPLES = 7 };
    if (window->count <= EARLY_COMPARE_SAMPLES ||
        blood_oxygen_evaluate_short(window->red, window->ir, window->count, result) !=
            BLOOD_OXYGEN_VALID ||
        !result->has_beat_ratio) {
        return false;
    }

    /* 当前采样率约 13 Hz，去掉末尾 7 组约等于提前半秒。 */
    struct blood_oxygen_result earlier;
    const size_t earlier_count = window->count - EARLY_COMPARE_SAMPLES;
    if (blood_oxygen_evaluate_short(window->red, window->ir, earlier_count, &earlier) !=
            BLOOD_OXYGEN_VALID ||
        !earlier.has_beat_ratio) {
        return false;
    }

    return result->beat_ratio >= earlier.beat_ratio * 0.90 &&
        result->beat_ratio <= earlier.beat_ratio * 1.10;
}

static void discard_blood_oxygen_samples(
    struct blood_oxygen_window *window, size_t discard)
{
    if (discard == 0) {
        return;
    }

    const size_t keep = window->count - discard;
    memmove(window->red, window->red + discard, keep * sizeof window->red[0]);
    memmove(window->ir, window->ir + discard, keep * sizeof window->ir[0]);
    memmove(window->sample_times, window->sample_times + discard,
            keep * sizeof window->sample_times[0]);
    window->count = keep;
}

static void publish_blood_oxygen(
    struct heart_rate_round *round, struct blood_oxygen_window *window,
    enum blood_oxygen_round_state state, double sampled_at)
{
    window->last_result_at = sampled_at;

    /* 先发布测量状态，再通知界面刷新两项读数。 */
    atomic_store(&round->blood_oxygen_state, state);
    atomic_fetch_add(&round->blood_oxygen_revision, 1u);
}

static void update_blood_oxygen(
    struct heart_rate_round *round, struct blood_oxygen_window *window,
    const struct max30102_i2c_sample *sample, double sampled_at)
{
    const double elapsed = sampled_at - window->started_at;
    if (elapsed < 2.0) {
        return;
    }

    const bool rolling = window->last_result_at > 0.0;
    if (rolling) {
        /* 首值之后，保留最近约 10 秒的配对样本。 */
        size_t discard = 0;
        while (discard < window->count &&
               sampled_at - window->sample_times[discard] > 10.0) {
            ++discard;
        }
        discard_blood_oxygen_samples(window, discard);
    }

    const bool full_check = rolling
        ? sampled_at - window->last_result_at >= 6.0
        : elapsed >= 12.0;
    const bool early_check = !rolling && !full_check &&
        !window->early_checked && elapsed >= 8.0;

    if (full_check || early_check) {
        struct blood_oxygen_result result = {0};
        enum blood_oxygen_status status = BLOOD_OXYGEN_INCOMPLETE_WINDOW;
        bool accepted;

        if (early_check) {
            window->early_checked = true;
            accepted = evaluate_early_blood_oxygen(window, &result);
        } else {
            status = blood_oxygen_evaluate(window->red, window->ir, window->count, &result);
            accepted = status == BLOOD_OXYGEN_VALID && result.has_beat_ratio;
        }

        const double scaled = result.beat_ratio * 1000.0;
        if (accepted && scaled >= 0.5 && scaled < (double)UINT_MAX) {
            const unsigned int spo2 = estimate_reference_spo2(window);

            /* 先写入百分比，再发布本轮刷新。0 表示本轮无估算值。 */
            atomic_store(&round->blood_oxygen_spo2_percent, spo2);
            publish_blood_oxygen(round, window, BLOOD_OXYGEN_ROUND_VALID, sampled_at);
            fprintf(stderr, "Blood Oxygen: R_beat=%.3f after %.2f s (%zu samples)\n",
                    result.beat_ratio, elapsed, window->count);
            if (spo2 != 0) {
                data_manager_health(round->storage, round->contact_id, 0, spo2);
                fprintf(stderr, "Blood Oxygen reference: Est_SpO2=%u%% after %.2f s\n",
                        spo2, elapsed);
            } else {
                fprintf(stderr, "Blood Oxygen reference: unavailable after %.2f s\n",
                        elapsed);
            }
        } else if (full_check) {
            publish_blood_oxygen(round, window, BLOOD_OXYGEN_ROUND_UNSTABLE, sampled_at);
            fprintf(stderr, "Blood Oxygen: unstable after %.2f s (status=%d, samples=%zu)\n",
                    elapsed, (int)status, window->count);
        } else {
            fprintf(stderr, "Blood Oxygen: early check deferred (%.2f s)\n", elapsed);
        }
    }

    if (window->count == BLOOD_OXYGEN_MAX_SAMPLES) {
        discard_blood_oxygen_samples(window, 1);
    }
    window->red[window->count] = sample->red;
    window->ir[window->count] = sample->ir;
    window->sample_times[window->count] = sampled_at;
    ++window->count;
}

static enum heart_rate_round_state monitor_contact(struct heart_rate_round *round, int fd)
{
    enum { CONTACT_COUNT = 6, CONTACT_THRESHOLD = 30000 };
    uint32_t contact_ir[CONTACT_COUNT];
    uint32_t measurement_ir[MEASUREMENT_SAMPLES];
    double sample_times[MEASUREMENT_SAMPLES];
    struct blood_oxygen_window oxygen = {0};
    struct max30102_i2c_sample first_sample = {0};
    double first_sampled_at = 0.0;
    bool have_first_sample = false;
    size_t next = 0;
    size_t contact_count = 0;
    size_t measurement_count = 0;
    double last_check_at = 0.0;
    bool live = false;
    const bool log_live = getenv("AIWATCH_HEART_RATE_LOG_LIVE") != NULL;
    const struct timespec idle_wait = { .tv_nsec = 20000000L };

    atomic_store(&round->blood_oxygen_state, BLOOD_OXYGEN_ROUND_IDLE);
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

        struct timespec now;
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
            return HEART_RATE_ROUND_ERROR;
        }
        const double raw_sampled_at = (double)now.tv_sec + (double)now.tv_nsec / 1e9;

        /* 相邻两组分别对红光和红外取平均，时间取两次读取的中点。 */
        if (!have_first_sample) {
            first_sample = sample;
            first_sampled_at = raw_sampled_at;
            have_first_sample = true;
            continue;
        }

        const struct max30102_i2c_sample averaged = {
            .red = (first_sample.red + sample.red) / 2u,
            .ir = (first_sample.ir + sample.ir) / 2u,
        };
        const double sampled_at =
            first_sampled_at + (raw_sampled_at - first_sampled_at) / 2.0;
        have_first_sample = false;

        /* 用最近 6 组平均后的红外计数确认接触。 */
        contact_ir[next] = averaged.ir;
        next = (next + 1) % CONTACT_COUNT;
        if (contact_count < CONTACT_COUNT) {
            ++contact_count;
        }
        if (contact_count < CONTACT_COUNT) {
            continue;
        }
        if (!heart_rate_has_contact(contact_ir, contact_count, CONTACT_THRESHOLD)) {
            measurement_count = 0;
            live = false;
            atomic_store(&round->blood_oxygen_state, BLOOD_OXYGEN_ROUND_IDLE);
            atomic_store(&round->state, HEART_RATE_ROUND_NO_CONTACT);
            continue;
        }

        if (measurement_count == 0) {
            /* 每次确认接触只分配一个序号，离页后再进入也不会复用。 */
            ++round->contact_id;
            oxygen.count = 0;
            oxygen.started_at = sampled_at;
            oxygen.early_checked = false;
            oxygen.last_result_at = 0.0;
            oxygen.reference_count = 0;
            oxygen.reference_next = 0;
            atomic_store(&round->blood_oxygen_state, BLOOD_OXYGEN_ROUND_MEASURING);
            atomic_store(&round->state, HEART_RATE_ROUND_MEASURING);
        }

        update_blood_oxygen(round, &oxygen, &averaged, sampled_at);

        /* 先估算，再保存本次原始样本，让两个窗口的结束位置一致。 */
        append_reference_sample(&oxygen, &first_sample);
        append_reference_sample(&oxygen, &sample);

        /* 滚动窗口满了就移出旧样本，红外值和时间戳一起移动。 */
        const size_t capacity = live ? LIVE_WINDOW_SAMPLES : MEASUREMENT_SAMPLES;
        if (measurement_count >= capacity) {
            const size_t keep = capacity - 1;
            const size_t discard = measurement_count - keep;
            memmove(measurement_ir, measurement_ir + discard,
                    keep * sizeof measurement_ir[0]);
            memmove(sample_times, sample_times + discard,
                    keep * sizeof sample_times[0]);
            measurement_count = keep;
        }

        measurement_ir[measurement_count] = averaged.ir;
        sample_times[measurement_count] = sampled_at;
        ++measurement_count;
        const bool full_first_window = measurement_count == MEASUREMENT_SAMPLES;
        const double since_last_check = sampled_at - last_check_at;
        if (live) {
            if (since_last_check < 1.0) {
                continue;
            }
        } else if (!full_first_window &&
                   (measurement_count < FIRST_CHECK_SAMPLES ||
                    (measurement_count - FIRST_CHECK_SAMPLES) % CHECK_INTERVAL_SAMPLES != 0)) {
            continue;
        }
        if (atomic_load(&round->stop_requested)) {
            break;
        }

        /* 每次都用当前窗口的首末样本时间计算采样率。 */
        const double elapsed = sampled_at - sample_times[0];
        if (elapsed <= 0.0) {
            return HEART_RATE_ROUND_ERROR;
        }

        const double sample_rate = (measurement_count - 1) / elapsed;
        const enum heart_rate_round_state state =
            estimate_measurement(round, measurement_ir, measurement_count, sample_rate, live);

        if (!live && !full_first_window && state != HEART_RATE_ROUND_VALID) {
            continue;
        }

        atomic_store(&round->state, state);
        if (state == HEART_RATE_ROUND_VALID) {
            data_manager_health(round->storage, round->contact_id,
                                atomic_load(&round->bpm), 0);
        }
        if (!live) {
            fprintf(stderr, "Heart Rate: %s after %.2f s (%zu samples, %.2f Hz)\n",
                    state == HEART_RATE_ROUND_VALID ? "valid" : "unstable",
                    elapsed, measurement_count, sample_rate);
        } else if (log_live) {
            if (state == HEART_RATE_ROUND_VALID) {
                fprintf(stderr, "Heart Rate live: %u BPM (+%.2f s)\n",
                        atomic_load(&round->bpm), since_last_check);
            } else {
                fprintf(stderr, "Heart Rate live: unstable (+%.2f s)\n",
                        since_last_check);
            }
        }

        live = true;
        last_check_at = sampled_at;
    }

    return HEART_RATE_ROUND_IDLE;
}

static void *run_sensor(void *context)
{
    (void)pthread_setname_np(pthread_self(), "aw-health");
    struct heart_rate_round *round = context;
    enum heart_rate_round_state final_state = HEART_RATE_ROUND_ERROR;
    const int fd = max30102_i2c_open();

    if (fd >= 0) {
        if (atomic_load(&round->stop_requested)) {
            final_state = HEART_RATE_ROUND_IDLE;
        } else if (max30102_i2c_start_sampling_25hz(fd)) {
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
    round->storage = NULL;
    round->contact_id = 0;
    atomic_init(&round->stop_requested, false);
    atomic_init(&round->state, HEART_RATE_ROUND_IDLE);
    atomic_init(&round->bpm, 0);
    atomic_init(&round->blood_oxygen_state, BLOOD_OXYGEN_ROUND_IDLE);
    atomic_init(&round->blood_oxygen_spo2_percent, 0);
    atomic_init(&round->blood_oxygen_revision, 0);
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
