#ifndef AIWATCH_DISPLAY_PROFILE_H
#define AIWATCH_DISPLAY_PROFILE_H

#ifdef AIWATCH_PROFILE
#include <lvgl/lvgl.h>
#include <stdbool.h>
#include <stdint.h>

/* 只在性能构建中启用。所有入口均由 LVGL 主线程调用。 */
void profile_attach(lv_obj_t *home, lv_obj_t *apps_pager, lv_obj_t *stats_pager);
uint64_t profile_now_us(void);
void profile_touch(bool pressed);
void profile_flush(uint64_t start, unsigned pixels, bool last, bool ok);
void profile_handler(uint64_t start);
void profile_finish(void);
#endif

#endif
