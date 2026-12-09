#define _POSIX_C_SOURCE 200809L

#include "motion_monitor.h"
#include "drivers/mpu6050/mpu6050_i2c.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    SAMPLE_INTERVAL_MS = 20,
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

static void publish_snapshot(struct motion_monitor *monitor,
                             const struct motion_snapshot *snapshot)
{
    pthread_mutex_lock(&monitor->mutex);
    monitor->available = snapshot != NULL;
    if (snapshot != NULL) {
        monitor->snapshot = *snapshot;
        /* 合并瞬时抬腕事件，等主循环读取后再清除。 */
        monitor->wrist_pending = monitor->wrist_pending || snapshot->wrist_raise;
    } else {
        monitor->wrist_pending = false;
    }
    pthread_mutex_unlock(&monitor->mutex);
}

static bool take_reset_request(struct motion_monitor *monitor)
{
    pthread_mutex_lock(&monitor->mutex);
    const bool requested = monitor->reset_requested;
    monitor->reset_requested = false;
    pthread_mutex_unlock(&monitor->mutex);
    return requested;
}

static void *sample_motion(void *context)
{
    struct motion_monitor *monitor = context;
    struct mpu6050_i2c device = { .fd = -1 };
    struct motion_service motion;

    /* 芯片 +Z 与屏幕正面同向。安装翻面时改为 MOTION_AXIS_NEG_Z。 */
    motion_service_init(&motion, MOTION_AXIS_POS_Z);

    uint64_t retry_at = 0;
    int last_open_error = 0;
    unsigned read_failures = 0;
    const struct timespec pause = { .tv_nsec = SAMPLE_INTERVAL_MS * 1000000L };

    while (!atomic_load(&monitor->stop_requested)) {
        if (take_reset_request(monitor)) {
            motion_service_reset_steps(&motion);
        }

        if (device.fd < 0 && motion_now_ms() >= retry_at) {
            if (mpu6050_i2c_open(&device)) {
                fprintf(stderr, "Motion: MPU6050 on i2c-3 at 0x%02x\n",
                        (unsigned)device.address);
                read_failures = 0;
                last_open_error = 0;
            } else {
                const int error = errno;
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
                motion_service_update(&motion, sample.accel_g, sample.gyro_dps,
                                      motion_now_ms());
                const struct motion_snapshot snapshot = motion_service_get_snapshot(&motion);
                publish_snapshot(monitor, &snapshot);
            } else {
                const int error = errno;
                publish_snapshot(monitor, NULL);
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

int motion_monitor_start(struct motion_monitor *monitor)
{
    int status = pthread_mutex_init(&monitor->mutex, NULL);
    if (status != 0) {
        return status;
    }

    atomic_init(&monitor->stop_requested, false);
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
    const bool available = monitor->available;
    if (available) {
        *snapshot = monitor->snapshot;
        snapshot->wrist_raise = monitor->wrist_pending;
    }
    monitor->wrist_pending = false;
    pthread_mutex_unlock(&monitor->mutex);
    return available;
}

void motion_monitor_reset_steps(struct motion_monitor *monitor)
{
    if (monitor->started) {
        pthread_mutex_lock(&monitor->mutex);
        monitor->reset_requested = true;
        pthread_mutex_unlock(&monitor->mutex);
    }
}
