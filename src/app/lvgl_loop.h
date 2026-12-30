#ifndef AIWATCH_LVGL_LOOP_H
#define AIWATCH_LVGL_LOOP_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

struct screen_idle;

/* 处理一轮 LVGL 任务、熄屏检查和等待。 */
void lvgl_loop_step(lv_display_t *display, struct screen_idle *idle,
                    bool touch_available, bool on_watchface);

#endif