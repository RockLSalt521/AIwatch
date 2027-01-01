#ifndef AIWATCH_P6_ART_H
#define AIWATCH_P6_ART_H

#include <lvgl/lvgl.h>

/* 日期和时分由有限字形组合，不加载整套中文字库。 */
enum p6_icon {
    P6_RUN, P6_HEALTH, P6_CLOCK, P6_VOICE, P6_STATS, P6_SETTINGS, P6_INFO,
    P6_TITLE, P6_BACK, P6_HORIZON, P6_DOT, P6_WALK, P6_TIMER, P6_COLON,
    P6_MONTH, P6_WEEK, P6_DAY, P6_MON, P6_TUE, P6_WED, P6_THU, P6_FRI, P6_SAT,
    P6_N0, P6_N1, P6_N2, P6_N3, P6_N4, P6_N5, P6_N6, P6_N7, P6_N8, P6_N9,
    P6_NAME_RUN, P6_NAME_CLOCK, P6_NAME_HEALTH, P6_NAME_VOICE,
    P6_NAME_SETTINGS, P6_NAME_INFO, P6_NAME_STATS, P6_NAME_BACK,
    P6_MODE_RING, P6_MODE_HONEY, P6_MODE_LIST, P6_CHEVRON,
#ifdef AIWATCH_MENU_PREVIEW
    P6_DEMO_0, P6_DEMO_1, P6_DEMO_2, P6_DEMO_3,
    P6_DEMO_4, P6_DEMO_5, P6_DEMO_6, P6_DEMO_7,
#endif
    P6_ICON_COUNT
};

lv_obj_t *p6_image(lv_obj_t *parent, enum p6_icon icon);
void p6_set_image(lv_obj_t *image, enum p6_icon icon);

#endif
