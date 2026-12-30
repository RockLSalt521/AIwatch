#include "display_port.h"
#include "display_profile.h"
#include "lcd.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* 一个显示器，同步写屏。LVGL 只保留分区缓冲，另存一份已成功写入的 RGB565 像素。 */
enum { DRAW_ROWS = 64, STRIP_ROWS = 8, MERGE_PIXELS = 800 };
_Alignas(4) static uint8_t draw_buffer[LCD_WIDTH * DRAW_ROWS * 2];
static uint8_t panel[LCD_HEIGHT][LCD_WIDTH * 2];
static bool known[LCD_HEIGHT];

struct region {
    const lv_area_t *area;
    const uint8_t *pixels;
    size_t stride;
};

static const uint8_t *pixel_at(const struct region *src, int x, int y)
{
    return src->pixels + (y - src->area->y1) * src->stride + 2 * (x - src->area->x1);
}

/* 比较原始字节，跳过未变化的行。横向按 8 像素裁边，末尾不足 8 像素也保留。 */
static bool changed_strip(const struct region *src, int top, lv_area_t *out)
{
    const lv_area_t *a = src->area;
    int bytes = 2 * lv_area_get_width(a);
    bool found = false;
    for (int y = top; y < top + STRIP_ROWS && y <= a->y2; ++y) {
        const uint8_t *row = pixel_at(src, a->x1, y);
        const uint8_t *old = panel[y] + 2 * a->x1;
        int left = 0, right = bytes;
        if (known[y]) {
            if (memcmp(row, old, bytes) == 0) continue;
            while (right - left >= 16 && !memcmp(row + left, old + left, 16)) left += 16;
            while (right - left >= 16 && !memcmp(row + right - 16, old + right - 16, 16)) right -= 16;
        }
        int x1 = a->x1 + left / 2, x2 = a->x1 + right / 2 - 1;
        if (!found) {
            *out = (lv_area_t){ x1, y, x2, y };
            found = true;
        } else {
            if (x1 < out->x1) out->x1 = x1;
            if (x2 > out->x2) out->x2 = x2;
            out->y2 = y;
        }
    }
    return found;
}

static int send_window(int fd, const struct region *src, const lv_area_t *a)
{
    if (lcd_write_rgb565(fd, a->x1, a->y1, a->x2, a->y2,
                         pixel_at(src, a->x1, a->y1), src->stride) < 0) return -1;
    int width = lv_area_get_width(a);
    for (int y = a->y1; y <= a->y2; ++y) {
        memcpy(panel[y] + 2 * a->x1, pixel_at(src, a->x1, y), 2 * width);
        if (width == LCD_WIDTH) known[y] = true;
    }
    return 0;
}

static int write_changes(int fd, const struct region *src)
{
    lv_area_t pending = {0};
    int sent = 0;
    bool have_window = false;
    for (int y = src->area->y1; y <= src->area->y2; y += STRIP_ROWS) {
        lv_area_t next;
        if (!changed_strip(src, y, &next)) continue;
        if (have_window) {
            /* 每新开一个窗口需要 5 次 SPI 命令/参数写。少量空白合并发送。 */
            lv_area_t both = pending;
            if (next.x1 < both.x1) both.x1 = next.x1;
            if (next.x2 > both.x2) both.x2 = next.x2;
            both.y2 = next.y2;
            if (lv_area_get_size(&both) <= lv_area_get_size(&pending) +
                                            lv_area_get_size(&next) + MERGE_PIXELS) {
                pending = both;
                continue;
            }
            if (send_window(fd, src, &pending) < 0) return -1;
            sent += lv_area_get_size(&pending);
        }
        pending = next;
        have_window = true;
    }
    if (have_window) {
        if (send_window(fd, src, &pending) < 0) return -1;
        sent += lv_area_get_size(&pending);
    }
    return sent;
}

static void flush_display(lv_display_t *display, const lv_area_t *area,
                          uint8_t *pixels)
{
    struct display_port *port = lv_display_get_driver_data(display);
    struct region src = { area, pixels, lv_draw_buf_width_to_stride(
        (uint32_t)lv_area_get_width(area), LV_COLOR_FORMAT_RGB565) };
#ifdef AIWATCH_PROFILE
    uint64_t start = profile_now_us();
#endif
    int sent = port->failed ? 0 : write_changes(port->lcd_fd, &src);
    if (sent < 0) {
        perror("LCD write");
        port->failed = true;
    }
#ifdef AIWATCH_PROFILE
    profile_flush(start, sent < 0 ? 0 : (unsigned)sent,
                  lv_display_flush_is_last(display), !port->failed);
#endif
    /* 无变化、分成多个窗口和写失败都只确认一次。 */
    lv_display_flush_ready(display);
}

lv_display_t *display_port_create(struct display_port *port)
{
    lv_display_t *display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    if (display == NULL) {
        return NULL;
    }

    memset(known, 0, sizeof known);
    lv_display_set_driver_data(display, port);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof draw_buffer,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);
    return display;
}
