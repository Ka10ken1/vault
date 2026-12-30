/*
 * A list of items that scrolls, a whole item at a time. The user picks one with a
 * click, or with the arrow keys and Enter.
 *
 * The list only knows how many items there are. The application draws each one.
 */
#ifndef UI_WIDGETS_LIST_H
#define UI_WIDGETS_LIST_H

#include <stdbool.h>

#include "ui/drawing/canvas.h"
#include "ui/input/event.h"
#include "ui/widgets/widget.h"

enum
{
    UI_LIST_NOTHING = -1
};

struct ui_list
{
    struct ui_rect bounds;
    bool focused;
    int item_height;
    int item_count;
    int selected; /* or UI_LIST_NOTHING */

    int first_shown;
    int hovered; /* or UI_LIST_NOTHING */
    int held;    /* the mouse went down on it and is not up yet */
    int scrolled_pixels;
};

struct ui_list_style
{
    ui_color hovered_background;
    ui_color selected_background;
    ui_color scrollbar;
    int scrollbar_width;
};

typedef void (*ui_draw_item_function)(struct ui_canvas *canvas, struct ui_rect area,
                                      int item, void *user_data);

/* Call when the items changed. Scrolls so that `selected` can be seen. */
void ui_list_set_items(struct ui_list *list, int item_count, int selected);

/* UI_ACTIVATED means that the user picked the selected item. */
enum ui_response ui_list_handle_event(struct ui_list *list, const struct ui_event *event);
void ui_list_draw(const struct ui_list *list, struct ui_canvas *canvas,
                  const struct ui_list_style *style, ui_draw_item_function draw_item,
                  void *user_data);

#endif
