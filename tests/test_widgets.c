#include <string.h>

#include "tests/check.h"
#include "ui/widgets/button.h"
#include "ui/widgets/focus.h"
#include "ui/widgets/list.h"
#include "ui/widgets/text_field.h"

/* --- Text field --------------------------------------------------------- */

static enum ui_response press(struct ui_text_field *field, enum ui_key key)
{
    struct ui_event event = {.kind = UI_KEY_PRESSED, .key = key};
    return ui_text_field_handle_event(field, &event);
}

static void type(struct ui_text_field *field, const char *text)
{
    for (; *text != '\0'; text++)
    {
        struct ui_event event = {
            .kind = UI_KEY_PRESSED, .key = UI_KEY_CHARACTER, .character = *text};
        ui_text_field_handle_event(field, &event);
    }
}

static void test_editing_in_the_middle(void)
{
    struct ui_text_field field = {.focused = true};
    type(&field, "vult");
    press(&field, UI_KEY_HOME);
    press(&field, UI_KEY_RIGHT);
    type(&field, "a");
    CHECK(strcmp(field.text, "vault") == 0);
    CHECK(field.cursor == 2);

    press(&field, UI_KEY_BACKSPACE);
    CHECK(strcmp(field.text, "vult") == 0 && field.cursor == 1);
    press(&field, UI_KEY_DELETE);
    CHECK(strcmp(field.text, "vlt") == 0 && field.cursor == 1);
}

static void test_edges_do_nothing(void)
{
    struct ui_text_field field = {.focused = true};
    CHECK(press(&field, UI_KEY_BACKSPACE) == UI_UNCHANGED);
    CHECK(press(&field, UI_KEY_DELETE) == UI_UNCHANGED);
    CHECK(press(&field, UI_KEY_LEFT) == UI_UNCHANGED);
    CHECK(press(&field, UI_KEY_RIGHT) == UI_UNCHANGED);

    for (int i = 0; i < UI_TEXT_FIELD_MAX_LENGTH + 10; i++)
    {
        type(&field, "x");
    }
    CHECK(field.length == UI_TEXT_FIELD_MAX_LENGTH);
    CHECK(field.text[UI_TEXT_FIELD_MAX_LENGTH] == '\0');
}

static bool contains_only_zeros(const char *bytes, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        if (bytes[i] != 0)
        {
            return false;
        }
    }
    return true;
}

static void test_removed_text_leaves_no_trace(void)
{
    struct ui_text_field field = {.focused = true};
    type(&field, "secret");
    press(&field, UI_KEY_BACKSPACE);
    CHECK(contains_only_zeros(field.text + 5, sizeof field.text - 5));

    ui_text_field_clear(&field);
    CHECK(contains_only_zeros(field.text, sizeof field.text));
    CHECK(field.length == 0 && field.cursor == 0);
}

static void test_setting_the_text(void)
{
    struct ui_text_field field = {.focused = true};
    char too_long[UI_TEXT_FIELD_MAX_LENGTH + 20];
    memset(too_long, 'x', sizeof too_long);
    too_long[sizeof too_long - 1] = '\0';

    ui_text_field_set_text(&field, too_long);
    CHECK(field.length == UI_TEXT_FIELD_MAX_LENGTH);
    CHECK(strlen(field.text) == UI_TEXT_FIELD_MAX_LENGTH);

    ui_text_field_set_text(&field, "ab");
    CHECK(contains_only_zeros(field.text + 2, sizeof field.text - 2));
    type(&field, "c");
    CHECK(strcmp(field.text, "abc") == 0);
}

static void test_only_a_focused_field_listens(void)
{
    struct ui_text_field field = {.focused = false};
    type(&field, "x");
    CHECK(field.length == 0);
    CHECK(press(&field, UI_KEY_ENTER) == UI_UNCHANGED);
    field.focused = true;
    CHECK(press(&field, UI_KEY_ENTER) == UI_ACTIVATED);
}

/* Any text length and cursor must draw inside the field. */
static void test_long_text_stays_inside_the_field(void)
{
    enum
    {
        WIDTH = 120,
        HEIGHT = 40,
        OUTSIDE = 0x123456
    };
    static ui_color pixels[WIDTH * HEIGHT];
    struct ui_canvas canvas = {pixels, WIDTH, HEIGHT};
    struct ui_text_field_style style = {
        .border_thickness = 1, .padding = 6, .text = {.color = 0xffffff, .scale = 2}};
    struct ui_text_field field = {.bounds = {10, 5, 100, 30}, .focused = true};

    for (int length = 0; length < 30; length++)
    {
        field.hides_text = length % 2 == 0;
        field.focused = length % 3 != 0;
        ui_fill(&canvas, OUTSIDE);
        ui_text_field_draw(&field, &canvas, &style);
        for (int i = 0; i < WIDTH * HEIGHT; i++)
        {
            bool is_inside = ui_rect_contains(field.bounds, i % WIDTH, i / WIDTH);
            CHECK(is_inside == (pixels[i] != OUTSIDE));
        }
        field.focused = true;
        type(&field, "W");
    }
}

/* --- Button ------------------------------------------------------------- */

static enum ui_response point(struct ui_button *button, enum ui_event_kind kind, int x)
{
    struct ui_event event = {.kind = kind, .x = x, .y = 5};
    return ui_button_handle_event(button, &event);
}

static void test_click(void)
{
    struct ui_button button = {.label = "OK", .bounds = {10, 0, 20, 10}};
    CHECK(point(&button, UI_POINTER_MOVED, 5) == UI_UNCHANGED);
    CHECK(point(&button, UI_POINTER_MOVED, 15) == UI_CHANGED);
    CHECK(point(&button, UI_POINTER_MOVED, 16) == UI_UNCHANGED);
    CHECK(point(&button, UI_POINTER_PRESSED, 15) == UI_CHANGED);
    CHECK(point(&button, UI_POINTER_RELEASED, 15) == UI_ACTIVATED);
}

static void test_cancelled_clicks(void)
{
    struct ui_button button = {.label = "OK", .bounds = {10, 0, 20, 10}};
    point(&button, UI_POINTER_PRESSED, 15);
    CHECK(point(&button, UI_POINTER_RELEASED, 50) == UI_CHANGED);

    point(&button, UI_POINTER_PRESSED, 50);
    CHECK(point(&button, UI_POINTER_RELEASED, 15) == UI_UNCHANGED);
}

static void test_button_keys(void)
{
    struct ui_button button = {.label = "OK"};
    struct ui_event enter = {.kind = UI_KEY_PRESSED, .key = UI_KEY_ENTER};
    CHECK(ui_button_handle_event(&button, &enter) == UI_UNCHANGED);
    button.focused = true;
    CHECK(ui_button_handle_event(&button, &enter) == UI_ACTIVATED);
    enter.repeated = true;
    CHECK(ui_button_handle_event(&button, &enter) == UI_UNCHANGED);
}

/* --- List --------------------------------------------------------------- */

/* Shows 5 items of 10 pixels each. */
static struct ui_list example_list(int item_count, int selected)
{
    struct ui_list list = {
        .bounds = {0, 100, 50, 55}, .focused = true, .item_height = 10};
    ui_list_set_items(&list, item_count, selected);
    return list;
}

static enum ui_response press_in_list(struct ui_list *list, enum ui_key key)
{
    struct ui_event event = {.kind = UI_KEY_PRESSED, .key = key};
    return ui_list_handle_event(list, &event);
}

static enum ui_response point_at_list(struct ui_list *list, enum ui_event_kind kind,
                                      int y)
{
    struct ui_event event = {.kind = kind, .x = 5, .y = y};
    return ui_list_handle_event(list, &event);
}

static enum ui_response scroll_list(struct ui_list *list, int pixels)
{
    struct ui_event event = {
        .kind = UI_POINTER_SCROLLED, .x = 5, .y = 105, .scroll = pixels};
    return ui_list_handle_event(list, &event);
}

struct drawn_items
{
    struct ui_rect list_bounds;
    int first;
    int last;
    int count;
};

static void remember_item(struct ui_canvas *canvas, struct ui_rect area, int item,
                          void *user_data)
{
    struct drawn_items *drawn = user_data;
    (void)canvas;
    if (drawn->count == 0)
    {
        drawn->first = item;
        CHECK(area.y == drawn->list_bounds.y);
    }
    CHECK(area.y + area.height <= drawn->list_bounds.y + drawn->list_bounds.height);
    drawn->last = item;
    drawn->count++;
}

/* Draws the list and tells whether it showed exactly these items. */
static bool shows(const struct ui_list *list, int first, int last)
{
    enum
    {
        WIDTH = 60,
        HEIGHT = 200,
        OUTSIDE = 0x123456
    };
    static ui_color pixels[WIDTH * HEIGHT];
    struct ui_canvas canvas = {pixels, WIDTH, HEIGHT};
    struct ui_list_style style = {.scrollbar_width = 4};
    struct drawn_items drawn = {.list_bounds = list->bounds, .last = -1};

    ui_fill(&canvas, OUTSIDE);
    ui_list_draw(list, &canvas, &style, remember_item, &drawn);
    for (int i = 0; i < WIDTH * HEIGHT; i++)
    {
        bool is_inside = ui_rect_contains(list->bounds, i % WIDTH, i / WIDTH);
        CHECK(is_inside || pixels[i] == OUTSIDE);
    }
    return drawn.first == first && drawn.last == last && drawn.count == last - first + 1;
}

static void test_list_keys(void)
{
    struct ui_list list = example_list(12, 0);
    CHECK(shows(&list, 0, 4));
    press_in_list(&list, UI_KEY_UP);
    CHECK(list.selected == 0);
    for (int i = 0; i < 4; i++)
    {
        press_in_list(&list, UI_KEY_DOWN);
    }
    CHECK(list.selected == 4 && shows(&list, 0, 4));
    press_in_list(&list, UI_KEY_DOWN);
    CHECK(list.selected == 5 && shows(&list, 1, 5));
    press_in_list(&list, UI_KEY_PAGE_DOWN);
    CHECK(list.selected == 10 && shows(&list, 6, 10));
    press_in_list(&list, UI_KEY_PAGE_DOWN);
    CHECK(list.selected == 11 && shows(&list, 7, 11));
    press_in_list(&list, UI_KEY_PAGE_UP);
    CHECK(list.selected == 6 && shows(&list, 6, 10));
    CHECK(press_in_list(&list, UI_KEY_ENTER) == UI_ACTIVATED);
    list.focused = false;
    CHECK(press_in_list(&list, UI_KEY_ENTER) == UI_UNCHANGED);
}

static void test_list_scrolling(void)
{
    struct ui_list list = example_list(7, 0);
    CHECK(scroll_list(&list, -15) == UI_UNCHANGED);
    CHECK(scroll_list(&list, 10) == UI_UNCHANGED);
    CHECK(scroll_list(&list, 10) == UI_CHANGED && shows(&list, 1, 5));
    CHECK(scroll_list(&list, 1000) == UI_CHANGED && shows(&list, 2, 6));
    CHECK(list.selected == 0);
    CHECK(scroll_list(&list, 1000) == UI_UNCHANGED);

    list.bounds.height = 200; /* the window grew */
    CHECK(shows(&list, 0, 6));
}

static void test_list_clicks(void)
{
    struct ui_list list = example_list(7, 0);
    scroll_list(&list, 15);
    CHECK(point_at_list(&list, UI_POINTER_MOVED, 121) == UI_CHANGED);
    CHECK(list.hovered == 3);
    point_at_list(&list, UI_POINTER_PRESSED, 121);
    CHECK(point_at_list(&list, UI_POINTER_RELEASED, 129) == UI_ACTIVATED);
    CHECK(list.selected == 3);

    /* Letting go somewhere else is no click, and neither is the space at the end. */
    point_at_list(&list, UI_POINTER_PRESSED, 121);
    CHECK(point_at_list(&list, UI_POINTER_RELEASED, 131) == UI_UNCHANGED);
    point_at_list(&list, UI_POINTER_PRESSED, 152);
    CHECK(point_at_list(&list, UI_POINTER_RELEASED, 152) == UI_UNCHANGED);
    CHECK(list.selected == 3);
}

static void test_short_and_empty_lists(void)
{
    struct ui_list list = example_list(2, 1);
    CHECK(shows(&list, 0, 1));
    CHECK(scroll_list(&list, 100) == UI_UNCHANGED);
    point_at_list(&list, UI_POINTER_PRESSED, 125);
    CHECK(point_at_list(&list, UI_POINTER_RELEASED, 125) == UI_UNCHANGED);

    list = example_list(0, UI_LIST_NOTHING);
    CHECK(press_in_list(&list, UI_KEY_DOWN) == UI_UNCHANGED);
    CHECK(press_in_list(&list, UI_KEY_ENTER) == UI_UNCHANGED);
    CHECK(shows(&list, 0, -1));

    list = example_list(100, 50);
    ui_list_set_items(&list, 3, 2); /* fewer items than it was scrolled to */
    CHECK(shows(&list, 0, 2));
    list.bounds.height = -20; /* a tiny window */
    press_in_list(&list, UI_KEY_DOWN);
    CHECK(list.selected == 2);
    press_in_list(&list, UI_KEY_PAGE_UP); /* still moves by one item */
    CHECK(list.selected == 1);
}

/* --- Focus -------------------------------------------------------------- */

static void test_moving_the_focus(void)
{
    bool a = false;
    bool b = false;
    bool c = false;
    struct ui_focus_group group = {0};
    ui_focus_add(&group, &a);
    ui_focus_add(&group, &b);
    ui_focus_add(&group, &c);

    CHECK(ui_focus_find(&group) == UI_FOCUS_NONE);
    ui_focus_next(&group, false);
    CHECK(a && !b && !c);
    ui_focus_next(&group, true);
    CHECK(!a && !b && c);
    ui_focus_next(&group, false);
    CHECK(a && !b && !c);
    ui_focus_only(&group, UI_FOCUS_NONE);
    ui_focus_next(&group, true);
    CHECK(!a && !b && c);
}

static void test_several_buttons(void)
{
    struct ui_button buttons[] = {{.label = "A", .bounds = {0, 0, 10, 10}},
                                  {.label = "B", .bounds = {10, 0, 10, 10}}};
    struct ui_event event = {.kind = UI_POINTER_MOVED, .x = 5, .y = 5};
    int used = -1;

    CHECK(ui_buttons_handle_event(buttons, 2, &event, &used) == UI_CHANGED);
    event.x = 15; /* from one to the other in one step */
    CHECK(ui_buttons_handle_event(buttons, 2, &event, &used) == UI_CHANGED);
    CHECK(!buttons[0].hovered && buttons[1].hovered && used == -1);
    event.kind = UI_POINTER_PRESSED;
    ui_buttons_handle_event(buttons, 2, &event, &used);
    event.kind = UI_POINTER_RELEASED;
    CHECK(ui_buttons_handle_event(buttons, 2, &event, &used) == UI_ACTIVATED);
    CHECK(used == 1);
}

int main(void)
{
    test_setting_the_text();
    test_list_keys();
    test_list_scrolling();
    test_list_clicks();
    test_short_and_empty_lists();
    test_moving_the_focus();
    test_several_buttons();
    test_editing_in_the_middle();
    test_edges_do_nothing();
    test_removed_text_leaves_no_trace();
    test_only_a_focused_field_listens();
    test_long_text_stays_inside_the_field();
    test_click();
    test_cancelled_clicks();
    test_button_keys();
    return report_checks("widgets");
}
