#ifndef AIWATCH_TOUCH_I2C_H
#define AIWATCH_TOUCH_I2C_H

#include <stdbool.h>

struct touch_i2c_sample {
    unsigned int point_count;
    int x;
    int y;
};

int touch_i2c_open(void);

/* 读取成功返回 true。只有单指触摸时，x 和 y 才表示有效坐标。 */
bool touch_i2c_read(int fd, struct touch_i2c_sample *sample);

void touch_i2c_close(int fd);

#endif