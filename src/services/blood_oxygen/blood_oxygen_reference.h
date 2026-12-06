#ifndef AIWATCH_BLOOD_OXYGEN_REFERENCE_H
#define AIWATCH_BLOOD_OXYGEN_REFERENCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BLOOD_OXYGEN_REFERENCE_SAMPLES = 100 };

/* 调用方先确认脉搏质量，再由 Health 采样线程串行调用。
 * 输入为按时间排列的约 25 Hz 原始配对样本。 */
bool blood_oxygen_reference_estimate(
    const uint32_t *red, const uint32_t *ir, size_t count,
    unsigned int *spo2_percent);

#endif