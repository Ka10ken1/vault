#include "app/sidebar.h"

#include "app/theme.h"

enum
{
    MARGIN = 16,
    GAP = 12,
    ITEM_HEIGHT = 52,
    ITEM_PADDING = 12,
    ITEM_TITLE_TOP = 9,
    ITEM_USERNAME_TOP = 30
};

/* --- Which entries are shown -------------------------------------------- */

static int find_item(const struct sidebar *sidebar, size_t entry)
{
    for (size_t i = 0; i < sidebar->results.count; i++)
    {
        if (sidebar->results.entries[i] == entry)
        {
            return (int)i;
        }
    }
    return UI_LIST_NOTHING;
}

const struct entry *sidebar_selected(const struct sidebar *sidebar)
{
    if (sidebar->list.selected == UI_LIST_NOTHING)
    {
        return NULL;
    }
    return &sidebar->entries->entries[sidebar->results.entries[sidebar->list.selected]];
}

/* Selects the item, or the nearest one that exists. */
static void search_again(struct sidebar *sidebar, int item)
{
    sidebar->search_failed =
        !search_entries(&sidebar->results, sidebar->entries, sidebar->search.text);

    int count = (int)sidebar->results.count;
    if (item == UI_LIST_NOTHING)
    {
        item = 0;
    }
    if (item >= count)
    {
        item = count - 1; /* which is UI_LIST_NOTHING if there are no items */
    }
    ui_list_set_items(&sidebar->list, count, item);
}

/* The first result is the most likely one. */
static void search_and_select_first(struct sidebar *sidebar)
{
    search_again(sidebar, 0);
}

void sidebar_clear_search(struct sidebar *sidebar)
{
    ui_text_field_clear(&sidebar->search);
    search_and_select_first(sidebar);
}

void sidebar_show_entry(struct sidebar *sidebar, size_t entry)
{
    search_and_select_first(sidebar);
    if (find_item(sidebar, entry) == UI_LIST_NOTHING)
    {
        sidebar_clear_search(sidebar);
    }
    ui_list_set_items(&sidebar->list, sidebar->list.item_count,
                      find_item(sidebar, entry));
}

void sidebar_entry_removed(struct sidebar *sidebar)
{
    search_again(sidebar, sidebar->list.selected);
}

/* --- Opening and closing ------------------------------------------------ */

void sidebar_open(struct sidebar *sidebar, const struct entry_list *entries)
{
    *sidebar = (struct sidebar){
        .entries = entries,
        .search = {.placeholder = "Search", .focused = true},
        .list = {.item_height = ITEM_HEIGHT},
        .buttons = {[SIDEBAR_NEW] = {.label = "New"}, [SIDEBAR_LOCK] = {.label = "Lock"}},
    };
    search_and_select_first(sidebar);
}

void sidebar_close(struct sidebar *sidebar)
{
    ui_text_field_clear(&sidebar->search);
    search_results_free(&sidebar->results);
    *sidebar = (struct sidebar){.list = {.selected = UI_LIST_NOTHING}};
}

/* --- Events ------------------------------------------------------------- */

void sidebar_add_focus(struct sidebar *sidebar, struct ui_focus_group *group)
{
    ui_focus_add(group, &sidebar->search.focused);
    for (int i = 0; i < SIDEBAR_BUTTON_COUNT; i++)
    {
        ui_focus_add(group, &sidebar->buttons[i].focused);
    }
}

static enum ui_response send_to_list(struct sidebar *sidebar,
                                     const struct ui_event *event)
{
    sidebar->list.focused = sidebar->search.focused;
    enum ui_response response = ui_list_handle_event(&sidebar->list, event);
    if (response == UI_ACTIVATED && event->kind != UI_KEY_PRESSED)
    {
        return UI_CHANGED; /* a click only selects */
    }
    if (response == UI_ACTIVATED)
    {
        sidebar->request = SIDEBAR_USE_SELECTED;
    }
    return response;
}

static enum ui_response send_to_search(struct sidebar *sidebar,
                                       const struct ui_event *event)
{
    int length_before = sidebar->search.length;
    enum ui_response response = ui_text_field_handle_event(&sidebar->search, event);
    if (sidebar->search.length != length_before)
    {
        search_and_select_first(sidebar);
    }
    /* Enter gets here if there is nothing to use. */
    return response == UI_ACTIVATED ? UI_UNCHANGED : response;
}

static enum ui_response send_to_buttons(struct sidebar *sidebar,
                                        const struct ui_event *event)
{
    int used;
    enum ui_response response =
        ui_buttons_handle_event(sidebar->buttons, SIDEBAR_BUTTON_COUNT, event, &used);
    if (response == UI_ACTIVATED)
    {
        sidebar->request = (enum sidebar_request)used;
    }
    return response;
}

enum ui_response sidebar_handle_event(struct sidebar *sidebar,
                                      const struct ui_event *event)
{
    /* The mouse may leave the list and enter a button in one step, so try all. */
    enum ui_response from_list = send_to_list(sidebar, event);
    if (from_list == UI_ACTIVATED)
    {
        return UI_ACTIVATED;
    }
    enum ui_response from_search = send_to_search(sidebar, event);
    enum ui_response from_buttons = send_to_buttons(sidebar, event);
    if (from_buttons == UI_ACTIVATED)
    {
        return UI_ACTIVATED;
    }
    bool changed = from_list == UI_CHANGED || from_search == UI_CHANGED ||
                   from_buttons == UI_CHANGED;
    return changed ? UI_CHANGED : UI_UNCHANGED;
}

/* --- Drawing ------------------------------------------------------------ */

static void place_widgets(struct sidebar *sidebar, struct ui_rect bounds)
{
    int width = bounds.width - 2 * MARGIN;
    int left = bounds.x + MARGIN;
    int top = bounds.y + MARGIN;
    int buttons_top = bounds.y + bounds.height - MARGIN - THEME_CONTROL_HEIGHT;
    int list_top = top + THEME_CONTROL_HEIGHT + GAP;
    int button_width = (width - GAP) / SIDEBAR_BUTTON_COUNT;

    sidebar->bounds = bounds;
    sidebar->search.bounds = (struct ui_rect){left, top, width, THEME_CONTROL_HEIGHT};
    sidebar->list.bounds =
        (struct ui_rect){left, list_top, width, buttons_top - GAP - list_top};
    for (int i = 0; i < SIDEBAR_BUTTON_COUNT; i++)
    {
        int x = left + i * (button_width + GAP);
        sidebar->buttons[i].bounds =
            (struct ui_rect){x, buttons_top, button_width, THEME_CONTROL_HEIGHT};
    }
}

/* The title, with the username below it. */
static void draw_item(struct ui_canvas *canvas, struct ui_rect area, int item,
                      void *user_data)
{
    const struct sidebar *sidebar = user_data;
    const struct entry *entry =
        &sidebar->entries->entries[sidebar->results.entries[item]];
    struct ui_rect line = {
        .x = area.x + ITEM_PADDING,
        .y = area.y + ITEM_TITLE_TOP,
        .width = area.width - 2 * ITEM_PADDING,
        .height = ui_capital_height(THEME_TEXT),
    };

    if (entry->username[0] == '\0')
    {
        line.y = area.y;
        line.height = area.height;
        ui_draw_text_fitted(canvas, line, entry->title, THEME_TEXT);
        return;
    }
    ui_draw_text_fitted(canvas, line, entry->title, THEME_TEXT);
    line.y = area.y + ITEM_USERNAME_TOP;
    ui_draw_text_fitted(canvas, line, entry->username, THEME_FAINT_TEXT);
}

static const char *explain_empty_list(const struct sidebar *sidebar)
{
    if (sidebar->search_failed)
    {
        return "Not enough memory";
    }
    return sidebar->entries->count == 0 ? "No passwords yet" : "Nothing found";
}

void sidebar_draw(struct sidebar *sidebar, struct ui_canvas *canvas,
                  struct ui_rect bounds)
{
    place_widgets(sidebar, bounds);
    ui_fill_rect(canvas, bounds, THEME_SIDEBAR);
    ui_text_field_draw(&sidebar->search, canvas, &THEME_TEXT_FIELD);
    ui_button_draw(&sidebar->buttons[SIDEBAR_NEW], canvas, &THEME_OTHER_BUTTON);
    ui_button_draw(&sidebar->buttons[SIDEBAR_LOCK], canvas, &THEME_OTHER_BUTTON);

    if (sidebar->results.count > 0)
    {
        ui_list_draw(&sidebar->list, canvas, &THEME_LIST, draw_item, sidebar);
    }
    else
    {
        ui_draw_text_centered(canvas, sidebar->list.bounds, explain_empty_list(sidebar),
                              THEME_FAINT_TEXT);
    }
}
