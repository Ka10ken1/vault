#include "ui/widgets/button.h"

static enum ui_response set_hovered(struct ui_button *button, bool hovered)
{
    if (button->hovered == hovered)
    {
        return UI_UNCHANGED;
    }
    button->hovered = hovered;
    return UI_CHANGED;
}

static bool is_activating_key(const struct ui_event *event)
{
    bool is_space = event->key == UI_KEY_CHARACTER && event->character == ' ';
    return !event->repeated && (event->key == UI_KEY_ENTER || is_space);
}

enum ui_response ui_button_handle_event(struct ui_button *button,
                                        const struct ui_event *event)
{
    bool is_inside = ui_rect_contains(button->bounds, event->x, event->y);

    switch (event->kind)
    {
    case UI_POINTER_MOVED:
        return set_hovered(button, is_inside);

    case UI_POINTER_LEFT:
        button->held = false;
        return set_hovered(button, false);

    case UI_POINTER_PRESSED:
        button->held = is_inside;
        return is_inside ? UI_CHANGED : UI_UNCHANGED;

    case UI_POINTER_RELEASED:
        if (!button->held)
        {
            return UI_UNCHANGED;
        }
        button->held = false;
        /* Moving away before letting go is how a user cancels a click. */
        return is_inside ? UI_ACTIVATED : UI_CHANGED;

    case UI_POINTER_SCROLLED:
    case UI_SECOND_PASSED:
        return UI_UNCHANGED;

    case UI_KEY_PRESSED:
        return button->focused && is_activating_key(event) ? UI_ACTIVATED : UI_UNCHANGED;
    }
    return UI_UNCHANGED;
}

enum ui_response ui_buttons_handle_event(struct ui_button *buttons, int count,
                                         const struct ui_event *event, int *used)
{
    enum ui_response result = UI_UNCHANGED;
    for (int i = 0; i < count; i++)
    {
        enum ui_response response = ui_button_handle_event(&buttons[i], event);
        if (response == UI_ACTIVATED)
        {
            *used = i;
            return UI_ACTIVATED;
        }
        if (response == UI_CHANGED)
        {
            result = UI_CHANGED;
        }
    }
    return result;
}

void ui_button_draw(const struct ui_button *button, struct ui_canvas *canvas,
                    const struct ui_button_style *style)
{
    ui_color background = style->background;
    if (button->hovered)
    {
        background = button->held ? style->held_background : style->hovered_background;
    }

    ui_fill_rect(canvas, button->bounds, background);
    if (button->focused)
    {
        ui_outline_rect(canvas, button->bounds, style->border_thickness,
                        style->focus_border);
    }
    ui_draw_text_centered(canvas, button->bounds, button->label, style->label);
}
