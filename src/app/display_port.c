#include "display_port.h"
#include "lcd.h"

#include <stdint.h>
#include <stdio.h>

/* 缓冲区可容纳 32 行全宽 RGB565 像素，用于分区刷新 LCD。 */
enum { DRAW_ROWS = 32 };

_Alignas(4) static uint8_t draw_buffer[LCD_WIDTH * DRAW_ROWS * 2];

static void flush_display(lv_display_t *display, const lv_area_t *area,
                          uint8_t *pixels)
{
    struct display_port *port = lv_display_get_driver_data(display);

    /* stride 是内存中相邻两行像素起点之间的字节数。 */
    uint32_t stride = lv_draw_buf_width_to_stride(
        (uint32_t)lv_area_get_width(area), LV_COLOR_FORMAT_RGB565);

    if (!port->failed &&
        lcd_write_rgb565(port->lcd_fd, area->x1, area->y1,
                         area->x2, area->y2, pixels, stride) < 0) {
        perror("LCD write");
        port->failed = true;
    }

    /* 写入失败时也结束本次刷新，让 LVGL 可以复用缓冲区。 */
    lv_display_flush_ready(display);
}

lv_display_t *display_port_create(struct display_port *port)
{
    lv_display_t *display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    if (display == NULL) {
        return NULL;
    }

    lv_display_set_driver_data(display, port);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof draw_buffer,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);
    return display;
}