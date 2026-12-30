#include "app/app.h"

#include <stdio.h>

#include "app/change_password_screen.h"
#include "app/create_screen.h"
#include "app/entry_fields.h"
#include "app/theme.h"
#include "app/unlock_screen.h"

/* --- Starting and stopping ---------------------------------------------- */

/* `notice` may be NULL. */
static void ask_for_password(struct app *app, const char *notice)
{
    if (vault_exists(app->vault_directory))
    {
        app->screen = SCREEN_UNLOCK;
        unlock_screen_open(&app->password_form);
    }
    else
    {
        app->screen = SCREEN_CREATE;
        create_screen_open(&app->password_form);
    }
    app->password_form.notice = notice;
}

static void ask_to_change_password(struct app *app, const char *notice)
{
    app->screen = SCREEN_CHANGE_PASSWORD;
    change_password_screen_open(&app->password_form);
    app->password_form.notice = notice;
}

void app_start(struct app *app, const char *vault_directory, struct argon2id_cost cost)
{
    *app = (struct app){.vault = VAULT_CLOSED, .cost = cost};
    snprintf(app->vault_directory, sizeof app->vault_directory, "%s", vault_directory);
    ask_for_password(app, NULL);
}

void app_stop(struct app *app)
{
    form_clear(&app->password_form);
    vault_screen_close(&app->vault_screen);
    vault_close(&app->vault);
    ui_clipboard_clear(&app->copying.clipboard);
}

/* --- Opening the vault -------------------------------------------------- */

static void wait_for_key(struct app *app)
{
    static const char *const LABELS[] = {
        [SCREEN_CREATE] = "Creating...",
        [SCREEN_UNLOCK] = "Unlocking...",
        [SCREEN_CHANGE_PASSWORD] = "Changing...",
    };
    app->is_waiting_for_key = true;
    app->password_form.buttons[FORM_MAIN_BUTTON].label = LABELS[app->screen];
}

static enum store_result change_password(struct app *app)
{
    enum store_result result =
        vault_open(&app->vault, app->vault_directory,
                   change_password_screen_current(&app->password_form));
    if (result != STORE_OK)
    {
        return result;
    }
    result = vault_change_password(
        &app->vault, change_password_screen_new(&app->password_form), app->cost);
    if (result != STORE_OK && result != STORE_OLD_BACKUPS_LEFT)
    {
        vault_close(&app->vault);
    }
    return result;
}

static enum store_result open_vault(struct app *app)
{
    if (app->screen == SCREEN_CREATE)
    {
        return vault_create(&app->vault, app->vault_directory,
                            create_screen_password(&app->password_form), app->cost);
    }
    if (app->screen == SCREEN_CHANGE_PASSWORD)
    {
        return change_password(app);
    }
    return vault_open(&app->vault, app->vault_directory,
                      unlock_screen_password(&app->password_form));
}

static void show_vault(struct app *app, const char *notice)
{
    form_clear(&app->password_form);
    app->screen = SCREEN_VAULT;
    vault_screen_open(&app->vault_screen, &app->vault.entries);
    vault_screen_set_notice(&app->vault_screen, notice);
}

bool app_after_frame(void *user_data)
{
    struct app *app = user_data;
    if (!app->is_waiting_for_key)
    {
        return false;
    }

    bool is_changing = app->screen == SCREEN_CHANGE_PASSWORD;
    enum store_result result = open_vault(app);
    app->is_waiting_for_key = false;
    if (result == STORE_OK)
    {
        show_vault(app, is_changing ? "Master password changed" : NULL);
    }
    else if (result == STORE_OLD_BACKUPS_LEFT)
    {
        show_vault(app, store_result_text(result));
    }
    else if (is_changing)
    {
        ask_to_change_password(app, store_result_text(result));
    }
    else
    {
        ask_for_password(app, store_result_text(result));
    }
    return true;
}

/* --- Locking the vault -------------------------------------------------- */

static void lock(struct app *app)
{
    vault_screen_close(&app->vault_screen);
    vault_close(&app->vault);
    ask_for_password(app, NULL);
}

/* Returns true if it did. */
static bool lock_if_unused(struct app *app, int64_t now_ms)
{
    const int64_t limit_ms = (int64_t)LOCK_AFTER_MINUTES * 60 * 1000;
    if (app->screen != SCREEN_VAULT || now_ms - app->last_used_ms < limit_ms)
    {
        return false;
    }

    bool kept_draft = vault_screen_close_but_keep_draft(&app->vault_screen);
    vault_close(&app->vault);
    ask_for_password(app, kept_draft ? "Unlock to go on editing"
                                     : "Locked, because it was not used");
    return true;
}

/* --- What the vault screen asks for ------------------------------------- */

static void copy_field(struct app *app, int64_t now_ms)
{
    enum entry_field field = app->vault_screen.copied_field;
    size_t selected = vault_screen_selected(&app->vault_screen);
    const struct entry *entry = &app->vault.entries.entries[selected];
    copying_start(&app->copying, entry_field_label(field), entry_field_text(entry, field),
                  now_ms);
}

static void save_entry(struct app *app)
{
    struct vault_screen *screen = &app->vault_screen;
    const struct entry *typed = entry_editor_read(&screen->editor);
    size_t position = screen->edited_entry;
    enum store_result result;

    if (screen->editor.is_new)
    {
        position = app->vault.entries.count; /* where it will be */
        result = vault_add_entry(&app->vault, typed);
    }
    else
    {
        result = vault_change_entry(&app->vault, position, typed);
    }

    if (result == STORE_OK)
    {
        vault_screen_entry_saved(screen, position);
    }
    else
    {
        /* The editor stays open, so that nothing the user typed is lost. */
        vault_screen_set_notice(screen, store_result_text(result));
    }
}

static void delete_entry(struct app *app)
{
    struct vault_screen *screen = &app->vault_screen;
    enum store_result result =
        vault_remove_entry(&app->vault, vault_screen_selected(screen));
    if (result == STORE_OK)
    {
        vault_screen_entry_deleted(screen);
    }
    else
    {
        vault_screen_set_notice(screen, store_result_text(result));
    }
}

static void do_vault_request(struct app *app, int64_t now_ms)
{
    switch (app->vault_screen.request)
    {
    case VAULT_SCREEN_COPY:
        copy_field(app, now_ms);
        break;
    case VAULT_SCREEN_SAVE:
        save_entry(app);
        break;
    case VAULT_SCREEN_DELETE:
        delete_entry(app);
        break;
    case VAULT_SCREEN_LOCK:
        lock(app);
        break;
    }
}

/* --- Events and drawing ------------------------------------------------- */

static enum ui_response send_to_screen(struct app *app, const struct ui_event *event)
{
    switch (app->screen)
    {
    case SCREEN_CREATE:
        return create_screen_handle_event(&app->password_form, event);
    case SCREEN_UNLOCK:
        return unlock_screen_handle_event(&app->password_form, event);
    case SCREEN_CHANGE_PASSWORD:
        return change_password_screen_handle_event(&app->password_form, event);
    case SCREEN_VAULT:
        return vault_screen_handle_event(&app->vault_screen, event);
    }
    return UI_UNCHANGED;
}

static void do_request(struct app *app, int64_t now_ms)
{
    int button = app->password_form.used_button;
    if (app->screen == SCREEN_VAULT)
    {
        do_vault_request(app, now_ms);
    }
    else if (app->screen == SCREEN_UNLOCK && button == UNLOCK_SCREEN_CHANGE_PASSWORD)
    {
        ask_to_change_password(app, NULL);
    }
    else if (app->screen == SCREEN_CHANGE_PASSWORD &&
             button == CHANGE_PASSWORD_SCREEN_CANCEL)
    {
        ask_for_password(app, NULL);
    }
    else
    {
        wait_for_key(app);
    }
}

bool app_handle_event(const struct ui_event *event, void *user_data)
{
    struct app *app = user_data;
    if (app->is_waiting_for_key)
    {
        return false;
    }
    if (event->kind == UI_SECOND_PASSED)
    {
        bool notice_changed = copying_update(&app->copying, event->time_ms);
        return lock_if_unused(app, event->time_ms) || notice_changed;
    }

    /* After sleeping, the user can be faster than the next second. */
    if (lock_if_unused(app, event->time_ms))
    {
        return true;
    }
    app->last_used_ms = event->time_ms;

    enum ui_response response = send_to_screen(app, event);
    if (response == UI_ACTIVATED)
    {
        do_request(app, event->time_ms);
    }
    return response != UI_UNCHANGED;
}

void app_draw(struct ui_canvas *canvas, void *user_data)
{
    struct app *app = user_data;
    if (app->screen == SCREEN_VAULT)
    {
        vault_screen_draw(&app->vault_screen, canvas, copying_notice(&app->copying));
        return;
    }
    ui_fill(canvas, THEME_BACKGROUND);
    form_draw(&app->password_form, canvas, ui_canvas_bounds(canvas));
}
