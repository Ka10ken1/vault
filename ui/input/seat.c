#include "ui/input/seat.h"

#include "ui/wayland/protocol.h"

void seat_on_event(void *owner, uint32_t object, uint16_t event,
                   struct wire_reader *arguments)
{
    struct seat *seat = owner;
    if (event != WL_SEAT_EVENT_CAPABILITIES)
    {
        return;
    }

    uint32_t capabilities = wire_read_uint(arguments);
    bool offers_pointer = capabilities & WL_SEAT_CAPABILITY_POINTER;
    bool offers_keyboard = capabilities & WL_SEAT_CAPABILITY_KEYBOARD;
    bool have_pointer = seat->pointer.object != 0;
    bool have_keyboard = seat->keyboard.object != 0;

    if (offers_pointer && !have_pointer)
    {
        pointer_connect(&seat->pointer, seat->connection, object,
                        seat->cursor_shape_manager, seat->sink);
    }
    else if (!offers_pointer && have_pointer)
    {
        pointer_disconnect(&seat->pointer);
    }

    if (offers_keyboard && !have_keyboard)
    {
        keyboard_connect(&seat->keyboard, seat->connection, object, seat->sink);
    }
    else if (!offers_keyboard && have_keyboard)
    {
        keyboard_disconnect(&seat->keyboard);
    }
}
