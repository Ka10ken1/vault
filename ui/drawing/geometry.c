#include "ui/drawing/geometry.h"

#include <stdint.h>

static int64_t smaller(int64_t a, int64_t b)
{
    return a < b ? a : b;
}

static int64_t larger(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

bool ui_rect_contains(struct ui_rect rect, int x, int y)
{
    return x >= rect.x && (int64_t)x < (int64_t)rect.x + rect.width && y >= rect.y &&
           (int64_t)y < (int64_t)rect.y + rect.height;
}

/* Works in 64 bits because x + width may not fit in an int. */
struct ui_rect ui_rect_intersection(struct ui_rect a, struct ui_rect b)
{
    int64_t left = larger(a.x, b.x);
    int64_t top = larger(a.y, b.y);
    int64_t right = smaller((int64_t)a.x + a.width, (int64_t)b.x + b.width);
    int64_t bottom = smaller((int64_t)a.y + a.height, (int64_t)b.y + b.height);

    if (right <= left || bottom <= top)
    {
        return (struct ui_rect){0};
    }
    return (struct ui_rect){
        .x = (int)left,
        .y = (int)top,
        .width = (int)(right - left),
        .height = (int)(bottom - top),
    };
}

struct ui_rect ui_rect_centered(struct ui_rect outer, struct ui_size size)
{
    return (struct ui_rect){
        .x = outer.x + (outer.width - size.width) / 2,
        .y = outer.y + (outer.height - size.height) / 2,
        .width = size.width,
        .height = size.height,
    };
}
