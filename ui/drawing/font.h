/*
 * The built-in font. Each glyph is a small grid of on and off pixels.
 *
 * This only answers "which pixels make up this character?". See text.h for
 * drawing whole strings.
 */
#ifndef UI_DRAWING_FONT_H
#define UI_DRAWING_FONT_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    FONT_GLYPH_WIDTH = 5,
    FONT_GLYPH_HEIGHT = 9,
    FONT_CAPITAL_HEIGHT = 7, /* the rows below hold the tails of g, j, p, q, y */
    FONT_GLYPH_SPACING = 1
};

/* Characters the font does not have look like an empty box. */
bool font_has_pixel(uint32_t character, int column, int row);

#endif
