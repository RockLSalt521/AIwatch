#define _POSIX_C_SOURCE 200809L

#include "mpu6050_i2c.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum {
    MPU6050_REG_SAMPLE_RATE_DIV = 0x19,
    MPU6050_REG_CONFIG = 0x1A,
    MPU6050_REG_GYRO_CONFIG = 0x1B,
    MPU6050_REG_ACCEL_CONFIG = 0x1C,
    MPU6050_REG_ACCEL_XOUT_H = 0x3B,
    MPU6050_REG_PWR_MGMT_1 = 0x6B,
    MPU6050_REG_WHO_AM_I = 0x75,

    MPU6050_WHO_AM_I_VALUE = 0x68,
    MPU6050_PWR_RESET = 0x80,
    MPU6050_PWR_SLEEP = 0x40,
    MPU6050_CLOCK_PLL_X_GYRO = 0x01,
    MPU6050_DLPF_20_HZ = 0x04,
    MPU6050_SAMPLE_RATE_DIV_50_HZ = 19,
};

static bool transfer(int fd, struct i2c_msg *messages, uint32_t count)
{
    struct i2c_rdwr_ioctl_data request = {
        .msgs = messages,
        .nmsgs = count,
    };
    int result;

    do {
        result = ioctl(fd, I2C_RDWR, &request);
    } while (result < 0 && errno == EINTR);

    if (result == (int)count) {
        return true;
    }
    if (result >= 0) {
        errno = EIO;
    }
    return false;
}

static bool read_registers(int fd, uint8_t address, uint8_t reg,
                           uint8_t *data, uint16_t count)
{
    /* 读寄存器使用一次组合事务，地址只指向 MPU6050。 */
    struct i2c_msg messages[] = {
        { .addr = address, .len = 1, .buf = &reg },
        { .addr = address, .flags = I2C_M_RD, .len = count, .buf = data },
    };
    return transfer(fd, messages, 2);
}

static bool write_register(int fd, uint8_t address, uint8_t reg, uint8_t value)
{
    uint8_t data[] = { reg, value };
    struct i2c_msg message = { .addr = address, .len = sizeof data, .buf = data };
    return transfer(fd, &message, 1);
}

static uint8_t find_address(int fd)
{
    const uint8_t addresses[] = { 0x68, 0x69 };
    int failure = ENODEV;

    for (size_t i = 0; i < sizeof addresses / sizeof addresses[0]; ++i) {
        uint8_t id;
        if (!read_registers(fd, addresses[i], MPU6050_REG_WHO_AM_I, &id, 1)) {
            if (errno != ENXIO && errno != EREMOTEIO) {
                failure = errno;
            }
            continue;
        }
        if (id == MPU6050_WHO_AM_I_VALUE) {
            return addresses[i];
        }
    }

    errno = failure;
    return 0;
}

static bool wait_until_settled(void)
{
    struct timespec remaining = { .tv_nsec = 100000000L };
    while (nanosleep(&remaining, &remaining) < 0) {
        if (errno != EINTR) {
            return false;
        }
    }
    return true;
}

static bool configure(int fd, uint8_t address)
{
    /* 启用低通后内部采样率为 1 kHz，二十分频得到 50 Hz。 */
    return write_register(fd, address, MPU6050_REG_PWR_MGMT_1, MPU6050_PWR_RESET)
        && wait_until_settled()
        && write_register(fd, address, MPU6050_REG_PWR_MGMT_1, MPU6050_CLOCK_PLL_X_GYRO)
        && write_register(fd, address, MPU6050_REG_CONFIG, MPU6050_DLPF_20_HZ)
        && write_register(fd, address, MPU6050_REG_SAMPLE_RATE_DIV, MPU6050_SAMPLE_RATE_DIV_50_HZ)
        && write_register(fd, address, MPU6050_REG_GYRO_CONFIG, 0)
        && write_register(fd, address, MPU6050_REG_ACCEL_CONFIG, 0)
        && wait_until_settled();
}

bool mpu6050_i2c_open(struct mpu6050_i2c *device)
{
    if (device->fd >= 0) {
        return true;
    }

    int fd = open("/dev/i2c-3", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }

    struct mpu6050_i2c candidate = { .fd = fd, .address = find_address(fd) };
    if (candidate.address == 0 || !configure(fd, candidate.address)) {
        mpu6050_i2c_close(&candidate);
        return false;
    }

    *device = candidate;
    return true;
}

/* 传感器以大端二补码输出，先扩展到 int 再恢复符号。 */
static int read_signed_axis(const uint8_t *data)
{
    int value = ((int)data[0] << 8) | data[1];
    return value >= 0x8000 ? value - 0x10000 : value;
}

bool mpu6050_i2c_read(const struct mpu6050_i2c *device,
                      struct mpu6050_sample *sample)
{
    uint8_t data[14];
    if (device->fd < 0) {
        errno = EBADF;
        return false;
    }
    if (!read_registers(device->fd, device->address, MPU6050_REG_ACCEL_XOUT_H,
                        data, sizeof data)) {
        return false;
    }

    /* 依次读取加速度、温度和陀螺仪，温度占用中间两个字节。 */
    for (size_t axis = 0; axis < 3; ++axis) {
        sample->accel_g[axis] = (float)read_signed_axis(&data[2 * axis]) / 16384.0f;
        sample->gyro_dps[axis] = (float)read_signed_axis(&data[8 + 2 * axis]) / 131.0f;
    }
    return true;
}

void mpu6050_i2c_close(struct mpu6050_i2c *device)
{
    if (device->fd < 0) {
        return;
    }

    int saved_error = errno;
    if (device->address != 0) {
        (void)write_register(device->fd, device->address,
                             MPU6050_REG_PWR_MGMT_1, MPU6050_PWR_SLEEP);
    }
    (void)close(device->fd);
    *device = (struct mpu6050_i2c){ .fd = -1 };
    errno = saved_error;
}
