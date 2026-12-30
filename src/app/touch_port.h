#ifndef AIWATCH_TOUCH_PORT_H
#define AIWATCH_TOUCH_PORT_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

struct screen_idle;

struct touch_port {
    int fd;
    struct screen_idle *idle;
    lv_obj_t *apps, *stats;
    bool fast;
};

/* port 和 idle 都需要存活到 LVGL 输入设备销毁。 */
bool touch_port_start(struct touch_port *port, lv_display_t *display,
                      struct screen_idle *idle);

/* 正常退出时，先释放 LVGL 输入设备，再关闭 I²C。 */
void touch_port_stop(struct touch_port *port);

#endif