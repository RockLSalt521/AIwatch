#include "touch_port.h"
#include "screen_idle.h"
#include "drivers/touch/touch_i2c.h"
#include "lcd.h"

#include <stdio.h>

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    struct touch_port *port = lv_indev_get_user_data(input);
    lv_display_t *display = lv_indev_get_display(input);
    struct touch_i2c_sample sample;

    /* 读取失败时向 LVGL 上报松手，保留当前唤醒屏蔽状态。 */
    data->state = LV_INDEV_STATE_RELEASED;
    if (!touch_i2c_read(port->fd, &sample)) {
        return;
    }

    /* 确实读到零触点时，才解除唤醒触摸的屏蔽。 */
    if (sample.point_count == 0) {
        screen_idle_touch_released(port->idle);
        return;
    }
    if (sample.point_count != 1) {
        return;
    }

    int x = sample.x;
    int y = sample.y;
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) {
        return;
    }

    if (!screen_idle_accept_press(port->idle, display)) {
        return;
    }

    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
}

bool touch_port_start(struct touch_port *port, lv_display_t *display,
                      struct screen_idle *idle)
{
    port->idle = idle;
    port->fd = touch_i2c_open();
    if (port->fd < 0) {
        perror("Touch initialization");
        return false;
    }

    lv_indev_t *input = lv_indev_create();
    if (input == NULL) {
        fputs("Could not create LVGL touch input\n", stderr);
        touch_port_stop(port);
        return false;
    }

    /* 回调直接取得触摸状态和熄屏状态，无需通过表盘对象查找。 */
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(input, display);
    lv_indev_set_user_data(input, port);
    lv_indev_set_read_cb(input, read_touch);

    return true;
}

void touch_port_stop(struct touch_port *port)
{
    if (port->fd >= 0) {
        touch_i2c_close(port->fd);
        port->fd = -1;
    }
}