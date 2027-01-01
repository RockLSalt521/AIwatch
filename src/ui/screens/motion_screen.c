#include "motion_screen.h"

#include "app/data_manager.h"
#include "services/time/time_service.h"
#include "ui/components/p6_art.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

enum {
    WHITE = 0xffffff, MUTED = 0xb2bbc5, LIME = 0xceff37, PANEL = 0x1a1d21,
    WARM = 0xffac75, SWEEP_MS = 280, CONFIRM_MS = 3000, TAP_GUARD_MS = 350
};

/* 坐标以屏幕上边和水平中心为基准。中文用小型 A8 字图，数字直接用 LVGL 字体。 */
static lv_obj_t *art(lv_obj_t *parent, enum p6_icon icon, uint32_t color, int x, int y)
{
    lv_obj_t *obj = p6_image(parent, icon);
    lv_obj_set_style_image_recolor(obj, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(obj, LV_OPA_COVER, 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                       uint32_t color, int x, int y)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    return obj;
}

static void show(lv_obj_t *obj, const char *text)
{
    if (strcmp(lv_label_get_text(obj), text)) lv_label_set_text(obj, text);
}

static lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_size(obj, w, h);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

static lv_obj_t *action(lv_obj_t *parent, lv_event_cb_t callback, struct motion_screen_view *v)
{
    lv_obj_t *button = panel(parent, 0, 224, 190, 44, PANEL);
    lv_obj_set_style_radius(button, 20, 0);
    lv_obj_set_clickable(button, true);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x383d42), LV_STATE_PRESSED);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, v);
    return button;
}

static void sweep(void *obj, int32_t angle)
{
    lv_arc_set_value(obj, angle);
}

static void set_progress(struct motion_screen_view *v, int angle, bool entering)
{
    if (!entering && v->progress == angle) return;
    v->progress = angle;
    lv_anim_delete(v->ring, sweep);
    lv_obj_set_style_bg_opa(v->ring, angle ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_KNOB);
    if (entering && angle > 0) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, v->ring);
        lv_anim_set_exec_cb(&a, sweep);
        lv_anim_set_values(&a, 0, angle);
        lv_anim_set_duration(&a, SWEEP_MS);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        if (lv_anim_start(&a)) return;
    }
    sweep(v->ring, angle);
}

static void set_armed(struct motion_screen_view *v, bool armed)
{
    if (v->armed == armed) return;
    v->armed = armed;
    if (armed) v->armed_at = lv_tick_get();
    p6_set_image(v->reset_text, armed ? P6_M_CONFIRM : P6_M_RESET);
    lv_obj_set_style_bg_color(v->reset, lv_color_hex(armed ? 0x56251c : PANEL), 0);
}

void motion_screen_suspend(struct motion_screen_view *v)
{
    set_armed(v, false);
    if (lv_anim_delete(v->ring, sweep)) sweep(v->ring, v->progress);
}

static void format_count(char *out, size_t size, int64_t count)
{
    if (count < 0) snprintf(out, size, "--");
    else if (count < 1000) snprintf(out, size, "%" PRId64, count);
    else if (count <= 99999)
        snprintf(out, size, "%" PRId64 ",%03" PRId64, count / 1000, count % 1000);
    else snprintf(out, size, "99999+");
}

static void overview(struct motion_screen_view *v, const char *date, bool entering)
{
    const struct storage_snapshot saved = data_manager_read(v->storage);
    const struct stats_day *day = &saved.week[STATS_TODAY];
    const bool valid = saved.today >= 0 && day->steps >= 0 && date[0] &&
                       !strcmp(day->date, date);
    const unsigned goal = valid ? day->goal : 0;
    p6_set_image(v->caption, valid ? P6_M_TODAY :
                 saved.records < 0 ? P6_M_STORAGE : P6_M_TIME);
    char text[32];
    format_count(text, sizeof text, valid ? day->steps : -1);
    show(v->today, text);
    format_count(text, sizeof text, goal ? (int64_t)goal : -1);
    show(v->goal, text);
    if (valid && day->active_ms >= 0) {
        const int64_t minutes = day->active_ms / 60000;
        snprintf(text, sizeof text, "%" PRId64, minutes > 9999 ? (int64_t)9999 : minutes);
        show(v->minutes, text);
    } else show(v->minutes, "--");

    /* 日常步数和活动时间同字号，长数字只在越过阈值时换小字号。 */
    const bool compact = v->available && v->sample.ready && v->sample.steps >= 10000;
    const lv_font_t *font = compact ? LV_FONT_DEFAULT : &lv_font_montserrat_20;
    if (lv_obj_get_style_text_font(v->session, LV_PART_MAIN) != font) {
        lv_obj_set_style_text_font(v->session, font, 0);
        lv_obj_set_y(v->session, compact ? 188 : 184);
    }
    if (v->available && v->sample.ready) {
        if (v->sample.steps > 99999) strcpy(text, "99999+");
        else snprintf(text, sizeof text, "%" PRIu32, v->sample.steps);
        show(v->session, text);
    } else show(v->session, "--");

    /* 先比较达标再乘，零目标和异常大值均不溢出。 */
    int angle = !goal ? 0 : day->steps >= goal ? 180 : (int)(day->steps * 180 / goal);
    set_progress(v, angle, entering);
}

static void details(struct motion_screen_view *v)
{
    const struct motion_snapshot *s = &v->sample;
    const bool ready = v->available && s->ready;
    p6_set_image(v->status, !v->available ? P6_M_ERROR : !ready ? P6_M_WAIT :
                 s->moving ? P6_M_MOVING : P6_M_STILL);
    char text[48];
    snprintf(text, sizeof text, "%" PRIu32, v->wrist_wakes);
    show(v->wakes, text);
    for (unsigned i = 0; i < 3; ++i) {
        if (ready) snprintf(text, sizeof text, "%+.2f", s->accel_g[i]);
        show(v->accel[i], ready ? text : "--");
        if (ready) snprintf(text, sizeof text, "%+.0f", s->gyro_dps[i]);
        show(v->gyro[i], ready ? text : "--");
    }
    if (ready)
        snprintf(text, sizeof text, "Pitch %+.0f     Roll %+.0f", s->pitch_deg, s->roll_deg);
    show(v->angles, ready ? text : "Pitch --     Roll --");
    if (ready) snprintf(text, sizeof text, "%" PRIu32, s->steps);
    show(v->detail_steps, ready ? text : "--");
    bool enabled = ready && s->steps && v->reset_session;
    if (!enabled || (v->armed && lv_tick_elaps(v->armed_at) >= CONFIRM_MS)) set_armed(v, false);
    if (enabled != lv_obj_is_clickable(v->reset)) {
        lv_obj_set_clickable(v->reset, enabled);
        lv_obj_set_style_image_recolor(v->reset_text, lv_color_hex(enabled ? WARM : MUTED), 0);
    }
}

static void refresh(struct motion_screen_view *v, bool entering)
{
    struct tm local;
    char date[16] = {0}, clock[8] = {0};
    if (time_service_read_local(&local)) {
        strftime(clock, sizeof clock, "%H:%M", &local);
        strftime(date, sizeof date, "%Y-%m-%d", &local);
    }
    show(v->clock, clock[0] ? clock : "--:--");
    if (v->in_details) details(v);
    else overview(v, date, entering);
}

void motion_screen_update(struct motion_screen_view *v, const struct motion_snapshot *snapshot,
                          uint32_t wrist_wakes)
{
    v->available = snapshot != NULL;
    if (snapshot) v->sample = *snapshot;
    v->wrist_wakes = wrist_wakes;
    refresh(v, false);
}

static void select_page(struct motion_screen_view *v, bool detail, bool entering)
{
    motion_screen_suspend(v);
    v->in_details = detail;
    lv_obj_set_hidden(v->overview, detail);
    lv_obj_set_hidden(v->details, !detail);
    p6_set_image(v->title, detail ? P6_M_DETAILS : P6_NAME_RUN);
    refresh(v, entering);
}

static void go_back(lv_event_t *event)
{
    struct motion_screen_view *v = lv_event_get_user_data(event);
    if (v->in_details) select_page(v, false, false);
    else if (v->menu) lv_screen_load(v->menu);
}

static void open_details(lv_event_t *event)
{
    select_page(lv_event_get_user_data(event), true, false);
}

static void reset_clicked(lv_event_t *event)
{
    struct motion_screen_view *v = lv_event_get_user_data(event);
    if (!v->in_details || !v->available || !v->sample.ready || !v->sample.steps ||
        !v->reset_session) return;

    /* 连续误触不能清零。只有在三秒内单独确认，才调用原有本次计步接口。 */
    if (v->armed && lv_tick_elaps(v->armed_at) >= CONFIRM_MS) set_armed(v, false);
    if (!v->armed) {
        set_armed(v, true);
        return;
    }
    if (lv_tick_elaps(v->armed_at) < TAP_GUARD_MS) return;
    v->reset_session(v->reset_context);
    v->sample.steps = 0;
    details(v);
}

static void screen_event(lv_event_t *event)
{
    struct motion_screen_view *v = lv_event_get_user_data(event);
    if (lv_event_get_code(event) == LV_EVENT_SCREEN_LOADED) {
        v->available = false;
        select_page(v, false, true);
    } else motion_screen_suspend(v);
}

static void create_overview(struct motion_screen_view *v)
{
    lv_obj_t *p = v->overview;
    lv_obj_t *ring = v->ring = lv_arc_create(p);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 192, 192);
    lv_obj_align(ring, LV_ALIGN_TOP_MID, 0, 52);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_scrollable(ring, false);
    lv_obj_set_style_arc_width(ring, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, lv_color_hex(0x272b27), LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring, lv_color_hex(LIME), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(ring, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
    lv_obj_set_style_pad_all(ring, -3, LV_PART_KNOB);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(ring, lv_color_hex(0x111803), LV_PART_KNOB);
    lv_arc_set_rotation(ring, 180);
    lv_arc_set_bg_angles(ring, 0, 180);
    lv_arc_set_range(ring, 0, 180);
    lv_arc_set_value(ring, 0);

    v->caption = art(p, P6_M_TODAY, LIME, 0, 79);
    v->today = label(p, "--", &lv_font_montserrat_42, WHITE, 0, 98);
    lv_obj_set_style_text_letter_space(v->today, -1, 0);
    art(p, P6_M_GOAL, MUTED, -38, 151);
    v->goal = label(p, "--", LV_FONT_DEFAULT, MUTED, 6, 151);
    art(p, P6_M_STEPS, MUTED, 45, 151);

    art(p, P6_M_ACTIVE, WHITE, -94, 188);
    v->minutes = label(p, "--", &lv_font_montserrat_20, LIME, -52, 184);
    art(p, P6_M_MIN, WHITE, -17, 188);
    panel(p, 0, 187, 1, 18, 0x3b4043);
    art(p, P6_M_SESSION, WHITE, 23, 188);
    v->session = label(p, "--", &lv_font_montserrat_20, LIME, 67, 184);
    art(p, P6_M_STEPS, WHITE, 104, 188);
    lv_obj_t *button = action(p, open_details, v);
    art(button, P6_M_DETAILS, LIME, -9, 12);
    art(button, P6_CHEVRON, LIME, 43, 14);
}

static void create_details(struct motion_screen_view *v)
{
    lv_obj_t *p = v->details;
    v->status = art(p, P6_M_WAIT, LIME, -61, 53);
    art(p, P6_M_WAKES, MUTED, 13, 54);
    v->wakes = label(p, "--", LV_FONT_DEFAULT, WHITE, 72, 54);

    lv_obj_t *table = panel(p, 0, 80, 216, 99, 0x111416);
    lv_obj_set_style_radius(table, 15, 0);
    label(table, "g", LV_FONT_DEFAULT, MUTED, -85, 27);
    label(table, "dps", LV_FONT_DEFAULT, MUTED, -85, 50);
    const char *axes[] = { "X", "Y", "Z" };
    for (int i = 0; i < 3; ++i) {
        int x = -36 + i * 55;
        label(table, axes[i], LV_FONT_DEFAULT, MUTED, x, 6);
        v->accel[i] = label(table, "--", LV_FONT_DEFAULT, WHITE, x, 27);
        v->gyro[i] = label(table, "--", LV_FONT_DEFAULT, WHITE, x, 50);
    }
    v->angles = label(table, "--", LV_FONT_DEFAULT, MUTED, 0, 74);
    art(p, P6_M_SESSION, WHITE, -78, 192);
    v->detail_steps = label(p, "--", &lv_font_montserrat_20, LIME, 6, 188);
    art(p, P6_M_STEPS, WHITE, 88, 192);
    v->reset = action(p, reset_clicked, v);
    v->reset_text = art(v->reset, P6_M_RESET, MUTED, 0, 12);
    lv_obj_set_clickable(v->reset, false);
}

lv_obj_t *motion_screen_create(struct motion_screen_view *v,
                               void (*reset_session)(void *), void *context)
{
    v->reset_session = reset_session;
    v->reset_context = context;
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    v->overview = panel(screen, 0, 0, 240, 280, 0);
    v->details = panel(screen, 0, 0, 240, 280, 0);
    create_overview(v);
    create_details(v);
    lv_obj_set_hidden(v->details, true);
    lv_obj_t *back = panel(screen, -91, 6, 44, 44, 0);
    lv_obj_set_clickable(back, true);
    lv_obj_t *arrow = p6_image(back, P6_BACK);
    lv_obj_center(arrow);
    lv_obj_set_style_opa(back, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_add_event_cb(back, go_back, LV_EVENT_SHORT_CLICKED, v);
    v->title = art(screen, P6_NAME_RUN, WHITE, 0, 16);
    v->clock = label(screen, "--:--", LV_FONT_DEFAULT, 0xc4c7cd, 79, 20);
    lv_obj_add_event_cb(screen, screen_event, LV_EVENT_SCREEN_LOADED, v);
    lv_obj_add_event_cb(screen, screen_event, LV_EVENT_SCREEN_UNLOAD_START, v);
    return screen;
}
