/*
 * Turns Wayland's keyboard messages into key presses.
 *
 * Wayland only says when a key goes down and up. Repeating a held key is our
 * job, so the main loop must wake up in time for it.
 */
#ifndef UI_INPUT_KEYBOARD_H
#define UI_INPUT_KEYBOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/input/event.h"
#include "ui/wayland/connection.h"

struct keyboard
{
    struct wayland_connection *connection;
    struct ui_event_sink sink;
    uint32_t object; /* 0 while there is no keyboard */
    uint32_t modifiers;

    int repeat_delay_ms;
    int repeat_interval_ms; /* 0 if keys should not repeat */

    bool is_repeating;
    uint32_t repeating_key;
    int64_t next_repeat_ms;
};

void keyboard_connect(struct keyboard *keyboard, struct wayland_connection *connection,
                      uint32_t seat, struct ui_event_sink sink);
void keyboard_disconnect(struct keyboard *keyboard);

/* How long until the next repeat, or WAYLAND_WAIT_FOREVER. */
int keyboard_ms_until_repeat(const struct keyboard *keyboard);
void keyboard_send_due_repeat(struct keyboard *keyboard);

#endif
