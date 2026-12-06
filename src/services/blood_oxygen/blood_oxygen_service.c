#include "blood_oxygen_service.h"

#include "services/heart_rate/heart_rate_service.h"

#include <math.h>
#include <stdlib.h>

enum {
    MIN_SAMPLES = 120,
    EARLY_MIN_SAMPLES = 70,
    BASELINE_RADIUS = 8,
    CONTACT_SAMPLES = 6,
    CONTACT_THRESHOLD = 30000,
    MAX_ADC_VALUE = 262143,
    MIN_PEAKS = 5,
};

static int compare_ratios(const void *left, const void *right)
{
    const double a = *(const double *)left;
    const double b = *(const double *)right;
    return (a > b) - (a < b);
}

static size_t collect_beat_ratios(
    const uint32_t *red, const uint32_t *ir,
    const double *red_ac, const double *ir_ac,
    const size_t *peaks, size_t peak_count, double *ratios)
{
    size_t beat_count = 0;

    for (size_t i = 1; i < peak_count; ++i) {
        /* 将去边后的峰索引转换为原始样本位置。 */
        const size_t start = BASELINE_RADIUS + peaks[i - 1];
        const size_t end = BASELINE_RADIUS + peaks[i];
        double red_min = red_ac[start];
        double red_max = red_ac[start];
        double ir_min = ir_ac[start];
        double ir_max = ir_ac[start];
        double red_dc_sum = 0.0;
        double ir_dc_sum = 0.0;

        for (size_t j = start; j < end; ++j) {
            red_min = fmin(red_min, red_ac[j]);
            red_max = fmax(red_max, red_ac[j]);
            ir_min = fmin(ir_min, ir_ac[j]);
            ir_max = fmax(ir_max, ir_ac[j]);
            red_dc_sum += red[j];
            ir_dc_sum += ir[j];
        }

        const double red_span = red_max - red_min;
        const double ir_span = ir_max - ir_min;
        if (!(red_span > 0.0 && ir_span > 0.0 &&
              red_dc_sum > 0.0 && ir_dc_sum > 0.0)) {
            continue;
        }

        /* 两路样本数相同，直流均值之比等于样本和之比。 */
        const double ratio = (red_span / ir_span) * (ir_dc_sum / red_dc_sum);
        if (isfinite(ratio)) {
            ratios[beat_count++] = ratio;
        }
    }

    return beat_count;
}

static enum blood_oxygen_status evaluate_window(
    const uint32_t *red, const uint32_t *ir, size_t count,
    size_t min_samples, struct blood_oxygen_result *result)
{
    if (result == NULL) {
        return BLOOD_OXYGEN_INVALID_INPUT;
    }
    *result = (struct blood_oxygen_result){0};

    if (red == NULL || ir == NULL || count > BLOOD_OXYGEN_MAX_SAMPLES) {
        return BLOOD_OXYGEN_INVALID_INPUT;
    }
    if (count < min_samples) {
        return BLOOD_OXYGEN_INCOMPLETE_WINDOW;
    }

    /* 检查整段采样期间的手指接触和 ADC 削顶。 */
    for (size_t i = 0; i + CONTACT_SAMPLES <= count; ++i) {
        if (!heart_rate_has_contact(ir + i, CONTACT_SAMPLES, CONTACT_THRESHOLD)) {
            return BLOOD_OXYGEN_NO_CONTACT;
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (red[i] >= MAX_ADC_VALUE || ir[i] >= MAX_ADC_VALUE) {
            return BLOOD_OXYGEN_CLIPPED;
        }
    }

    double red_ac[BLOOD_OXYGEN_MAX_SAMPLES];
    double ir_ac[BLOOD_OXYGEN_MAX_SAMPLES];
    heart_rate_remove_baseline(red, count, red_ac);
    heart_rate_remove_baseline(ir, count, ir_ac);

    /* 去掉两端各 8 组，只使用完整的居中基线窗口。 */
    const size_t interior_count = count - 2 * BASELINE_RADIUS;
    size_t peaks[32];
    result->peak_count = heart_rate_find_peaks(
        ir_ac + BASELINE_RADIUS, interior_count, 120.0, 6,
        peaks, sizeof peaks / sizeof peaks[0]);
    if (result->peak_count < MIN_PEAKS ||
        !heart_rate_peak_spacing_is_stable(peaks, result->peak_count, 0.25)) {
        return BLOOD_OXYGEN_UNSTABLE_PULSE;
    }

    double red_dc_sum = 0.0;
    double ir_dc_sum = 0.0;
    double red_ac_sum = 0.0;
    double ir_ac_sum = 0.0;
    double red_squared = 0.0;
    double ir_squared = 0.0;
    double paired_ac = 0.0;

    for (size_t i = BASELINE_RADIUS; i < count - BASELINE_RADIUS; ++i) {
        red_dc_sum += red[i];
        ir_dc_sum += ir[i];
        red_ac_sum += red_ac[i];
        ir_ac_sum += ir_ac[i];
        red_squared += red_ac[i] * red_ac[i];
        ir_squared += ir_ac[i] * ir_ac[i];
        paired_ac += red_ac[i] * ir_ac[i];
    }

    const double n = (double)interior_count;
    const double red_variation = red_squared - red_ac_sum * red_ac_sum / n;
    const double ir_variation = ir_squared - ir_ac_sum * ir_ac_sum / n;
    if (!(red_dc_sum > 0.0 && ir_dc_sum > 0.0 &&
          red_variation > 0.0 && ir_variation > 0.0)) {
        return BLOOD_OXYGEN_WEAK_SIGNAL;
    }

    result->correlation = (paired_ac - red_ac_sum * ir_ac_sum / n) /
        sqrt(red_variation * ir_variation);
    if (!(result->correlation >= 0.80)) {
        return BLOOD_OXYGEN_POOR_CHANNEL_SYNC;
    }

    const double red_normalized = sqrt(red_squared / n) / (red_dc_sum / n);
    const double ir_normalized = sqrt(ir_squared / n) / (ir_dc_sum / n);
    result->window_ratio = red_normalized / ir_normalized;

    double beat_ratios[sizeof peaks / sizeof peaks[0]];
    result->beat_count = collect_beat_ratios(
        red, ir, red_ac, ir_ac, peaks, result->peak_count, beat_ratios);
    if (result->beat_count >= MIN_PEAKS - 1) {
        const size_t beats = result->beat_count;
        qsort(beat_ratios, beats, sizeof beat_ratios[0], compare_ratios);
        result->beat_ratio = (beat_ratios[(beats - 1) / 2] +
                              beat_ratios[beats / 2]) / 2.0;
        result->has_beat_ratio = true;
    }

    return BLOOD_OXYGEN_VALID;
}


enum blood_oxygen_status blood_oxygen_evaluate(
    const uint32_t *red, const uint32_t *ir, size_t count,
    struct blood_oxygen_result *result)
{
    return evaluate_window(red, ir, count, MIN_SAMPLES, result);
}

enum blood_oxygen_status blood_oxygen_evaluate_short(
    const uint32_t *red, const uint32_t *ir, size_t count,
    struct blood_oxygen_result *result)
{
    return evaluate_window(red, ir, count, EARLY_MIN_SAMPLES, result);
}