#define _POSIX_C_SOURCE 200809L

#include "max30102_i2c.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <time.h>

enum {
    MAX30102_ADDRESS = 0x57,
    REG_FIFO_WR_PTR = 0x04,
    REG_FIFO_OVF = 0x05,
    REG_FIFO_RD_PTR = 0x06,
    REG_FIFO_DATA = 0x07,
    REG_MODE_CONFIG = 0x09,
    REG_PART_ID = 0xFF,
    MODE_RESET = 0x40,
    MODE_DUAL_LED = 0x03,
    MODE_SHUTDOWN = 0x83,
    FIFO_MASK = 0x1F,
};

static bool transfer_messages(int fd, struct i2c_msg *messages, uint32_t count)
{
    struct i2c_rdwr_ioctl_data transfer = { .msgs = messages, .nmsgs = count };
    return fd >= 0 && ioctl(fd, I2C_RDWR, &transfer) == (int)count;
}

static bool read_registers(int fd, uint8_t reg, uint8_t *bytes, uint16_t length)
{
    struct i2c_msg messages[] = {
        { .addr = MAX30102_ADDRESS, .len = 1, .buf = &reg },
        { .addr = MAX30102_ADDRESS, .flags = I2C_M_RD, .len = length, .buf = bytes },
    };
    return transfer_messages(fd, messages, 2);
}

static bool write_register(int fd, uint8_t reg, uint8_t value)
{
    uint8_t bytes[] = { reg, value };
    struct i2c_msg message = {
        .addr = MAX30102_ADDRESS, .len = sizeof bytes, .buf = bytes,
    };
    return transfer_messages(fd, &message, 1);
}

int max30102_i2c_open(void)
{
    return open("/dev/i2c-3", O_RDWR | O_CLOEXEC);
}

bool max30102_i2c_read_part_id(int fd, uint8_t *part_id)
{
    uint8_t value = 0;
    if (part_id == NULL || !read_registers(fd, REG_PART_ID, &value, 1)) {
        return false;
    }
    *part_id = value;
    return true;
}

bool max30102_i2c_stop_sampling(int fd)
{
    return write_register(fd, REG_MODE_CONFIG, MODE_SHUTDOWN);
}

static bool start_sampling(int fd, uint8_t spo2_config)
{
    const struct timespec reset_wait = { .tv_nsec = 200000000L };
    uint8_t mode = 0;

    if (!write_register(fd, REG_MODE_CONFIG, MODE_RESET) ||
        nanosleep(&reset_wait, NULL) != 0 ||
        !read_registers(fd, REG_MODE_CONFIG, &mode, 1) ||
        (mode & MODE_RESET) != 0 ||
        !max30102_i2c_stop_sampling(fd)) {
        return false;
    }

    /* 在关断状态下配置采样并清零 FIFO 指针。 */
    const struct {
        uint8_t reg;
        uint8_t value;
    } settings[] = {
        { 0x08, 0x40 },
        { 0x0A, spo2_config },
        { 0x0C, 0x1F },
        { 0x0D, 0x1F },
        { 0x02, 0x40 },
        { REG_FIFO_WR_PTR, 0 },
        { REG_FIFO_OVF, 0 },
        { REG_FIFO_RD_PTR, 0 },
    };

    for (size_t index = 0; index < sizeof settings / sizeof settings[0]; ++index) {
        if (!write_register(fd, settings[index].reg, settings[index].value)) {
            return false;
        }
    }

    return write_register(fd, REG_MODE_CONFIG, MODE_DUAL_LED);
}

bool max30102_i2c_start_sampling(int fd)
{
    return start_sampling(fd, 0x23); /* 50 次采样、4 次平均 */
}

bool max30102_i2c_start_sampling_25hz(int fd)
{
    return start_sampling(fd, 0x27); /* 100 次采样、4 次平均 */
}
bool max30102_i2c_read_fifo_status(int fd, struct max30102_i2c_fifo_status *status)
{
    uint8_t bytes[3] = {0};
    if (status == NULL || !read_registers(fd, REG_FIFO_WR_PTR, bytes, sizeof bytes)) {
        return false;
    }

    *status = (struct max30102_i2c_fifo_status) {
        .write_pointer = bytes[0] & FIFO_MASK,
        .overflow_count = bytes[1] & FIFO_MASK,
        .read_pointer = bytes[2] & FIFO_MASK,
    };
    return true;
}

static uint32_t decode_fifo_channel(const uint8_t bytes[3])
{
    return ((uint32_t)(bytes[0] & 0x03) << 16) |
           ((uint32_t)bytes[1] << 8) |
           (uint32_t)bytes[2];
}

enum max30102_i2c_sample_result max30102_i2c_read_sample(
    int fd, struct max30102_i2c_sample *sample)
{
    struct max30102_i2c_fifo_status status;
    if (sample == NULL || !max30102_i2c_read_fifo_status(fd, &status)) {
        return MAX30102_I2C_SAMPLE_ERROR;
    }
    if (status.overflow_count != 0) {
        return MAX30102_I2C_SAMPLE_OVERFLOW;
    }
    if (status.write_pointer == status.read_pointer) {
        return MAX30102_I2C_SAMPLE_EMPTY;
    }

    /* 每组 6 字节，前 3 字节为红光，后 3 字节为红外。 */
    uint8_t bytes[6] = {0};
    if (!read_registers(fd, REG_FIFO_DATA, bytes, sizeof bytes)) {
        return MAX30102_I2C_SAMPLE_ERROR;
    }

    *sample = (struct max30102_i2c_sample) {
        .red = decode_fifo_channel(bytes),
        .ir = decode_fifo_channel(bytes + 3),
    };
    return MAX30102_I2C_SAMPLE_READY;
}