#ifndef AIWATCH_APPS_LAYOUT_H
#define AIWATCH_APPS_LAYOUT_H

enum apps_mode { APPS_RING, APPS_HONEY, APPS_LIST, APPS_MODE_COUNT };
enum { APPS_HEADER = 50, APPS_WIDTH = 240, APPS_HEIGHT = 280,
       APPS_PAGE = 7, APPS_STRIDE = 54, APPS_MAX_VISIBLE = 16 };

struct apps_cell {
    int index;
    int x, y;    /* 屏幕坐标，图标中心 */
    int size;    /* 直径 */
};

struct apps_layout {
    int count;
    enum apps_mode mode;
    int offset[APPS_MODE_COUNT]; /* 像素，三种布局分别保留 */
};

int apps_layout_limit(const struct apps_layout *v);
int apps_layout_clamp(const struct apps_layout *v, int offset);
int apps_layout_page(const struct apps_layout *v);
/* 仅计算可见图标。逻辑位置和触摸命中使用同一份数据。 */
int apps_layout_cells(const struct apps_layout *v, int unfold,
                      struct apps_cell cells[APPS_MAX_VISIBLE]);
#endif
