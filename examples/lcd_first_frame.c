#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <wiringPi.h>

enum {
    LCD_DC = 18,
    LCD_RST = 13,
    LCD_BL = 12,
    LCD_WIDTH = 240,
    LCD_HEIGHT = 280
};

static void spi_send(int fd, const void *bytes, size_t length)
{
    ssize_t written = write(fd, bytes, length);
    if (written < 0) {
        perror("SPI write");
        exit(EXIT_FAILURE);
    }
    if ((size_t)written != length) {
        fputs("Incomplete SPI write\n", stderr);
        exit(EXIT_FAILURE);
    }
}

static void lcd_command(int fd, uint8_t command,
                        const uint8_t *data, size_t length)
{
    digitalWrite(LCD_DC, LOW);
    spi_send(fd, &command, 1);

    if (length != 0) {
        digitalWrite(LCD_DC, HIGH);
        spi_send(fd, data, length);
    }
}

int main(void)
{
    int fd = open("/dev/spidev3.0", O_RDWR);
    if (fd < 0) {
        perror("/dev/spidev3.0");
        return EXIT_FAILURE;
    }

    uint8_t mode = SPI_MODE_0;
    uint8_t bits = 8;
    uint32_t speed = 2000000;
    if (ioctl(fd, SPI_IOC_WR_MODE, &mode) < 0 ||
        ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
        ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0) {
        perror("SPI configuration");
        close(fd);
        return EXIT_FAILURE;
    }

    if (wiringPiSetupPhys() < 0) {
        fputs("Could not initialize wiringOP\n", stderr);
        close(fd);
        return EXIT_FAILURE;
    }

    pinMode(LCD_DC, OUTPUT);
    pinMode(LCD_RST, OUTPUT);
    pinMode(LCD_BL, OUTPUT);
    digitalWrite(LCD_BL, LOW);
    digitalWrite(LCD_RST, HIGH);
    delay(100);
    digitalWrite(LCD_RST, LOW);
    delay(100);
    digitalWrite(LCD_RST, HIGH);
    delay(100);

    // Panel-specific ST7789V2 settings from the Waveshare sample.
    static const struct {
        uint8_t command;
        uint8_t length;
        uint8_t data[14];
    } init[] = {
        {0x36, 1, {0x00}},
        {0x3A, 1, {0x05}},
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
        {0xE4, 3, {0x25, 0x00, 0x00}}
    };
    for (size_t i = 0; i < sizeof init / sizeof init[0]; ++i) {
        lcd_command(fd, init[i].command, init[i].data, init[i].length);
    }

    lcd_command(fd, 0x21, NULL, 0);  // Enable panel inversion.
    lcd_command(fd, 0x11, NULL, 0);  // Sleep out.
    delay(120);
    lcd_command(fd, 0x29, NULL, 0);  // Display on.

    const uint8_t columns[] = {0x00, 0x00, 0x00, 0xEF};  // 0..239
    const uint8_t rows[] = {0x00, 0x14, 0x01, 0x2B};     // 20..299
    lcd_command(fd, 0x2A, columns, sizeof columns);
    lcd_command(fd, 0x2B, rows, sizeof rows);
    lcd_command(fd, 0x2C, NULL, 0);  // Begin writing pixels.

    uint8_t green_row[LCD_WIDTH * 2];
    for (int x = 0; x < LCD_WIDTH; ++x) {
        green_row[2 * x] = 0x07;
        green_row[2 * x + 1] = 0xE0;
    }

    digitalWrite(LCD_DC, HIGH);
    for (int y = 0; y < LCD_HEIGHT; ++y) {
        spi_send(fd, green_row, sizeof green_row);
    }

    digitalWrite(LCD_BL, HIGH);
    close(fd);
    return EXIT_SUCCESS;
}