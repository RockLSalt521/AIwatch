#define _POSIX_C_SOURCE 200809L

#include "motion_monitor.h"
#include "data_manager.h"
#include "drivers/mpu6050/mpu6050_i2c.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    SAMPLE_INTERVAL_MS = 20,
    MAX_SNAPSHOT_AGE_MS = 300,
    REOPEN_INTERVAL_MS = 1000,
    MAX_READ_FAILURES = 3,
};

static uint64_t motion_now_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static void publish_sample(struct motion_monitor *monitor,
                           const struct mpu6050_sample *sample)
{
    /* I2C 读写在锁外完成，配置、清零和样本更新共用一把锁。 */
    pthread_mutex_lock(&monitor->mutex);
    const uint32_t before = monitor->service.snapshot.steps;
    if (sample == NULL) {
        motion_service_invalidate(&monitor->service);
        monitor->wrist_pending_until_ms = 0;
    } else {
        const uint64_t now = motion_now_ms();
        motion_service_update(&monitor->service, sample->accel_g, sample->gyro_dps, now);
        if (!monitor->service.snapshot.ready) {
            monitor->wrist_pending_until_ms = 0;
        } else if (monitor->service.snapshot.wrist_raise) {
            /* 主循环约每 100 ms 读取一次，过期事件不补触发。 */
            monitor->wrist_pending_until_ms = now + MAX_SNAPSHOT_AGE_MS;
        }
    }
    const uint32_t after = monitor->service.snapshot.steps;
    const uint32_t active_ms = monitor->service.active_delta_ms;
    pthread_mutex_unlock(&monitor->mutex);

    /* 按增量记入今日步数。保留起步回补，手动清零只影响本次会话。 */
    if (after > before) {
        data_manager_steps(monitor->storage, after - before, active_ms);
    }
}

static void *sample_motion(void *context)
{
    struct motion_monitor *monitor = context;
    struct mpu6050_i2c device = { .fd = -1 };

    uint64_t retry_at = 0;
    int last_open_error = 0;
    unsigned read_failures = 0;
    const struct timespec pause = { .tv_nsec = SAMPLE_INTERVAL_MS * 1000000L };

    while (!atomic_load(&monitor->stop_requested)) {
        if (device.fd < 0 && motion_now_ms() >= retry_at) {
            if (mpu6050_i2c_open(&device)) {
                fprintf(stderr, "Motion: MPU6050 on i2c-3 at 0x%02x\n",
                        (unsigned)device.address);
                read_failures = 0;
                last_open_error = 0;
            } else {
                const int error = errno;
                atomic_store(&monitor->io_error, true);
                if (error != last_open_error) {
                    fprintf(stderr, "Motion: could not open MPU6050: %s\n",
                            strerror(error));
                    last_open_error = error;
                }
                retry_at = motion_now_ms() + REOPEN_INTERVAL_MS;
            }
        }

        if (device.fd >= 0) {
            struct mpu6050_sample sample;
            if (mpu6050_i2c_read(&device, &sample)) {
                read_failures = 0;
                publish_sample(monitor, &sample);
                if (atomic_load(&monitor->io_error)) {
                    atomic_store(&monitor->io_error, false);
                }
            } else {
                const int error = errno;
                atomic_store(&monitor->io_error, true);
                publish_sample(monitor, NULL);
                if (++read_failures >= MAX_READ_FAILURES) {
                    fprintf(stderr, "Motion: sensor read failed: %s\n", strerror(error));
                    mpu6050_i2c_close(&device);
                    retry_at = motion_now_ms() + REOPEN_INTERVAL_MS;
                }
            }
        }

        nanosleep(&pause, NULL);
    }

    mpu6050_i2c_close(&device);
    return NULL;
}

int motion_monitor_start(struct motion_monitor *monitor,
                         struct motion_wrist_config wrist)
{
    int status = pthread_mutex_init(&monitor->mutex, NULL);
    if (status != 0) {
        return status;
    }

    motion_service_init(&monitor->service, wrist);
    monitor->wrist_pending_until_ms = 0;
    atomic_init(&monitor->stop_requested, false);
    atomic_init(&monitor->io_error, false);
    status = pthread_create(&monitor->thread, NULL, sample_motion, monitor);
    if (status != 0) {
        pthread_mutex_destroy(&monitor->mutex);
        return status;
    }

    monitor->started = true;
    return 0;
}

void motion_monitor_stop(struct motion_monitor *monitor)
{
    if (!monitor->started) {
        return;
    }

    atomic_store(&monitor->stop_requested, true);
    pthread_join(monitor->thread, NULL);
    pthread_mutex_destroy(&monitor->mutex);
    monitor->started = false;
}

bool motion_monitor_read(struct motion_monitor *monitor, struct motion_snapshot *snapshot)
{
    if (!monitor->started) {
        return false;
    }

    pthread_mutex_lock(&monitor->mutex);
    const uint64_t now = motion_now_ms();
    const bool available = monitor->service.snapshot.ready &&
        now - monitor->service.last_sample_ms <= MAX_SNAPSHOT_AGE_MS;
    if (available) {
        *snapshot = motion_service_get_snapshot(&monitor->service);
        snapshot->wrist_raise = now < monitor->wrist_pending_until_ms;
    }
    monitor->wrist_pending_until_ms = 0;
    pthread_mutex_unlock(&monitor->mutex);
    return available;
}

bool motion_monitor_configure_wrist(struct motion_monitor *monitor,
                                    struct motion_wrist_config wrist)
{
    if (!monitor->started) {
        return false;
    }

    pthread_mutex_lock(&monitor->mutex);
    motion_service_configure_wrist(&monitor->service, wrist);
    monitor->wrist_pending_until_ms = 0;
    pthread_mutex_unlock(&monitor->mutex);
    return true;
}

void motion_monitor_reset_steps(struct motion_monitor *monitor)
{
    if (monitor->started) {
        pthread_mutex_lock(&monitor->mutex);
        motion_service_reset_steps(&monitor->service);
        pthread_mutex_unlock(&monitor->mutex);
    }
}
