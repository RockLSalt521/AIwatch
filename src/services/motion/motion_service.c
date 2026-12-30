#include "motion_service.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

enum {
    MOTION_MAX_SAMPLE_GAP_MS = 100,
    HEALTH_CONFIRM_SAMPLES = 3,
    HEALTH_HOLD_MS = 600,
    MOTION_HOLD_MS = 450,
    STEP_MIN_PULSE_MS = 40,
    STEP_MAX_PULSE_MS = 380,
    STEP_MIN_INTERVAL_MS = 270,
    STEP_MAX_INTERVAL_MS = 1200,
    STEP_CONFIRMATION_COUNT = 3,
    STEP_INTERVAL_RATIO_PERCENT = 165,
    WRIST_AWAY_MS = 100,
    WRIST_PROGRESS_MS = 1350,
    WRIST_MAX_TURN_MS = 2600,
    WRIST_MAX_VIEW_MS = 1800,
    WRIST_SETTLE_MS = 160,
    WRIST_EVENT_MS = 300,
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

/* 用两个相邻峰值的时间差判断步频，波形回落快慢不影响步间隔。 */
static void accept_peak(struct motion_service *service, uint64_t peak_ms)
{
    const uint64_t interval = peak_ms - service->last_step_peak_ms;
    if (service->step_sequence != 0 && interval < STEP_MIN_INTERVAL_MS) {
        return;
    }
    service->last_step_peak_ms = peak_ms;

    if (service->step_sequence == 0 || interval > STEP_MAX_INTERVAL_MS) {
        service->step_sequence = 1;
    } else if (service->step_sequence == 1) {
        service->step_sequence = 2;
    } else if (service->step_sequence < STEP_CONFIRMATION_COUNT) {
        /* 起步节奏差异过大时保留最近两峰，避免把单次晃动算进来。 */
        const uint64_t previous = service->last_step_interval_ms;
        const uint64_t longer = interval > previous ? interval : previous;
        const uint64_t shorter = interval < previous ? interval : previous;
        if (longer * 100 <= shorter * STEP_INTERVAL_RATIO_PERCENT) {
            service->step_sequence = STEP_CONFIRMATION_COUNT;
            /* 起步确认后回补两个有效间隔，不计静止或采样中断的时间。 */
            add_steps(service, STEP_CONFIRMATION_COUNT);
            service->active_delta_ms = (uint32_t)(previous + interval);
        }
    } else {
        add_steps(service, 1);
        service->active_delta_ms = (uint32_t)interval;
    }
    service->last_step_interval_ms = interval;
}

static void update_steps(struct motion_service *service, float step_signal_g,
                         uint64_t now_ms)
{
    if (!service->step_pulse_active) {
        if (step_signal_g >= step_peak_g) {
            service->step_pulse_active = true;
            service->step_pulse_started_ms = now_ms;
            service->pulse_peak_ms = now_ms;
            service->pulse_peak_g = step_signal_g;
            service->pulse_samples = 1;
        }
        return;
    }
    if (step_signal_g > step_release_g) {
        ++service->pulse_samples;
        if (step_signal_g > service->pulse_peak_g) {
            service->pulse_peak_g = step_signal_g;
            service->pulse_peak_ms = now_ms;
        }
        return;
    }

    service->step_pulse_active = false;
    const uint64_t width_ms = now_ms - service->step_pulse_started_ms;
    if (service->pulse_samples >= 2 &&
        width_ms >= STEP_MIN_PULSE_MS && width_ms <= STEP_MAX_PULSE_MS) {
        accept_peak(service, service->pulse_peak_ms);
    }
}

float motion_service_wrist_alignment(const struct motion_service *service)
{
    const float *gravity = service->gravity_g;
    const float gravity_length = magnitude(gravity);
    if (gravity_length < 0.1f) {
        return 0.0f;
    }

    switch (service->wrist.watch_normal) {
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
    if (!service->wrist.enabled || now_ms < service->wrist_rearm_at_ms) {
        return false;
    }

    const float alignment = motion_service_wrist_alignment(service);
    const bool stable_g = fabsf(accel_length_g - 1.0f) <= 0.18f;
    const bool away = alignment <= 0.35f && stable_g && turn_dps <= 35.0f;
    const bool in_view = alignment >= 0.65f;
    const bool turning = turn_dps >= 38.0f;
    const bool settled = in_view && stable_g && turn_dps <= 25.0f;

    /* 持续放下后才允许触发，转动至少连续两帧，过滤单点尖峰。 */
    switch (service->wrist_phase) {
    case MOTION_WRIST_WAIT_AWAY:
        if (away) {
            service->wrist_started_ms = now_ms;
            service->wrist_phase = MOTION_WRIST_ARMING;
        }
        return false;
    case MOTION_WRIST_ARMING:
        if (!away) {
            service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
        } else if (now_ms - service->wrist_started_ms >= WRIST_AWAY_MS) {
            service->wrist_phase = MOTION_WRIST_ARMED;
        }
        return false;
    case MOTION_WRIST_ARMED:
        if (in_view) {
            service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
        } else if (turning) {
            service->wrist_start_alignment = alignment;
            service->wrist_started_ms = now_ms;
            service->wrist_phase = MOTION_WRIST_STARTING;
        }
        return false;
    case MOTION_WRIST_STARTING:
        service->wrist_phase = turning ? MOTION_WRIST_TURNING : MOTION_WRIST_ARMED;
        return false;
    case MOTION_WRIST_TURNING: {
        /* 角速度也包含绕屏幕法线的转动。仅向正面翻转的动作可以继续。 */
        const uint64_t elapsed = now_ms - service->wrist_started_ms;
        if (elapsed > WRIST_MAX_TURN_MS ||
            (!in_view && elapsed >= WRIST_PROGRESS_MS &&
             alignment < service->wrist_start_alignment + 0.10f)) {
            service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
            return false;
        }
        if (!in_view) return false;

        /* 第一次转到可视角度才开始计算停稳时限，后续抖动不能延长它。 */
        service->wrist_started_ms = now_ms;
        service->wrist_phase = MOTION_WRIST_IN_VIEW;
        break;
    }
    case MOTION_WRIST_IN_VIEW:
    case MOTION_WRIST_SETTLING:
        break;
    }

    if (alignment < 0.50f || now_ms - service->wrist_started_ms > WRIST_MAX_VIEW_MS) {
        service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
    } else if (!settled) {
        service->wrist_phase = MOTION_WRIST_IN_VIEW;
    } else if (service->wrist_phase != MOTION_WRIST_SETTLING) {
        service->wrist_settled_since_ms = now_ms;
        service->wrist_phase = MOTION_WRIST_SETTLING;
    } else if (now_ms - service->wrist_settled_since_ms >= WRIST_SETTLE_MS) {
        service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
        service->wrist_rearm_at_ms = now_ms + WRIST_COOLDOWN_MS;
        return true;
    }
    return false;
}

static void start_sample_window(struct motion_service *service, const float accel_g[3],
                                const float gyro_dps[3], uint64_t now_ms)
{
    /* 首帧和采样断点只重新建立基线，保留已经确认的步数。 */
    memcpy(service->gravity_g, accel_g, sizeof service->gravity_g);
    service->snapshot.ready = true;
    service->snapshot.moving = false;
    service->moving_until_ms = 0;
    service->snapshot.health_motion = false;
    service->health_hold_until_ms = 0;
    service->health_motion_samples = 0;
    service->last_sample_ms = now_ms;
    service->step_baseline_g = magnitude(accel_g);
    service->step_pulse_active = false;
    service->step_sequence = 0;
    service->wrist_phase = MOTION_WRIST_WAIT_AWAY;

    for (size_t axis = 0; axis < 3; ++axis) {
        service->snapshot.gyro_dps[axis] = gyro_dps[axis] - service->gyro_bias_dps[axis];
    }
    update_tilt(service);
}

static void update_motion_flags(struct motion_service *service, float turn_dps,
                                float acceleration_change, uint64_t now_ms)
{
    const bool moving = turn_dps >= 28.0f || acceleration_change >= 0.15f;
    if (moving) {
        service->moving_until_ms = now_ms + MOTION_HOLD_MS;
    }
    service->snapshot.moving = now_ms < service->moving_until_ms;

    /* Health 连续多帧晃动才提示，轻微余振期间保持提示，避免闪烁。 */
    const bool lingering = service->snapshot.health_motion &&
                           (turn_dps >= 18.0f || acceleration_change >= 0.09f);
    if (moving || lingering) {
        if (service->health_motion_samples < HEALTH_CONFIRM_SAMPLES) {
            ++service->health_motion_samples;
        }
        if (service->health_motion_samples >= HEALTH_CONFIRM_SAMPLES) {
            service->health_hold_until_ms = now_ms + HEALTH_HOLD_MS;
        }
    } else {
        service->health_motion_samples = 0;
    }
    service->snapshot.health_motion = now_ms < service->health_hold_until_ms;
}

void motion_service_configure_wrist(struct motion_service *service,
                                    struct motion_wrist_config wrist)
{
    if ((unsigned)wrist.watch_normal > MOTION_AXIS_NEG_Z) {
        wrist.watch_normal = MOTION_AXIS_POS_Z;
    }
    /* 修改安装方向或开关时放弃当前手势，保留步数和零偏。 */
    service->wrist = wrist;
    service->wrist_pending_until_ms = 0;
    service->wrist_phase = MOTION_WRIST_WAIT_AWAY;
    service->snapshot.wrist_raise = false;
}

void motion_service_init(struct motion_service *service, struct motion_wrist_config wrist)
{
    *service = (struct motion_service){0};
    motion_service_configure_wrist(service, wrist);
}

void motion_service_invalidate(struct motion_service *service)
{
    /* 恢复首帧重新建立基线。已经确认的事件仍可在原有效期内取走。 */
    service->snapshot.ready = false;
    service->snapshot.moving = false;
    service->snapshot.health_motion = false;
    service->snapshot.wrist_raise = false;
}

void motion_service_update(struct motion_service *service, const float accel_g[3],
                           const float gyro_dps[3], uint64_t now_ms)
{
    service->active_delta_ms = 0;
    service->snapshot.wrist_raise = false;
    for (size_t axis = 0; axis < 3; ++axis) {
        if (!isfinite(accel_g[axis]) || !isfinite(gyro_dps[axis])) {
            motion_service_invalidate(service);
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

    update_motion_flags(service, turn_dps, acceleration_change, now_ms);

    const float step_alpha = elapsed_s / (0.65f + elapsed_s);
    service->step_baseline_g += step_alpha * (accel_length_g - service->step_baseline_g);
    update_steps(service, accel_length_g - service->step_baseline_g, now_ms);
    service->snapshot.wrist_raise = detect_wrist_raise(service, turn_dps, accel_length_g, now_ms);
    if (service->snapshot.wrist_raise) {
        service->wrist_pending_until_ms = now_ms + WRIST_EVENT_MS;
    }
}

bool motion_service_take_wrist_raise(struct motion_service *service, uint64_t now_ms)
{
    const bool pending = now_ms < service->wrist_pending_until_ms;
    service->wrist_pending_until_ms = 0;
    return pending;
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
