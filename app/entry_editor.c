#include "app/entry_editor.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app/theme.h"
#include "crypto/secret.h"

enum
{
    HEADER_HEIGHT = 64,
    ROW_SPACING = 52,
    GAP = 8,
    SHOW_BUTTON_WIDTH = 76,
    SAVE_BUTTON_WIDTH = 120,
    NOTICE_MARGIN = 20,

    /* The generator's row. */
    STEP_BUTTON_WIDTH = 36,
    LENGTH_WIDTH = 40,
    SYMBOLS_BUTTON_WIDTH = 148,
    GENERATE_BUTTON_WIDTH = 116,

    LENGTH_STEP = 4,
    USUAL_LENGTH = 20,

    LAST_FIELD = FIELD_COUNT - 1
};

_Static_assert((int)ENTRY_TEXT_SIZE == (int)UI_TEXT_FIELD_MAX_LENGTH + 1,
               "a text field must hold a whole text of an entry");
_Static_assert((int)PASSWORD_LONGEST < (int)ENTRY_TEXT_SIZE,
               "an entry must hold any password");

/* --- Labels that change ------------------------------------------------- */

static void update_labels(struct entry_editor *editor)
{
    bool is_hidden = editor->inputs[FIELD_PASSWORD].hides_text;
    editor->buttons[ENTRY_EDITOR_SHOW_BUTTON].label = is_hidden ? "Show" : "Hide";
    editor->buttons[ENTRY_EDITOR_SYMBOLS_BUTTON].label =
        editor->rules.has_symbols ? "[x] Symbols" : "[ ] Symbols";
}

/* --- Opening and closing ------------------------------------------------ */

static struct ui_focus_group focus_group(struct entry_editor *editor)
{
    struct ui_focus_group group = {0};
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        ui_focus_add(&group, &editor->inputs[i].focused);
    }
    for (int i = 0; i < ENTRY_EDITOR_BUTTON_COUNT; i++)
    {
        ui_focus_add(&group, &editor->buttons[i].focused);
    }
    return group;
}

static void focus_field(struct entry_editor *editor, enum entry_field field)
{
    struct ui_focus_group group = focus_group(editor);
    ui_focus_only(&group, (int)field);
}

void entry_editor_open(struct entry_editor *editor, const struct entry *entry)
{
    entry_editor_close(editor);
    editor->is_new = entry == NULL;
    editor->rules = (struct password_rules){USUAL_LENGTH, .has_symbols = true};
    editor->buttons[ENTRY_EDITOR_SAVE_BUTTON].label = "Save";
    editor->buttons[ENTRY_EDITOR_CANCEL_BUTTON].label = "Cancel";
    editor->buttons[ENTRY_EDITOR_SHORTER_BUTTON].label = "-";
    editor->buttons[ENTRY_EDITOR_LONGER_BUTTON].label = "+";
    editor->buttons[ENTRY_EDITOR_GENERATE_BUTTON].label = "Generate";
    editor->inputs[FIELD_PASSWORD].hides_text = true;
    update_labels(editor);

    if (entry != NULL)
    {
        editor->original = *entry;
        for (int i = 0; i < FIELD_COUNT; i++)
        {
            ui_text_field_set_text(&editor->inputs[i],
                                   entry_field_text(entry, (enum entry_field)i));
        }
    }
    focus_field(editor, FIELD_TITLE);
}

void entry_editor_close(struct entry_editor *editor)
{
    secret_wipe(editor, sizeof *editor);
}

/* --- What was typed ----------------------------------------------------- */

bool entry_editor_has_changes(const struct entry_editor *editor)
{
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        if (strcmp(entry_field_text(&editor->original, (enum entry_field)i),
                   editor->inputs[i].text) != 0)
        {
            return true;
        }
    }
    return false;
}

const struct entry *entry_editor_read(struct entry_editor *editor)
{
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        entry_field_set_text(&editor->typed, (enum entry_field)i, editor->inputs[i].text);
    }
    editor->typed.modified_at = time(NULL);
    return &editor->typed;
}

/* --- What the buttons do ------------------------------------------------ */

static enum ui_response save(struct entry_editor *editor)
{
    if (editor->inputs[FIELD_TITLE].length == 0)
    {
        editor->notice = "Give it a title, so that you can find it";
        focus_field(editor, FIELD_TITLE);
        return UI_CHANGED;
    }
    editor->request = ENTRY_EDITOR_SAVE;
    return UI_ACTIVATED;
}

static enum ui_response generate(struct entry_editor *editor)
{
    struct ui_text_field *input = &editor->inputs[FIELD_PASSWORD];
    char password[PASSWORD_LONGEST + 1];

    if (password_generate(password, editor->rules))
    {
        ui_text_field_set_text(input, password);
        input->hides_text = false; /* so that the user sees what they got */
        editor->notice = NULL;
    }
    else
    {
        editor->notice = "Could not get random numbers";
    }
    secret_wipe(password, sizeof password);
    return UI_CHANGED;
}

static void change_length(struct entry_editor *editor, int difference)
{
    int length = editor->rules.length + difference;
    if (length >= PASSWORD_SHORTEST && length <= PASSWORD_LONGEST)
    {
        editor->rules.length = length;
    }
}

static enum ui_response use_button(struct entry_editor *editor, int button)
{
    enum ui_response response = UI_CHANGED;
    switch (button)
    {
    case ENTRY_EDITOR_SAVE_BUTTON:
        response = save(editor);
        break;
    case ENTRY_EDITOR_CANCEL_BUTTON:
        editor->request = ENTRY_EDITOR_CANCEL;
        response = UI_ACTIVATED;
        break;
    case ENTRY_EDITOR_SHOW_BUTTON:
        editor->inputs[FIELD_PASSWORD].hides_text ^= true;
        break;
    case ENTRY_EDITOR_SHORTER_BUTTON:
        change_length(editor, -LENGTH_STEP);
        break;
    case ENTRY_EDITOR_LONGER_BUTTON:
        change_length(editor, LENGTH_STEP);
        break;
    case ENTRY_EDITOR_SYMBOLS_BUTTON:
        editor->rules.has_symbols ^= true;
        break;
    case ENTRY_EDITOR_GENERATE_BUTTON:
        response = generate(editor);
        break;
    }
    update_labels(editor);
    return response;
}

/* --- Events ------------------------------------------------------------- */

static bool focus_clicked_field(struct entry_editor *editor, const struct ui_event *event)
{
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        if (ui_rect_contains(editor->inputs[i].bounds, event->x, event->y))
        {
            focus_field(editor, (enum entry_field)i);
            return true;
        }
    }
    return false;
}

/* Enter goes to the next field, and in the last one it saves. */
static enum ui_response send_to_fields(struct entry_editor *editor,
                                       const struct ui_event *event)
{
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        enum ui_response response = ui_text_field_handle_event(&editor->inputs[i], event);
        if (response == UI_ACTIVATED && i == LAST_FIELD)
        {
            return use_button(editor, ENTRY_EDITOR_SAVE_BUTTON);
        }
        if (response == UI_ACTIVATED)
        {
            focus_field(editor, (enum entry_field)(i + 1));
            return UI_CHANGED;
        }
        if (response == UI_CHANGED)
        {
            editor->notice = NULL;
            return UI_CHANGED;
        }
    }
    return UI_UNCHANGED;
}

enum ui_response entry_editor_handle_event(struct entry_editor *editor,
                                           const struct ui_event *event)
{
    if (event->kind == UI_KEY_PRESSED && event->key == UI_KEY_TAB)
    {
        struct ui_focus_group group = focus_group(editor);
        ui_focus_next(&group, event->shift);
        return UI_CHANGED;
    }
    if (event->kind == UI_KEY_PRESSED && event->key == UI_KEY_ESCAPE)
    {
        return use_button(editor, ENTRY_EDITOR_CANCEL_BUTTON);
    }
    if (event->kind == UI_POINTER_PRESSED && focus_clicked_field(editor, event))
    {
        return UI_CHANGED;
    }

    enum ui_response response = send_to_fields(editor, event);
    if (response != UI_UNCHANGED)
    {
        return response;
    }
    int used;
    response =
        ui_buttons_handle_event(editor->buttons, ENTRY_EDITOR_BUTTON_COUNT, event, &used);
    return response == UI_ACTIVATED ? use_button(editor, used) : response;
}

/* --- Drawing ------------------------------------------------------------ */

/* Draws the button at the start of the row, and moves the start behind it. */
static void draw_button(struct entry_editor *editor, struct ui_canvas *canvas, int button,
                        struct ui_rect *row, int width)
{
    editor->buttons[button].bounds =
        (struct ui_rect){row->x, row->y, width, THEME_CONTROL_HEIGHT};
    row->x += width + GAP;
    row->width -= width + GAP;
    ui_button_draw(&editor->buttons[button], canvas,
                   button == ENTRY_EDITOR_SAVE_BUTTON ? &THEME_MAIN_BUTTON
                                                      : &THEME_OTHER_BUTTON);
}

static void draw_field(struct entry_editor *editor, struct ui_canvas *canvas,
                       struct ui_rect row, enum entry_field field)
{
    int label_top = (row.height - ui_capital_height(THEME_FAINT_TEXT)) / 2;
    ui_draw_text(canvas, row.x - THEME_LABEL_WIDTH, row.y + label_top,
                 entry_field_label(field), THEME_FAINT_TEXT);

    struct ui_text_field *input = &editor->inputs[field];
    input->bounds = row;
    if (field == FIELD_PASSWORD)
    {
        input->bounds.width -= SHOW_BUTTON_WIDTH + GAP;
        struct ui_rect end = row;
        end.x += input->bounds.width + GAP;
        draw_button(editor, canvas, ENTRY_EDITOR_SHOW_BUTTON, &end, SHOW_BUTTON_WIDTH);
    }
    ui_text_field_draw(input, canvas, &THEME_TEXT_FIELD);
}

/* For example: [-] 20 [+]  [x] Symbols  Generate */
static void draw_generator(struct entry_editor *editor, struct ui_canvas *canvas,
                           struct ui_rect row)
{
    char text[8];
    snprintf(text, sizeof text, "%d", editor->rules.length);

    draw_button(editor, canvas, ENTRY_EDITOR_SHORTER_BUTTON, &row, STEP_BUTTON_WIDTH);
    struct ui_rect length = {row.x - GAP, row.y, LENGTH_WIDTH, row.height};
    ui_draw_text_centered(canvas, length, text, THEME_TEXT);
    row.x += LENGTH_WIDTH - GAP;
    draw_button(editor, canvas, ENTRY_EDITOR_LONGER_BUTTON, &row, STEP_BUTTON_WIDTH);
    draw_button(editor, canvas, ENTRY_EDITOR_SYMBOLS_BUTTON, &row, SYMBOLS_BUTTON_WIDTH);
    draw_button(editor, canvas, ENTRY_EDITOR_GENERATE_BUTTON, &row,
                GENERATE_BUTTON_WIDTH);
}

void entry_editor_draw(struct entry_editor *editor, struct ui_canvas *canvas,
                       struct ui_rect area)
{
    struct ui_rect heading = {area.x, area.y, area.width, THEME_CONTROL_HEIGHT};
    ui_draw_text_fitted(canvas, heading,
                        editor->is_new ? "New password" : "Edit password", THEME_HEADING);

    struct ui_rect row = {
        .x = area.x + THEME_LABEL_WIDTH,
        .y = area.y + HEADER_HEIGHT,
        .width = area.width - THEME_LABEL_WIDTH,
        .height = THEME_CONTROL_HEIGHT,
    };
    for (int i = 0; i < FIELD_COUNT; i++)
    {
        draw_field(editor, canvas, row, (enum entry_field)i);
        row.y += ROW_SPACING;
        if (i == FIELD_PASSWORD)
        {
            draw_generator(editor, canvas, row);
            row.y += ROW_SPACING;
        }
    }

    struct ui_rect buttons = row;
    draw_button(editor, canvas, ENTRY_EDITOR_SAVE_BUTTON, &buttons, SAVE_BUTTON_WIDTH);
    draw_button(editor, canvas, ENTRY_EDITOR_CANCEL_BUTTON, &buttons, SAVE_BUTTON_WIDTH);
    if (editor->notice != NULL)
    {
        ui_draw_text(canvas, row.x, row.y + THEME_CONTROL_HEIGHT + NOTICE_MARGIN,
                     editor->notice, THEME_NOTICE);
    }
}
