#include "watchface.h"
#include "services/time/time_service.h"

#include <math.h>
#include <string.h>
#include <time.h>

enum {
    HAND_AREA_SIZE = 160,
    HAND_CENTER = HAND_AREA_SIZE / 2,
};

static void set_clock_hand(struct watchface_hand *hand, double turns)
{
    /* 从十二点方向起算，屏幕的 y 轴向下。 */
    double angle = turns * 6.283185307179586;
    int32_t x = HAND_CENTER + (int32_t)lround(sin(angle) * hand->length);
    int32_t y = HAND_CENTER - (int32_t)lround(cos(angle) * hand->length);

    if (hand->points[1].x == x && hand->points[1].y == y) {
        return;
    }

    hand->points[1] = (lv_point_precise_t){ x, y };
    lv_line_set_points(hand->line, hand->points, 2);
}

void watchface_refresh(struct watchface_view *view)
{
    struct tm local;
    char date_text[16];
    char time_text[16];

    if (!time_service_read_local(&local) ||
        strftime(date_text, sizeof date_text, "%Y-%m-%d", &local) == 0 ||
        strftime(time_text, sizeof time_text, "%H:%M", &local) == 0) {
        return;
    }

    /* 分针计入秒，时针计入分钟，使它们在刻度之间正常推进。 */
    double minutes = local.tm_min + local.tm_sec / 60.0;
    double hours = (local.tm_hour % 12) + minutes / 60.0;
    set_clock_hand(&view->hour_hand, hours / 12.0);
    set_clock_hand(&view->minute_hand, minutes / 60.0);
    set_clock_hand(&view->second_hand, local.tm_sec / 60.0);

    if (strcmp(lv_label_get_text(view->date_label), date_text) != 0) {
        lv_label_set_text(view->date_label, date_text);
    }
    if (strcmp(lv_label_get_text(view->time_label), time_text) != 0) {
        lv_label_set_text(view->time_label, time_text);
    }
}

static void update_clock(lv_timer_t *timer)
{
    struct watchface_view *view = lv_timer_get_user_data(timer);
    watchface_refresh(view);
}

void watchface_set_visible(struct watchface_view *view, bool visible)
{
    if (visible) {
        if (lv_timer_get_paused(view->clock_timer)) {
            watchface_refresh(view);
            lv_timer_reset(view->clock_timer);
            lv_timer_resume(view->clock_timer);
        }
    } else if (!lv_timer_get_paused(view->clock_timer)) {
        lv_timer_pause(view->clock_timer);
    }
}

static void on_enter(lv_event_t *event)
{
    /* 页面切换可能在本轮绘制前完成，避免先显示离开时的时间。 */
    watchface_set_visible(lv_event_get_user_data(event), true);
}

static void add_clock_mark(lv_obj_t *dial, int32_t width, int32_t height,
                           int32_t x, int32_t y)
{
    lv_obj_t *mark = lv_obj_create(dial);
    lv_obj_remove_style_all(mark);
    lv_obj_set_size(mark, width, height);
    lv_obj_set_style_radius(mark, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(mark, lv_color_hex(0x62A8BD), 0);
    lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
    lv_obj_set_clickable(mark, false);
    lv_obj_set_scrollable(mark, false);
    lv_obj_align(mark, LV_ALIGN_CENTER, x, y);
}

static void create_clock_hand(lv_obj_t *dial, struct watchface_hand *hand,
                              int32_t length, int32_t width, lv_color_t color)
{
    hand->length = length;
    hand->points[0] = (lv_point_precise_t){ HAND_CENTER, HAND_CENTER };
    hand->points[1] = hand->points[0];

    hand->line = lv_line_create(dial);
    lv_obj_remove_style_all(hand->line);
    lv_obj_set_size(hand->line, HAND_AREA_SIZE, HAND_AREA_SIZE);
    lv_obj_center(hand->line);
    lv_obj_set_style_line_width(hand->line, width, 0);
    lv_obj_set_style_line_color(hand->line, color, 0);
    lv_obj_set_style_line_opa(hand->line, LV_OPA_COVER, 0);
    lv_obj_set_style_line_rounded(hand->line, true, 0);
    lv_obj_set_clickable(hand->line, false);
    lv_obj_set_scrollable(hand->line, false);
    lv_line_set_points(hand->line, hand->points, 2);
}

bool watchface_create(lv_obj_t *screen, struct watchface_view *view)
{
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_t *dial = lv_obj_create(screen);
    lv_obj_remove_style_all(dial);
    lv_obj_set_size(dial, 168, 168);
    lv_obj_set_style_radius(dial, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dial, lv_color_hex(0x192B40), 0);
    lv_obj_set_style_bg_opa(dial, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dial, 2, 0);
    lv_obj_set_style_border_color(dial, lv_color_hex(0x3D7089), 0);
    lv_obj_set_style_border_opa(dial, LV_OPA_COVER, 0);
    lv_obj_set_clickable(dial, false);
    lv_obj_set_scrollable(dial, false);
    lv_obj_align(dial, LV_ALIGN_CENTER, 0, 12);

    add_clock_mark(dial, 2, 8, 0, -72);
    add_clock_mark(dial, 8, 2, 72, 0);
    add_clock_mark(dial, 2, 8, 0, 72);
    add_clock_mark(dial, 8, 2, -72, 0);

    /* 四个主刻度之间，用小圆点补齐其余八个时位。 */
    static const int32_t hour_marks[][2] = {
        { 36, -62 }, { 62, -36 }, { 62, 36 }, { 36, 62 },
        { -36, 62 }, { -62, 36 }, { -62, -36 }, { -36, -62 },
    };
    for (size_t i = 0; i < sizeof hour_marks / sizeof hour_marks[0]; ++i) {
        add_clock_mark(dial, 3, 3, hour_marks[i][0], hour_marks[i][1]);
    }

    create_clock_hand(dial, &view->hour_hand, 42, 5, lv_color_hex(0xF3F4F6));
    create_clock_hand(dial, &view->minute_hand, 60, 3, lv_color_hex(0xCCDDE6));
    create_clock_hand(dial, &view->second_hand, 67, 2, lv_color_hex(0x8DEBD8));
    add_clock_mark(dial, 8, 8, 0, 0);

    view->time_label = lv_label_create(screen);
    lv_obj_set_clickable(view->time_label, false);
    lv_label_set_text(view->time_label, "--:--");
    lv_obj_set_style_text_font(view->time_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->time_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(view->time_label, LV_ALIGN_BOTTOM_MID, -64, -10);

    view->date_label = lv_label_create(screen);
    lv_obj_set_clickable(view->date_label, false);
    lv_label_set_text(view->date_label, "---- -- --");
    lv_obj_set_style_text_font(view->date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(view->date_label, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(view->date_label, LV_ALIGN_BOTTOM_MID, 40, -10);

    view->clock_timer = lv_timer_create(update_clock, 1000, view);
    if (!view->clock_timer) return false;
    lv_obj_add_event_cb(screen, on_enter, LV_EVENT_SCREEN_LOADED, view);
    return true;
}