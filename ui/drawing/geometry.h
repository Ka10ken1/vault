/* Sizes and rectangles, in pixels. The origin is the top left corner. */
#ifndef UI_DRAWING_GEOMETRY_H
#define UI_DRAWING_GEOMETRY_H

#include <stdbool.h>

struct ui_size
{
    int width;
    int height;
};

struct ui_rect
{
    int x;
    int y;
    int width;
    int height;
};

bool ui_rect_contains(struct ui_rect rect, int x, int y);

/* The part two rectangles share. Its width and height are 0 if there is none. */
struct ui_rect ui_rect_intersection(struct ui_rect a, struct ui_rect b);

/* A rectangle of the given size in the middle of another one. */
struct ui_rect ui_rect_centered(struct ui_rect outer, struct ui_size size);

#endif
