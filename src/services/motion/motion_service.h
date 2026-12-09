#ifndef AIWATCH_MOTION_SERVICE_H
#define AIWATCH_MOTION_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

enum motion_axis {
    MOTION_AXIS_POS_X,
    MOTION_AXIS_NEG_X,
    MOTION_AXIS_POS_Y,
    MOTION_AXIS_NEG_Y,
    MOTION_AXIS_POS_Z,
    MOTION_AXIS_NEG_Z
};

struct motion_snapshot {
    float accel_g[3];
    float gyro_dps[3];
    float pitch_deg;
    float roll_deg;
    uint32_t steps;
    bool ready;
    bool moving;
    bool wrist_raise;
};

enum motion_wrist_phase {
    MOTION_WRIST_WAIT_AWAY,
    MOTION_WRIST_ARMED,
    MOTION_WRIST_TURNING,
    MOTION_WRIST_SETTLING
};

struct motion_service {
    struct motion_snapshot snapshot;
    enum motion_axis watch_normal;
    float gravity_g[3];
    float gyro_bias_dps[3];
    float step_baseline_g;
    uint64_t last_sample_ms;
    uint64_t moving_until_ms;
    uint64_t step_pulse_started_ms;
    uint64_t last_step_peak_ms;
    unsigned step_sequence;
    bool step_pulse_active;
    enum motion_wrist_phase wrist_phase;
    uint64_t wrist_started_ms;
    uint64_t wrist_settled_since_ms;
    uint64_t wrist_rearm_at_ms;
};

void motion_service_init(struct motion_service *service, enum motion_axis watch_normal);
void motion_service_update(struct motion_service *service, const float accel_g[3],
                           const float gyro_dps[3], uint64_t now_ms);
void motion_service_reset_steps(struct motion_service *service);
struct motion_snapshot motion_service_get_snapshot(const struct motion_service *service);

#endif
