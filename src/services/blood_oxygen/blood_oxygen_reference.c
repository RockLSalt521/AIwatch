#include "blood_oxygen_reference.h"

#include "services/heart_rate/heart_rate_service.h"

enum {
    CONTACT_SAMPLES = 6,
    CONTACT_THRESHOLD = 30000,
    ADC_MAX = 262143,
};

/* MAXREFDES117 Arduino 参考算法的 32 位接口。 */
void maxim_heart_rate_and_oxygen_saturation(
    uint32_t *ir, int32_t count, uint32_t *red, int32_t *spo2,
    int8_t *spo2_valid, int32_t *heart_rate, int8_t *heart_rate_valid);

bool blood_oxygen_reference_estimate(
    const uint32_t *red, const uint32_t *ir, size_t count,
    unsigned int *spo2_percent)
{
    if (spo2_percent == NULL) {
        return false;
    }
    *spo2_percent = 0;
    if (red == NULL || ir == NULL || count != BLOOD_OXYGEN_REFERENCE_SAMPLES) {
        return false;
    }

    /* 白卡纸可能让红外过门槛，因此两路都要检查。 */
    for (size_t i = 0; i + CONTACT_SAMPLES <= count; ++i) {
        if (!heart_rate_has_contact(ir + i, CONTACT_SAMPLES, CONTACT_THRESHOLD) ||
            !heart_rate_has_contact(red + i, CONTACT_SAMPLES, CONTACT_THRESHOLD)) {
            return false;
        }
    }

    uint32_t red_input[BLOOD_OXYGEN_REFERENCE_SAMPLES];
    uint32_t ir_input[BLOOD_OXYGEN_REFERENCE_SAMPLES];
    uint32_t red_min = red[0];
    uint32_t red_max = red[0];
    uint32_t ir_min = ir[0];
    uint32_t ir_max = ir[0];

    for (size_t i = 0; i < count; ++i) {
        if (red[i] >= ADC_MAX || ir[i] >= ADC_MAX) {
            return false;
        }
        if (red[i] < red_min) {
            red_min = red[i];
        }
        if (red[i] > red_max) {
            red_max = red[i];
        }
        if (ir[i] < ir_min) {
            ir_min = ir[i];
        }
        if (ir[i] > ir_max) {
            ir_max = ir[i];
        }

        red_input[i] = red[i];
        ir_input[i] = ir[i];
    }

    /* 限制输入幅度，保护原厂算法中的 32 位定点乘法。 */
    if ((uint64_t)(red_max - red_min) * ir_max > INT32_MAX ||
        (uint64_t)(ir_max - ir_min) * red_max > INT32_MAX) {
        return false;
    }

    int32_t spo2 = 0;
    int32_t reference_bpm = 0;
    int8_t spo2_valid = 0;
    int8_t reference_bpm_valid = 0;
    maxim_heart_rate_and_oxygen_saturation(
        ir_input, (int32_t)count, red_input, &spo2,
        &spo2_valid, &reference_bpm, &reference_bpm_valid);
    if (!spo2_valid || spo2 <= 0 || spo2 > 100) {
        return false;
    }

    *spo2_percent = (unsigned int)spo2;
    return true;
}