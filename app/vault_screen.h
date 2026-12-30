/*
 * The open vault: the sidebar with all entries, and beside it the selected one, the
 * editor, or a question whether the user is sure.
 */
#ifndef APP_VAULT_SCREEN_H
#define APP_VAULT_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "app/entry_editor.h"
#include "app/entry_view.h"
#include "app/form.h"
#include "app/sidebar.h"
#include "store/entries.h"
#include "ui/ui.h"

/* What is beside the sidebar. */
enum vault_screen_mode
{
    VAULT_SCREEN_VIEWING,
    VAULT_SCREEN_EDITING,
    VAULT_SCREEN_ASKING_TO_DISCARD,
    VAULT_SCREEN_ASKING_TO_DELETE
};

/* What the user wants, set together with UI_ACTIVATED. */
enum vault_screen_request
{
    VAULT_SCREEN_COPY,   /* `copied_field` of the selected entry */
    VAULT_SCREEN_SAVE,   /* what the editor contains */
    VAULT_SCREEN_DELETE, /* the selected entry */
    VAULT_SCREEN_LOCK
};

struct vault_screen
{
    const struct entry_list *entries; /* belongs to the vault */
    enum vault_screen_mode mode;
    struct sidebar sidebar;
    struct entry_view view;
    struct entry_editor editor;
    struct form question;
    const char *notice; /* or NULL; goes away with the next key or click */

    size_t edited_entry; /* its position, unless the editor has a new entry */

    enum vault_screen_request request;
    enum entry_field copied_field;
};

/*
 * The entries must stay where they are until the screen is closed. If a draft was kept,
 * the user goes on editing it.
 */
void vault_screen_open(struct vault_screen *screen, const struct entry_list *entries);

/* Wipes everything the screen knew. */
void vault_screen_close(struct vault_screen *screen);

/*
 * Wipes everything except changes that the user has not saved, if there are any. Then it
 * returns true.
 */
bool vault_screen_close_but_keep_draft(struct vault_screen *screen);

/* The position of the selected entry. Only if a request is about it. */
size_t vault_screen_selected(const struct vault_screen *screen);

/* Call after the request was done. */
void vault_screen_entry_saved(struct vault_screen *screen, size_t entry);
void vault_screen_entry_deleted(struct vault_screen *screen);

/* Shows it where the user is looking. The text must stay where it is. */
void vault_screen_set_notice(struct vault_screen *screen, const char *notice);

enum ui_response vault_screen_handle_event(struct vault_screen *screen,
                                           const struct ui_event *event);

/* `copying_notice` goes before other notices. It may be NULL. */
void vault_screen_draw(struct vault_screen *screen, struct ui_canvas *canvas,
                       const char *copying_notice);

#endif
