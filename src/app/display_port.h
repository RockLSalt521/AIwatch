#ifndef AIWATCH_DISPLAY_PORT_H
#define AIWATCH_DISPLAY_PORT_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

struct display_port {
    int lcd_fd;
    bool failed;
};

/* port 指向的状态要一直有效，直到 LVGL 显示对象销毁。 */
lv_display_t *display_port_create(struct display_port *port);

#endif