#ifndef AIWATCH_MPU6050_I2C_H
#define AIWATCH_MPU6050_I2C_H

#include <stdbool.h>
#include <stdint.h>

struct mpu6050_i2c {
    int fd;
    uint8_t address;
};

struct mpu6050_sample {
    float accel_g[3];
    float gyro_dps[3];
};

/* 从 {.fd = -1} 开始使用。同一个设备句柄由同一线程持有。 */
bool mpu6050_i2c_open(struct mpu6050_i2c *device);
bool mpu6050_i2c_read(const struct mpu6050_i2c *device,
                      struct mpu6050_sample *sample);
void mpu6050_i2c_close(struct mpu6050_i2c *device);

#endif
