#include "motion_service.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

enum {
    MOTION_MAX_SAMPLE_GAP_MS = 250,
    MOTION_HOLD_MS = 450,
    STEP_MIN_PULSE_MS = 40,
    STEP_MAX_PULSE_MS = 380,
    STEP_MIN_INTERVAL_MS = 270,
    STEP_MAX_INTERVAL_MS = 1200,
    STEP_CONFIRMATION_COUNT = 3,
    WRIST_MAX_TURN_MS = 1000,
    WRIST_SETTLE_MS = 160,
    WRIST_COOLDOWN_MS = 1500
};

static const float radians_to_degrees = 57.2957795f;
static const float step_peak_g = 0.13f;
static const float step_release_g = 0.04f;

static float magnitude(const float values[3])
{
    return sqrtf(values[0] * values[0] +
                 values[1] * values[1] +
                 values[2] * values[2]);
}

static void update_tilt(struct motion_service *service)
{
    const float *gravity = service->gravity_g;

    service->snapshot.pitch_deg =
        atan2f(-gravity[0], hypotf(gravity[1], gravity[2])) * radians_to_degrees;
    service->snapshot.roll_deg =
        atan2f(gravity[1], gravity[2]) * radians_to_degrees;
}

static void add_steps(struct motion_service *service, unsigned count)
{
    if (UINT32_MAX - service->snapshot.steps < count) {
        service->snapshot.steps = UINT32_MAX;
        return;
    }
    service->snapshot.steps += count;
}

static void update_steps(struct motion_service *service, float step_signal_g,
                         uint64_t now_ms)
{
    if (!service->step_pulse_active) {
        if (step_signal_g >= step_peak_g) {
            service->step_pulse_active = true;
            service->step_pulse_started_ms = now_ms;
        }
        return;
    }
    if (step_signal_g > step_release_g) {
        return;
    }

    service->step_pulse_active = false;
    const uint64_t pulse_ms = now_ms - service->step_pulse_started_ms;
    if (pulse_ms < STEP_MIN_PULSE_MS || pulse_ms > STEP_MAX_PULSE_MS) {
        return;
    }

    const uint64_t interval_ms = now_ms - service->last_step_peak_ms;
    if (service->step_sequence > 0 && interval_ms < STEP_MIN_INTERVAL_MS) {
        return;
    }

    service->last_step_peak_ms = now_ms;
    /* 连续三个节奏合理的峰才确认起步，减少单次挥动误计。 */
    if (service->step_sequence == 0 || interval_ms > STEP_MAX_INTERVAL_MS) {
        service->step_sequence = 1;
    } else if (service->step_sequence < STEP_CONFIRMATION_COUNT) {
        ++service->step_sequence;
        if (service->step_sequence == STEP_CONFIRMATION_COUNT) {
            add_steps(service, STEP_CONFIRMATION_COUNT);
        }
    } else {
        add_steps(service, 1);
    }
}

static float watch_up_alignment(const struct motion_service *service)
{
    const float *gravity = service->gravity_g;
    const float gravity_length = magnitude(gravity);
    if (gravity_length < 0.1f) {
        return 0.0f;
    }

    switch (service->watch_normal) {
    case MOTION_AXIS_POS_X:
        return gravity[0] / gravity_length;
    case MOTION_AXIS_NEG_X:
        return -gravity[0] / gravity_length;
    case MOTION_AXIS_POS_Y:
        return gravity[1] / gravity_length;
    case MOTION_AXIS_NEG_Y:
        return -gravity[1] / gravity_length;
    case MOTION_AXIS_NEG_Z:
        return -gravity[2] / gravity_length;
    case MOTION_AXIS_POS_Z:
    default:
        return gravity[2] / gravity_length;
    }
}

static bool detect_wrist_raise(struct motion_service *service, float turn_dps,
                               float accel_length_g, uint64_t now_ms)
{
    const float alignment = watch_up_alignment(service);
    const bool facing_away = alignment <= 0.30f;
    const bool in_view = alignment >= 0.65f;

    /* 先离开可读姿态，再检测抬腕转动和停稳。 */
    switch (service->wrist_phase) {
    case MOTION_WRIST_WAIT_AWAY:
        if (now_ms >= service->wrist_rearm_at_ms && facing_away && turn_dps <= 25.0f) {
            service->wrist_phase = MOTION_WRIST_ARMED;
        }
        return false;
    case MOTION_WRIST_ARMED:
        if (in_view) {
            service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
        } else if (turn_dps >= 45.0f) {
            service->wrist_started_ms = now_ms;
            service->wrist_phase = MOTION_WRIST_TURNING;
        }
        return false;
    case MOTION_WRIST_TURNING:
    case MOTION_WRIST_SETTLING:
        break;
    }

    if (now_ms - service->wrist_started_ms > WRIST_MAX_TURN_MS) {
        service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
        return false;
    }

    const bool settled = in_view && turn_dps <= 25.0f &&
                         fabsf(accel_length_g - 1.0f) <= 0.18f;
    if (!settled) {
        service->wrist_phase = MOTION_WRIST_TURNING;
        return false;
    }
    if (service->wrist_phase == MOTION_WRIST_TURNING) {
        service->wrist_settled_since_ms = now_ms;
        service->wrist_phase = MOTION_WRIST_SETTLING;
        return false;
    }
    if (now_ms - service->wrist_settled_since_ms < WRIST_SETTLE_MS) {
        return false;
    }

    service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
    service->wrist_rearm_at_ms = now_ms + WRIST_COOLDOWN_MS;
    return true;
}

static void start_sample_window(struct motion_service *service, const float accel_g[3],
                                const float gyro_dps[3], uint64_t now_ms)
{
    /* 首帧和采样断点只重新建立基线，保留已经确认的步数。 */
    memcpy(service->gravity_g, accel_g, sizeof service->gravity_g);
    service->snapshot.ready = true;
    service->snapshot.moving = false;
    service->moving_until_ms = 0;
    service->last_sample_ms = now_ms;
    service->step_baseline_g = magnitude(accel_g);
    service->step_pulse_active = false;
    service->step_sequence = 0;
    service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
    service->wrist_rearm_at_ms = now_ms;

    for (size_t axis = 0; axis < 3; ++axis) {
        service->snapshot.gyro_dps[axis] = gyro_dps[axis] - service->gyro_bias_dps[axis];
    }
    update_tilt(service);
}

void motion_service_init(struct motion_service *service, enum motion_axis watch_normal)
{
    *service = (struct motion_service){ .watch_normal = watch_normal };
}

void motion_service_update(struct motion_service *service, const float accel_g[3],
                           const float gyro_dps[3], uint64_t now_ms)
{
    service->snapshot.wrist_raise = false;
    for (size_t axis = 0; axis < 3; ++axis) {
        if (!isfinite(accel_g[axis]) || !isfinite(gyro_dps[axis])) {
            service->snapshot.ready = false;
            service->snapshot.moving = false;
            return;
        }
    }
    memcpy(service->snapshot.accel_g, accel_g, sizeof service->snapshot.accel_g);

    const uint64_t gap_ms = now_ms - service->last_sample_ms;
    if (!service->snapshot.ready || gap_ms > MOTION_MAX_SAMPLE_GAP_MS) {
        start_sample_window(service, accel_g, gyro_dps, now_ms);
        return;
    }
    if (gap_ms == 0) {
        return;
    }
    service->last_sample_ms = now_ms;

    const float elapsed_s = (float)gap_ms * 0.001f;
    const float gravity_alpha = elapsed_s / (0.20f + elapsed_s);
    float acceleration_change_g[3];
    for (size_t axis = 0; axis < 3; ++axis) {
        service->gravity_g[axis] += gravity_alpha * (accel_g[axis] - service->gravity_g[axis]);
        acceleration_change_g[axis] = accel_g[axis] - service->gravity_g[axis];
        service->snapshot.gyro_dps[axis] = gyro_dps[axis] - service->gyro_bias_dps[axis];
    }
    update_tilt(service);

    const float accel_length_g = magnitude(accel_g);
    const float acceleration_change = magnitude(acceleration_change_g);
    const float turn_dps = magnitude(service->snapshot.gyro_dps);

    /* 接近静止时缓慢修正陀螺仪零偏。 */
    if (turn_dps < 5.0f && acceleration_change < 0.04f &&
        fabsf(accel_length_g - 1.0f) < 0.08f) {
        const float bias_alpha = elapsed_s / (3.0f + elapsed_s);
        for (size_t axis = 0; axis < 3; ++axis) {
            service->gyro_bias_dps[axis] += bias_alpha * service->snapshot.gyro_dps[axis];
        }
    }

    if (turn_dps >= 28.0f || acceleration_change >= 0.15f) {
        service->moving_until_ms = now_ms + MOTION_HOLD_MS;
    }
    service->snapshot.moving = now_ms < service->moving_until_ms;

    const float step_alpha = elapsed_s / (0.65f + elapsed_s);
    service->step_baseline_g += step_alpha * (accel_length_g - service->step_baseline_g);
    update_steps(service, accel_length_g - service->step_baseline_g, now_ms);
    service->snapshot.wrist_raise = detect_wrist_raise(service, turn_dps, accel_length_g, now_ms);
}

void motion_service_reset_steps(struct motion_service *service)
{
    service->snapshot.steps = 0;
    service->step_sequence = 0;
    service->step_pulse_active = false;
}

struct motion_snapshot motion_service_get_snapshot(const struct motion_service *service)
{
    return service->snapshot;
}
