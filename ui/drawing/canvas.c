#include "ui/drawing/canvas.h"

#include <stddef.h>

struct ui_rect ui_canvas_bounds(const struct ui_canvas *canvas)
{
    return (struct ui_rect){0, 0, canvas->width, canvas->height};
}

void ui_fill(struct ui_canvas *canvas, ui_color color)
{
    ui_fill_rect(canvas, ui_canvas_bounds(canvas), color);
}

void ui_fill_rect(struct ui_canvas *canvas, struct ui_rect rect, ui_color color)
{
    struct ui_rect visible = ui_rect_intersection(rect, ui_canvas_bounds(canvas));

    for (int y = visible.y; y < visible.y + visible.height; y++)
    {
        ui_color *row = canvas->pixels + (size_t)y * (size_t)canvas->width;
        for (int x = visible.x; x < visible.x + visible.width; x++)
        {
            row[x] = color;
        }
    }
}

void ui_outline_rect(struct ui_canvas *canvas, struct ui_rect rect, int thickness,
                     ui_color color)
{
    struct ui_rect top = {rect.x, rect.y, rect.width, thickness};
    struct ui_rect bottom = {rect.x, rect.y + rect.height - thickness, rect.width,
                             thickness};
    struct ui_rect left = {rect.x, rect.y, thickness, rect.height};
    struct ui_rect right = {rect.x + rect.width - thickness, rect.y, thickness,
                            rect.height};

    ui_fill_rect(canvas, top, color);
    ui_fill_rect(canvas, bottom, color);
    ui_fill_rect(canvas, left, color);
    ui_fill_rect(canvas, right, color);
}
