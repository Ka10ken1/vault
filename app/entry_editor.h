/* Text fields for a new or existing entry, and a password generator. */
#ifndef APP_ENTRY_EDITOR_H
#define APP_ENTRY_EDITOR_H

#include <stdbool.h>

#include "app/entry_fields.h"
#include "app/password_generator.h"
#include "store/entries.h"
#include "ui/ui.h"

/* What the user wants, set together with UI_ACTIVATED. */
enum entry_editor_request
{
    ENTRY_EDITOR_SAVE, /* see entry_editor_read() */
    ENTRY_EDITOR_CANCEL
};

/* In the order in which Tab goes through them, after the text fields. */
enum
{
    ENTRY_EDITOR_SAVE_BUTTON,
    ENTRY_EDITOR_CANCEL_BUTTON,
    ENTRY_EDITOR_SHOW_BUTTON,
    ENTRY_EDITOR_SHORTER_BUTTON,
    ENTRY_EDITOR_LONGER_BUTTON,
    ENTRY_EDITOR_SYMBOLS_BUTTON,
    ENTRY_EDITOR_GENERATE_BUTTON,
    ENTRY_EDITOR_BUTTON_COUNT
};

struct entry_editor
{
    bool is_new;
    struct entry original; /* empty for a new entry */
    struct entry typed;    /* only used by entry_editor_read() */

    struct ui_text_field inputs[FIELD_COUNT];
    struct ui_button buttons[ENTRY_EDITOR_BUTTON_COUNT];
    struct password_rules rules;
    const char *notice; /* or NULL; goes away when typing */

    enum entry_editor_request request;
};

/* `entry` is copied. It is NULL for a new one. */
void entry_editor_open(struct entry_editor *editor, const struct entry *entry);

/* Wipes everything the editor knew. */
void entry_editor_close(struct entry_editor *editor);

bool entry_editor_has_changes(const struct entry_editor *editor);

/* The entry as it was typed, modified just now. Belongs to the editor. */
const struct entry *entry_editor_read(struct entry_editor *editor);

enum ui_response entry_editor_handle_event(struct entry_editor *editor,
                                           const struct ui_event *event);
void entry_editor_draw(struct entry_editor *editor, struct ui_canvas *canvas,
                       struct ui_rect area);

#endif
