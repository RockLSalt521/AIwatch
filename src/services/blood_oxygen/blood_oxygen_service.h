#ifndef AIWATCH_BLOOD_OXYGEN_SERVICE_H
#define AIWATCH_BLOOD_OXYGEN_SERVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BLOOD_OXYGEN_MAX_SAMPLES = 192 };

enum blood_oxygen_status {
    BLOOD_OXYGEN_VALID,
    BLOOD_OXYGEN_INVALID_INPUT,
    BLOOD_OXYGEN_INCOMPLETE_WINDOW,
    BLOOD_OXYGEN_NO_CONTACT,
    BLOOD_OXYGEN_CLIPPED,
    BLOOD_OXYGEN_UNSTABLE_PULSE,
    BLOOD_OXYGEN_WEAK_SIGNAL,
    BLOOD_OXYGEN_POOR_CHANNEL_SYNC,
};

struct blood_oxygen_result {
    double window_ratio;
    double beat_ratio;
    double correlation;
    size_t peak_count;
    size_t beat_count;
    bool has_beat_ratio;
};

/* 输入为当前采样配置下已截取的红光、红外配对样本。 */
enum blood_oxygen_status blood_oxygen_evaluate(
    const uint32_t *red, const uint32_t *ir, size_t count,
    struct blood_oxygen_result *result);

enum blood_oxygen_status blood_oxygen_evaluate_short(
    const uint32_t *red, const uint32_t *ir, size_t count,
    struct blood_oxygen_result *result);

#endif