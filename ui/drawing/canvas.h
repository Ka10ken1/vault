/*
 * Pixels to draw on, and the basic shapes.
 *
 * Shapes may lie partly or fully outside the canvas; only what is inside is
 * drawn. Everything else in the UI is built from these functions.
 */
#ifndef UI_DRAWING_CANVAS_H
#define UI_DRAWING_CANVAS_H

#include <stdint.h>

#include "ui/drawing/geometry.h"

typedef uint32_t ui_color; /* 0x00RRGGBB */

struct ui_canvas
{
    ui_color *pixels; /* row by row, with no gaps between rows */
    int width;
    int height;
};

struct ui_rect ui_canvas_bounds(const struct ui_canvas *canvas);

void ui_fill(struct ui_canvas *canvas, ui_color color);
void ui_fill_rect(struct ui_canvas *canvas, struct ui_rect rect, ui_color color);

/* Draws a border just inside the edges of `rect`. */
void ui_outline_rect(struct ui_canvas *canvas, struct ui_rect rect, int thickness,
                     ui_color color);

#endif
