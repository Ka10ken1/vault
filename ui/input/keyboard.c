#include "ui/input/keyboard.h"

#include "ui/clock.h"
#include "ui/input/us_layout.h"
#include "ui/wayland/protocol.h"

enum
{
    MS_PER_SECOND = 1000,

    /* Used until the desktop tells us the user's settings. */
    DEFAULT_REPEAT_DELAY_MS = 600,
    DEFAULT_REPEAT_INTERVAL_MS = 40
};

/* Returns false if the key has no meaning to us. */
static bool send_key(struct keyboard *keyboard, uint32_t key_code, bool repeated)
{
    struct key_meaning meaning = us_layout_translate(key_code, keyboard->modifiers);
    if (meaning.key == UI_KEY_NONE)
    {
        return false;
    }

    struct ui_event event = {
        .kind = UI_KEY_PRESSED,
        .key = meaning.key,
        .character = meaning.character,
        .shift = keyboard->modifiers & MODIFIER_SHIFT,
        .repeated = repeated,
    };
    keyboard->sink.receive(keyboard->sink.owner, &event);
    return true;
}

static void on_key(struct keyboard *keyboard, uint32_t key_code, bool is_down)
{
    if (!is_down)
    {
        if (key_code == keyboard->repeating_key)
        {
            keyboard->is_repeating = false;
        }
        return;
    }

    if (send_key(keyboard, key_code, false) && keyboard->repeat_interval_ms > 0)
    {
        keyboard->is_repeating = true;
        keyboard->repeating_key = key_code;
        keyboard->next_repeat_ms = ui_now_ms() + keyboard->repeat_delay_ms;
    }
}

static void on_repeat_settings(struct keyboard *keyboard, int repeats_per_second,
                               int delay_ms)
{
    keyboard->repeat_delay_ms = delay_ms > 0 ? delay_ms : 0;
    keyboard->repeat_interval_ms = 0;
    if (repeats_per_second > 0)
    {
        int interval_ms = MS_PER_SECOND / repeats_per_second;
        keyboard->repeat_interval_ms = interval_ms > 0 ? interval_ms : 1;
    }
}

static void on_keyboard_event(void *owner, uint32_t object, uint16_t event,
                              struct wire_reader *arguments)
{
    struct keyboard *keyboard = owner;
    (void)object;

    if (event == WL_KEYBOARD_EVENT_KEY)
    {
        wayland_set_input_serial(keyboard->connection, wire_read_uint(arguments));
        wire_read_uint(arguments); /* time */
        uint32_t key_code = wire_read_uint(arguments);
        uint32_t state = wire_read_uint(arguments);
        on_key(keyboard, key_code, state == WL_KEYBOARD_KEY_STATE_PRESSED);
    }
    else if (event == WL_KEYBOARD_EVENT_MODIFIERS)
    {
        wire_read_uint(arguments); /* serial */
        uint32_t held = wire_read_uint(arguments);
        uint32_t latched = wire_read_uint(arguments);
        uint32_t locked = wire_read_uint(arguments);
        keyboard->modifiers = held | latched | locked;
    }
    else if (event == WL_KEYBOARD_EVENT_LEAVE)
    {
        /* Typing now goes to another window, so we will not see keys go up. */
        keyboard->is_repeating = false;
        keyboard->modifiers = 0;
    }
    else if (event == WL_KEYBOARD_EVENT_REPEAT_INFO)
    {
        int repeats_per_second = wire_read_int(arguments);
        int delay_ms = wire_read_int(arguments);
        on_repeat_settings(keyboard, repeats_per_second, delay_ms);
    }
}

void keyboard_connect(struct keyboard *keyboard, struct wayland_connection *connection,
                      uint32_t seat, struct ui_event_sink sink)
{
    *keyboard = (struct keyboard){
        .connection = connection,
        .sink = sink,
        .repeat_delay_ms = DEFAULT_REPEAT_DELAY_MS,
        .repeat_interval_ms = DEFAULT_REPEAT_INTERVAL_MS,
    };
    keyboard->object = wl_seat_get_keyboard(
        connection, seat, (struct wayland_listener){on_keyboard_event, keyboard});
}

void keyboard_disconnect(struct keyboard *keyboard)
{
    wl_keyboard_release(keyboard->connection, keyboard->object);
    *keyboard = (struct keyboard){0};
}

int keyboard_ms_until_repeat(const struct keyboard *keyboard)
{
    if (!keyboard->is_repeating)
    {
        return WAYLAND_WAIT_FOREVER;
    }
    int64_t remaining = keyboard->next_repeat_ms - ui_now_ms();
    return remaining > 0 ? (int)remaining : 0;
}

void keyboard_send_due_repeat(struct keyboard *keyboard)
{
    if (keyboard->is_repeating && ui_now_ms() >= keyboard->next_repeat_ms)
    {
        keyboard->next_repeat_ms = ui_now_ms() + keyboard->repeat_interval_ms;
        send_key(keyboard, keyboard->repeating_key, true);
    }
}
