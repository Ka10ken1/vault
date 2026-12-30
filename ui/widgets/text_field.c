#include "ui/widgets/text_field.h"

#include <string.h>

/* --- Editing ------------------------------------------------------------ */

static enum ui_response insert_character(struct ui_text_field *field, char character)
{
    if (field->length >= UI_TEXT_FIELD_MAX_LENGTH)
    {
        return UI_UNCHANGED;
    }
    char *at_cursor = &field->text[field->cursor];
    size_t bytes_after = (size_t)(field->length - field->cursor);

    memmove(at_cursor + 1, at_cursor, bytes_after);
    *at_cursor = character;
    field->length++;
    field->cursor++;
    return UI_CHANGED;
}

static enum ui_response remove_character(struct ui_text_field *field, int position)
{
    if (position < 0 || position >= field->length)
    {
        return UI_UNCHANGED;
    }
    char *removed = &field->text[position];
    size_t bytes_after = (size_t)(field->length - position - 1);

    memmove(removed, removed + 1, bytes_after);
    field->length--;
    field->text[field->length] = '\0'; /* leave no copy of the last character */
    field->cursor = position;
    return UI_CHANGED;
}

static enum ui_response move_cursor(struct ui_text_field *field, int position)
{
    if (position < 0 || position > field->length || position == field->cursor)
    {
        return UI_UNCHANGED;
    }
    field->cursor = position;
    return UI_CHANGED;
}

enum ui_response ui_text_field_handle_event(struct ui_text_field *field,
                                            const struct ui_event *event)
{
    if (event->kind != UI_KEY_PRESSED || !field->focused)
    {
        return UI_UNCHANGED;
    }

    switch (event->key)
    {
    case UI_KEY_CHARACTER:
        return insert_character(field, event->character);
    case UI_KEY_BACKSPACE:
        return remove_character(field, field->cursor - 1);
    case UI_KEY_DELETE:
        return remove_character(field, field->cursor);
    case UI_KEY_LEFT:
        return move_cursor(field, field->cursor - 1);
    case UI_KEY_RIGHT:
        return move_cursor(field, field->cursor + 1);
    case UI_KEY_HOME:
        return move_cursor(field, 0);
    case UI_KEY_END:
        return move_cursor(field, field->length);
    case UI_KEY_ENTER:
        return event->repeated ? UI_UNCHANGED : UI_ACTIVATED;
    default:
        return UI_UNCHANGED;
    }
}

void ui_text_field_clear(struct ui_text_field *field)
{
    /* Unlike memset, the compiler may not skip this. */
    explicit_bzero(field->text, sizeof field->text);
    field->length = 0;
    field->cursor = 0;
}

void ui_text_field_set_text(struct ui_text_field *field, const char *text)
{
    ui_text_field_clear(field);
    field->length = (int)strnlen(text, UI_TEXT_FIELD_MAX_LENGTH);
    field->cursor = field->length;
    memcpy(field->text, text, (size_t)field->length);
}

/* --- Drawing ------------------------------------------------------------ */

void ui_text_field_draw(const struct ui_text_field *field, struct ui_canvas *canvas,
                        const struct ui_text_field_style *style)
{
    ui_color border = field->focused ? style->focused_border : style->border;
    ui_fill_rect(canvas, field->bounds, style->background);
    ui_outline_rect(canvas, field->bounds, style->border_thickness, border);

    int text_height = ui_capital_height(style->text);
    int character_width = ui_character_width(style->text);
    struct ui_size text_size = {field->bounds.width - 2 * style->padding, text_height};
    struct ui_rect text_area = ui_rect_centered(field->bounds, text_size);

    if (field->length == 0 && field->placeholder != NULL)
    {
        ui_draw_text_fitted(canvas, text_area, field->placeholder, style->placeholder);
    }

    /* When the text does not fit, show its start, or while editing where the cursor is. */
    int characters_that_fit = text_area.width / character_width;
    int first_shown = 0;
    if (field->focused && field->cursor > characters_that_fit)
    {
        first_shown = field->cursor - characters_that_fit;
    }

    int shown_count = field->length - first_shown;
    if (shown_count > characters_that_fit)
    {
        shown_count = characters_that_fit;
    }

    if (field->hides_text)
    {
        ui_draw_dots(canvas, text_area.x, text_area.y, shown_count, style->text);
    }
    else
    {
        for (int i = 0; i < shown_count; i++)
        {
            unsigned char character = (unsigned char)field->text[first_shown + i];
            ui_draw_character(canvas, text_area.x + i * character_width, text_area.y,
                              character, style->text);
        }
    }

    if (field->focused)
    {
        struct ui_rect cursor = {
            .x = text_area.x + (field->cursor - first_shown) * character_width -
                 style->text.scale,
            .y = text_area.y - style->text.scale,
            .width = style->text.scale,
            .height = text_height + 2 * style->text.scale,
        };
        ui_fill_rect(canvas, cursor, style->text.color);
    }
}
