#include "info_screen.h"
#include "aiwatch_version.h"
#include "ui/components/clock_controls.h"

#include <stdio.h>
#include <string.h>

enum { ACTIVE = 0x166D63, PANEL = 0x24374B, WHITE = 0xF3F4F6,
       MUTED = 0xB7CADF, GREEN = 0x64EBBE, BLUE = 0x79C8FF };

static void select_tab(struct info_screen_view *v, bool system)
{
    v->show_system = system;
    lv_obj_set_hidden(v->about, system);
    lv_obj_set_hidden(v->system, !system);
    lv_obj_set_style_bg_color(v->about_tab, lv_color_hex(system ? PANEL : ACTIVE), 0);
    lv_obj_set_style_bg_color(v->system_tab, lv_color_hex(system ? ACTIVE : PANEL), 0);
}

static void on_tab(lv_event_t *event)
{
    struct info_screen_view *v = lv_event_get_user_data(event);
    /* 离开 Info 后，下次进入仍然优先显示版本。 */
    select_tab(v, lv_event_get_current_target(event) == v->system_tab);
}

static lv_obj_t *content(lv_obj_t *screen)
{
    lv_obj_t *area = lv_obj_create(screen);
    lv_obj_remove_style_all(area);
    lv_obj_set_size(area, 218, 154);
    lv_obj_align(area, LV_ALIGN_TOP_MID, 0, 53);
    lv_obj_set_scrollable(area, false);
    return area;
}

static lv_obj_t *add_row(lv_obj_t *area, const char *name, int row, uint32_t color)
{
    int y = 3 + row * 25;
    lv_obj_t *key = clock_label(area, name, LV_FONT_DEFAULT, MUTED, 0, 0);
    lv_obj_align(key, LV_ALIGN_TOP_LEFT, 10, y);
    lv_obj_t *value = clock_label(area, "--", LV_FONT_DEFAULT, color, 0, 0);
    lv_obj_align(value, LV_ALIGN_TOP_RIGHT, -10, y);
    return value;
}

lv_obj_t *info_screen_create(struct info_screen_view *v)
{
    v->screen = clock_page();
    v->about_tab = clock_button(v->screen, 96, 38, -51, 9, ACTIVE);
    v->system_tab = clock_button(v->screen, 96, 38, 51, 9, PANEL);
    clock_button_text(v->about_tab, "About");
    clock_button_text(v->system_tab, "System");
    lv_obj_add_event_cb(v->about_tab, on_tab, LV_EVENT_SHORT_CLICKED, v);
    lv_obj_add_event_cb(v->system_tab, on_tab, LV_EVENT_SHORT_CLICKED, v);
    lv_obj_add_event_cb(v->screen, on_tab, LV_EVENT_SCREEN_UNLOADED, v);

    /* y=212 起留给 Apps 统一添加的 Back。 */
    v->about = content(v->screen);
    clock_label(v->about, "AIWatch", &lv_font_montserrat_20, WHITE, 0, 2);
    clock_label(v->about, "Orange Pi 3B", LV_FONT_DEFAULT, MUTED, 0, 31);
    clock_label(v->about, "LCD 240 x 280   Touch: I2C2", LV_FONT_DEFAULT, MUTED, 0, 52);
    clock_label(v->about, "Git " AIWATCH_GIT_VERSION, &lv_font_montserrat_20, GREEN, 0, 81);
    clock_label(v->about, AIWATCH_BUILD_DATE "   " AIWATCH_BUILD_TIME,
                LV_FONT_DEFAULT, WHITE, 0, 118);

    v->system = content(v->screen);
    v->cpu = add_row(v->system, "CPU (all)", 0, BLUE);
    v->app = add_row(v->system, "App CPU", 1, GREEN);
    v->ram = add_row(v->system, "RAM (all)", 2, BLUE);
    v->rss = add_row(v->system, "App RSS", 3, GREEN);
    v->motion = add_row(v->system, "MPU6050", 4, WHITE);
    v->health = add_row(v->system, "MAX30102", 5, WHITE);
    select_tab(v, false);
    return v->screen;
}

static void set_text(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}

static void set_value(lv_obj_t *label, double number, const char *unit)
{
    char text[24] = "--";
    if (number >= 0) {
        snprintf(text, sizeof text, "%.1f%s", number, unit);
    }
    set_text(label, text);
}

void info_screen_update(struct info_screen_view *v, const struct system_metrics *m,
                        const char *motion, const char *health)
{
    set_value(v->cpu, m->cpu_pct, "%");
    set_value(v->app, m->app_pct, "%");
    set_value(v->ram, m->ram_pct, "%");
    set_value(v->rss, m->rss_mib, " MiB");
    set_text(v->motion, motion);
    set_text(v->health, health);
}
