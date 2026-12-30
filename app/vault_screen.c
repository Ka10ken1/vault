#include "app/vault_screen.h"

#include <string.h>

#include "app/theme.h"

enum
{
    SIDEBAR_NARROWEST = 260,
    SIDEBAR_WIDEST = 360,
    MARGIN = 32,
    TOP_MARGIN = 16, /* lines up with the sidebar's search field */

    /* A narrower window cuts off the right side. */
    CONTENT_NARROWEST = 520,
    /* In a wider one, the buttons would be too far from what they belong to. */
    CONTENT_WIDEST = 760,

    /* The answers to a question. The main button is the one that does no harm. */
    NO = FORM_MAIN_BUTTON,
    YES,
    ANSWER_COUNT
};

/* --- Focus -------------------------------------------------------------- */

/* While viewing. The editor and the question look after their own. */
static struct ui_focus_group focus_group(struct vault_screen *screen)
{
    struct ui_focus_group group = {0};
    sidebar_add_focus(&screen->sidebar, &group);
    entry_view_add_focus(&screen->view, &group);
    return group;
}

static void focus_search(struct vault_screen *screen)
{
    struct ui_focus_group group = focus_group(screen);
    ui_focus_only(&group, 0);
}

/* --- Viewing ------------------------------------------------------------ */

static void view_selected(struct vault_screen *screen)
{
    entry_view_open(&screen->view, sidebar_selected(&screen->sidebar));
}

static void start_viewing(struct vault_screen *screen)
{
    screen->mode = VAULT_SCREEN_VIEWING;
    entry_editor_close(&screen->editor);
    view_selected(screen);
    focus_search(screen);
}

size_t vault_screen_selected(const struct vault_screen *screen)
{
    return (size_t)(sidebar_selected(&screen->sidebar) - screen->entries->entries);
}

void vault_screen_entry_saved(struct vault_screen *screen, size_t entry)
{
    sidebar_show_entry(&screen->sidebar, entry);
    start_viewing(screen);
}

void vault_screen_entry_deleted(struct vault_screen *screen)
{
    sidebar_entry_removed(&screen->sidebar);
    start_viewing(screen);
}

void vault_screen_set_notice(struct vault_screen *screen, const char *notice)
{
    if (screen->mode == VAULT_SCREEN_EDITING)
    {
        screen->editor.notice = notice;
    }
    else
    {
        screen->notice = notice;
    }
}

/* --- Opening and closing ------------------------------------------------ */

/* The file may have been replaced since then, and nothing else may be overwritten. */
static bool draft_belongs_to_its_entry(const struct vault_screen *screen)
{
    return screen->edited_entry < screen->entries->count &&
           memcmp(&screen->entries->entries[screen->edited_entry],
                  &screen->editor.original, sizeof screen->editor.original) == 0;
}

void vault_screen_open(struct vault_screen *screen, const struct entry_list *entries)
{
    screen->entries = entries;
    sidebar_open(&screen->sidebar, entries);

    bool has_draft = screen->mode == VAULT_SCREEN_EDITING;
    if (!has_draft)
    {
        start_viewing(screen);
        return;
    }
    if (!screen->editor.is_new && draft_belongs_to_its_entry(screen))
    {
        sidebar_show_entry(&screen->sidebar, screen->edited_entry);
    }
    else
    {
        screen->editor.is_new = true;
    }
    view_selected(screen);
}

static void close_all_but_editor(struct vault_screen *screen)
{
    sidebar_close(&screen->sidebar);
    entry_view_open(&screen->view, NULL);
    screen->question = (struct form){0};
    screen->notice = NULL;
    screen->entries = NULL;
}

void vault_screen_close(struct vault_screen *screen)
{
    close_all_but_editor(screen);
    entry_editor_close(&screen->editor);
    screen->mode = VAULT_SCREEN_VIEWING;
}

bool vault_screen_close_but_keep_draft(struct vault_screen *screen)
{
    bool is_editing = screen->mode == VAULT_SCREEN_EDITING ||
                      screen->mode == VAULT_SCREEN_ASKING_TO_DISCARD;
    if (!is_editing || !entry_editor_has_changes(&screen->editor))
    {
        vault_screen_close(screen);
        return false;
    }
    close_all_but_editor(screen);
    screen->mode = VAULT_SCREEN_EDITING;
    return true;
}

/* --- Starting and stopping to edit -------------------------------------- */

/* `entry` is NULL for a new one. */
static enum ui_response start_editing(struct vault_screen *screen,
                                      const struct entry *entry)
{
    /* The sidebar does not see the mouse while editing, so nothing should light up. */
    const struct ui_event mouse_left = {.kind = UI_POINTER_LEFT};
    sidebar_handle_event(&screen->sidebar, &mouse_left);

    if (entry != NULL)
    {
        screen->edited_entry = vault_screen_selected(screen);
    }
    entry_editor_open(&screen->editor, entry);
    screen->mode = VAULT_SCREEN_EDITING;
    return UI_CHANGED;
}

static enum ui_response ask(struct vault_screen *screen, enum vault_screen_mode mode,
                            struct form question)
{
    question.button_count = ANSWER_COUNT;
    screen->question = question;
    screen->mode = mode;
    form_focus_start(&screen->question);
    return UI_CHANGED;
}

static enum ui_response stop_editing(struct vault_screen *screen)
{
    if (entry_editor_has_changes(&screen->editor))
    {
        struct form question = {
            .title = "Discard changes?",
            .hint = "What you typed is not saved",
            .buttons = {[NO] = {.label = "Go back"}, [YES] = {.label = "Discard"}},
        };
        return ask(screen, VAULT_SCREEN_ASKING_TO_DISCARD, question);
    }
    start_viewing(screen);
    return UI_CHANGED;
}

static enum ui_response ask_to_delete(struct vault_screen *screen)
{
    struct form question = {
        .title = "Delete password?",
        .hint = screen->view.entry->title,
        .buttons = {[NO] = {.label = "Keep"}, [YES] = {.label = "Delete"}},
    };
    return ask(screen, VAULT_SCREEN_ASKING_TO_DELETE, question);
}

/* --- Events while viewing ----------------------------------------------- */

static enum ui_response ask_app_for(struct vault_screen *screen,
                                    enum vault_screen_request request)
{
    screen->request = request;
    return UI_ACTIVATED;
}

static enum ui_response copy_field(struct vault_screen *screen, enum entry_field field)
{
    const struct entry *entry = sidebar_selected(&screen->sidebar);
    if (entry == NULL || entry_field_text(entry, field)[0] == '\0')
    {
        return UI_UNCHANGED;
    }
    screen->copied_field = field;
    return ask_app_for(screen, VAULT_SCREEN_COPY);
}

static enum ui_response do_sidebar_request(struct vault_screen *screen)
{
    switch (screen->sidebar.request)
    {
    case SIDEBAR_NEW:
        return start_editing(screen, NULL);
    case SIDEBAR_LOCK:
        return ask_app_for(screen, VAULT_SCREEN_LOCK);
    case SIDEBAR_USE_SELECTED:
        return copy_field(screen, FIELD_PASSWORD);
    }
    return UI_UNCHANGED;
}

static enum ui_response do_view_request(struct vault_screen *screen)
{
    switch (screen->view.request)
    {
    case ENTRY_VIEW_COPY:
        return copy_field(screen, screen->view.copied_field);
    case ENTRY_VIEW_EDIT:
        return start_editing(screen, screen->view.entry);
    case ENTRY_VIEW_DELETE:
        return ask_to_delete(screen);
    }
    return UI_UNCHANGED;
}

static enum ui_response send_to_sidebar_and_view(struct vault_screen *screen,
                                                 const struct ui_event *event)
{
    enum ui_response from_sidebar = sidebar_handle_event(&screen->sidebar, event);
    if (from_sidebar == UI_ACTIVATED)
    {
        return do_sidebar_request(screen);
    }
    if (sidebar_selected(&screen->sidebar) != screen->view.entry)
    {
        view_selected(screen);
    }
    enum ui_response from_view = entry_view_handle_event(&screen->view, event);
    if (from_view == UI_ACTIVATED)
    {
        return do_view_request(screen);
    }
    return from_view == UI_UNCHANGED ? from_sidebar : from_view;
}

static enum ui_response handle_key_while_viewing(struct vault_screen *screen,
                                                 const struct ui_event *event)
{
    struct ui_focus_group group = focus_group(screen);
    switch (event->key)
    {
    case UI_KEY_TAB:
        ui_focus_next(&group, event->shift);
        return UI_CHANGED;
    case UI_KEY_ESCAPE:
        sidebar_clear_search(&screen->sidebar);
        start_viewing(screen);
        return UI_CHANGED;
    case UI_KEY_COPY:
        return copy_field(screen, FIELD_PASSWORD);
    default:
        return send_to_sidebar_and_view(screen, event);
    }
}

static enum ui_response handle_event_while_viewing(struct vault_screen *screen,
                                                   const struct ui_event *event)
{
    bool is_key = event->kind == UI_KEY_PRESSED;
    bool is_press = event->kind == UI_POINTER_PRESSED;
    bool looks_different = false;

    if ((is_key || is_press) && screen->notice != NULL)
    {
        screen->notice = NULL;
        looks_different = true;
    }
    if (is_press && ui_rect_contains(screen->sidebar.bounds, event->x, event->y))
    {
        focus_search(screen);
        looks_different = true;
    }

    enum ui_response response = is_key ? handle_key_while_viewing(screen, event)
                                       : send_to_sidebar_and_view(screen, event);
    return response == UI_UNCHANGED && looks_different ? UI_CHANGED : response;
}

/* --- Events while editing or asking ------------------------------------- */

static enum ui_response handle_event_while_editing(struct vault_screen *screen,
                                                   const struct ui_event *event)
{
    /* Clicking in the sidebar means leaving. If that is fine, the click counts too. */
    if (event->kind == UI_POINTER_PRESSED &&
        ui_rect_contains(screen->sidebar.bounds, event->x, event->y))
    {
        stop_editing(screen);
        if (screen->mode == VAULT_SCREEN_VIEWING)
        {
            handle_event_while_viewing(screen, event);
        }
        return UI_CHANGED;
    }

    enum ui_response response = entry_editor_handle_event(&screen->editor, event);
    if (response != UI_ACTIVATED)
    {
        return response;
    }
    return screen->editor.request == ENTRY_EDITOR_SAVE
               ? ask_app_for(screen, VAULT_SCREEN_SAVE)
               : stop_editing(screen);
}

static enum ui_response handle_answer(struct vault_screen *screen,
                                      const struct ui_event *event)
{
    bool is_escape = event->kind == UI_KEY_PRESSED && event->key == UI_KEY_ESCAPE;
    enum ui_response response = form_handle_event(&screen->question, event);
    if (response != UI_ACTIVATED && !is_escape)
    {
        return response;
    }

    bool is_yes = !is_escape && screen->question.used_button == YES;
    bool is_about_deleting = screen->mode == VAULT_SCREEN_ASKING_TO_DELETE;
    if (!is_yes && !is_about_deleting)
    {
        screen->mode = VAULT_SCREEN_EDITING;
        return UI_CHANGED;
    }
    start_viewing(screen);
    return is_yes && is_about_deleting ? ask_app_for(screen, VAULT_SCREEN_DELETE)
                                       : UI_CHANGED;
}

enum ui_response vault_screen_handle_event(struct vault_screen *screen,
                                           const struct ui_event *event)
{
    switch (screen->mode)
    {
    case VAULT_SCREEN_VIEWING:
        return handle_event_while_viewing(screen, event);
    case VAULT_SCREEN_EDITING:
        return handle_event_while_editing(screen, event);
    case VAULT_SCREEN_ASKING_TO_DISCARD:
    case VAULT_SCREEN_ASKING_TO_DELETE:
        return handle_answer(screen, event);
    }
    return UI_UNCHANGED;
}

/* --- Drawing ------------------------------------------------------------ */

static int limit(int value, int lowest, int highest)
{
    if (value > highest)
    {
        return highest;
    }
    return value < lowest ? lowest : value;
}

static void draw_viewing(struct vault_screen *screen, struct ui_canvas *canvas,
                         struct ui_rect content, const char *notice)
{
    if (screen->view.entry != NULL)
    {
        entry_view_draw(&screen->view, canvas, content, notice);
        return;
    }
    if (notice == NULL && screen->entries->count == 0)
    {
        notice = "Add your first password with New";
    }
    if (notice != NULL)
    {
        ui_draw_text_centered(canvas, content, notice, THEME_LABEL);
    }
}

void vault_screen_draw(struct vault_screen *screen, struct ui_canvas *canvas,
                       const char *copying_notice)
{
    int sidebar_width = limit(canvas->width / 3, SIDEBAR_NARROWEST, SIDEBAR_WIDEST);
    struct ui_rect sidebar = {0, 0, sidebar_width, canvas->height};
    struct ui_rect content = {
        .x = sidebar_width + MARGIN,
        .y = TOP_MARGIN,
        .width = limit(canvas->width - sidebar_width - 2 * MARGIN, CONTENT_NARROWEST,
                       CONTENT_WIDEST),
        .height = canvas->height - 2 * TOP_MARGIN,
    };

    ui_fill(canvas, THEME_BACKGROUND);
    sidebar_draw(&screen->sidebar, canvas, sidebar);
    switch (screen->mode)
    {
    case VAULT_SCREEN_VIEWING:
        draw_viewing(screen, canvas, content,
                     copying_notice != NULL ? copying_notice : screen->notice);
        break;
    case VAULT_SCREEN_EDITING:
        entry_editor_draw(&screen->editor, canvas, content);
        break;
    case VAULT_SCREEN_ASKING_TO_DISCARD:
    case VAULT_SCREEN_ASKING_TO_DELETE:
        form_draw(&screen->question, canvas, content);
        break;
    }
}
