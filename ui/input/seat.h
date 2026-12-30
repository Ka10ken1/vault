/*
 * A seat is Wayland's name for one user's mouse and keyboard. Either can be
 * plugged in or removed at any time.
 */
#ifndef UI_INPUT_SEAT_H
#define UI_INPUT_SEAT_H

#include <stdint.h>

#include "ui/input/event.h"
#include "ui/input/keyboard.h"
#include "ui/input/pointer.h"
#include "ui/wayland/connection.h"

struct seat
{
    struct wayland_connection *connection;
    struct ui_event_sink sink;
    uint32_t cursor_shape_manager; /* 0 if the desktop has none */
    struct pointer pointer;
    struct keyboard keyboard;
};

/* Handles the events of a wl_seat. The owner must be a struct seat. */
void seat_on_event(void *owner, uint32_t object, uint16_t event,
                   struct wire_reader *arguments);

#endif
