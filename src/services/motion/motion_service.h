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

struct motion_wrist_config {
    bool enabled;
    /* 指向屏幕正面的芯片轴，原始三轴读数保持芯片坐标。 */
    enum motion_axis watch_normal;
};

struct motion_snapshot {
    float accel_g[3];
    float gyro_dps[3];
    float pitch_deg;
    float roll_deg;
    uint32_t steps;
    bool ready;
    bool moving;
    bool health_motion;
    bool wrist_raise;
};

enum motion_wrist_phase {
    MOTION_WRIST_WAIT_AWAY,
    MOTION_WRIST_ARMING,
    MOTION_WRIST_ARMED,
    MOTION_WRIST_STARTING,
    MOTION_WRIST_TURNING,
    MOTION_WRIST_IN_VIEW,
    MOTION_WRIST_SETTLING
};

struct motion_service {
    struct motion_snapshot snapshot;
    struct motion_wrist_config wrist;
    float gravity_g[3];
    float gyro_bias_dps[3];
    float step_baseline_g;
    uint64_t last_sample_ms;
    uint64_t moving_until_ms;
    uint64_t health_hold_until_ms;
    unsigned health_motion_samples;
    uint64_t step_pulse_started_ms;
    uint64_t pulse_peak_ms;
    float pulse_peak_g;
    unsigned pulse_samples;
    uint64_t last_step_peak_ms;
    uint64_t last_step_interval_ms;
    unsigned step_sequence;
    uint32_t active_delta_ms;  /* 本帧已确认的步行时长 */
    bool step_pulse_active;
    enum motion_wrist_phase wrist_phase;
    float wrist_start_alignment;
    uint64_t wrist_started_ms;
    uint64_t wrist_settled_since_ms;
    uint64_t wrist_rearm_at_ms;
    uint64_t wrist_pending_until_ms;
};

void motion_service_init(struct motion_service *service, struct motion_wrist_config wrist);
void motion_service_configure_wrist(struct motion_service *service,
                                    struct motion_wrist_config wrist);
float motion_service_wrist_alignment(const struct motion_service *service);
/* 已确认的抬腕独立于最新样本，在有效期内只交付一次。 */
bool motion_service_take_wrist_raise(struct motion_service *service, uint64_t now_ms);
void motion_service_invalidate(struct motion_service *service);
void motion_service_update(struct motion_service *service, const float accel_g[3],
                           const float gyro_dps[3], uint64_t now_ms);
void motion_service_reset_steps(struct motion_service *service);
struct motion_snapshot motion_service_get_snapshot(const struct motion_service *service);

#endif
