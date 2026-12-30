#include "app/form.h"

#include <stddef.h>

#include "app/theme.h"

enum
{
    PANEL_WIDTH = 480,
    PANEL_PADDING = 32,
    BUTTON_GAP = 12,

    /* The space below each part. */
    TITLE_MARGIN = 28,
    HINT_MARGIN = 28,
    LABEL_MARGIN = 10,
    INPUT_MARGIN = 20,
    BUTTONS_MARGIN = 18
};

/* --- Focus -------------------------------------------------------------- */

static struct ui_focus_group focus_group(struct form *form)
{
    struct ui_focus_group group = {0};
    for (int i = 0; i < form->field_count; i++)
    {
        ui_focus_add(&group, &form->fields[i].input.focused);
    }
    for (int i = 0; i < form->button_count; i++)
    {
        ui_focus_add(&group, &form->buttons[i].focused);
    }
    return group;
}

void form_focus_start(struct form *form)
{
    struct ui_focus_group group = focus_group(form);
    ui_focus_only(&group, 0);
}

static void focus_next(struct form *form, bool backwards)
{
    struct ui_focus_group group = focus_group(form);
    ui_focus_next(&group, backwards);
}

static bool focus_clicked_field(struct form *form, const struct ui_event *event)
{
    struct ui_focus_group group = focus_group(form);
    for (int i = 0; i < form->field_count; i++)
    {
        if (ui_rect_contains(form->fields[i].input.bounds, event->x, event->y))
        {
            ui_focus_only(&group, i);
            return true;
        }
    }
    return false;
}

/* --- Text --------------------------------------------------------------- */

void form_clear(struct form *form)
{
    for (int i = 0; i < FORM_MAX_FIELDS; i++)
    {
        ui_text_field_clear(&form->fields[i].input);
    }
}

struct byte_span form_password(const struct form *form, int field)
{
    const struct ui_text_field *input = &form->fields[field].input;
    return (struct byte_span){(const uint8_t *)input->text, (size_t)input->length};
}

/* --- Events ------------------------------------------------------------- */

static enum ui_response send_to_fields(struct form *form, const struct ui_event *event)
{
    for (int i = 0; i < form->field_count; i++)
    {
        enum ui_response response =
            ui_text_field_handle_event(&form->fields[i].input, event);
        bool is_last = i == form->field_count - 1;
        if (response == UI_ACTIVATED && !is_last)
        {
            focus_next(form, false);
            return UI_CHANGED;
        }
        if (response == UI_ACTIVATED)
        {
            form->used_button = FORM_MAIN_BUTTON;
        }
        if (response != UI_UNCHANGED)
        {
            return response;
        }
    }
    return UI_UNCHANGED;
}

enum ui_response form_handle_event(struct form *form, const struct ui_event *event)
{
    if (event->kind == UI_KEY_PRESSED && event->key == UI_KEY_TAB)
    {
        focus_next(form, event->shift);
        return UI_CHANGED;
    }
    if (event->kind == UI_POINTER_PRESSED && focus_clicked_field(form, event))
    {
        return UI_CHANGED;
    }

    enum ui_response response = send_to_fields(form, event);
    if (response != UI_UNCHANGED)
    {
        form->notice = NULL;
        return response;
    }
    return ui_buttons_handle_event(form->buttons, form->button_count, event,
                                   &form->used_button);
}

/* --- Drawing ------------------------------------------------------------ */

/* Takes the next `height` pixels from the top of what is left of the panel. */
static struct ui_rect take_row(struct ui_rect *left, int height, int margin)
{
    struct ui_rect row = {left->x, left->y, left->width, height};
    left->y += height + margin;
    left->height -= height + margin;
    return row;
}

static int panel_height(const struct form *form)
{
    int label_height = ui_capital_height(THEME_LABEL);
    int height = ui_capital_height(THEME_TITLE) + TITLE_MARGIN;
    if (form->hint != NULL)
    {
        height += label_height + HINT_MARGIN;
    }
    height += form->field_count *
              (label_height + LABEL_MARGIN + THEME_CONTROL_HEIGHT + INPUT_MARGIN);
    height += THEME_CONTROL_HEIGHT;
    if (form->field_count > 0)
    {
        /* Room for a notice, even if there is none yet, so that nothing jumps. */
        height += BUTTONS_MARGIN + ui_capital_height(THEME_NOTICE);
    }
    return height + 2 * PANEL_PADDING;
}

/* All buttons are equally wide, and fill the row together. */
static void draw_buttons(struct form *form, struct ui_canvas *canvas, struct ui_rect row)
{
    int width = (row.width + BUTTON_GAP) / form->button_count - BUTTON_GAP;
    for (int i = 0; i < form->button_count; i++)
    {
        struct ui_button *button = &form->buttons[i];
        button->bounds = (struct ui_rect){
            .x = row.x + i * (width + BUTTON_GAP),
            .y = row.y,
            .width = width,
            .height = row.height,
        };
        ui_button_draw(button, canvas,
                       i == FORM_MAIN_BUTTON ? &THEME_MAIN_BUTTON : &THEME_OTHER_BUTTON);
    }
}

void form_draw(struct form *form, struct ui_canvas *canvas, struct ui_rect area)
{
    struct ui_size size = {PANEL_WIDTH, panel_height(form)};
    if (size.width > area.width)
    {
        size.width = area.width;
    }
    struct ui_rect panel = ui_rect_centered(area, size);
    struct ui_rect left = {
        .x = panel.x + PANEL_PADDING,
        .y = panel.y + PANEL_PADDING,
        .width = panel.width - 2 * PANEL_PADDING,
        .height = panel.height - 2 * PANEL_PADDING,
    };
    int label_height = ui_capital_height(THEME_LABEL);

    ui_fill_rect(canvas, panel, THEME_PANEL);
    struct ui_rect title = take_row(&left, ui_capital_height(THEME_TITLE), TITLE_MARGIN);
    ui_draw_text_centered(canvas, title, form->title, THEME_TITLE);
    if (form->hint != NULL)
    {
        struct ui_rect hint = take_row(&left, label_height, HINT_MARGIN);
        ui_draw_text_centered(canvas, hint, form->hint, THEME_LABEL);
    }

    for (int i = 0; i < form->field_count; i++)
    {
        struct form_field *field = &form->fields[i];
        struct ui_rect label = take_row(&left, label_height, LABEL_MARGIN);
        ui_draw_text(canvas, label.x, label.y, field->label, THEME_LABEL);
        field->input.bounds = take_row(&left, THEME_CONTROL_HEIGHT, INPUT_MARGIN);
        ui_text_field_draw(&field->input, canvas, &THEME_TEXT_FIELD);
    }

    draw_buttons(form, canvas, take_row(&left, THEME_CONTROL_HEIGHT, BUTTONS_MARGIN));
    if (form->notice != NULL && form->field_count > 0)
    {
        ui_draw_text_centered(canvas, left, form->notice, THEME_NOTICE);
    }
}
