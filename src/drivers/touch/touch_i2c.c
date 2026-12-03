#define _POSIX_C_SOURCE 200809L

#include "touch_i2c.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <unistd.h>

int touch_i2c_open(void)
{
    return open("/dev/i2c-2", O_RDWR | O_CLOEXEC);
}

bool touch_i2c_read(int fd, struct touch_i2c_sample *sample)
{
    enum { TOUCH_ADDRESS = 0x15 };
    uint8_t reg = 0x02;
    uint8_t bytes[5];

    /* 在同一次 I²C 事务中选择寄存器，再读取 5 字节。 */
    struct i2c_msg messages[] = {
        { .addr = TOUCH_ADDRESS, .len = sizeof reg, .buf = &reg },
        { .addr = TOUCH_ADDRESS, .flags = I2C_M_RD,
          .len = sizeof bytes, .buf = bytes },
    };
    struct i2c_rdwr_ioctl_data transfer = {
        .msgs = messages,
        .nmsgs = 2,
    };

    if (ioctl(fd, I2C_RDWR, &transfer) != 2) {
        return false;
    }

    *sample = (struct touch_i2c_sample){ .point_count = bytes[0] };
    if (sample->point_count == 1) {
        /* 每个坐标由前一字节的低 4 位和后一字节的 8 位组成。 */
        sample->x = ((bytes[1] & 0x0f) << 8) | bytes[2];
        sample->y = ((bytes[3] & 0x0f) << 8) | bytes[4];
    }

    return true;
}

void touch_i2c_close(int fd)
{
    close(fd);
}