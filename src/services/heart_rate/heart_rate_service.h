#ifndef AIWATCH_HEART_RATE_SERVICE_H
#define AIWATCH_HEART_RATE_SERVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 输入严格递增的峰样本序号。估算成功时将结果写入 bpm。 */
bool heart_rate_estimate_from_peaks(
    const size_t *peak_indices,
    size_t peak_count,
    double sample_rate_hz,
    double *bpm);

/* 用 17 点居中滑动平均去基线。输出数组和输入数组等长。 */
bool heart_rate_remove_baseline(
    const uint32_t *ir_samples,
    size_t sample_count,
    double *ac_samples);

/* 返回写入的峰数。峰序号从输入数组的第 0 点开始。 */
size_t heart_rate_find_peaks(
    const double *ac_samples,
    size_t sample_count,
    double min_height,
    size_t min_spacing,
    size_t *peak_indices,
    size_t peak_capacity);

/* 判断多数相邻峰的间距是否接近中位间距。 */
bool heart_rate_peak_spacing_is_stable(
    const size_t *peak_indices,
    size_t peak_count,
    double max_relative_deviation);

/* 一批红外样本中，超过半数达到门槛即判定为接触。 */
bool heart_rate_has_contact(
    const uint32_t *ir_samples,
    size_t sample_count,
    uint32_t ir_threshold);

#endif