#include "ui/input/pointer.h"

#include <linux/input-event-codes.h>

#include "ui/wayland/protocol.h"

static void send_event(const struct pointer *pointer, enum ui_event_kind kind)
{
    struct ui_event event = {.kind = kind, .x = pointer->x, .y = pointer->y};
    pointer->sink.receive(pointer->sink.owner, &event);
}

static void read_position(struct pointer *pointer, struct wire_reader *arguments)
{
    pointer->x = wire_read_fixed(arguments);
    pointer->y = wire_read_fixed(arguments);
}

/* Touchpads scroll by parts of a pixel at a time, so add them up. */
static void on_scroll(struct pointer *pointer, int32_t parts)
{
    pointer->scrolled_parts += parts % WIRE_PARTS_PER_PIXEL;
    int pixels = parts / WIRE_PARTS_PER_PIXEL;
    pixels += pointer->scrolled_parts / WIRE_PARTS_PER_PIXEL;
    pointer->scrolled_parts %= WIRE_PARTS_PER_PIXEL;

    if (pixels != 0)
    {
        struct ui_event event = {
            .kind = UI_POINTER_SCROLLED,
            .x = pointer->x,
            .y = pointer->y,
            .scroll = pixels,
        };
        pointer->sink.receive(pointer->sink.owner, &event);
    }
}

static void on_pointer_event(void *owner, uint32_t object, uint16_t event,
                             struct wire_reader *arguments)
{
    struct pointer *pointer = owner;
    (void)object;

    if (event == WL_POINTER_EVENT_ENTER)
    {
        uint32_t serial = wire_read_uint(arguments);
        wire_read_uint(arguments); /* surface: we only have one */
        read_position(pointer, arguments);

        if (pointer->cursor_shape != 0)
        {
            wp_cursor_shape_device_set_shape(pointer->connection, pointer->cursor_shape,
                                             serial, WP_CURSOR_SHAPE_DEFAULT);
        }
        send_event(pointer, UI_POINTER_MOVED);
    }
    else if (event == WL_POINTER_EVENT_LEAVE)
    {
        send_event(pointer, UI_POINTER_LEFT);
    }
    else if (event == WL_POINTER_EVENT_MOTION)
    {
        wire_read_uint(arguments); /* time */
        read_position(pointer, arguments);
        send_event(pointer, UI_POINTER_MOVED);
    }
    else if (event == WL_POINTER_EVENT_BUTTON)
    {
        wayland_set_input_serial(pointer->connection, wire_read_uint(arguments));
        wire_read_uint(arguments); /* time */
        uint32_t button = wire_read_uint(arguments);
        uint32_t state = wire_read_uint(arguments);

        if (button == BTN_LEFT)
        {
            send_event(pointer, state == WL_POINTER_BUTTON_STATE_PRESSED
                                    ? UI_POINTER_PRESSED
                                    : UI_POINTER_RELEASED);
        }
    }
    else if (event == WL_POINTER_EVENT_AXIS)
    {
        wire_read_uint(arguments); /* time */
        uint32_t axis = wire_read_uint(arguments);
        int32_t distance = wire_read_int(arguments);

        if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        {
            on_scroll(pointer, distance);
        }
    }
}

void pointer_connect(struct pointer *pointer, struct wayland_connection *connection,
                     uint32_t seat, uint32_t cursor_shape_manager,
                     struct ui_event_sink sink)
{
    *pointer = (struct pointer){.connection = connection, .sink = sink};
    pointer->object = wl_seat_get_pointer(
        connection, seat, (struct wayland_listener){on_pointer_event, pointer});
    if (cursor_shape_manager != 0)
    {
        pointer->cursor_shape = wp_cursor_shape_manager_get_pointer(
            connection, cursor_shape_manager, pointer->object);
    }
}

void pointer_disconnect(struct pointer *pointer)
{
    send_event(pointer, UI_POINTER_LEFT);
    if (pointer->cursor_shape != 0)
    {
        wp_cursor_shape_device_destroy(pointer->connection, pointer->cursor_shape);
    }
    wl_pointer_release(pointer->connection, pointer->object);
    *pointer = (struct pointer){0};
}
