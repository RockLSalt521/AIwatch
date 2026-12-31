#include "p6_art.h"

#include "p6_art.inc"

void p6_set_image(lv_obj_t *image, enum p6_icon icon)
{
    if (lv_image_get_src(image) != art[icon]) lv_image_set_src(image, art[icon]);
}

lv_obj_t *p6_image(lv_obj_t *parent, enum p6_icon icon)
{
    lv_obj_t *image = lv_image_create(parent);
    lv_obj_set_clickable(image, false);
    lv_obj_set_scrollable(image, false);
    p6_set_image(image, icon);
    return image;
}
