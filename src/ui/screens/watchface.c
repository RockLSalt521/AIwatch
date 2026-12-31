#include "watchface.h"

#include "app/data_manager.h"
#include "services/time/time_service.h"
#include "ui/components/p6_art.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static lv_obj_t *art_at(lv_obj_t *parent, enum p6_icon icon, int x, int y)
{
    lv_obj_t *image = p6_image(parent, icon);
    lv_obj_set_pos(image, x, y);
    return image;
}

static lv_obj_t *value_label(lv_obj_t *parent, int x, int y, int width)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_clickable(label, false);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_width(label, width);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text_static(label, "--");
    lv_obj_set_pos(label, x, y);
    return label;
}

static void set_value(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

/* 进度点与 p61_art.cjs 的光弧共用曲线，两端避开边缘，达标后停在终点。 */
static void update_activity(struct watchface_view *v, const char *date)
{
    struct storage_snapshot saved = data_manager_read(v->storage);
    const struct stats_day *day = &saved.week[STATS_TODAY];
    if (saved.today < 0 || day->steps < 0 || strcmp(day->date, date) != 0) {
        set_value(v->steps, "--");
        set_value(v->minutes, "--");
        lv_obj_set_hidden(v->marker, true);
        return;
    }

    char text[32];
    if (day->steps < 1000) {
        snprintf(text, sizeof text, "%" PRId64, day->steps);
    } else if (day->steps <= 99999) {
        snprintf(text, sizeof text, "%" PRId64 ",%03" PRId64,
                 day->steps / 1000, day->steps % 1000);
    } else {
        strcpy(text, "99999+");
    }
    set_value(v->steps, text);
    if (day->active_ms >= 0) {
        snprintf(text, sizeof text, "%" PRId64, day->active_ms / 60000);
        set_value(v->minutes, text);
    } else {
        set_value(v->minutes, "--");
    }

    lv_obj_set_hidden(v->marker, day->goal == 0);
    if (day->goal) {
        int x = day->steps >= day->goal ? 229 : 10 + (int)(day->steps * 219 / day->goal);
        int y = 148 + (56 * (239 - x) * (239 - x) + 28560) / (239 * 239);
        lv_obj_set_pos(v->marker, x - 7, y - 7);
    }
}

void watchface_refresh(struct watchface_view *v)
{
    struct tm local;
    char date[16];
    if (!time_service_read_local(&local) ||
        !strftime(date, sizeof date, "%Y-%m-%d", &local)) {
        set_value(v->steps, "--");
        set_value(v->minutes, "--");
        lv_obj_set_hidden(v->marker, true);
        return;
    }

    if (strcmp(v->shown_date, date)) {
        char text[16];
        snprintf(text, sizeof text, "%02d", local.tm_mon + 1);
        set_value(v->month, text);
        snprintf(text, sizeof text, "%02d", local.tm_mday);
        set_value(v->day, text);
        p6_set_image(v->weekday, P6_DAY + local.tm_wday);
        strcpy(v->shown_date, date);
    }

    int minute = 60 * local.tm_hour + local.tm_min;
    if (minute != v->shown_minute) {
        p6_set_image(v->digits[0], P6_N0 + local.tm_hour / 10);
        p6_set_image(v->digits[1], P6_N0 + local.tm_hour % 10);
        p6_set_image(v->digits[2], P6_N0 + local.tm_min / 10);
        p6_set_image(v->digits[3], P6_N0 + local.tm_min % 10);
        v->shown_minute = minute;
    }
    update_activity(v, date);
}

static void update_clock(lv_timer_t *timer)
{
    watchface_refresh(lv_timer_get_user_data(timer));
}

void watchface_set_visible(struct watchface_view *view, bool visible)
{
    if (visible && lv_timer_get_paused(view->clock_timer)) {
        watchface_refresh(view);
        lv_timer_reset(view->clock_timer);
        lv_timer_resume(view->clock_timer);
    } else if (!visible && !lv_timer_get_paused(view->clock_timer)) {
        lv_timer_pause(view->clock_timer);
    }
}

static void on_enter(lv_event_t *event)
{
    watchface_set_visible(lv_event_get_user_data(event), true);
}

bool watchface_create(lv_obj_t *screen, struct watchface_view *v)
{
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    art_at(screen, P6_HORIZON, 0, 126);
    v->marker = art_at(screen, P6_DOT, 3, 192);
    lv_obj_set_hidden(v->marker, true);
    v->month = value_label(screen, 47, 21, 29);
    art_at(screen, P6_MONTH, 76, 24);
    v->day = value_label(screen, 97, 21, 29);
    art_at(screen, P6_DAY, 126, 24);
    art_at(screen, P6_WEEK, 157, 24);
    v->weekday = art_at(screen, P6_DAY, 176, 24);

    static const int x[] = { 10, 59, 129, 178 };
    for (int i = 0; i < 4; ++i) {
        v->digits[i] = art_at(screen, P6_N0, x[i], 63);
        lv_obj_set_style_image_recolor(v->digits[i],
                                       i < 2 ? lv_color_white() : lv_color_hex(0xD2FF28), 0);
        lv_obj_set_style_image_recolor_opa(v->digits[i], LV_OPA_COVER, 0);
    }
    art_at(screen, P6_COLON, 114, 63);
    art_at(screen, P6_WALK, 14, 218);
    v->steps = value_label(screen, 38, 218, 84);
    art_at(screen, P6_TIMER, 128, 218);
    v->minutes = value_label(screen, 153, 218, 52);
    lv_obj_t *unit = value_label(screen, 205, 223, 30);
    lv_obj_set_style_text_font(unit, LV_FONT_DEFAULT, 0);
    lv_label_set_text_static(unit, "min");

    v->shown_minute = -1;
    v->shown_date[0] = '\0';
    v->clock_timer = lv_timer_create(update_clock, 1000, v);
    if (!v->clock_timer) return false;
    lv_obj_add_event_cb(screen, on_enter, LV_EVENT_SCREEN_LOADED, v);
    return true;
}
