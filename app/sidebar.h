/*
 * The left side of the open vault: a search field, the list of entries, and buttons.
 *
 * The search field and the list are focused together: letters go to the search field,
 * and the arrow keys to the list. So finding an entry takes only typing.
 */
#ifndef APP_SIDEBAR_H
#define APP_SIDEBAR_H

#include <stddef.h>

#include "app/search.h"
#include "store/entries.h"
#include "ui/ui.h"

/* What the user wants, set together with UI_ACTIVATED. */
enum sidebar_request
{
    SIDEBAR_NEW,
    SIDEBAR_LOCK,
    SIDEBAR_USE_SELECTED /* Enter was pressed */
};

enum
{
    SIDEBAR_BUTTON_COUNT = 2
};

struct sidebar
{
    struct ui_rect bounds;
    const struct entry_list *entries; /* belongs to the vault */
    struct search_results results;
    bool search_failed;

    struct ui_text_field search;
    struct ui_list list;
    struct ui_button buttons[SIDEBAR_BUTTON_COUNT];
    enum sidebar_request request;
};

/* The entries must stay where they are until the sidebar is closed. */
void sidebar_open(struct sidebar *sidebar, const struct entry_list *entries);
void sidebar_close(struct sidebar *sidebar);

/* Returns NULL if there is nothing to select. */
const struct entry *sidebar_selected(const struct sidebar *sidebar);

/* Call when an entry was added or changed. Selects it, and makes sure it is shown. */
void sidebar_show_entry(struct sidebar *sidebar, size_t entry);

/* Call when an entry was removed. Selects the one that took its place in the list. */
void sidebar_entry_removed(struct sidebar *sidebar);

void sidebar_clear_search(struct sidebar *sidebar);

/* Adds everything that Tab can reach. The search field comes first. */
void sidebar_add_focus(struct sidebar *sidebar, struct ui_focus_group *group);

/* UI_CHANGED can mean that another entry is selected. */
enum ui_response sidebar_handle_event(struct sidebar *sidebar,
                                      const struct ui_event *event);
void sidebar_draw(struct sidebar *sidebar, struct ui_canvas *canvas,
                  struct ui_rect bounds);

#endif
