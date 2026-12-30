#include "ui/widgets/list.h"

enum
{
    /* One step of most mouse wheels, which should scroll by one item. */
    PIXELS_PER_ITEM = 15
};

static int limit(int value, int lowest, int highest)
{
    if (value > highest)
    {
        value = highest;
    }
    return value < lowest ? lowest : value;
}

/* --- Which items are shown ---------------------------------------------- */

static int items_that_fit(const struct ui_list *list)
{
    int count = list->bounds.height / list->item_height;
    return count < 1 ? 1 : count;
}

/* The window may have grown since the list was scrolled, so check each time. */
static int first_shown(const struct ui_list *list)
{
    return limit(list->first_shown, 0, list->item_count - items_that_fit(list));
}

static void scroll_to_selected(struct ui_list *list)
{
    if (list->selected == UI_LIST_NOTHING)
    {
        return;
    }
    int first_that_shows_it = list->selected - items_that_fit(list) + 1;
    list->first_shown = limit(first_shown(list), first_that_shows_it, list->selected);
}

static struct ui_rect item_area(const struct ui_list *list, int item)
{
    return (struct ui_rect){
        .x = list->bounds.x,
        .y = list->bounds.y + (item - first_shown(list)) * list->item_height,
        .width = list->bounds.width,
        .height = list->item_height,
    };
}

static int item_at(const struct ui_list *list, int x, int y)
{
    if (!ui_rect_contains(list->bounds, x, y))
    {
        return UI_LIST_NOTHING;
    }
    int row = (y - list->bounds.y) / list->item_height;
    int item = first_shown(list) + row;
    bool is_shown = row < items_that_fit(list) && item < list->item_count;
    return is_shown ? item : UI_LIST_NOTHING;
}

void ui_list_set_items(struct ui_list *list, int item_count, int selected)
{
    list->item_count = item_count;
    list->selected = selected;
    list->hovered = UI_LIST_NOTHING;
    list->held = UI_LIST_NOTHING;
    list->first_shown = first_shown(list);
    scroll_to_selected(list);
}

/* --- Events ------------------------------------------------------------- */

static enum ui_response set_hovered(struct ui_list *list, int item)
{
    if (list->hovered == item)
    {
        return UI_UNCHANGED;
    }
    list->hovered = item;
    return UI_CHANGED;
}

static enum ui_response scroll(struct ui_list *list, const struct ui_event *event)
{
    list->scrolled_pixels += event->scroll;
    int items = list->scrolled_pixels / PIXELS_PER_ITEM;
    list->scrolled_pixels %= PIXELS_PER_ITEM;

    int before = first_shown(list);
    list->first_shown = before + items;
    list->first_shown = first_shown(list);
    if (list->first_shown == before)
    {
        return UI_UNCHANGED;
    }
    list->hovered = item_at(list, event->x, event->y);
    return UI_CHANGED;
}

static enum ui_response move_selected(struct ui_list *list, int distance)
{
    if (list->item_count == 0)
    {
        return UI_UNCHANGED;
    }
    /* With nothing selected, any key starts at the first item. */
    int next = list->selected == UI_LIST_NOTHING ? 0 : list->selected + distance;
    list->selected = limit(next, 0, list->item_count - 1);
    scroll_to_selected(list);
    return UI_CHANGED;
}

static enum ui_response handle_key(struct ui_list *list, const struct ui_event *event)
{
    switch (event->key)
    {
    case UI_KEY_UP:
        return move_selected(list, -1);
    case UI_KEY_DOWN:
        return move_selected(list, 1);
    case UI_KEY_PAGE_UP:
        return move_selected(list, -items_that_fit(list));
    case UI_KEY_PAGE_DOWN:
        return move_selected(list, items_that_fit(list));
    case UI_KEY_ENTER:
        return list->selected == UI_LIST_NOTHING || event->repeated ? UI_UNCHANGED
                                                                    : UI_ACTIVATED;
    default:
        return UI_UNCHANGED;
    }
}

static enum ui_response release(struct ui_list *list, int item)
{
    bool is_click = list->held != UI_LIST_NOTHING && list->held == item;
    list->held = UI_LIST_NOTHING;
    if (!is_click)
    {
        return UI_UNCHANGED;
    }
    list->selected = item;
    return UI_ACTIVATED;
}

enum ui_response ui_list_handle_event(struct ui_list *list, const struct ui_event *event)
{
    switch (event->kind)
    {
    case UI_POINTER_MOVED:
        return set_hovered(list, item_at(list, event->x, event->y));
    case UI_POINTER_LEFT:
        list->held = UI_LIST_NOTHING;
        return set_hovered(list, UI_LIST_NOTHING);
    case UI_POINTER_PRESSED:
        list->held = item_at(list, event->x, event->y);
        return UI_UNCHANGED;
    case UI_POINTER_RELEASED:
        return release(list, item_at(list, event->x, event->y));
    case UI_POINTER_SCROLLED:
        return ui_rect_contains(list->bounds, event->x, event->y) ? scroll(list, event)
                                                                  : UI_UNCHANGED;
    case UI_KEY_PRESSED:
        return list->focused ? handle_key(list, event) : UI_UNCHANGED;
    case UI_SECOND_PASSED:
        return UI_UNCHANGED;
    }
    return UI_UNCHANGED;
}

/* --- Drawing ------------------------------------------------------------ */

static void draw_scrollbar(const struct ui_list *list, struct ui_canvas *canvas,
                           const struct ui_list_style *style)
{
    enum
    {
        SHORTEST = 16
    };
    int shown = items_that_fit(list);
    int hidden = list->item_count - shown;
    if (hidden <= 0)
    {
        return;
    }
    int height = (int)((int64_t)list->bounds.height * shown / list->item_count);
    height = limit(height, SHORTEST, list->bounds.height);
    int room = list->bounds.height - height;
    int top = (int)((int64_t)room * first_shown(list) / hidden);

    struct ui_rect bar = {
        .x = list->bounds.x + list->bounds.width - style->scrollbar_width,
        .y = list->bounds.y + top,
        .width = style->scrollbar_width,
        .height = height,
    };
    ui_fill_rect(canvas, bar, style->scrollbar);
}

void ui_list_draw(const struct ui_list *list, struct ui_canvas *canvas,
                  const struct ui_list_style *style, ui_draw_item_function draw_item,
                  void *user_data)
{
    int first = first_shown(list);
    int end = limit(first + items_that_fit(list), 0, list->item_count);

    for (int item = first; item < end; item++)
    {
        struct ui_rect area = item_area(list, item);
        if (item == list->selected)
        {
            ui_fill_rect(canvas, area, style->selected_background);
        }
        else if (item == list->hovered)
        {
            ui_fill_rect(canvas, area, style->hovered_background);
        }
        draw_item(canvas, area, item, user_data);
    }
    draw_scrollbar(list, canvas, style);
}
