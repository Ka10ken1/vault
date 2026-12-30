/* A desktop window that asks the application to draw its contents. */
#ifndef UI_WINDOW_H
#define UI_WINDOW_H

#include <stdbool.h>

#include "ui/clipboard/clipboard.h"
#include "ui/drawing/canvas.h"
#include "ui/input/event.h"

/* Must draw the whole canvas. Its size can differ from one call to the next. */
typedef void (*ui_draw_function)(struct ui_canvas *canvas, void *user_data);

/* Returns true if the window should be drawn again. */
typedef bool (*ui_event_function)(const struct ui_event *event, void *user_data);

/*
 * Called after each frame was sent to the screen, so slow work can be done here
 * while the user sees that it is going on. The window does not react meanwhile.
 * Returns true if the window should be drawn again.
 */
typedef bool (*ui_after_frame_function)(void *user_data);

struct ui_window_options
{
    const char *title;
    const char *app_id;          /* how the desktop recognizes the application */
    struct ui_size initial_size; /* the desktop may choose another size */
    ui_draw_function draw;
    ui_event_function handle_event;      /* may be NULL */
    ui_after_frame_function after_frame; /* may be NULL */
    struct ui_clipboard *clipboard;      /* may be NULL */
    void *user_data;                     /* passed to these functions unchanged */
};

/* Shows a window until it is closed. Returns false, after printing why, on error. */
bool ui_run_window(const struct ui_window_options *options);

#endif
