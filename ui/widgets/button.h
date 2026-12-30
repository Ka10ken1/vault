/* A button that is pressed with the mouse, or with Enter or Space. */
#ifndef UI_WIDGETS_BUTTON_H
#define UI_WIDGETS_BUTTON_H

#include <stdbool.h>

#include "ui/drawing/canvas.h"
#include "ui/drawing/text.h"
#include "ui/input/event.h"
#include "ui/widgets/widget.h"

struct ui_button
{
    const char *label;
    struct ui_rect bounds;
    bool focused;

    bool hovered;
    bool held; /* the mouse went down on it and is not up yet */
};

struct ui_button_style
{
    ui_color background;
    ui_color hovered_background;
    ui_color held_background;
    ui_color focus_border;
    int border_thickness;
    struct ui_text_style label;
};

enum ui_response ui_button_handle_event(struct ui_button *button,
                                        const struct ui_event *event);
/*
 * Sends the event to all of them, since one may light up while another goes dark. If it
 * gives UI_ACTIVATED, `used` tells which button it was.
 */
enum ui_response ui_buttons_handle_event(struct ui_button *buttons, int count,
                                         const struct ui_event *event, int *used);
void ui_button_draw(const struct ui_button *button, struct ui_canvas *canvas,
                    const struct ui_button_style *style);

#endif
