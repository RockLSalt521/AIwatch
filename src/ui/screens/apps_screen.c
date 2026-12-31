#include "apps_screen.h"
#include "ui/components/p6_art.h"

#include <stdbool.h>
#include <stdint.h>

enum { CENTER_X = 120, CENTER_Y = 155, OPEN_MS = 250, TAP_SLOP = 14 };
enum slot {
    SLOT_CLOCK, SLOT_HEALTH, SLOT_VOICE, SLOT_SETTINGS, SLOT_INFO, SLOT_STATS,
    SLOT_RUN, SLOT_BACK, SLOT_COUNT
};

/* 240×280，前六项从正上方顺时针排列。点击圈比图标稍大，互不相交。 */
static const struct {
    enum p6_icon icon;
    int x, y, radius;
} slots[SLOT_COUNT] = {
    [SLOT_CLOCK]    = { P6_CLOCK,    120,  73, 31 },
    [SLOT_HEALTH]   = { P6_HEALTH,   191, 114, 31 },
    [SLOT_VOICE]    = { P6_VOICE,    191, 196, 31 },
    [SLOT_SETTINGS] = { P6_SETTINGS, 120, 237, 31 },
    [SLOT_INFO]     = { P6_INFO,      49, 196, 31 },
    [SLOT_STATS]    = { P6_STATS,     49, 114, 31 },
    [SLOT_RUN]      = { P6_RUN, CENTER_X, CENTER_Y, 35 },
    [SLOT_BACK]     = { P6_BACK,      29,  28, 25 },
};

struct menu {
    lv_obj_t *screen;
    lv_obj_t *outer[SLOT_RUN]; /* SLOT_RUN 之前的六个外圈图标 */
    lv_obj_t *dest[SLOT_COUNT];
    lv_obj_t *pressed;
    lv_point_t start;
    bool opening;
};

/* 按钮携带目标页面，切换时保留已创建的页面对象。 */
static void switch_screen(lv_event_t *event)
{
    lv_obj_t *destination = lv_event_get_user_data(event);
    lv_screen_load(destination);
}

static void add_navigation_button(lv_obj_t *parent, const char *text,
                                  lv_obj_t *destination)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 128, 44);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, switch_screen, LV_EVENT_CLICKED, destination);
}

/* 六个外圈图标共享一条动画，中心图标最后绘制并保持原位。 */
static void unfold(void *var, int32_t progress)
{
    struct menu *m = var;
    m->opening = progress < 1000;
    for (int i = 0; i < SLOT_RUN; ++i) {
        int x = CENTER_X + (slots[i].x - CENTER_X) * progress / 1000;
        int y = CENTER_Y + (slots[i].y - CENTER_Y) * progress / 1000;
        lv_obj_set_pos(m->outer[i], x - 23, y - 23);
    }
}

static void from_home(lv_event_t *event)
{
    struct menu *m = lv_event_get_user_data(event);
    m->pressed = NULL;
    unfold(m, 0);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, m);
    lv_anim_set_exec_cb(&anim, unfold);
    lv_anim_set_values(&anim, 0, 1000);
    lv_anim_set_duration(&anim, OPEN_MS);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    if (!lv_anim_start(&anim)) unfold(m, 1000);
    lv_screen_load(m->screen);
}

static lv_obj_t *destination(const struct menu *m, lv_point_t point)
{
    for (int i = 0; i < SLOT_COUNT; ++i) {
        int dx = point.x - slots[i].x;
        int dy = point.y - slots[i].y;
        if (dx * dx + dy * dy <= slots[i].radius * slots[i].radius) {
            return m->dest[i];
        }
    }
    return NULL;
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
        m->pressed = NULL;
        if (lv_anim_delete(m, unfold)) unfold(m, 1000);
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
        code != LV_EVENT_SHORT_CLICKED) return;

    lv_indev_t *input = lv_indev_active();
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
        m->start = point;
        m->pressed = m->opening ? NULL : destination(m, point);
        return;
    }
    if (!m->pressed) return;
    int dx = point.x - m->start.x, dy = point.y - m->start.y;
    if (dx * dx + dy * dy > TAP_SLOP * TAP_SLOP) m->pressed = NULL;
    if (code == LV_EVENT_SHORT_CLICKED) {
        lv_obj_t *target = m->pressed;
        m->pressed = NULL;
        if (target && target == destination(m, point)) lv_screen_load(target);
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
        .screen = apps,
        .dest = { [SLOT_CLOCK] = clock_page, [SLOT_HEALTH] = heart_rate, [SLOT_VOICE] = voice,
                  [SLOT_SETTINGS] = settings, [SLOT_INFO] = info, [SLOT_STATS] = stats,
                  [SLOT_RUN] = motion, [SLOT_BACK] = home },
    };
    lv_obj_set_style_bg_color(apps, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(apps, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(apps, false);
    lv_obj_set_clickable(apps, true);
    lv_obj_add_event_cb(apps, menu_event, LV_EVENT_ALL, m);
    lv_obj_set_pos(p6_image(apps, P6_TITLE), 98, 16);
    lv_obj_set_pos(p6_image(apps, P6_BACK), slots[SLOT_BACK].x - 17, slots[SLOT_BACK].y - 17);
    for (int i = 0; i < SLOT_RUN; ++i) m->outer[i] = p6_image(apps, slots[i].icon);
    lv_obj_set_pos(p6_image(apps, P6_RUN), CENTER_X - 29, CENTER_Y - 29);
    unfold(m, 1000);

    lv_obj_set_clickable(home, true);
    lv_obj_add_event_cb(home, from_home, LV_EVENT_SHORT_CLICKED, m);

    /* 应用返回只切屏，不重播进场动画。 */
    add_navigation_button(info, "Back", apps);
    add_navigation_button(settings, "Back", apps);
    add_navigation_button(clock_page, "Back", apps);
    add_navigation_button(voice, "Back", apps);
    add_navigation_button(heart_rate, "Back", apps);
    add_navigation_button(motion, "Back", apps);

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
