#include "app/entry_view.h"

#include <stddef.h>
#include <time.h>

#include "app/theme.h"

enum
{
    HEADER_HEIGHT = 64,
    HEADER_BUTTON_WIDTH = 92,
    COPY_BUTTON_WIDTH = 76,
    GAP = 8,
    ROW_PADDING = 8,
    LINE_THICKNESS = 2,
    FOOTER_MARGIN = 24,

    /* Always the same number, so that nobody can see how long the password is. */
    PASSWORD_DOTS = 12
};

/* --- Opening ------------------------------------------------------------ */

void entry_view_open(struct entry_view *view, const struct entry *entry)
{
    *view = (struct entry_view){.entry = entry};
    for (int field = 0; field < FIELD_COUNT; field++)
    {
        view->buttons[field].label = "Copy";
    }
    view->buttons[ENTRY_VIEW_SHOW_BUTTON].label = "Show";
    view->buttons[ENTRY_VIEW_EDIT_BUTTON].label = "Edit";
    view->buttons[ENTRY_VIEW_DELETE_BUTTON].label = "Delete";
}

/* --- Which parts are there ---------------------------------------------- */

static bool has_row(const struct entry_view *view, enum entry_field field)
{
    return field != FIELD_TITLE && entry_field_text(view->entry, field)[0] != '\0';
}

static bool has_button(const struct entry_view *view, int button)
{
    if (view->entry == NULL)
    {
        return false;
    }
    if (button == ENTRY_VIEW_SHOW_BUTTON)
    {
        return has_row(view, FIELD_PASSWORD);
    }
    return button >= FIELD_COUNT || has_row(view, (enum entry_field)button);
}

/* --- Events ------------------------------------------------------------- */

void entry_view_add_focus(struct entry_view *view, struct ui_focus_group *group)
{
    for (int i = 0; i < ENTRY_VIEW_BUTTON_COUNT; i++)
    {
        if (has_button(view, i))
        {
            ui_focus_add(group, &view->buttons[i].focused);
        }
    }
}

static enum ui_response show_or_hide_password(struct entry_view *view)
{
    view->shows_password = !view->shows_password;
    view->buttons[ENTRY_VIEW_SHOW_BUTTON].label = view->shows_password ? "Hide" : "Show";
    return UI_CHANGED;
}

enum ui_response entry_view_handle_event(struct entry_view *view,
                                         const struct ui_event *event)
{
    int used;
    enum ui_response response =
        ui_buttons_handle_event(view->buttons, ENTRY_VIEW_BUTTON_COUNT, event, &used);
    if (response != UI_ACTIVATED)
    {
        return response;
    }

    switch (used)
    {
    case ENTRY_VIEW_SHOW_BUTTON:
        return show_or_hide_password(view);
    case ENTRY_VIEW_EDIT_BUTTON:
        view->request = ENTRY_VIEW_EDIT;
        break;
    case ENTRY_VIEW_DELETE_BUTTON:
        view->request = ENTRY_VIEW_DELETE;
        break;
    default:
        view->request = ENTRY_VIEW_COPY;
        view->copied_field = (enum entry_field)used;
        break;
    }
    return UI_ACTIVATED;
}

/* --- Drawing ------------------------------------------------------------ */

/* Puts the button at the right end of the row, and makes the row shorter by it. */
static void draw_button_at_end(struct entry_view *view, struct ui_canvas *canvas,
                               int button, struct ui_rect *row, int width,
                               const struct ui_button_style *style)
{
    view->buttons[button].bounds = (struct ui_rect){
        .x = row->x + row->width - width,
        .y = row->y,
        .width = width,
        .height = THEME_CONTROL_HEIGHT,
    };
    row->width -= width + GAP;
    ui_button_draw(&view->buttons[button], canvas, style);
}

static void draw_header(struct entry_view *view, struct ui_canvas *canvas,
                        struct ui_rect area)
{
    struct ui_rect row = {area.x, area.y, area.width, THEME_CONTROL_HEIGHT};
    draw_button_at_end(view, canvas, ENTRY_VIEW_DELETE_BUTTON, &row, HEADER_BUTTON_WIDTH,
                       &THEME_OTHER_BUTTON);
    draw_button_at_end(view, canvas, ENTRY_VIEW_EDIT_BUTTON, &row, HEADER_BUTTON_WIDTH,
                       &THEME_OTHER_BUTTON);
    ui_draw_text_fitted(canvas, row, view->entry->title, THEME_HEADING);
}

/* Returns the height, which depends on how many lines the text needs. */
static int draw_field(struct entry_view *view, struct ui_canvas *canvas,
                      struct ui_rect area, enum entry_field field)
{
    bool is_password = field == FIELD_PASSWORD;
    int text_top = (THEME_CONTROL_HEIGHT - ui_capital_height(THEME_TEXT)) / 2;
    struct ui_rect row = {
        .x = area.x + THEME_LABEL_WIDTH,
        .y = area.y,
        .width = area.width - THEME_LABEL_WIDTH,
        .height = THEME_CONTROL_HEIGHT,
    };

    /* Copying the password is what people come here for, so that button stands out. */
    draw_button_at_end(view, canvas, field, &row, COPY_BUTTON_WIDTH,
                       is_password ? &THEME_MAIN_BUTTON : &THEME_OTHER_BUTTON);
    if (is_password)
    {
        draw_button_at_end(view, canvas, ENTRY_VIEW_SHOW_BUTTON, &row, COPY_BUTTON_WIDTH,
                           &THEME_OTHER_BUTTON);
    }
    ui_draw_text(canvas, area.x, area.y + text_top, entry_field_label(field),
                 THEME_FAINT_TEXT);

    if (is_password && !view->shows_password)
    {
        ui_draw_dots(canvas, row.x, row.y + text_top, PASSWORD_DOTS, THEME_TEXT);
        return THEME_CONTROL_HEIGHT;
    }
    int text_height =
        ui_draw_text_wrapped(canvas, row.x, row.y + text_top, row.width,
                             entry_field_text(view->entry, field), THEME_TEXT);
    int one_line_height = ui_measure_wrapped_text("", row.width, THEME_TEXT);
    return THEME_CONTROL_HEIGHT + text_height - one_line_height;
}

static void draw_date(const struct entry_view *view, struct ui_canvas *canvas, int x,
                      int y)
{
    char text[64];
    struct tm date;
    time_t modified_at = (time_t)view->entry->modified_at;
    if (localtime_r(&modified_at, &date) != NULL &&
        strftime(text, sizeof text, "Changed on %Y-%m-%d", &date) > 0)
    {
        ui_draw_text(canvas, x, y, text, THEME_FAINT_TEXT);
    }
}

void entry_view_draw(struct entry_view *view, struct ui_canvas *canvas,
                     struct ui_rect area, const char *notice)
{
    draw_header(view, canvas, area);
    struct ui_rect left = area;
    left.y += HEADER_HEIGHT;
    for (int field = 0; field < FIELD_COUNT; field++)
    {
        if (has_row(view, (enum entry_field)field))
        {
            struct ui_rect line = {left.x, left.y, left.width, LINE_THICKNESS};
            ui_fill_rect(canvas, line, THEME_LINE);
            left.y += LINE_THICKNESS + ROW_PADDING;
            left.y += draw_field(view, canvas, left, (enum entry_field)field);
            left.y += ROW_PADDING;
        }
    }

    left.y += FOOTER_MARGIN;
    draw_date(view, canvas, left.x, left.y);
    if (notice != NULL)
    {
        left.y += ui_capital_height(THEME_FAINT_TEXT) + FOOTER_MARGIN;
        ui_draw_text(canvas, left.x, left.y, notice, THEME_NOTICE);
    }
}
