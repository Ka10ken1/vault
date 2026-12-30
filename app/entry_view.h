/* The right side of the open vault: shows the selected entry, and copies its texts. */
#ifndef APP_ENTRY_VIEW_H
#define APP_ENTRY_VIEW_H

#include <stdbool.h>

#include "app/entry_fields.h"
#include "store/entries.h"
#include "ui/ui.h"

/* What the user wants, set together with UI_ACTIVATED. */
enum entry_view_request
{
    ENTRY_VIEW_COPY, /* see `copied_field` */
    ENTRY_VIEW_EDIT,
    ENTRY_VIEW_DELETE
};

enum
{
    /* The first ones copy the field with the same number. */
    ENTRY_VIEW_SHOW_BUTTON = FIELD_COUNT,
    ENTRY_VIEW_EDIT_BUTTON,
    ENTRY_VIEW_DELETE_BUTTON,
    ENTRY_VIEW_BUTTON_COUNT
};

struct entry_view
{
    const struct entry *entry; /* belongs to the vault; NULL if none is selected */
    bool shows_password;
    struct ui_button buttons[ENTRY_VIEW_BUTTON_COUNT];

    enum entry_view_request request;
    enum entry_field copied_field;
};

/* `entry` may be NULL. The password is hidden at first. */
void entry_view_open(struct entry_view *view, const struct entry *entry);

/* Adds the buttons that are there: a field without text cannot be copied. */
void entry_view_add_focus(struct entry_view *view, struct ui_focus_group *group);

enum ui_response entry_view_handle_event(struct entry_view *view,
                                         const struct ui_event *event);

/* `notice` is shown below the entry. It may be NULL. */
void entry_view_draw(struct entry_view *view, struct ui_canvas *canvas,
                     struct ui_rect area, const char *notice);

#endif
