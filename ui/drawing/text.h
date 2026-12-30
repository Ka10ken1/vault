/* Measuring and drawing single lines of UTF-8 text. */
#ifndef UI_DRAWING_TEXT_H
#define UI_DRAWING_TEXT_H

#include "ui/drawing/canvas.h"
#include "ui/drawing/geometry.h"

struct ui_text_style
{
    ui_color color;
    int scale; /* each pixel of the font becomes a square this wide */
};

/* Every character is equally wide. This includes the gap after it. */
int ui_character_width(struct ui_text_style style);

/* From the top of a capital letter to its foot, without tails as in g or y. */
int ui_capital_height(struct ui_text_style style);

struct ui_size ui_measure_text(const char *text, struct ui_text_style style);

/* (x, y) is the top left corner of the first character. */
void ui_draw_text(struct ui_canvas *canvas, int x, int y, const char *text,
                  struct ui_text_style style);

void ui_draw_character(struct ui_canvas *canvas, int x, int y, uint32_t character,
                       struct ui_text_style style);

/* Starts at the left of `area`. Text that is too long is cut off and ends in "...". */
void ui_draw_text_fitted(struct ui_canvas *canvas, struct ui_rect area, const char *text,
                         struct ui_text_style style);

/* Dots in place of characters, for text that others should not see. */
void ui_draw_dots(struct ui_canvas *canvas, int x, int y, int count,
                  struct ui_text_style style);

/* Draws text on as many lines as it needs, and returns their height together. */
int ui_draw_text_wrapped(struct ui_canvas *canvas, int x, int y, int width,
                         const char *text, struct ui_text_style style);

/* The same height, without drawing. */
int ui_measure_wrapped_text(const char *text, int width, struct ui_text_style style);

/* Draws text in the middle of `area`, or fitted if it is too long. */
void ui_draw_text_centered(struct ui_canvas *canvas, struct ui_rect area,
                           const char *text, struct ui_text_style style);

#endif
