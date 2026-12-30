/*
 * A single line of text that the user can edit.
 *
 * The text lives only inside this struct, never in a copy, so clearing the
 * field really removes a password from it.
 */
#ifndef UI_WIDGETS_TEXT_FIELD_H
#define UI_WIDGETS_TEXT_FIELD_H

#include <stdbool.h>

#include "ui/drawing/canvas.h"
#include "ui/drawing/text.h"
#include "ui/input/event.h"
#include "ui/widgets/widget.h"

enum
{
    UI_TEXT_FIELD_MAX_LENGTH = 255
};

struct ui_text_field
{
    struct ui_rect bounds;
    bool focused;
    bool hides_text;         /* shows a dot for each character */
    const char *placeholder; /* shown while the field is empty, or NULL */

    char text[UI_TEXT_FIELD_MAX_LENGTH + 1];
    int length;
    int cursor; /* how many characters are before it */
};

struct ui_text_field_style
{
    ui_color background;
    ui_color border;
    ui_color focused_border;
    int border_thickness;
    int padding;
    struct ui_text_style text;
    struct ui_text_style placeholder;
};

/* Enter gives UI_ACTIVATED. */
enum ui_response ui_text_field_handle_event(struct ui_text_field *field,
                                            const struct ui_event *event);
void ui_text_field_draw(const struct ui_text_field *field, struct ui_canvas *canvas,
                        const struct ui_text_field_style *style);

/* Replaces the text, and puts the cursor at its end. Text that is too long is cut. */
void ui_text_field_set_text(struct ui_text_field *field, const char *text);

/* Empties the field and overwrites the text in memory. */
void ui_text_field_clear(struct ui_text_field *field);

#endif
