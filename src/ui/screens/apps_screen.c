#include "apps_screen.h"

#include <stdint.h>
#include <string.h>

enum { APPS_PAGE_HEIGHT = 144 };

static int32_t display_width(lv_obj_t *obj)
{
    return lv_display_get_horizontal_resolution(lv_obj_get_display(obj));
}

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

/* 每个子页占一个屏宽，横滑交给父容器，由父容器按页吸附。 */
static lv_obj_t *create_apps_page(lv_obj_t *pager, int32_t width, int32_t x)
{
    lv_obj_t *page = lv_obj_create(pager);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, width, APPS_PAGE_HEIGHT);
    lv_obj_set_pos(page, x, 0);
    lv_obj_set_scrollable(page, false);
    lv_obj_set_scroll_chain_hor(page, true);
    lv_obj_set_snappable(page, true);
    return page;
}

static void update_apps_page_indicator(lv_event_t *event)
{
    lv_obj_t *pager = lv_event_get_current_target(event);
    lv_obj_t *indicator = lv_event_get_user_data(event);

    /* 越过半个屏宽时切换页码，文字变化时才更新标签。 */
    const char *text = lv_obj_get_scroll_x(pager) < display_width(pager) / 2
                           ? "1 / 2"
                           : "2 / 2";
    if (strcmp(lv_label_get_text(indicator), text) != 0) {
        lv_label_set_text(indicator, text);
    }
}

/* 表针和柱状图只用于绘制，触摸交给外层按钮。 */
static void icon_bar(lv_obj_t *dial, int32_t w, int32_t h, int32_t x, int32_t y)
{
    lv_obj_t *hand = lv_obj_create(dial);
    lv_obj_remove_style_all(hand);
    lv_obj_set_size(hand, w, h);
    lv_obj_align(hand, LV_ALIGN_CENTER, x, y);
    lv_obj_set_style_bg_color(hand, lv_color_hex(0xCFFFF1), 0);
    lv_obj_set_style_bg_opa(hand, LV_OPA_COVER, 0);
    lv_obj_set_clickable(hand, false);
    lv_obj_set_scrollable(hand, false);
}

/* 图标用短按打开应用，从图标上起滑时由父容器翻页。 */
static void add_app_button(lv_obj_t *parent, const char *glyph,
                           const char *text, int32_t x, int32_t y,
                           lv_obj_t *destination)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, 96, 64);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_scrollable(button, false);
    lv_obj_set_scroll_chain_hor(button, true);
    lv_obj_add_event_cb(button, switch_screen, LV_EVENT_SHORT_CLICKED,
                        destination);

    lv_obj_t *icon_bg = lv_obj_create(button);
    lv_obj_remove_style_all(icon_bg);
    lv_obj_set_size(icon_bg, 34, 34);
    lv_obj_set_style_radius(icon_bg, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(icon_bg, lv_color_hex(0x244E75), 0);
    lv_obj_set_style_bg_opa(icon_bg, LV_OPA_COVER, 0);
    /* 圆底负责显示，外层按钮负责接收触摸。 */
    lv_obj_set_clickable(icon_bg, false);
    lv_obj_set_scrollable(icon_bg, false);
    lv_obj_align(icon_bg, LV_ALIGN_CENTER, 0, -11);

    if (glyph && !*glyph) {
        lv_obj_set_style_bg_color(icon_bg, lv_color_hex(0x155957), 0);
        icon_bar(icon_bg, 4, 9, -7, 4);
        icon_bar(icon_bg, 4, 19, 0, -1);
        icon_bar(icon_bg, 4, 14, 7, 1);
    } else if (glyph == NULL) {
        lv_obj_set_style_bg_color(icon_bg, lv_color_hex(0x194A48), 0);
        lv_obj_set_style_border_color(icon_bg, lv_color_hex(0x7BDECA), 0);
        lv_obj_set_style_border_width(icon_bg, 2, 0);
        icon_bar(icon_bg, 2, 11, 0, -4);
        icon_bar(icon_bg, 8, 2, 3, 0);
    } else {
        lv_obj_t *icon = lv_label_create(icon_bg);
        lv_label_set_text(icon, glyph);
        lv_obj_set_style_text_font(icon, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(icon, lv_color_hex(0xF3F4F6), 0);
        lv_obj_center(icon);
    }

    lv_obj_t *caption = lv_label_create(button);
    lv_label_set_text(caption, text);
    lv_obj_set_style_text_color(caption, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(caption, LV_ALIGN_CENTER, 0, 18);
}

void apps_screen_connect(lv_obj_t *home, lv_obj_t *info,
                         lv_obj_t *settings, lv_obj_t *clock_page,
                         lv_obj_t *voice, lv_obj_t *heart_rate, lv_obj_t *motion,
                         lv_obj_t *stats)
{
    lv_obj_t *apps = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(apps, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(apps, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(apps, false);

    lv_obj_t *title = lv_label_create(apps);
    lv_label_set_text(title, "Apps");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

    /* 只滚动图标区域，标题、页码和 Back 按钮留在外面。 */
    int32_t width = display_width(home);
    lv_obj_t *pager = lv_obj_create(apps);
    lv_obj_remove_style_all(pager);
    lv_obj_set_size(pager, width, APPS_PAGE_HEIGHT);
    lv_obj_align(pager, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_set_scroll_dir(pager, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(pager, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_snap_x(pager, LV_SCROLL_SNAP_START);
    lv_obj_set_scroll_one(pager, true);
    lv_obj_set_scroll_elastic(pager, false);

    lv_obj_t *first_page = create_apps_page(pager, width, 0);
    lv_obj_t *second_page = create_apps_page(pager, width, width);

    lv_obj_t *page_indicator = lv_label_create(apps);
    lv_label_set_text(page_indicator, "1 / 2");
    lv_obj_set_style_text_color(page_indicator, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(page_indicator, LV_ALIGN_BOTTOM_RIGHT, -12, -36);
    lv_obj_add_event_cb(pager, update_apps_page_indicator, LV_EVENT_SCROLL,
                        page_indicator);

    add_app_button(first_page, "i", "Info", 16, 4, info);
    add_app_button(first_page, LV_SYMBOL_SETTINGS, "Settings", 128, 4, settings);
    add_app_button(first_page, "M", "Motion", 16, 76, motion);
    add_app_button(first_page, NULL, "Clock", 128, 76, clock_page);
    add_app_button(second_page, "V", "Voice", 16, 4, voice);
    add_app_button(second_page, "H", "Health", 128, 4, heart_rate);
    add_app_button(second_page, "", "Stats", 72, 76, stats);

    /* 轻点表盘本身打开 Apps。 */
    lv_obj_set_clickable(home, true);
    lv_obj_add_event_cb(home, switch_screen, LV_EVENT_SHORT_CLICKED, apps);

    /* 各应用返回同一个 Apps 页面，保留菜单滚动位置。 */
    add_navigation_button(apps, "Back", home);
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
}
