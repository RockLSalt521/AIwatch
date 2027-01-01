#include "apps_screen.h"
#include "ui/components/p6_art.h"

#include <stdbool.h>
#include <stdint.h>

enum { CENTER_X = 120, CENTER_Y = 155, OPEN_MS = 230, CLOSE_MS = 170,
       SLIDE_MS = 150, SLIDE_PX = 16, PRESS_SCALE = 228, TAP_SLOP = 14 };
enum slot {
    SLOT_CLOCK, SLOT_HEALTH, SLOT_VOICE, SLOT_SETTINGS, SLOT_INFO, SLOT_STATS,
    SLOT_RUN, SLOT_BACK, SLOT_COUNT
};

/* 240×280，前六项从正上方顺时针排列。点击圈比图标稍大，互不相交。 */
static const struct {
    enum p6_icon icon, name;
    int x, y, radius;
} slots[SLOT_COUNT] = {
    [SLOT_CLOCK]    = { P6_CLOCK,    P6_NAME_CLOCK,    120,  73, 31 },
    [SLOT_HEALTH]   = { P6_HEALTH,   P6_NAME_HEALTH,   191, 114, 31 },
    [SLOT_VOICE]    = { P6_VOICE,    P6_NAME_VOICE,    191, 196, 31 },
    [SLOT_SETTINGS] = { P6_SETTINGS, P6_NAME_SETTINGS, 120, 237, 31 },
    [SLOT_INFO]     = { P6_INFO,      P6_NAME_INFO,      49, 196, 31 },
    [SLOT_STATS]    = { P6_STATS,     P6_NAME_STATS,     49, 114, 31 },
    [SLOT_RUN]      = { P6_RUN, P6_NAME_RUN, CENTER_X, CENTER_Y, 35 },
    [SLOT_BACK]     = { P6_BACK,      P6_NAME_BACK,      29,  28, 25 },
};

struct menu {
    lv_obj_t *screen;
    lv_obj_t *title;
    lv_obj_t *icons[SLOT_COUNT];
    lv_obj_t *dest[SLOT_COUNT];
    enum slot pressed;
    lv_point_t start;
};

static void switch_screen(lv_event_t *event)
{
    lv_screen_load(lv_event_get_user_data(event));
}

static void add_navigation_button(lv_obj_t *parent, lv_obj_t *destination,
                                  lv_event_cb_t on_back)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 128, 44);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Back");
    lv_obj_center(label);
    lv_obj_add_event_cb(button, on_back, LV_EVENT_CLICKED, destination);
}

static void load_after_motion(lv_anim_t *anim)
{
    lv_screen_load(lv_anim_get_user_data(anim));
}

/* 进场先切屏，退场结束才切屏。分配失败时直接到达目标状态。 */
static void animate(void *var, lv_anim_exec_xcb_t draw, int from, int to,
                    uint32_t duration, lv_anim_path_cb_t path, lv_obj_t *next)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, var);
    lv_anim_set_exec_cb(&anim, draw);
    lv_anim_set_values(&anim, from, to);
    lv_anim_set_duration(&anim, duration);
    lv_anim_set_path_cb(&anim, path);
    if (next) {
        lv_anim_set_user_data(&anim, next);
        lv_anim_set_completed_cb(&anim, load_after_motion);
    }
    if (lv_anim_start(&anim)) return;
    if (next) lv_screen_load(next);
    else draw(var, to);
}

/* Info 试用短位移。只移动现有控件，不创建第二张整屏位图。 */
static void slide_info(void *info, int32_t offset)
{
    const uint32_t count = lv_obj_get_child_count(info);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_set_style_translate_x(lv_obj_get_child(info, i), offset, LV_PART_MAIN);
    }
}

static void leave_info(lv_event_t *event)
{
    lv_obj_t *info = lv_obj_get_screen(lv_event_get_current_target(event));
    if (lv_anim_get(info, slide_info)) return;
    animate(info, slide_info, 0, SLIDE_PX, SLIDE_MS, lv_anim_path_ease_in,
            lv_event_get_user_data(event));
}

static void reset_info(lv_event_t *event)
{
    lv_obj_t *info = lv_event_get_current_target(event);
    lv_anim_delete(info, slide_info);
    slide_info(info, 0);
}

/* 六个外圈图标共享一条动画，中心图标最后绘制并保持原位。 */
static void unfold(void *var, int32_t progress)
{
    struct menu *m = var;
    for (int i = 0; i < SLOT_RUN; ++i) {
        int x = CENTER_X + (slots[i].x - CENTER_X) * progress / 1000;
        int y = CENTER_Y + (slots[i].y - CENTER_Y) * progress / 1000;
        lv_obj_set_pos(m->icons[i], x - 23, y - 23);
    }
}

static void from_home(lv_event_t *event)
{
    struct menu *m = lv_event_get_user_data(event);
    lv_screen_load(m->screen);
    animate(m, unfold, 0, 1000, OPEN_MS, lv_anim_path_ease_in_out, NULL);
}

static enum slot hit_test(lv_point_t point)
{
    for (int i = 0; i < SLOT_COUNT; ++i) {
        int dx = point.x - slots[i].x;
        int dy = point.y - slots[i].y;
        if (dx * dx + dy * dy <= slots[i].radius * slots[i].radius) return i;
    }
    return SLOT_COUNT;
}

static void clear_press(struct menu *m)
{
    if (m->pressed == SLOT_COUNT) return;
    lv_image_set_scale(m->icons[m->pressed], LV_SCALE_NONE);
    p6_set_image(m->title, P6_TITLE);
    m->pressed = SLOT_COUNT;
}

static void activate(struct menu *m, enum slot slot)
{
    lv_obj_t *target = m->dest[slot];
    if (slot == SLOT_BACK) {
        animate(m, unfold, 1000, 0, CLOSE_MS, lv_anim_path_ease_in, target);
    } else {
        lv_screen_load(target);
        if (slot == SLOT_INFO) {
            animate(target, slide_info, SLIDE_PX, 0, SLIDE_MS, lv_anim_path_ease_out, NULL);
        }
    }
}

/* 屏幕统一收触摸。动画中按下、空白处起滑、拖出后又滑回都不算轻点。 */
static void menu_event(lv_event_t *event)
{
    struct menu *m = lv_event_get_user_data(event);
    if (lv_event_get_target(event) != lv_event_get_current_target(event)) return;
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_DELETE) {
        lv_anim_delete(m, unfold);
        lv_free(m);
        return;
    }
    if (code == LV_EVENT_SCREEN_UNLOAD_START) {
        clear_press(m);
        lv_anim_delete(m, unfold);
        unfold(m, 1000);
        return;
    }
    if (code == LV_EVENT_PRESS_LOST || code == LV_EVENT_LONG_PRESSED) {
        clear_press(m);
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
        code != LV_EVENT_SHORT_CLICKED) return;

    lv_indev_t *input = lv_indev_active();
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
        clear_press(m);
        if (lv_anim_get(m, unfold)) return;
        m->start = point;
        m->pressed = hit_test(point);
        if (m->pressed != SLOT_COUNT) {
            lv_image_set_scale(m->icons[m->pressed], PRESS_SCALE);
            p6_set_image(m->title, slots[m->pressed].name);
        }
        return;
    }
    const enum slot slot = m->pressed;
    if (slot == SLOT_COUNT) return;
    int dx = point.x - m->start.x, dy = point.y - m->start.y;
    if (dx * dx + dy * dy > TAP_SLOP * TAP_SLOP || hit_test(point) != slot) {
        clear_press(m);
    } else if (code == LV_EVENT_SHORT_CLICKED) {
        clear_press(m);
        activate(m, slot);
    }
}

lv_obj_t *apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                              lv_obj_t *settings, lv_obj_t *clock_page,
                              lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                              lv_obj_t *stats)
{
    struct menu *m = lv_malloc(sizeof *m);
    if (!m) return NULL;
    lv_obj_t *apps = lv_obj_create(NULL);
    if (!apps) {
        lv_free(m);
        return NULL;
    }
    *m = (struct menu){
        .screen = apps, .pressed = SLOT_COUNT,
        .dest = { [SLOT_CLOCK] = clock_page, [SLOT_HEALTH] = heart_rate, [SLOT_VOICE] = voice,
                  [SLOT_SETTINGS] = settings, [SLOT_INFO] = info, [SLOT_STATS] = stats,
                  [SLOT_RUN] = motion, [SLOT_BACK] = home },
    };
    lv_obj_set_style_bg_color(apps, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(apps, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(apps, false);
    lv_obj_set_clickable(apps, true);
    lv_obj_add_event_cb(apps, menu_event, LV_EVENT_ALL, m);
    m->title = p6_image(apps, P6_TITLE);
    lv_obj_set_pos(m->title, 98, 16);
    m->icons[SLOT_BACK] = p6_image(apps, P6_BACK);
    lv_obj_set_pos(m->icons[SLOT_BACK], slots[SLOT_BACK].x - 17, slots[SLOT_BACK].y - 17);
    for (int i = 0; i <= SLOT_RUN; ++i) m->icons[i] = p6_image(apps, slots[i].icon);
    lv_obj_set_pos(m->icons[SLOT_RUN], CENTER_X - 29, CENTER_Y - 29);
    unfold(m, 1000);

    lv_obj_set_clickable(home, true);
    lv_obj_add_event_cb(home, from_home, LV_EVENT_SHORT_CLICKED, m);

    /* 应用返回不重播星轨展开。只有 Info 试用滑入、滑出。 */
    lv_obj_add_event_cb(info, reset_info, LV_EVENT_SCREEN_UNLOAD_START, NULL);
    add_navigation_button(info, apps, leave_info);
    add_navigation_button(settings, apps, switch_screen);
    add_navigation_button(clock_page, apps, switch_screen);
    add_navigation_button(voice, apps, switch_screen);
    add_navigation_button(heart_rate, apps, switch_screen);
    add_navigation_button(motion, apps, switch_screen);

    /* Stats 使用顶部返回，底部留给页码和历史翻页。 */
    lv_obj_t *back = lv_button_create(stats);
    lv_obj_set_size(back, 62, 36);
    lv_obj_align(back, LV_ALIGN_TOP_MID, -71, 9);
    lv_obj_set_style_pad_all(back, 0, 0);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x223548), 0);
    lv_obj_set_style_shadow_width(back, 0, 0);
    lv_obj_t *caption = lv_label_create(back);
    lv_label_set_text(caption, LV_SYMBOL_LEFT " Back");
    lv_obj_center(caption);
    lv_obj_add_event_cb(back, switch_screen, LV_EVENT_SHORT_CLICKED, apps);
    return apps;
}
