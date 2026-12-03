#include "watchface.h"
#include "services/time/time_service.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

void watchface_refresh(struct watchface_view *view)
{
    struct tm local;
    char date_text[16];
    char time_text[16];

    if (!time_service_read_local(&local) ||
        strftime(date_text, sizeof date_text, "%Y-%m-%d", &local) == 0 ||
        strftime(time_text, sizeof time_text, "%H:%M:%S", &local) == 0) {
        return;
    }

    /* 日期变化时再更新标签，减少每秒刷新的绘制范围。 */
    if (strcmp(lv_label_get_text(view->date_label), date_text) != 0) {
        lv_label_set_text(view->date_label, date_text);
    }
    lv_label_set_text(view->time_label, time_text);
}

static void update_clock(lv_timer_t *timer)
{
    struct watchface_view *view = lv_timer_get_user_data(timer);
    watchface_refresh(view);
}

bool watchface_create(lv_obj_t *screen, struct watchface_view *view)
{
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    view->date_label = lv_label_create(screen);
    lv_label_set_text(view->date_label, "---- -- --");
    lv_obj_set_style_text_font(view->date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->date_label, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(view->date_label, LV_ALIGN_CENTER, 0, -44);

    view->time_label = lv_label_create(screen);
    lv_label_set_text(view->time_label, "--:--:--");
    lv_obj_set_style_text_font(view->time_label, &lv_font_montserrat_42, 0);
    lv_obj_set_style_text_color(view->time_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->time_label, LV_ALIGN_CENTER, 0, 15);

    return lv_timer_create(update_clock, 1000, view) != NULL;
}