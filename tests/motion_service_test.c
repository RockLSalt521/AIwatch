/* 仅向运动服务输入合成样本，不访问 I2C、显示屏或正式服务。 */
#include "services/motion/motion_service.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static struct motion_service motion;
static uint64_t now_ms;
static unsigned raises;
static uint64_t active_ms;

static void start(enum motion_axis axis, bool enabled)
{
    now_ms = 0;
    raises = 0;
    active_ms = 0;
    motion_service_init(&motion, (struct motion_wrist_config){
        .enabled = enabled, .watch_normal = axis,
    });
}

static void sample(const float accel[3], const float gyro[3])
{
    now_ms += 20;
    motion_service_update(&motion, accel, gyro, now_ms);
    active_ms += motion.active_delta_ms;
    if (motion_service_get_snapshot(&motion).wrist_raise) {
        ++raises;
    }
}

static void hold(unsigned frames, float z, float speed)
{
    const float accel[] = {0, 0, z};
    const float gyro[] = {speed, 0, 0};
    for (unsigned i = 0; i < frames; ++i) {
        sample(accel, gyro);
    }
}

static void pulse(unsigned width, unsigned period)
{
    hold(width, 1.35f, 0);
    hold(period - width, 1, 0);
}

static void test_steps(void)
{
    start(MOTION_AXIS_POS_Z, true);
    hold(15000, 1, 0);
    for (unsigned i = 0; i < 8; ++i) {
        pulse(1, 25);
    }
    assert(motion.snapshot.steps == 0 && raises == 0 && active_ms == 0);

    /* 峰间距固定，交替改变脉冲宽度，第三峰确认后补记前两步。 */
    for (unsigned i = 1; i <= 100; ++i) {
        pulse(i % 2 ? 3 : 13, 25);
        assert(motion.snapshot.steps == (i < 3 ? 0 : i));
        assert(active_ms == (i < 3 ? 0 : (i - 1) * 500u));
    }
    motion_service_configure_wrist(&motion, (struct motion_wrist_config){
        .enabled = false, .watch_normal = MOTION_AXIS_NEG_Z,
    });
    pulse(3, 25);
    assert(motion.snapshot.steps == 101 && active_ms == 50000);
    motion_service_reset_steps(&motion);
    assert(motion.snapshot.steps == 0);

    /* 前两个间隔为 300 ms、1000 ms，不能当成连续三步。 */
    pulse(3, 15);
    pulse(3, 50);
    pulse(3, 50);
    assert(motion.snapshot.steps == 0);
    pulse(3, 25);
    assert(motion.snapshot.steps == 3 && active_ms == 52000);
    motion_service_invalidate(&motion);
    assert(!motion.snapshot.ready);
    hold(10, 1, 0);
    pulse(3, 25);
    pulse(3, 25);
    now_ms += 200;
    hold(10, 1, 0);
    pulse(3, 25);
    assert(motion.snapshot.steps == 3 && active_ms == 52000);
    hold(150, 1, 0);
    assert(active_ms == 52000);
}

static void test_hint(void)
{
    start(MOTION_AXIS_POS_Z, false);
    hold(10, 1, 0);
    hold(1, 1, 50);
    assert(motion.snapshot.moving && !motion.snapshot.health_motion);
    hold(5, 1, 0);
    hold(3, 1, 50);
    assert(motion.snapshot.health_motion);
    hold(40, 1, 20);
    assert(motion.snapshot.health_motion);
    hold(35, 1, 0);
    assert(!motion.snapshot.health_motion);
    hold(4, 1, 50);
    hold(1, NAN, 0);
    assert(!motion.snapshot.ready && !motion.snapshot.health_motion);
    hold(1, 1, 0);
    assert(motion.snapshot.ready && !motion.snapshot.health_motion);
}

/* 从侧向匀速转到屏幕朝上，覆盖不同安装方向。 */
static void raise_watch(enum motion_axis axis, unsigned frames, bool gap)
{
    const unsigned normal = (unsigned)axis / 2;
    const float sign = (unsigned)axis % 2 ? -1.0f : 1.0f;
    float accel[3] = {0};
    float gyro[3] = {0};
    accel[(normal + 1) % 3] = 1;
    for (unsigned i = 0; i < 25; ++i) {
        sample(accel, gyro);
    }

    gyro[(normal + 2) % 3] = sign * 4500.0f / frames;
    for (unsigned i = 1; i <= frames; ++i) {
        const float angle = 1.57079633f * i / frames;
        accel[normal] = sign * sinf(angle);
        accel[(normal + 1) % 3] = cosf(angle);
        sample(accel, gyro);
    }
    if (gap) {
        now_ms += 200;
    }
    gyro[(normal + 2) % 3] = 0;
    for (unsigned i = 0; i < 100; ++i) {
        sample(accel, gyro);
    }
}

static void test_wrist(void)
{
    for (int axis = MOTION_AXIS_POS_X; axis <= MOTION_AXIS_NEG_Z; ++axis) {
        start((enum motion_axis)axis, true);
        raise_watch((enum motion_axis)axis, 20, false);
        assert(raises == 1);
    }

    start(MOTION_AXIS_POS_Z, true);
    raise_watch(MOTION_AXIS_POS_Z, 65, false); /* 转动 1.3 秒，再停稳。 */
    assert(raises == 1);
    start(MOTION_AXIS_POS_Z, true);
    raise_watch(MOTION_AXIS_POS_Z, 20, true);
    assert(raises == 0);
    start(MOTION_AXIS_NEG_Z, true);
    raise_watch(MOTION_AXIS_POS_Z, 20, false);
    assert(raises == 0);
    start(MOTION_AXIS_POS_Z, false);
    raise_watch(MOTION_AXIS_POS_Z, 20, false);
    assert(raises == 0);
    motion_service_configure_wrist(&motion, (struct motion_wrist_config){
        .enabled = true, .watch_normal = MOTION_AXIS_POS_Z,
    });
    raise_watch(MOTION_AXIS_POS_Z, 20, false);
    assert(raises == 1);
}

int main(void)
{
    test_steps();
    test_hint();
    test_wrist();
    puts("[PASS] Motion service: steps, Health hint, wrist wake");
    return 0;
}
