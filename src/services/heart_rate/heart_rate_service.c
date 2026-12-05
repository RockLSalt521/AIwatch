#include "heart_rate_service.h"

#include <math.h>
#include <stdlib.h>

bool heart_rate_estimate_from_peaks(
    const size_t *peak_indices,
    size_t peak_count,
    double sample_rate_hz,
    double *bpm)
{
    if (peak_indices == NULL || bpm == NULL || peak_count < 2 ||
        !isfinite(sample_rate_hz) || sample_rate_hz <= 0.0) {
        return false;
    }

    for (size_t index = 1; index < peak_count; ++index) {
        if (peak_indices[index] <= peak_indices[index - 1]) {
            return false;
        }
    }

    /* 12 个峰包含 11 个间隔，用首尾样本差求平均间距。 */
    const size_t sample_span = peak_indices[peak_count - 1] - peak_indices[0];
    const double mean_interval = (double)sample_span / (double)(peak_count - 1);
    const double estimate = 60.0 * (sample_rate_hz / mean_interval);

    if (!isfinite(estimate) || estimate <= 0.0) {
        return false;
    }

    *bpm = estimate;
    return true;
}

bool heart_rate_remove_baseline(
    const uint32_t *ir_samples,
    size_t sample_count,
    double *ac_samples)
{
    if (ir_samples == NULL || ac_samples == NULL || sample_count == 0) {
        return false;
    }

    const size_t radius = 8;

    for (size_t index = 0; index < sample_count; ++index) {
        const size_t start = index > radius ? index - radius : 0;
        const size_t available_right = sample_count - index - 1;
        const size_t right = available_right < radius ? available_right : radius;
        const size_t end = index + right + 1;

        /* 首尾取不到完整窗口时，只用实际存在的样本。 */
        uint64_t sum = 0;
        for (size_t cursor = start; cursor < end; ++cursor) {
            sum += ir_samples[cursor];
        }

        const double baseline = (double)sum / (double)(end - start);
        ac_samples[index] = (double)ir_samples[index] - baseline;
    }

    return true;
}

size_t heart_rate_find_peaks(
    const double *ac_samples,
    size_t sample_count,
    double min_height,
    size_t min_spacing,
    size_t *peak_indices,
    size_t peak_capacity)
{
    if (ac_samples == NULL || peak_indices == NULL || sample_count < 3 ||
        peak_capacity == 0 || !isfinite(min_height)) {
        return 0;
    }

    size_t peak_count = 0;

    for (size_t index = 1; index < sample_count - 1; ++index) {
        const double left = ac_samples[index - 1];
        const double value = ac_samples[index];
        const double right = ac_samples[index + 1];

        if (!isfinite(left) || !isfinite(value) || !isfinite(right) ||
            value < min_height || value <= left || value < right) {
            continue;
        }

        /* 相距太近的两个候选峰，保留较高的那个。 */
        if (peak_count > 0 && index - peak_indices[peak_count - 1] < min_spacing) {
            if (value > ac_samples[peak_indices[peak_count - 1]]) {
                peak_indices[peak_count - 1] = index;
            }
            continue;
        }

        if (peak_count == peak_capacity) {
            break;
        }
        peak_indices[peak_count++] = index;
    }

    return peak_count;
}

static int compare_peak_gaps(const void *left, const void *right)
{
    const size_t first = *(const size_t *)left;
    const size_t second = *(const size_t *)right;

    if (first < second) {
        return -1;
    }
    return first > second ? 1 : 0;
}

bool heart_rate_peak_spacing_is_stable(
    const size_t *peak_indices,
    size_t peak_count,
    double max_relative_deviation)
{
    if (peak_indices == NULL || peak_count < 3 ||
        !isfinite(max_relative_deviation) || max_relative_deviation < 0.0) {
        return false;
    }

    const size_t gap_count = peak_count - 1;
    if (gap_count > SIZE_MAX / sizeof(size_t)) {
        return false;
    }

    size_t *gaps = malloc(gap_count * sizeof *gaps);
    if (gaps == NULL) {
        return false;
    }

    for (size_t index = 0; index < gap_count; ++index) {
        if (peak_indices[index + 1] <= peak_indices[index]) {
            free(gaps);
            return false;
        }
        gaps[index] = peak_indices[index + 1] - peak_indices[index];
    }

    qsort(gaps, gap_count, sizeof *gaps, compare_peak_gaps);
    const double median = ((double)gaps[(gap_count - 1) / 2] +
                           (double)gaps[gap_count / 2]) / 2.0;

    /* 大幅缩短或拉长的间隔可能来自多峰或漏峰。 */
    if ((double)gaps[0] < 0.5 * median ||
        (double)gaps[gap_count - 1] > 1.5 * median) {
        free(gaps);
        return false;
    }

    const double lower = median * (1.0 - max_relative_deviation);
    const double upper = median * (1.0 + max_relative_deviation);
    size_t in_band = 0;

    for (size_t index = 0; index < gap_count; ++index) {
        const double gap = (double)gaps[index];
        if (gap >= lower && gap <= upper) {
            ++in_band;
        }
    }

    free(gaps);
    return (double)in_band / (double)gap_count >= 0.8;
}

bool heart_rate_has_contact(
    const uint32_t *ir_samples,
    size_t sample_count,
    uint32_t ir_threshold)
{
    if (ir_samples == NULL || sample_count == 0) {
        return false;
    }

    size_t contact_count = 0;
    for (size_t index = 0; index < sample_count; ++index) {
        if (ir_samples[index] >= ir_threshold) {
            ++contact_count;
        }
    }

    return contact_count > sample_count / 2;
}