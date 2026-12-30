#ifndef AIWATCH_LCD_H
#define AIWATCH_LCD_H

#include <stddef.h>
#include <stdint.h>

enum { LCD_WIDTH = 240, LCD_HEIGHT = 280 };

/* Returns the SPI file descriptor or -1 with errno set. The caller closes it. */
int lcd_open(void);

#ifdef AIWATCH_PROFILE
/* 单线程调试计数，覆盖窗口命令、参数、像素和 EINTR 重试。 */
void lcd_profile_reset(void);
unsigned lcd_profile_writes(void);
uint64_t lcd_profile_us(void);
#endif

/* The bounds are inclusive. Pixels are little-endian RGB565 and stride is in bytes. */
int lcd_write_rgb565(int fd, int x1, int y1, int x2, int y2,
                     const uint8_t *pixels, size_t stride);

/* Call after a successful lcd_open. The backlight starts disabled. */
void lcd_set_backlight(int enabled);

#endif

