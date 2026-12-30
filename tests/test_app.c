/* Uses the app like a person would: with keys and clicks, looking at each frame. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>

#include "app/app.h"
#include "app/change_password_screen.h"
#include "app/unlock_screen.h"
#include "crypto/secret.h"
#include "tests/check.h"
#include "tests/temporary_directory.h"

static const struct argon2id_cost TEST_COST = {.memory_kib = 64, .passes = 1, .lanes = 1};

enum
{
    WIDTH = 960,
    HEIGHT = 640,

    /* The buttons of a question. */
    NO = 0,
    YES = 1
};

/* --- A person ----------------------------------------------------------- */

static int64_t now_ms = 1000; /* our own clock, so that tests need not wait */

static void send(struct app *app, struct ui_event event)
{
    event.time_ms = now_ms;
    app_handle_event(&event, app);
}

/* Draws until nothing changes any more, like the window does. */
static void show(struct app *app)
{
    static ui_color pixels[WIDTH * HEIGHT];
    struct ui_canvas canvas = {pixels, WIDTH, HEIGHT};
    do
    {
        app_draw(&canvas, app);
    } while (app_after_frame(app));
}

static void wait_seconds(struct app *app, int seconds)
{
    for (int i = 0; i < seconds; i++)
    {
        now_ms += 1000;
        send(app, (struct ui_event){.kind = UI_SECOND_PASSED});
    }
}

static void press(struct app *app, enum ui_key key)
{
    send(app, (struct ui_event){.kind = UI_KEY_PRESSED, .key = key});
    show(app);
}

static void type(struct app *app, const char *text)
{
    for (; *text != '\0'; text++)
    {
        send(app, (struct ui_event){.kind = UI_KEY_PRESSED,
                                    .key = UI_KEY_CHARACTER,
                                    .character = *text});
    }
}

static void click(struct app *app, struct ui_rect target)
{
    static const enum ui_event_kind KINDS[] = {UI_POINTER_MOVED, UI_POINTER_PRESSED,
                                               UI_POINTER_RELEASED};
    CHECK(target.width > 0);
    for (int i = 0; i < 3; i++)
    {
        send(app,
             (struct ui_event){.kind = KINDS[i], .x = target.x + 5, .y = target.y + 5});
    }
    show(app);
}

static void click_password_form(struct app *app, int button)
{
    show(app);
    click(app, app->password_form.buttons[button].bounds);
}

static void click_sidebar(struct app *app, enum sidebar_request button)
{
    show(app);
    click(app, app->vault_screen.sidebar.buttons[button].bounds);
}

static void click_item(struct app *app, int item)
{
    struct ui_rect target = app->vault_screen.sidebar.list.bounds;
    target.y += item * app->vault_screen.sidebar.list.item_height;
    click(app, target);
}

static void click_view(struct app *app, int button)
{
    click(app, app->vault_screen.view.buttons[button].bounds);
}

static void click_editor(struct app *app, int button)
{
    click(app, app->vault_screen.editor.buttons[button].bounds);
}

static void answer(struct app *app, int button)
{
    CHECK(app->vault_screen.mode == VAULT_SCREEN_ASKING_TO_DISCARD ||
          app->vault_screen.mode == VAULT_SCREEN_ASKING_TO_DELETE);
    click(app, app->vault_screen.question.buttons[button].bounds);
}

/* --- What the person sees ----------------------------------------------- */

static bool texts_are_equal(const char *text, const char *expected)
{
    return text != NULL && strcmp(text, expected) == 0;
}

static bool form_says(const struct app *app, const char *text)
{
    return texts_are_equal(app->password_form.notice, text);
}

static bool is_wiped(const void *memory, size_t size)
{
    const char *bytes = memory;
    for (size_t i = 0; i < size; i++)
    {
        if (bytes[i] != 0)
        {
            return false;
        }
    }
    return true;
}

static bool password_form_is_wiped(const struct app *app)
{
    for (int i = 0; i < FORM_MAX_FIELDS; i++)
    {
        const struct ui_text_field *input = &app->password_form.fields[i].input;
        if (!is_wiped(input->text, sizeof input->text))
        {
            return false;
        }
    }
    return true;
}

static bool editor_is_wiped(const struct app *app)
{
    return is_wiped(&app->vault_screen.editor, sizeof app->vault_screen.editor);
}

static const struct entry *viewed(const struct app *app)
{
    return app->vault_screen.view.entry;
}

static bool views(const struct app *app, const char *title)
{
    return app->screen == SCREEN_VAULT &&
           app->vault_screen.mode == VAULT_SCREEN_VIEWING && viewed(app) != NULL &&
           viewed(app) == sidebar_selected(&app->vault_screen.sidebar) &&
           strcmp(viewed(app)->title, title) == 0;
}

static bool edits(const struct app *app)
{
    return app->screen == SCREEN_VAULT && app->vault_screen.mode == VAULT_SCREEN_EDITING;
}

static const char *typed(const struct app *app, enum entry_field field)
{
    return app->vault_screen.editor.inputs[field].text;
}

static size_t found_count(const struct app *app)
{
    return app->vault_screen.sidebar.results.count;
}

/* --- The master password ------------------------------------------------ */

static void create(struct app *app, const char *password, const char *again)
{
    type(app, password);
    press(app, UI_KEY_ENTER); /* goes to the next field */
    type(app, again);
    press(app, UI_KEY_ENTER);
}

static void unlock(struct app *app, const char *password)
{
    CHECK(app->screen == SCREEN_UNLOCK);
    type(app, password);
    press(app, UI_KEY_ENTER);
}

static void test_moving_the_focus(struct app *app)
{
    const struct form *form = &app->password_form;
    struct ui_event back = {.kind = UI_KEY_PRESSED, .key = UI_KEY_TAB, .shift = true};

    CHECK(form->fields[0].input.focused);
    press(app, UI_KEY_TAB);
    CHECK(form->fields[1].input.focused && !form->fields[0].input.focused);
    press(app, UI_KEY_TAB);
    CHECK(form->buttons[0].focused && !form->fields[1].input.focused);
    press(app, UI_KEY_TAB);
    CHECK(form->fields[0].input.focused && !form->buttons[0].focused);
    send(app, back);
    CHECK(form->buttons[0].focused);
    click(app, form->fields[1].input.bounds);
    CHECK(form->fields[1].input.focused && !form->buttons[0].focused);
    click(app, form->fields[0].input.bounds);
    CHECK(form->fields[0].input.focused);
}

static void test_creating(struct app *app)
{
    CHECK(app->screen == SCREEN_CREATE);
    create(app, "short", "short");
    CHECK(app->screen == SCREEN_CREATE && form_says(app, "Use at least 8 characters"));
    create(app, "correct horse", "correct house");
    CHECK(form_says(app, "The passwords are not the same"));
    CHECK(password_form_is_wiped(app) && !vault_exists(app->vault_directory));

    type(app, "c");
    CHECK(app->password_form.notice == NULL);
    press(app, UI_KEY_BACKSPACE);

    create(app, "correct horse", "correct horse");
    CHECK(app->screen == SCREEN_VAULT && vault_exists(app->vault_directory));
    CHECK(password_form_is_wiped(app));
    press(app, UI_KEY_ENTER); /* a leftover key press must not do anything */
    CHECK(app->vault_screen.mode == VAULT_SCREEN_VIEWING && viewed(app) == NULL);
}

static void test_locking_and_unlocking(struct app *app)
{
    click_sidebar(app, SIDEBAR_LOCK);
    CHECK(app->screen == SCREEN_UNLOCK && app->vault.directory == -1);
    press(app, UI_KEY_ENTER);
    CHECK(form_says(app, "Enter your master password"));
    unlock(app, "wrong horse");
    CHECK(form_says(app, "Wrong password, or changed file"));
    CHECK(app->screen == SCREEN_UNLOCK && password_form_is_wiped(app));

    type(app, "correct horse");
    send(app, (struct ui_event){.kind = UI_KEY_PRESSED, .key = UI_KEY_ENTER});
    CHECK(app->screen == SCREEN_UNLOCK);
    CHECK(texts_are_equal(app->password_form.buttons[0].label, "Unlocking..."));
    type(app, "x"); /* ignored while waiting */
    show(app);
    CHECK(app->screen == SCREEN_VAULT);
}

static void set_full_disk(bool is_full)
{
    struct rlimit limit;
    getrlimit(RLIMIT_FSIZE, &limit);
    limit.rlim_cur = is_full ? 50 : limit.rlim_max;
    CHECK(setrlimit(RLIMIT_FSIZE, &limit) == 0);
}

static void change_password(struct app *app, const char *current, const char *new)
{
    type(app, current);
    press(app, UI_KEY_ENTER);
    create(app, new, new);
}

static void test_changing_the_master_password(struct app *app)
{
    size_t count = app->vault.entries.count;
    click_sidebar(app, SIDEBAR_LOCK);
    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    CHECK(app->screen == SCREEN_CHANGE_PASSWORD);
    press(app, UI_KEY_ESCAPE);
    CHECK(app->screen == SCREEN_UNLOCK);
    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    click_password_form(app, CHANGE_PASSWORD_SCREEN_CANCEL);
    CHECK(app->screen == SCREEN_UNLOCK);

    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    change_password(app, "correct horse", "short");
    CHECK(form_says(app, "Use at least 8 characters") && password_form_is_wiped(app));
    change_password(app, "wrong horse", "battery staple");
    CHECK(app->screen == SCREEN_CHANGE_PASSWORD);
    CHECK(form_says(app, "Wrong password, or changed file"));
    CHECK(app->vault.directory == -1 && password_form_is_wiped(app));

    change_password(app, "correct horse", "battery staple");
    CHECK(app->screen == SCREEN_VAULT && app->vault.entries.count == count);
    CHECK(texts_are_equal(app->vault_screen.notice, "Master password changed"));
    press(app, UI_KEY_DOWN);
    CHECK(app->vault_screen.notice == NULL && password_form_is_wiped(app));

    click_sidebar(app, SIDEBAR_LOCK);
    unlock(app, "correct horse");
    CHECK(app->screen == SCREEN_UNLOCK);
    unlock(app, "battery staple");
    CHECK(app->screen == SCREEN_VAULT);
    click_sidebar(app, SIDEBAR_LOCK);
    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    change_password(app, "battery staple", "correct horse");
}

static void test_problems_while_changing_the_password(struct app *app)
{
    click_sidebar(app, SIDEBAR_LOCK);
    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    set_full_disk(true);
    change_password(app, "correct horse", "battery staple");
    set_full_disk(false);
    CHECK(app->screen == SCREEN_CHANGE_PASSWORD && app->password_form.notice != NULL);
    CHECK(app->vault.directory == -1 && password_form_is_wiped(app));
    press(app, UI_KEY_ESCAPE);
    unlock(app, "correct horse");
    CHECK(app->screen == SCREEN_VAULT);

    /* A backup that cannot get the new password is no reason to stop. */
    char path[PATH_MAX + 64];
    snprintf(path, sizeof path, "%s/backups/vault-2020-01-01.vault",
             app->vault_directory);
    FILE *strange = fopen(path, "w");
    CHECK(strange != NULL && fputs("not a vault", strange) >= 0 && fclose(strange) == 0);
    click_sidebar(app, SIDEBAR_LOCK);
    click_password_form(app, UNLOCK_SCREEN_CHANGE_PASSWORD);
    change_password(app, "correct horse", "correct horse");
    CHECK(app->screen == SCREEN_VAULT);
    CHECK(
        texts_are_equal(app->vault_screen.notice, "Some backups keep the old password"));
    CHECK(remove(path) == 0);
}

/* --- Entries ------------------------------------------------------------ */

static void add(struct app *app, const char *title, const char *username,
                const char *password)
{
    click_sidebar(app, SIDEBAR_NEW);
    CHECK(edits(app));
    type(app, title);
    press(app, UI_KEY_ENTER);
    type(app, username);
    press(app, UI_KEY_TAB);
    type(app, password);
    press(app, UI_KEY_ENTER); /* website */
    press(app, UI_KEY_ENTER); /* notes */
    press(app, UI_KEY_ENTER); /* saves */
}

static void test_adding(struct app *app)
{
    add(app, "Mail", "anna", "secret 1");
    CHECK(views(app, "Mail") && editor_is_wiped(app));
    CHECK(strcmp(viewed(app)->password, "secret 1") == 0);
    CHECK(viewed(app)->modified_at > 0);
    add(app, "bank", "anna", "secret 2");
    add(app, "Zoo", "zed", "secret 3");
    CHECK(app->vault.entries.count == 3 && views(app, "Zoo"));

    /* Without a title, it is not saved, and nothing is lost. */
    click_sidebar(app, SIDEBAR_NEW);
    press(app, UI_KEY_TAB);
    type(app, "someone");
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(edits(app) && app->vault_screen.editor.notice != NULL);
    CHECK(strcmp(typed(app, FIELD_USERNAME), "someone") == 0);
    press(app, UI_KEY_ESCAPE);
    answer(app, YES);
    CHECK(views(app, "Zoo") && editor_is_wiped(app));
    CHECK(app->vault.entries.count == 3);
}

static void test_searching(struct app *app)
{
    type(app, "MAI");
    CHECK(found_count(app) == 1 && views(app, "Mail"));
    type(app, "xx");
    show(app);
    CHECK(found_count(app) == 0 && viewed(app) == NULL);
    press(app, UI_KEY_ENTER);
    press(app, UI_KEY_COPY);
    CHECK(ui_clipboard_is_empty(&app->copying.clipboard));

    /* An added entry is shown, even if the search does not match it. */
    add(app, "New", "", "");
    CHECK(app->vault_screen.sidebar.search.length == 0 && views(app, "New"));

    type(app, "anna");
    CHECK(found_count(app) == 2 && views(app, "bank"));
    press(app, UI_KEY_DOWN);
    CHECK(views(app, "Mail"));
    press(app, UI_KEY_ESCAPE);
    CHECK(found_count(app) == 4 && views(app, "bank"));

    click_item(app, 3);
    CHECK(views(app, "Zoo"));
    type(app, "ma"); /* clicking an item leaves the search field focused */
    CHECK(views(app, "Mail"));
    press(app, UI_KEY_ESCAPE);
}

static void test_editing(struct app *app)
{
    const struct ui_text_field *password =
        &app->vault_screen.editor.inputs[FIELD_PASSWORD];
    type(app, "mail");
    show(app);
    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    CHECK(edits(app) && strcmp(typed(app, FIELD_TITLE), "Mail") == 0);
    CHECK(strcmp(password->text, "secret 1") == 0 && password->hides_text);
    click_editor(app, ENTRY_EDITOR_SHOW_BUTTON);
    CHECK(!password->hides_text);
    click_editor(app, ENTRY_EDITOR_SHOW_BUTTON);
    CHECK(password->hides_text);

    /* Nothing was changed, so it does not ask. */
    press(app, UI_KEY_ESCAPE);
    CHECK(views(app, "Mail"));

    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    type(app, " 2");
    click_editor(app, ENTRY_EDITOR_CANCEL_BUTTON);
    answer(app, NO);
    CHECK(edits(app) && strcmp(typed(app, FIELD_TITLE), "Mail 2") == 0);
    press(app, UI_KEY_ESCAPE);
    press(app, UI_KEY_ESCAPE); /* also goes back */
    CHECK(edits(app));

    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Mail 2") && app->vault.entries.count == 4);
    CHECK(strcmp(viewed(app)->password, "secret 1") == 0);
    press(app, UI_KEY_ESCAPE);
}

/* Clicking in the sidebar while editing leaves the editor, but not without asking. */
static void test_leaving_the_editor(struct app *app)
{
    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    click_item(app, 3);
    CHECK(views(app, "Zoo"));

    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    type(app, "!");
    click_item(app, 0);
    CHECK(app->vault_screen.mode == VAULT_SCREEN_ASKING_TO_DISCARD);
    answer(app, YES);
    CHECK(views(app, "Zoo") && editor_is_wiped(app));
    click_sidebar(app, SIDEBAR_NEW);
    click_sidebar(app, SIDEBAR_LOCK);
    CHECK(app->screen == SCREEN_UNLOCK);
    unlock(app, "correct horse");
}

static void test_deleting(struct app *app)
{
    click_item(app, 1);
    CHECK(views(app, "Mail 2"));

    /* A double click, and then Enter, must not delete. */
    struct ui_rect button =
        app->vault_screen.view.buttons[ENTRY_VIEW_DELETE_BUTTON].bounds;
    click(app, button);
    click(app, button);
    CHECK(app->vault_screen.mode == VAULT_SCREEN_ASKING_TO_DELETE);
    press(app, UI_KEY_ENTER);
    CHECK(views(app, "Mail 2") && app->vault.entries.count == 4);
    click_view(app, ENTRY_VIEW_DELETE_BUTTON);
    press(app, UI_KEY_ESCAPE);
    CHECK(views(app, "Mail 2") && app->vault.entries.count == 4);

    click_view(app, ENTRY_VIEW_DELETE_BUTTON);
    answer(app, YES);
    CHECK(app->vault.entries.count == 3);
    CHECK(views(app, "New")); /* it took the place of the deleted one */
}

static void test_full_disk_loses_nothing(struct app *app)
{
    set_full_disk(true);
    add(app, "Unsaved", "", "");
    CHECK(edits(app) && app->vault_screen.editor.notice != NULL);
    CHECK(strcmp(typed(app, FIELD_TITLE), "Unsaved") == 0);
    CHECK(app->vault.entries.count == 3);
    set_full_disk(false);
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Unsaved"));

    set_full_disk(true);
    click_view(app, ENTRY_VIEW_DELETE_BUTTON);
    answer(app, YES);
    CHECK(views(app, "Unsaved") && app->vault_screen.notice != NULL);
    CHECK(app->vault.entries.count == 4);
    set_full_disk(false);
}

/* --- Copying ------------------------------------------------------------ */

static bool copied(const struct app *app, const char *text)
{
    return strcmp(app->copying.clipboard.text, text) == 0;
}

static void test_copying(struct app *app)
{
    const struct entry_view *view = &app->vault_screen.view;
    press(app, UI_KEY_ESCAPE);
    click_item(app, 0);
    CHECK(views(app, "bank"));
    CHECK(view->buttons[FIELD_WEBSITE].bounds.width == 0); /* it has none */

    press(app, UI_KEY_ENTER);
    CHECK(copied(app, "secret 2") && app->copying.clipboard.changed);
    CHECK(texts_are_equal(copying_notice(&app->copying),
                          "Password copied, for 20 more seconds"));
    wait_seconds(app, 19);
    CHECK(copied(app, "secret 2"));
    CHECK(texts_are_equal(copying_notice(&app->copying),
                          "Password copied, for 1 more second"));
    wait_seconds(app, 1);
    CHECK(is_wiped(app->copying.clipboard.text, UI_CLIPBOARD_SIZE));
    CHECK(copying_notice(&app->copying) == NULL);

    click_view(app, FIELD_USERNAME);
    CHECK(copied(app, "anna"));
    wait_seconds(app, 10);
    press(app, UI_KEY_COPY); /* Ctrl+C; the time starts again */
    CHECK(copied(app, "secret 2"));
    wait_seconds(app, 15);
    CHECK(copied(app, "secret 2"));

    /* Another program copied something: the window empties ours. */
    ui_clipboard_clear(&app->copying.clipboard);
    wait_seconds(app, 1);
    CHECK(copying_notice(&app->copying) == NULL);

    /* Locking right after copying is fine, and the time goes on. */
    click_view(app, FIELD_PASSWORD);
    click_sidebar(app, SIDEBAR_LOCK);
    CHECK(copied(app, "secret 2"));
    wait_seconds(app, 20);
    CHECK(copied(app, ""));
    unlock(app, "correct horse");
}

static void test_showing_the_password(struct app *app)
{
    const struct entry_view *view = &app->vault_screen.view;
    CHECK(views(app, "bank") && !view->shows_password);
    click_view(app, ENTRY_VIEW_SHOW_BUTTON);
    CHECK(view->shows_password);
    press(app, UI_KEY_DOWN);
    press(app, UI_KEY_UP);
    CHECK(views(app, "bank") && !view->shows_password);
}

static void test_tab_skips_what_is_not_there(struct app *app)
{
    struct vault_screen *screen = &app->vault_screen;
    CHECK(views(app, "bank") && screen->sidebar.search.focused);
    press(app, UI_KEY_TAB); /* New */
    press(app, UI_KEY_TAB); /* Lock */
    press(app, UI_KEY_TAB);
    CHECK(screen->view.buttons[FIELD_USERNAME].focused);
    press(app, UI_KEY_ENTER);
    CHECK(copied(app, "anna"));
    press(app, UI_KEY_TAB);
    CHECK(screen->view.buttons[FIELD_PASSWORD].focused);
    press(app, UI_KEY_TAB);
    CHECK(screen->view.buttons[ENTRY_VIEW_SHOW_BUTTON].focused);
    press(app, UI_KEY_TAB);
    press(app, UI_KEY_TAB); /* Edit, then Delete */
    press(app, UI_KEY_TAB);
    CHECK(screen->sidebar.search.focused);
}

/* --- Generating --------------------------------------------------------- */

static void test_generating(struct app *app)
{
    const struct entry_editor *editor = &app->vault_screen.editor;
    char first[UI_TEXT_FIELD_MAX_LENGTH + 1];

    click_sidebar(app, SIDEBAR_NEW);
    type(app, "Generated");
    click_editor(app, ENTRY_EDITOR_GENERATE_BUTTON);
    CHECK(editor->inputs[FIELD_PASSWORD].length == 20);
    CHECK(!editor->inputs[FIELD_PASSWORD].hides_text);
    strcpy(first, typed(app, FIELD_PASSWORD));
    click_editor(app, ENTRY_EDITOR_GENERATE_BUTTON);
    CHECK(strcmp(first, typed(app, FIELD_PASSWORD)) != 0);

    for (int i = 0; i < 30; i++)
    {
        click_editor(app, ENTRY_EDITOR_LONGER_BUTTON);
    }
    click_editor(app, ENTRY_EDITOR_SYMBOLS_BUTTON);
    click_editor(app, ENTRY_EDITOR_GENERATE_BUTTON);
    CHECK(strlen(typed(app, FIELD_PASSWORD)) == PASSWORD_LONGEST);
    CHECK(strpbrk(typed(app, FIELD_PASSWORD), "!#$%&*+-=?@_") == NULL);
    for (int i = 0; i < 30; i++)
    {
        click_editor(app, ENTRY_EDITOR_SHORTER_BUTTON);
    }
    click_editor(app, ENTRY_EDITOR_GENERATE_BUTTON);
    CHECK(strlen(typed(app, FIELD_PASSWORD)) == PASSWORD_SHORTEST);

    strcpy(first, typed(app, FIELD_PASSWORD));
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Generated") && strcmp(viewed(app)->password, first) == 0);
    click_view(app, ENTRY_VIEW_DELETE_BUTTON);
    answer(app, YES);
}

/* --- Locking by itself -------------------------------------------------- */

static void test_locking_when_unused(struct app *app)
{
    const int limit = LOCK_AFTER_MINUTES * 60;
    wait_seconds(app, limit - 1);
    CHECK(app->screen == SCREEN_VAULT);
    send(app, (struct ui_event){.kind = UI_POINTER_MOVED, .x = 1, .y = 1});
    wait_seconds(app, limit - 1);
    CHECK(app->screen == SCREEN_VAULT);
    wait_seconds(app, 1);
    CHECK(app->screen == SCREEN_UNLOCK && app->vault.directory == -1);
    CHECK(app->vault.entries.entries == NULL && viewed(app) == NULL);
    CHECK(app->password_form.notice != NULL);
    wait_seconds(app, limit); /* nothing more happens */
    unlock(app, "correct horse");
    CHECK(app->screen == SCREEN_VAULT);

    /* The computer slept, and the user presses a key before the next second. */
    now_ms += (int64_t)limit * 1000;
    press(app, UI_KEY_ENTER);
    CHECK(app->screen == SCREEN_UNLOCK && ui_clipboard_is_empty(&app->copying.clipboard));
    unlock(app, "correct horse");
}

static void test_locking_keeps_a_draft(struct app *app)
{
    const int limit = LOCK_AFTER_MINUTES * 60;
    size_t count = app->vault.entries.count;

    /* Without changes there is nothing to keep. */
    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    wait_seconds(app, limit);
    CHECK(app->screen == SCREEN_UNLOCK && editor_is_wiped(app));
    unlock(app, "correct horse");
    CHECK(views(app, "bank"));

    click_item(app, 1);
    CHECK(views(app, "New"));
    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    type(app, "er");
    press(app, UI_KEY_ESCAPE); /* even while asking */
    wait_seconds(app, limit);
    CHECK(form_says(app, "Unlock to go on editing"));
    CHECK(app->vault.entries.entries == NULL);
    unlock(app, "wrong horse");
    unlock(app, "correct horse");
    CHECK(edits(app) && strcmp(typed(app, FIELD_TITLE), "Newer") == 0);
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Newer") && app->vault.entries.count == count);

    /* A new entry. */
    click_sidebar(app, SIDEBAR_NEW);
    type(app, "Draft");
    wait_seconds(app, limit);
    unlock(app, "correct horse");
    CHECK(edits(app));
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Draft") && app->vault.entries.count == count + 1);
}

/* Changes the selected entry, and removes the first ones in the file while locked. */
static void edit_while_some_are_removed(struct app *app, size_t removed_count)
{
    click_view(app, ENTRY_VIEW_EDIT_BUTTON);
    type(app, " 2");
    wait_seconds(app, LOCK_AFTER_MINUTES * 60);

    struct vault vault;
    struct byte_span password = {(const uint8_t *)"correct horse", 13};
    CHECK(vault_open(&vault, app->vault_directory, password) == STORE_OK);
    for (size_t i = 0; i < removed_count; i++)
    {
        CHECK(vault_remove_entry(&vault, 0) == STORE_OK);
    }
    vault_close(&vault);
    unlock(app, "correct horse");
}

/* If the file was replaced meanwhile, a draft must not overwrite another entry. */
static void test_draft_of_an_entry_that_is_gone(struct app *app)
{
    size_t count = app->vault.entries.count;

    /* The last one: its position does not exist any more. */
    CHECK(views(app, "Draft"));
    edit_while_some_are_removed(app, 1);
    CHECK(edits(app) && app->vault_screen.editor.is_new);
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(views(app, "Draft 2") && app->vault.entries.count == count);

    /* The first one: another entry has its position now. */
    vault_screen_entry_saved(&app->vault_screen, 0);
    show(app);
    edit_while_some_are_removed(app, 1);
    CHECK(edits(app) && app->vault_screen.editor.is_new);
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(app->vault.entries.count == count);
    CHECK(strstr(viewed(app)->title, " 2") != NULL);
    CHECK(vault_screen_selected(&app->vault_screen) == count - 1);

    /* All of them. */
    edit_while_some_are_removed(app, count);
    CHECK(edits(app) && app->vault.entries.count == 0);
    click_editor(app, ENTRY_EDITOR_SAVE_BUTTON);
    CHECK(app->vault.entries.count == 1 && viewed(app) != NULL);
}

/* --- Other things ------------------------------------------------------- */

static void test_entries_survive_locking(struct app *app)
{
    static const char *const TITLES[] = {"bank", "New", "Unsaved", "Zoo"};
    click_sidebar(app, SIDEBAR_LOCK);
    CHECK(app->vault.entries.count == 0 && found_count(app) == 0);
    unlock(app, "correct horse");
    CHECK(found_count(app) == 4);
    for (int i = 0; i < 4; i++)
    {
        CHECK_FOR(TITLES[i], views(app, TITLES[i]));
        press(app, UI_KEY_DOWN);
    }
    press(app, UI_KEY_ESCAPE);
}

/* Any window size must be safe to draw and click in. */
static void test_strange_window_sizes(struct app *app)
{
    static ui_color pixels[WIDTH * WIDTH];
    static const int SIZES[] = {1, 30, 100, 101, 399, 960};
    const int count = sizeof SIZES / sizeof SIZES[0];

    for (int i = 0; i < count * count; i++)
    {
        struct ui_canvas canvas = {pixels, SIZES[i / count], SIZES[i % count]};
        app_draw(&canvas, app);
        press(app, UI_KEY_PAGE_DOWN);
        app_draw(&canvas, app);
        send(app, (struct ui_event){.kind = UI_POINTER_MOVED, .x = 20, .y = 80});
        click_view(app, ENTRY_VIEW_EDIT_BUTTON);
        app_draw(&canvas, app);
        type(app, "x");
        press(app, UI_KEY_ESCAPE);
        app_draw(&canvas, app);
        answer(app, YES);
        CHECK(app->vault_screen.mode == VAULT_SCREEN_VIEWING);
    }
}

static void test_second_copy_of_the_app(const char *directory)
{
    struct app *second = secret_allocate(sizeof *second);
    app_start(second, directory, TEST_COST);
    unlock(second, "correct horse");
    CHECK(form_says(second, "The vault is already open"));
    app_stop(second);
    secret_free(second, sizeof *second);
}

int main(void)
{
    struct temporary_directory directory = temporary_directory_create();
    struct app *app = secret_allocate(sizeof *app);
    signal(SIGXFSZ, SIG_IGN); /* writing too much should fail, not kill us */

    app_start(app, directory.path, TEST_COST);
    show(app);
    test_moving_the_focus(app);
    test_creating(app);
    test_locking_and_unlocking(app);
    test_adding(app);
    test_searching(app);
    test_editing(app);
    test_leaving_the_editor(app);
    test_deleting(app);
    test_full_disk_loses_nothing(app);
    test_entries_survive_locking(app);
    test_copying(app);
    test_showing_the_password(app);
    test_tab_skips_what_is_not_there(app);
    test_generating(app);
    test_changing_the_master_password(app);
    test_problems_while_changing_the_password(app);
    test_locking_when_unused(app);
    test_strange_window_sizes(app);
    test_second_copy_of_the_app(directory.path);
    press(app, UI_KEY_ESCAPE);
    test_locking_keeps_a_draft(app);
    test_draft_of_an_entry_that_is_gone(app);

    click_view(app, FIELD_USERNAME);
    CHECK(!ui_clipboard_is_empty(&app->copying.clipboard));
    app_stop(app);
    CHECK(app->vault.directory == -1 && editor_is_wiped(app));
    CHECK(is_wiped(app->copying.clipboard.text, UI_CLIPBOARD_SIZE));
    secret_free(app, sizeof *app);
    temporary_directory_delete(&directory);
    return report_checks("app");
}
