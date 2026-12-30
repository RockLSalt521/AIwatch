#define _POSIX_C_SOURCE 200809L

#include "lcd.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <wiringPi.h>

enum {
    LCD_PIN_DC = 18,
    LCD_PIN_RESET = 13,
    LCD_PIN_BACKLIGHT = 12,
    LCD_ROW_OFFSET = 20,
    LCD_SPI_BUFFER_SIZE = 4096
};

static int sleep_ms(long milliseconds)
{
    struct timespec remaining = {
        .tv_sec = milliseconds / 1000,
        .tv_nsec = (milliseconds % 1000) * 1000000L
    };
    while (nanosleep(&remaining, &remaining) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

static int spi_configure(int fd, unsigned long request, void *value)
{
    int result;
    do {
        result = ioctl(fd, request, value);
    } while (result == -1 && errno == EINTR);
    return result;
}

#ifdef AIWATCH_PROFILE
static unsigned writes;
static uint64_t spi_us;

void lcd_profile_reset(void) { writes = 0; spi_us = 0; }
unsigned lcd_profile_writes(void) { return writes; }
uint64_t lcd_profile_us(void) { return spi_us; }

static uint64_t now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000u;
}
#endif

static int spi_write(int fd, const uint8_t *data, size_t size)
{
    ssize_t written;
    do {
#ifdef AIWATCH_PROFILE
        ++writes;
        uint64_t start = now_us();
#endif
        written = write(fd, data, size);
#ifdef AIWATCH_PROFILE
        int saved = errno;
        spi_us += now_us() - start;
        errno = saved;
#endif
    } while (written == -1 && errno == EINTR);

    if (written == -1) {
        return -1;
    }
    if ((size_t)written != size) {
        errno = EIO;
        return -1;
    }
    return 0;
}

static int lcd_command(int fd, uint8_t command,
                       const uint8_t *parameters, size_t parameter_count)
{
    digitalWrite(LCD_PIN_DC, LOW);
    if (spi_write(fd, &command, 1) == -1) {
        return -1;
    }
    if (parameter_count == 0) {
        return 0;
    }

    digitalWrite(LCD_PIN_DC, HIGH);
    return spi_write(fd, parameters, parameter_count);
}

static int lcd_initialize(int fd)
{
    /* Power and gamma settings for the Waveshare 1.69-inch touch module. */
    static const struct {
        uint8_t command;
        size_t parameter_count;
        uint8_t parameters[14];
    } sequence[] = {
        {0x36, 1, {0x00}}, /* Portrait orientation, RGB. */
        {0x3A, 1, {0x05}}, /* RGB565 pixel data over SPI. */
        {0xB2, 5, {0x0B, 0x0B, 0x00, 0x33, 0x35}},
        {0xB7, 1, {0x11}},
        {0xBB, 1, {0x35}},
        {0xC0, 1, {0x2C}},
        {0xC2, 1, {0x01}},
        {0xC3, 1, {0x0D}},
        {0xC4, 1, {0x20}},
        {0xC6, 1, {0x13}},
        {0xD0, 2, {0xA4, 0xA1}},
        {0xD6, 1, {0xA1}},
        {0xE0, 14, {0xF0, 0x06, 0x0B, 0x0A, 0x09, 0x26, 0x29,
                    0x33, 0x41, 0x18, 0x16, 0x15, 0x29, 0x2D}},
        {0xE1, 14, {0xF0, 0x04, 0x08, 0x08, 0x07, 0x03, 0x28,
                    0x32, 0x40, 0x3B, 0x19, 0x18, 0x2A, 0x2E}},
        {0xE4, 3, {0x25, 0x00, 0x00}},
        {0x21, 0, {0}}, /* Display inversion on. */
        {0x11, 0, {0}}  /* Sleep out. */
    };

    for (size_t i = 0; i < sizeof sequence / sizeof sequence[0]; ++i) {
        if (lcd_command(fd, sequence[i].command, sequence[i].parameters,
                        sequence[i].parameter_count) == -1) {
            return -1;
        }
    }
    if (sleep_ms(120) == -1) {
        return -1;
    }
    return lcd_command(fd, 0x29, NULL, 0); /* Display on. */
}

int lcd_open(void)
{
    int fd;
    do {
        fd = open("/dev/spidev3.0", O_RDWR | O_CLOEXEC);
    } while (fd == -1 && errno == EINTR);
    if (fd == -1) {
        return -1;
    }

    uint8_t mode = SPI_MODE_0;
    uint8_t bits_per_word = 8;
    uint8_t lsb_first = 0;
    uint32_t speed_hz = 32000000;
    if (spi_configure(fd, SPI_IOC_WR_MODE, &mode) == -1 ||
        spi_configure(fd, SPI_IOC_WR_BITS_PER_WORD, &bits_per_word) == -1 ||
        spi_configure(fd, SPI_IOC_WR_LSB_FIRST, &lsb_first) == -1 ||
        spi_configure(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed_hz) == -1) {
        goto fail;
    }

    errno = 0;
    if (wiringPiSetupPhys() == -1) {
        if (errno == 0) {
            errno = EIO;
        }
        goto fail;
    }

    pinMode(LCD_PIN_BACKLIGHT, OUTPUT);
    lcd_set_backlight(0);
    pinMode(LCD_PIN_DC, OUTPUT);
    pinMode(LCD_PIN_RESET, OUTPUT);

    digitalWrite(LCD_PIN_RESET, HIGH);
    if (sleep_ms(100) == -1) {
        goto fail;
    }
    digitalWrite(LCD_PIN_RESET, LOW);
    if (sleep_ms(100) == -1) {
        goto fail;
    }
    digitalWrite(LCD_PIN_RESET, HIGH);
    if (sleep_ms(100) == -1 || lcd_initialize(fd) == -1) {
        goto fail;
    }
    return fd;

fail: {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return -1;
    }
}

int lcd_write_rgb565(int fd, int x1, int y1, int x2, int y2,
                     const uint8_t *pixels, size_t stride)
{
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    if (pixels == NULL || x1 < 0 || y1 < 0 || x2 < x1 || y2 < y1 ||
        x2 >= LCD_WIDTH || y2 >= LCD_HEIGHT) {
        errno = EINVAL;
        return -1;
    }

    const size_t row_bytes = (size_t)(x2 - x1 + 1) * 2;
    const size_t height = (size_t)(y2 - y1 + 1);
    if (stride < row_bytes) {
        errno = EINVAL;
        return -1;
    }
    if (height > 1 && stride > (SIZE_MAX - row_bytes) / (height - 1)) {
        errno = EOVERFLOW;
        return -1;
    }

    y1 += LCD_ROW_OFFSET;
    y2 += LCD_ROW_OFFSET;
    const uint8_t columns[] = {
        (uint8_t)(x1 >> 8), (uint8_t)x1, (uint8_t)(x2 >> 8), (uint8_t)x2
    };
    const uint8_t rows[] = {
        (uint8_t)(y1 >> 8), (uint8_t)y1, (uint8_t)(y2 >> 8), (uint8_t)y2
    };
    if (lcd_command(fd, 0x2A, columns, sizeof columns) == -1 ||
        lcd_command(fd, 0x2B, rows, sizeof rows) == -1 ||
        lcd_command(fd, 0x2C, NULL, 0) == -1) {
        return -1;
    }

    digitalWrite(LCD_PIN_DC, HIGH);
    uint8_t wire_pixels[LCD_SPI_BUFFER_SIZE];
    const size_t rows_per_transfer = sizeof wire_pixels / row_bytes;
    for (size_t first_row = 0; first_row < height; first_row += rows_per_transfer) {
        const size_t rows_left = height - first_row;
        const size_t row_count = rows_left < rows_per_transfer ? rows_left : rows_per_transfer;
        uint8_t *destination = wire_pixels;
        for (size_t row = 0; row < row_count; ++row) {
            const uint8_t *source = pixels + (first_row + row) * stride;
            for (size_t byte = 0; byte < row_bytes; byte += 2) {
                *destination++ = source[byte + 1];
                *destination++ = source[byte];
            }
        }
        if (spi_write(fd, wire_pixels, row_count * row_bytes) == -1) {
            return -1;
        }
    }
    return 0;
}

void lcd_set_backlight(int enabled)
{
    digitalWrite(LCD_PIN_BACKLIGHT, enabled ? HIGH : LOW);
}
