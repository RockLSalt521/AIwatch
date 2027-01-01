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

enum { ARC_START = 10, ARC_END = 229, WRIST_LIGHT_MS = 300 };

/* 与 p61_art.cjs 的光弧共用曲线。动画各帧只移动光点，不重新取时间或统计。 */
static void move_marker(void *marker, int32_t x)
{
    int y = 148 + (56 * (239 - x) * (239 - x) + 28560) / (239 * 239);
    lv_obj_set_pos(marker, x - 7, y - 7);
}

static void show_marker(struct watchface_view *v, int target, bool animate)
{
    v->marker_target_x = target;
    if (animate && target > ARC_START) {
        lv_anim_t anim;
        lv_anim_init(&anim);
        lv_anim_set_var(&anim, v->marker);
        lv_anim_set_exec_cb(&anim, move_marker);
        lv_anim_set_values(&anim, ARC_START, target);
        lv_anim_set_duration(&anim, WRIST_LIGHT_MS);
        lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
        if (lv_anim_start(&anim)) return;
    }
    move_marker(v->marker, target);
}

static void update_activity(struct watchface_view *v, const char *date, bool animate)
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
        int x = day->steps >= day->goal ? ARC_END :
                ARC_START + (int)(day->steps * (ARC_END - ARC_START) / day->goal);
        show_marker(v, x, animate);
    }
}

void watchface_refresh(struct watchface_view *v)
{
    /* 首帧只读一次缓存。旧动画不能跨日或覆盖本次刷新，异常也不留待播请求。 */
    bool animate = v->wrist_pending;
    v->wrist_pending = false;
    lv_anim_delete(v->marker, move_marker);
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
    update_activity(v, date, animate);
}

static void update_clock(lv_timer_t *timer)
{
    watchface_refresh(lv_timer_get_user_data(timer));
}

void watchface_wrist_wake(struct watchface_view *view)
{
    view->wrist_pending = true;
}

void watchface_set_visible(struct watchface_view *view, bool visible)
{
    bool paused = lv_timer_get_paused(view->clock_timer);
    if (visible && (paused || view->wrist_pending)) {
        watchface_refresh(view);
        lv_timer_reset(view->clock_timer);
        lv_timer_resume(view->clock_timer);
    } else if (!visible) {
        view->wrist_pending = false;
        if (!paused) {
            lv_anim_delete(view->marker, move_marker);
            lv_timer_pause(view->clock_timer);
        }
    }
}

static void on_watch_event(lv_event_t *event)
{
    struct watchface_view *v = lv_event_get_user_data(event);
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED:
        /* 不吞掉短按或下滑，立即交回交互。 */
        if (lv_anim_delete(v->marker, move_marker)) move_marker(v->marker, v->marker_target_x);
        break;
    case LV_EVENT_SCREEN_UNLOAD_START:
        watchface_set_visible(v, false);
        break;
    case LV_EVENT_SCREEN_LOADED:
        v->wrist_pending = false;
        watchface_set_visible(v, true);
        break;
    case LV_EVENT_DELETE:
        lv_timer_delete(v->clock_timer);
        v->clock_timer = NULL;
        break;
    default:
        break;
    }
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
    v->wrist_pending = false;
    v->clock_timer = lv_timer_create(update_clock, 1000, v);
    if (!v->clock_timer) return false;
    lv_obj_add_event_cb(screen, on_watch_event, LV_EVENT_SCREEN_LOADED, v);
    lv_obj_add_event_cb(screen, on_watch_event, LV_EVENT_SCREEN_UNLOAD_START, v);
    lv_obj_add_event_cb(screen, on_watch_event, LV_EVENT_PRESSED, v);
    lv_obj_add_event_cb(screen, on_watch_event, LV_EVENT_DELETE, v);
    return true;
}
