#include "apps_screen.h"
#include "apps_layout.h"
#include "ui/components/p6_art.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { OPEN_MS = 230, CLOSE_MS = 170, SLIDE_MS = 150, SLIDE_PX = 16,
       PRESS_SCALE = 228, TAP_SLOP = 14, ROWS = 6, MAX_DOTS = 5 };
enum { HIT_NONE = -1, HIT_BACK = -2, HIT_NEXT = -3 };
enum app_id { RUN, CLOCK, HEALTH, VOICE, SETTINGS, INFO, STATS, APP_COUNT };

struct entry {
    enum p6_icon icon, name;
    lv_obj_t *page;
};

struct row {
    lv_obj_t *name, *chevron, *line;
#ifdef AIWATCH_MENU_PREVIEW
    lv_obj_t *sample;
#endif
};

struct menu {
    struct apps_config config;
    struct entry entries[APP_COUNT];
    struct apps_layout layout;
    struct apps_cell cells[APPS_MAX_VISIBLE];
    int visible, unfold, pressed;
    lv_obj_t *screen, *home, *title, *back, *next, *content;
    lv_obj_t *icons[APPS_MAX_VISIBLE], *dots[MAX_DOTS];
    lv_obj_t *track, *thumb, *highlight;
    struct row rows[ROWS];
    lv_point_t start;
    int origin, travel, speed;
    uint32_t moved_at;
    bool tracking, dragging;
#ifdef AIWATCH_MENU_PREVIEW
    lv_obj_t *sample, *sample_icon, *sample_name, *sample_title;
#endif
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

static lv_obj_t *block(lv_obj_t *parent, uint32_t color, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    if (radius) lv_obj_set_style_radius(obj, radius, 0);
    return obj;
}

static void place(lv_obj_t *obj, int x, int y, int w, int h)
{
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_hidden(obj, false);
}

#ifdef AIWATCH_MENU_PREVIEW
/* 仅测试目录的独立版本含示例入口，没有真实设备操作。 */
static lv_obj_t *sample_label(lv_obj_t *parent)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_clickable(label, false);
    lv_obj_set_hidden(label, true);
    return label;
}

static void set_sample(lv_obj_t *label, int index)
{
    char name[20];
    lv_snprintf(name, sizeof name, "Demo %02d", index + 1);
    if (strcmp(lv_label_get_text(label), name)) lv_label_set_text(label, name);
    lv_obj_set_hidden(label, false);
}
#endif

static enum p6_icon app_icon(const struct menu *m, int index)
{
#ifdef AIWATCH_MENU_PREVIEW
    if (index >= APP_COUNT) return P6_DEMO_0 + (index - APP_COUNT) % 8;
#endif
    return m->entries[index].icon;
}

static void draw_row(struct menu *m, int i, int index, int y)
{
    struct row *r = &m->rows[i];
    lv_obj_set_hidden(r->name, index >= APP_COUNT);
    if (index < APP_COUNT) {
        p6_set_image(r->name, m->entries[index].name);
        lv_obj_set_pos(r->name, 72, y - 12);
    }
#ifdef AIWATCH_MENU_PREVIEW
    lv_obj_set_hidden(r->sample, index < APP_COUNT);
    if (index >= APP_COUNT) {
        set_sample(r->sample, index);
        lv_obj_set_pos(r->sample, 72, y - 8);
    }
#endif
    lv_obj_set_pos(r->chevron, 199, y - 8);
    lv_obj_set_hidden(r->chevron, false);
    lv_obj_set_pos(r->line, 72, y + 26);
    lv_obj_set_hidden(r->line, index + 1 == m->layout.count);
    if (m->pressed == index) place(m->highlight, 9, y - 26, 219, 52);
}

static void position_hint(struct menu *m)
{
    const struct apps_layout *v = &m->layout;
    const int limit = apps_layout_limit(v);
    const int pages = v->mode == APPS_RING && limit ? limit / APPS_WIDTH + 1 : 0;
    const int current = apps_layout_page(v);
    for (int i = 0; i < MAX_DOTS; ++i) {
        if (i >= pages) {
            lv_obj_set_hidden(m->dots[i], true);
            continue;
        }
        int w = current == i ? 16 : 5;
        int cx = 120 + (2 * i - pages + 1) * 10;
        place(m->dots[i], cx - w / 2, 264 - APPS_HEADER, w, 5);
        lv_obj_set_style_bg_color(m->dots[i], lv_color_hex(current == i ? 0xceff37 : 0x54585f), 0);
    }
    const bool scroll = v->mode != APPS_RING && limit > 0;
    lv_obj_set_hidden(m->track, !scroll);
    lv_obj_set_hidden(m->thumb, !scroll);
    if (scroll) {
        int h = 162 * 230 / (230 + limit);
        if (h < 23) h = 23;
        place(m->thumb, 233, 25 + (162 - h) * v->offset[v->mode] / limit, 3, h);
    }
}

/* 复用固定数量的对象。滚动时只改变可见项，不在触摸/动画回调中创建新控件。 */
static void render(struct menu *m)
{
    const struct apps_layout *v = &m->layout;
    m->visible = apps_layout_cells(v, m->unfold, m->cells);
    lv_obj_set_hidden(m->highlight, true);
    int rows = 0;
    for (int i = 0; i < m->visible; ++i) {
        const struct apps_cell *c = &m->cells[i];
        const int y = c->y - APPS_HEADER;
        const int base = c->index == RUN ? 58 : 46;
        const int scale = c->index == m->pressed ? PRESS_SCALE : LV_SCALE_NONE;
        lv_obj_t *icon = m->icons[i];
        p6_set_image(icon, app_icon(m, c->index));
        lv_image_set_scale(icon, (scale * c->size + base / 2) / base);
        lv_obj_set_pos(icon, c->x - base / 2, y - base / 2);
        lv_obj_set_hidden(icon, false);
        if (v->mode == APPS_LIST) draw_row(m, rows++, c->index, y);
    }
    for (int i = m->visible; i < APPS_MAX_VISIBLE; ++i) lv_obj_set_hidden(m->icons[i], true);
    for (int i = rows; i < ROWS; ++i) {
        lv_obj_set_hidden(m->rows[i].name, true);
        lv_obj_set_hidden(m->rows[i].chevron, true);
        lv_obj_set_hidden(m->rows[i].line, true);
#ifdef AIWATCH_MENU_PREVIEW
        lv_obj_set_hidden(m->rows[i].sample, true);
#endif
    }
    position_hint(m);
}

static void set_press(struct menu *m, int index)
{
    if (m->pressed == index) return;
    const int previous = m->pressed;
    m->pressed = index;
    enum p6_icon name = index == HIT_BACK ? P6_NAME_BACK : P6_TITLE;
    if (index >= 0 && index < APP_COUNT) name = m->entries[index].name;
    p6_set_image(m->title, name);
#ifdef AIWATCH_MENU_PREVIEW
    lv_obj_set_hidden(m->title, index >= APP_COUNT);
    lv_obj_set_hidden(m->sample_title, index < APP_COUNT);
    if (index >= APP_COUNT) {
        set_sample(m->sample_title, index);
        lv_obj_align(m->sample_title, LV_ALIGN_TOP_MID, 0, 20);
    }
#endif
    lv_image_set_scale(m->back, index == HIT_BACK ? PRESS_SCALE : LV_SCALE_NONE);
    lv_image_set_scale(m->next, index == HIT_NEXT ? PRESS_SCALE : LV_SCALE_NONE);
    if (previous >= 0 || index >= 0) render(m);
}

static void unfold(void *var, int32_t progress)
{
    struct menu *m = var;
    m->unfold = progress;
    render(m);
}

static void from_home(lv_event_t *event)
{
    struct menu *m = lv_event_get_user_data(event);
    lv_screen_load(m->screen);
    if (m->layout.mode == APPS_RING) {
        animate(m, unfold, 0, 1000, OPEN_MS, lv_anim_path_ease_in_out, NULL);
    }
}

static int hit_test(const struct menu *m, lv_point_t pt)
{
    if (pt.y < APPS_HEADER) {
        if (pt.x < 54) return HIT_BACK;
        if (pt.x >= 186) return HIT_NEXT;
        return HIT_NONE;
    }
    for (int i = m->visible - 1; i >= 0; --i) {
        const struct apps_cell *c = &m->cells[i];
        int dx = pt.x - c->x, dy = pt.y - c->y;
        if (m->layout.mode == APPS_LIST) {
            if (dy >= -27 && dy < 27) return c->index;
        } else {
            int r = m->layout.mode == APPS_RING ? (c->size == 58 ? 35 : 31) : 29;
            if (dx * dx + dy * dy <= r * r) return c->index;
        }
    }
    return HIT_NONE;
}

static void update_mode(struct menu *m)
{
    static const enum p6_icon next[] = {P6_MODE_HONEY, P6_MODE_LIST, P6_MODE_RING};
    p6_set_image(m->next, next[m->layout.mode]);
    render(m);
}

/* 单击先切换到新布局，只移动内容区；再触摸时立即结束位移。 */
static void arrive(void *var, int32_t x)
{
    struct menu *m = var;
    lv_obj_set_x(m->content, x);
}

static void activate(struct menu *m, int index)
{
    if (index == HIT_NEXT) {
        /* 点击即切换，不进入设置页。按钮提示下一项，当前布局位置独立保留。 */
        m->layout.mode = (m->layout.mode + 1) % APPS_MODE_COUNT;
        update_mode(m);
        animate(m, arrive, 10, 0, 125, lv_anim_path_ease_out, NULL);
        if (m->config.on_layout) m->config.on_layout(m->config.context, m->layout.mode);
    } else if (index == HIT_BACK) {
        if (m->layout.mode == APPS_RING)
            animate(m, unfold, 1000, 0, CLOSE_MS, lv_anim_path_ease_in, m->home);
        else lv_screen_load(m->home);
#ifdef AIWATCH_MENU_PREVIEW
    } else if (index >= APP_COUNT) {
        p6_set_image(m->sample_icon, app_icon(m, index));
        set_sample(m->sample_name, index);
        lv_obj_align(m->sample_name, LV_ALIGN_CENTER, 0, 10);
        lv_screen_load(m->sample);
#endif
    } else if (index >= 0) {
        lv_obj_t *target = m->entries[index].page;
        lv_screen_load(target);
        if (index == INFO)
            animate(target, slide_info, SLIDE_PX, 0, SLIDE_MS, lv_anim_path_ease_out, NULL);
    }
}

static void move_to(void *var, int32_t offset)
{
    struct menu *m = var;
    m->layout.offset[m->layout.mode] = offset;
    render(m);
}

/* 正在吸附/惯性滚动时再次按下，先停住原动画。星轨不留半页。 */
static void stop_scroll(struct menu *m)
{
    if (lv_anim_delete(m, arrive)) arrive(m, 0);
    lv_anim_delete(m, move_to);
    if (m->layout.mode == APPS_RING) {
        int x = apps_layout_page(&m->layout) * APPS_WIDTH;
        if (x != m->layout.offset[APPS_RING]) move_to(m, x);
    }
}

static void track(struct menu *m, lv_point_t point)
{
    struct apps_layout *v = &m->layout;
    const bool ring = v->mode == APPS_RING;
    int dx = m->start.x - point.x, dy = m->start.y - point.y;
    int travel = ring ? dx : dy;
    if (!m->dragging) {
        if (dx * dx + dy * dy <= TAP_SLOP * TAP_SLOP) {
            if (m->pressed != hit_test(m, point)) set_press(m, HIT_NONE);
            return;
        }
        set_press(m, HIT_NONE);
        if (m->start.y < APPS_HEADER || abs(travel) < abs(ring ? dy : dx) ||
            !apps_layout_limit(v)) {
            m->tracking = false;
            return;
        }
        m->dragging = true;
    }
    if (travel == m->travel) return;
    const uint32_t elapsed = lv_tick_elaps(m->moved_at);
    if (elapsed) {
        /* 用整数像素/秒估算速度，限制惯性距离。 */
        int speed = (travel - m->travel) * 1000 / (int)elapsed;
        m->speed = (m->speed + speed * 2) / 3;
    }
    m->moved_at = lv_tick_get();
    m->travel = travel;
    const int dest = apps_layout_clamp(v, m->origin + travel);
    if (dest != v->offset[v->mode]) move_to(m, dest);
}

static void release_drag(struct menu *m)
{
    const struct apps_layout *v = &m->layout;
    const int current = v->offset[v->mode];
    int speed = lv_tick_elaps(m->moved_at) < 100 ? m->speed : 0;
    int dest;
    if (v->mode == APPS_RING) {
        const bool flip = abs(m->travel) >= 44 || (abs(m->travel) >= 18 && abs(speed) >= 380);
        dest = m->origin + (flip ? (m->travel > 0 ? APPS_WIDTH : -APPS_WIDTH) : 0);
    } else {
        int inertia = speed / 8;
        dest = current + (inertia < -220 ? -220 : inertia > 220 ? 220 : inertia);
    }
    dest = apps_layout_clamp(v, dest);
    if (dest != current) {
        animate(m, move_to, current, dest, v->mode == APPS_RING ? 200 : 260,
                lv_anim_path_ease_out, NULL);
    }
    m->dragging = m->tracking = false;
}

static void menu_event(lv_event_t *event)
{
    struct menu *m = lv_event_get_user_data(event);
    if (lv_event_get_target(event) != lv_event_get_current_target(event)) return;
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_DELETE) {
        lv_anim_delete(m, NULL);
        lv_free(m);
        return;
    }
    if (code == LV_EVENT_SCREEN_UNLOAD_START || code == LV_EVENT_PRESS_LOST) {
        m->tracking = m->dragging = false;
        set_press(m, HIT_NONE);
        stop_scroll(m);
        if (code == LV_EVENT_SCREEN_UNLOAD_START) {
            lv_anim_delete(m, unfold);
            if (m->unfold != 1000) unfold(m, 1000);
        }
        return;
    }
    if (code == LV_EVENT_LONG_PRESSED) {
        if (!m->dragging) set_press(m, HIT_NONE);
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
        code != LV_EVENT_RELEASED && code != LV_EVENT_SHORT_CLICKED) return;
    lv_indev_t *input = lv_indev_active();
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
        m->dragging = m->tracking = false;
        set_press(m, HIT_NONE);
        if (lv_anim_get(m, unfold)) return;
        bool scrolling = lv_anim_get(m, move_to) != NULL;
        stop_scroll(m);
        m->tracking = true;
        m->origin = m->layout.offset[m->layout.mode];
        m->speed = m->travel = 0;
        m->moved_at = lv_tick_get();
        m->start = point;
        /* 滚动中的轻点只停止惯性，顶部的切换和返回仍然立即可用。 */
        if (!scrolling || point.y < APPS_HEADER) set_press(m, hit_test(m, point));
    } else if (m->tracking && code == LV_EVENT_PRESSING) {
        track(m, point);
    } else if (m->tracking && code == LV_EVENT_RELEASED) {
        track(m, point);
        if (m->dragging) release_drag(m);
        else m->tracking = false;
    } else if (code == LV_EVENT_SHORT_CLICKED && m->pressed != HIT_NONE) {
        int index = m->pressed;
        set_press(m, HIT_NONE);
        if (hit_test(m, point) == index) activate(m, index);
    }
}

static void create_content(struct menu *m)
{
    lv_obj_t *area = block(m->screen, 0, 0);
    m->content = area;
    place(area, 0, APPS_HEADER, APPS_WIDTH, APPS_HEIGHT - APPS_HEADER);
    m->highlight = block(area, 0x202228, 18);
    for (int i = 0; i < APPS_MAX_VISIBLE; ++i) m->icons[i] = p6_image(area, P6_CLOCK);
    for (int i = 0; i < ROWS; ++i) {
        struct row *r = &m->rows[i];
        r->name = p6_image(area, P6_NAME_RUN);
        r->line = block(area, 0x242527, 0);
        lv_obj_set_size(r->line, 137, 1);
        r->chevron = p6_image(area, P6_CHEVRON);
#ifdef AIWATCH_MENU_PREVIEW
        r->sample = sample_label(area);
#endif
    }
    for (int i = 0; i < MAX_DOTS; ++i) m->dots[i] = block(area, 0x54585f, 3);
    m->track = block(area, 0x1c1d20, 2);
    place(m->track, 233, 25, 3, 162);
    m->thumb = block(area, 0xa0a4ac, 2);
}

lv_obj_t *apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                              lv_obj_t *settings, lv_obj_t *clock_page,
                              lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                              lv_obj_t *stats, const struct apps_config *config)
{
    struct menu *m = lv_malloc(sizeof *m);
    if (!m) return NULL;
    lv_obj_t *apps = lv_obj_create(NULL);
    if (!apps) {
        lv_free(m);
        return NULL;
    }
    *m = (struct menu){
        .screen = apps, .home = home, .pressed = HIT_NONE, .unfold = 1000,
        .entries = {
            [RUN]      = {P6_RUN,      P6_NAME_RUN,      motion},
            [CLOCK]    = {P6_CLOCK,    P6_NAME_CLOCK,    clock_page},
            [HEALTH]   = {P6_HEALTH,   P6_NAME_HEALTH,   heart_rate},
            [VOICE]    = {P6_VOICE,    P6_NAME_VOICE,    voice},
            [SETTINGS] = {P6_SETTINGS, P6_NAME_SETTINGS, settings},
            [INFO]     = {P6_INFO,     P6_NAME_INFO,     info},
            [STATS]    = {P6_STATS,    P6_NAME_STATS,    stats},
        },
        .layout = {.count = APP_COUNT},
    };
    if (config) m->config = *config;
    if (m->config.initial_layout < APPS_MODE_COUNT) m->layout.mode = m->config.initial_layout;
    lv_obj_set_style_bg_color(apps, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(apps, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(apps, false);
    lv_obj_set_clickable(apps, true);
    lv_obj_add_event_cb(apps, menu_event, LV_EVENT_ALL, m);
    m->title = p6_image(apps, P6_TITLE);
    lv_obj_set_pos(m->title, 98, 16);
    m->back = p6_image(apps, P6_BACK);
    lv_obj_set_pos(m->back, 12, 11);
    m->next = p6_image(apps, P6_MODE_HONEY);
    lv_obj_set_pos(m->next, 194, 11);
#ifdef AIWATCH_MENU_PREVIEW
    m->sample_title = sample_label(apps);
    if (m->config.preview_count == 15 || m->config.preview_count == 30) {
        m->layout.count = (int)m->config.preview_count;
        m->sample = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(m->sample, lv_color_black(), 0);
        lv_obj_set_scrollable(m->sample, false);
        m->sample_icon = p6_image(m->sample, P6_DEMO_0);
        lv_obj_align(m->sample_icon, LV_ALIGN_CENTER, 0, -44);
        m->sample_name = sample_label(m->sample);
        add_navigation_button(m->sample, apps, switch_screen);
    }
#endif
    create_content(m);
    update_mode(m);
    lv_obj_set_clickable(home, true);
    lv_obj_add_event_cb(home, from_home, LV_EVENT_SHORT_CLICKED, m);

    lv_obj_add_event_cb(info, reset_info, LV_EVENT_SCREEN_UNLOAD_START, NULL);
    for (int i = 0; i < APP_COUNT; ++i) {
        /* 运动和健康页自带分层返回，底部留给页面自己的操作。 */
        if (i != STATS && i != RUN && i != HEALTH)
            add_navigation_button(m->entries[i].page, apps, i == INFO ? leave_info : switch_screen);
    }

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
