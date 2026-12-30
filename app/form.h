/*
 * A panel with a title, text fields and buttons. The screens that ask for a master
 * password are forms, and so are the questions whether the user is sure.
 */
#ifndef APP_FORM_H
#define APP_FORM_H

#include <stdbool.h>

#include "crypto/bytes.h"
#include "ui/ui.h"

enum
{
    FORM_MAX_FIELDS = 3,
    FORM_MAX_BUTTONS = 2,

    FORM_MAIN_BUTTON = 0 /* stands out; Enter in the last field uses it too */
};

struct form_field
{
    const char *label;
    struct ui_text_field input;
};

struct form
{
    const char *title;
    const char *hint; /* below the title, or NULL */
    const char
        *notice; /* below the buttons, or NULL; needs fields; goes away when typing */

    struct form_field fields[FORM_MAX_FIELDS];
    int field_count;
    struct ui_button buttons[FORM_MAX_BUTTONS];
    int button_count;
    int used_button; /* set together with UI_ACTIVATED */
};

/* Focuses the first field, or the main button if there are no fields. */
void form_focus_start(struct form *form);

/* Wipes the text of all fields. */
void form_clear(struct form *form);

/* The text of a field, as a password. Belongs to the form. */
struct byte_span form_password(const struct form *form, int field);

/* UI_ACTIVATED means that a button was used. */
enum ui_response form_handle_event(struct form *form, const struct ui_event *event);

/* Draws the panel in the middle of the area. */
void form_draw(struct form *form, struct ui_canvas *canvas, struct ui_rect area);

#endif
