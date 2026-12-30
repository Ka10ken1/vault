/* Turns Wayland's mouse messages into moves and clicks. */
#ifndef UI_INPUT_POINTER_H
#define UI_INPUT_POINTER_H

#include <stdint.h>

#include "ui/input/event.h"
#include "ui/wayland/connection.h"

struct pointer
{
    struct wayland_connection *connection;
    struct ui_event_sink sink;
    uint32_t object;       /* 0 while there is no pointer */
    uint32_t cursor_shape; /* sets the arrow's look, or 0 if we cannot */
    int x;
    int y;
    int scrolled_parts; /* less than a pixel, kept until there is more */
};

/* `cursor_shape_manager` may be 0; the desktop then decides on the cursor. */
void pointer_connect(struct pointer *pointer, struct wayland_connection *connection,
                     uint32_t seat, uint32_t cursor_shape_manager,
                     struct ui_event_sink sink);
void pointer_disconnect(struct pointer *pointer);

#endif
