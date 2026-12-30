/*
 * The application: which screen is shown, and everything that happens to the vault.
 *
 *   no vault yet:  create screen --> vault screen
 *   otherwise:     unlock screen <-> vault screen
 *                      ^
 *                      +--> change password screen --> vault screen
 */
#ifndef APP_APP_H
#define APP_APP_H

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>

#include "app/copying.h"
#include "app/form.h"
#include "app/vault_screen.h"
#include "store/vault.h"
#include "ui/ui.h"

enum
{
    LOCK_AFTER_MINUTES = 5 /* without a key press or mouse movement */
};

enum app_screen
{
    SCREEN_CREATE,
    SCREEN_UNLOCK,
    SCREEN_CHANGE_PASSWORD,
    SCREEN_VAULT
};

struct app
{
    enum app_screen screen;
    struct form password_form; /* all screens but the vault screen */
    struct vault_screen vault_screen;
    struct copying copying;

    /* The password was entered. The slow part starts once the screen says so. */
    bool is_waiting_for_key;
    int64_t last_used_ms;

    struct vault vault; /* open on the vault screen */
    char vault_directory[PATH_MAX];
    struct argon2id_cost cost; /* for a new master password */
};

/* Holds passwords, so it belongs in memory from secret_allocate(). */
void app_start(struct app *app, const char *vault_directory, struct argon2id_cost cost);
void app_stop(struct app *app);

/* For struct ui_window_options, with the app as user data. */
void app_draw(struct ui_canvas *canvas, void *user_data);
bool app_handle_event(const struct ui_event *event, void *user_data);
bool app_after_frame(void *user_data);

#endif
