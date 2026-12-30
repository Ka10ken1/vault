#include "ui/drawing/text.h"

#include <stdbool.h>
#include <stddef.h>

#include "ui/drawing/font.h"
#include "ui/drawing/utf8.h"

int ui_character_width(struct ui_text_style style)
{
    return (FONT_GLYPH_WIDTH + FONT_GLYPH_SPACING) * style.scale;
}

int ui_capital_height(struct ui_text_style style)
{
    return FONT_CAPITAL_HEIGHT * style.scale;
}

struct ui_size ui_measure_text(const char *text, struct ui_text_style style)
{
    int character_count = 0;

    while (utf8_next(&text) != 0)
    {
        character_count++;
    }
    if (character_count == 0)
    {
        return (struct ui_size){0, FONT_GLYPH_HEIGHT * style.scale};
    }

    int space_after_last = FONT_GLYPH_SPACING * style.scale;
    return (struct ui_size){
        .width = character_count * ui_character_width(style) - space_after_last,
        .height = FONT_GLYPH_HEIGHT * style.scale,
    };
}

void ui_draw_character(struct ui_canvas *canvas, int x, int y, uint32_t character,
                       struct ui_text_style style)
{
    for (int row = 0; row < FONT_GLYPH_HEIGHT; row++)
    {
        for (int column = 0; column < FONT_GLYPH_WIDTH; column++)
        {
            if (font_has_pixel(character, column, row))
            {
                struct ui_rect pixel = {
                    .x = x + column * style.scale,
                    .y = y + row * style.scale,
                    .width = style.scale,
                    .height = style.scale,
                };
                ui_fill_rect(canvas, pixel, style.color);
            }
        }
    }
}

void ui_draw_text(struct ui_canvas *canvas, int x, int y, const char *text,
                  struct ui_text_style style)
{
    uint32_t character;

    while ((character = utf8_next(&text)) != 0 && x < canvas->width)
    {
        ui_draw_character(canvas, x, y, character, style);
        x += ui_character_width(style);
    }
}

/* Text looks centered when its capitals are, so this leaves out the tails. */
static struct ui_rect center_vertically(struct ui_rect area, struct ui_text_style style)
{
    struct ui_size size = {area.width, ui_capital_height(style)};
    return ui_rect_centered(area, size);
}

void ui_draw_text_fitted(struct ui_canvas *canvas, struct ui_rect area, const char *text,
                         struct ui_text_style style)
{
    static const char ENDING[] = "...";
    struct ui_rect line = center_vertically(area, style);
    int x = line.x;
    int end = line.x + line.width;
    bool is_cut = ui_measure_text(text, style).width > line.width;
    int text_end = is_cut ? end - ui_measure_text(ENDING, style).width : end;

    uint32_t character;
    while ((character = utf8_next(&text)) != 0 &&
           x + FONT_GLYPH_WIDTH * style.scale <= text_end)
    {
        ui_draw_character(canvas, x, line.y, character, style);
        x += ui_character_width(style);
    }
    if (is_cut && text_end >= line.x)
    {
        ui_draw_text(canvas, x, line.y, ENDING, style);
    }
}

void ui_draw_text_centered(struct ui_canvas *canvas, struct ui_rect area,
                           const char *text, struct ui_text_style style)
{
    int text_width = ui_measure_text(text, style).width;
    if (text_width > area.width)
    {
        ui_draw_text_fitted(canvas, area, text, style);
        return;
    }
    struct ui_rect line = center_vertically(area, style);
    ui_draw_text(canvas, line.x + (line.width - text_width) / 2, line.y, text, style);
}

void ui_draw_dots(struct ui_canvas *canvas, int x, int y, int count,
                  struct ui_text_style style)
{
    struct ui_size dot = {3 * style.scale, 3 * style.scale};
    struct ui_rect character = {x, y, ui_character_width(style),
                                ui_capital_height(style)};
    for (int i = 0; i < count; i++)
    {
        ui_fill_rect(canvas, ui_rect_centered(character, dot), style.color);
        character.x += character.width;
    }
}

/* Without a canvas it only measures. Breaks lines anywhere, as passwords need. */
static int wrap_text(struct ui_canvas *canvas, int x, int y, int width, const char *text,
                     struct ui_text_style style)
{
    const int space_between_lines = 2 * style.scale;
    int line_height = FONT_GLYPH_HEIGHT * style.scale + space_between_lines;
    int columns = (width + FONT_GLYPH_SPACING * style.scale) / ui_character_width(style);
    int column = 0;
    int line = 0;

    if (columns < 1)
    {
        columns = 1;
    }
    uint32_t character;
    while ((character = utf8_next(&text)) != 0)
    {
        if (column == columns)
        {
            column = 0;
            line++;
        }
        if (canvas != NULL)
        {
            ui_draw_character(canvas, x + column * ui_character_width(style),
                              y + line * line_height, character, style);
        }
        column++;
    }
    return (line + 1) * line_height - space_between_lines;
}

int ui_draw_text_wrapped(struct ui_canvas *canvas, int x, int y, int width,
                         const char *text, struct ui_text_style style)
{
    return wrap_text(canvas, x, y, width, text, style);
}

int ui_measure_wrapped_text(const char *text, int width, struct ui_text_style style)
{
    return wrap_text(NULL, 0, 0, width, text, style);
}
