#include <limits.h>
#include <string.h>

#include "tests/check.h"
#include "ui/drawing/canvas.h"
#include "ui/drawing/font.h"
#include "ui/drawing/text.h"
#include "ui/drawing/utf8.h"

enum
{
    WIDTH = 20,
    HEIGHT = 12,
    INK = 0xffffff
};

static ui_color pixels[WIDTH * HEIGHT];
static struct ui_canvas canvas = {pixels, WIDTH, HEIGHT};

static ui_color pixel_at(int x, int y)
{
    return pixels[y * WIDTH + x];
}

static int count_ink(void)
{
    int count = 0;
    for (int i = 0; i < WIDTH * HEIGHT; i++)
    {
        count += pixels[i] == INK;
    }
    return count;
}

static void clear(void)
{
    memset(pixels, 0, sizeof pixels);
}

static void test_fill_rect_covers_exactly_its_area(void)
{
    clear();
    ui_fill_rect(&canvas, (struct ui_rect){2, 3, 4, 5}, INK);
    CHECK(count_ink() == 4 * 5);
    CHECK(pixel_at(2, 3) == INK && pixel_at(5, 7) == INK);
    CHECK(pixel_at(1, 3) == 0 && pixel_at(6, 7) == 0);
}

static void test_shapes_are_clipped_to_the_canvas(void)
{
    clear();
    ui_fill_rect(&canvas, (struct ui_rect){-3, -3, 5, 5}, INK);
    CHECK(count_ink() == 2 * 2);

    clear();
    ui_fill_rect(&canvas, (struct ui_rect){WIDTH, 0, 5, 5}, INK);
    ui_fill_rect(&canvas, (struct ui_rect){0, 0, -5, 5}, INK);
    CHECK(count_ink() == 0);

    ui_fill_rect(&canvas, (struct ui_rect){WIDTH - 1, 0, INT_MAX, INT_MAX}, INK);
    CHECK(count_ink() == HEIGHT);
}

static void test_outline_leaves_the_inside_empty(void)
{
    clear();
    ui_outline_rect(&canvas, (struct ui_rect){1, 1, 6, 5}, 1, INK);
    CHECK(count_ink() == 6 * 5 - 4 * 3);
    CHECK(pixel_at(1, 1) == INK && pixel_at(6, 5) == INK);
    CHECK(pixel_at(2, 2) == 0);
}

static void test_utf8(void)
{
    /* 1, 2, 3 and 4 byte characters */
    const char *text = "a\xC3\xA9\xE1\x83\x90\xF0\x9F\x94\x91";
    CHECK(utf8_next(&text) == 'a');
    CHECK(utf8_next(&text) == 0xE9);
    CHECK(utf8_next(&text) == 0x10D0);
    CHECK(utf8_next(&text) == 0x1F511);
    CHECK(utf8_next(&text) == 0);
    CHECK(utf8_next(&text) == 0);
}

static void test_invalid_utf8(void)
{
    const char *const invalid[] = {
        "\x80",             /* continuation byte with nothing to continue */
        "\xC0\xAF",         /* '/' in more bytes than it needs */
        "\xED\xA0\x80",     /* surrogate */
        "\xF4\x90\x80\x80", /* past the last character */
        "\xE1\x83",         /* cut short */
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++)
    {
        const char *text = invalid[i];
        CHECK(utf8_next(&text) == UTF8_INVALID);
        CHECK(utf8_next(&text) == 0);
    }
}

static bool glyphs_are_equal(uint32_t a, uint32_t b)
{
    for (int row = 0; row < FONT_GLYPH_HEIGHT; row++)
    {
        for (int column = 0; column < FONT_GLYPH_WIDTH; column++)
        {
            if (font_has_pixel(a, column, row) != font_has_pixel(b, column, row))
            {
                return false;
            }
        }
    }
    return true;
}

/* In a password manager, no two characters may look the same. */
static void test_every_glyph_is_unique(void)
{
    const uint32_t missing = 0x7F;
    for (uint32_t a = ' '; a <= missing; a++)
    {
        for (uint32_t b = a + 1; b <= missing; b++)
        {
            CHECK(!glyphs_are_equal(a, b));
        }
    }
    CHECK(glyphs_are_equal(missing, 0x10D0));
}

static void test_text_size_matches_what_is_drawn(void)
{
    struct ui_text_style style = {.color = INK, .scale = 1};
    struct ui_size size = ui_measure_text("HH", style);
    CHECK(size.width == 11 && size.height == 9);
    CHECK(ui_measure_text("", style).width == 0);

    clear();
    ui_draw_text(&canvas, 0, 0, "HH", style);
    CHECK(count_ink() == 2 * 17);
    CHECK(pixel_at(size.width - 1, 0) == INK);
    CHECK(pixel_at(size.width, 0) == 0);

    struct ui_text_style doubled = {.color = INK, .scale = 2};
    clear();
    ui_draw_text(&canvas, 0, -2, "-", doubled);
    CHECK(count_ink() == 5 * 2 * 2);
}

static void test_long_text_is_cut_off(void)
{
    static ui_color wide_pixels[100 * HEIGHT];
    struct ui_canvas wide = {wide_pixels, 100, HEIGHT};
    struct ui_text_style style = {.color = INK, .scale = 1};
    int character_width = ui_character_width(style);

    for (int width = 0; width <= 60; width++)
    {
        struct ui_rect area = {20, 0, width, HEIGHT};
        memset(wide_pixels, 0, sizeof wide_pixels);
        ui_draw_text_fitted(&wide, area, "WWWWWWWW", style);
        for (int i = 0; i < 100 * HEIGHT; i++)
        {
            int x = i % 100;
            bool is_inside = x >= area.x && x < area.x + width;
            CHECK(is_inside || wide_pixels[i] == 0);
        }
    }

    /* Exactly as wide as the text: nothing is cut. One less: it ends in dots. */
    static ui_color expected[100 * HEIGHT];
    struct ui_canvas expected_canvas = {expected, 100, HEIGHT};
    struct ui_rect area = {0, 0, ui_measure_text("abcdef", style).width, HEIGHT};
    int y = (HEIGHT - ui_capital_height(style)) / 2;
    memset(wide_pixels, 0, sizeof wide_pixels);
    ui_draw_text_fitted(&wide, area, "abcdef", style);
    ui_draw_text(&expected_canvas, 0, y, "abcdef", style);
    CHECK(memcmp(expected, wide_pixels, sizeof expected) == 0);

    area.width -= character_width;
    memset(wide_pixels, 0, sizeof wide_pixels);
    memset(expected, 0, sizeof expected);
    ui_draw_text_fitted(&wide, area, "abcdef", style);
    ui_draw_text(&expected_canvas, 0, y, "ab...", style);
    CHECK(memcmp(expected, wide_pixels, sizeof expected) == 0);
}

static void test_wrapped_text(void)
{
    enum
    {
        SIDE = 100
    };
    static ui_color wrapped[SIDE * SIDE];
    static ui_color expected[SIDE * SIDE];
    struct ui_canvas wrapped_canvas = {wrapped, SIDE, SIDE};
    struct ui_canvas expected_canvas = {expected, SIDE, SIDE};
    struct ui_text_style style = {.color = INK, .scale = 1};
    int three_wide = ui_measure_text("abc", style).width;
    int one_line = ui_measure_wrapped_text("abc", three_wide, style);
    int two_lines = ui_measure_wrapped_text("abcd", three_wide, style);

    CHECK(one_line == ui_measure_text("abc", style).height && two_lines > 2 * one_line);
    CHECK(ui_measure_wrapped_text("", three_wide, style) == one_line);
    CHECK(ui_measure_wrapped_text("abcdefghi", three_wide, style) >
          ui_measure_wrapped_text("abcdef", three_wide, style));
    CHECK(ui_measure_wrapped_text("ab", -5, style) == two_lines); /* one a line */

    int height =
        ui_draw_text_wrapped(&wrapped_canvas, 10, 20, three_wide, "abcdefg", style);
    int line_height = two_lines - one_line;
    ui_draw_text(&expected_canvas, 10, 20, "abc", style);
    ui_draw_text(&expected_canvas, 10, 20 + line_height, "def", style);
    ui_draw_text(&expected_canvas, 10, 20 + 2 * line_height, "g", style);
    CHECK(memcmp(wrapped, expected, sizeof wrapped) == 0);
    CHECK(height == one_line + 2 * line_height);
}

int main(void)
{
    test_wrapped_text();
    test_long_text_is_cut_off();
    test_fill_rect_covers_exactly_its_area();
    test_shapes_are_clipped_to_the_canvas();
    test_outline_leaves_the_inside_empty();
    test_utf8();
    test_invalid_utf8();
    test_every_glyph_is_unique();
    test_text_size_matches_what_is_drawn();
    return report_checks("drawing");
}
