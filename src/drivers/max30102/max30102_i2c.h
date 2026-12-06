#ifndef AIWATCH_MAX30102_I2C_H
#define AIWATCH_MAX30102_I2C_H

#include <stdbool.h>
#include <stdint.h>

struct max30102_i2c_fifo_status {
    uint8_t write_pointer;
    uint8_t overflow_count;
    uint8_t read_pointer;
};

/* 打开 I²C3，由调用者用 close() 释放描述符。 */
int max30102_i2c_open(void);
bool max30102_i2c_read_part_id(int fd, uint8_t *part_id);
bool max30102_i2c_start_sampling(int fd);
bool max30102_i2c_start_sampling_25hz(int fd);
bool max30102_i2c_stop_sampling(int fd);
bool max30102_i2c_read_fifo_status(int fd, struct max30102_i2c_fifo_status *status);

struct max30102_i2c_sample {
    uint32_t red;
    uint32_t ir;
};

enum max30102_i2c_sample_result {
    MAX30102_I2C_SAMPLE_ERROR = -1,
    MAX30102_I2C_SAMPLE_EMPTY = 0,
    MAX30102_I2C_SAMPLE_READY = 1,
    MAX30102_I2C_SAMPLE_OVERFLOW = 2,
};

enum max30102_i2c_sample_result max30102_i2c_read_sample(
    int fd, struct max30102_i2c_sample *sample);

#endif