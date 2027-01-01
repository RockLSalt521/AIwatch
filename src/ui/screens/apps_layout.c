#include "apps_layout.h"

#include <math.h>
#include <stdlib.h>

static int honey_row(int i)
{
    return 2 * (i / 5) + (i % 5 >= 2);
}

static int honey_y(int count, int row)
{
    return count <= 7 ? 96 + 63 * row : 80 + 57 * row;
}

int apps_layout_limit(const struct apps_layout *v)
{
    if (v->mode == APPS_RING) return (v->count - 1) / APPS_PAGE * APPS_WIDTH;
    int end = v->mode == APPS_LIST ? APPS_HEADER + v->count * APPS_STRIDE + 14
                                   : honey_y(v->count, honey_row(v->count - 1)) + 31;
    return end > APPS_HEIGHT ? end - APPS_HEIGHT : 0;
}

int apps_layout_clamp(const struct apps_layout *v, int offset)
{
    const int limit = apps_layout_limit(v);
    return offset < 0 ? 0 : offset > limit ? limit : offset;
}

int apps_layout_page(const struct apps_layout *v)
{
    return (v->offset[APPS_RING] + APPS_WIDTH / 2) / APPS_WIDTH;
}

static int ring_cells(const struct apps_layout *v, int unfold, struct apps_cell *cells)
{
    const int offset = v->offset[APPS_RING];
    const int first = offset / APPS_WIDTH;
    int used = 0;
    /* 整页时只排当前页，拖动时最多同时排两页。中心最后绘制。 */
    for (int p = first; p <= first + 1; ++p) {
        const int dx = p * APPS_WIDTH - offset;
        const int base = p * APPS_PAGE;
        if (dx >= APPS_WIDTH || base >= v->count) break;
        const int left = v->count - base;
        const int n = left < APPS_PAGE ? left : APPS_PAGE;
        const int scale = 1000 - abs(dx) * 180 / APPS_WIDTH;
        const int radius = v->count <= APPS_PAGE ? 82 : 76;
        const int center = n == 1 ? 140 : v->count <= APPS_PAGE ? 155 : 152;
        for (int j = n - 1; j >= 0; --j) {
            int x = 120 + dx, y = center;
            if (j) {
                const double a = (j - 1) * 6.283185307179586 / (n - 1);
                double r = radius * (double)unfold * scale / 1000000.0;
                x += (int)lround(r * sin(a));
                y -= (int)lround(r * cos(a));
            }
            const int size = ((j ? 46 : 58) * scale + 500) / 1000;
            if (x + size / 2 < 0 || x - size / 2 >= APPS_WIDTH) continue;
            cells[used++] = (struct apps_cell){base + j, x, y, size};
        }
    }
    return used;
}

int apps_layout_cells(const struct apps_layout *v, int unfold,
                      struct apps_cell cells[APPS_MAX_VISIBLE])
{
    if (v->mode == APPS_RING) return ring_cells(v, unfold, cells);
    const int offset = v->offset[v->mode];
    int used = 0;
    if (v->mode == APPS_LIST) {
        for (int i = offset / APPS_STRIDE; i < v->count; ++i) {
            int y = 84 + i * APPS_STRIDE - offset;
            if (y - APPS_STRIDE / 2 >= APPS_HEIGHT) break;
            cells[used++] = (struct apps_cell){i, 38, y, 36};
        }
        return used;
    }

    /* 蜂窝前七项沿用星轨的空间关系，外加应用从下一行继续排。 */
    static const int order[] = {6, 1, 5, 0, 2, 4, 3};
    for (int i = 0; i < v->count && used < APPS_MAX_VISIBLE; ++i) {
        const int row = honey_row(i);
        const int y = honey_y(v->count, row) - offset;
        if (y < APPS_HEADER - 30) continue;
        if (y >= APPS_HEIGHT + 30) break;
        const int start = i / 5 * 5 + (row % 2 ? 2 : 0);
        int n = row % 2 ? 3 : 2;
        if (v->count - start < n) n = v->count - start;
        const int x = 120 + (2 * (i - start) - n + 1) * 36;
        const int dx = x - 120, dy = y - 159;
        const int d2 = dx * dx / 2 + dy * dy;
        /* 中央最大 59 px，沿边缘逐步缩至 35 px。 */
        const int size = 35 + 24 * 6000 / (6000 + d2);
        const int index = v->count >= 7 && i < 7 ? order[i] : i;
        cells[used++] = (struct apps_cell){index, x, y, size};
    }
    return used;
}
