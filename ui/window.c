#include "ui/window.h"

#include <signal.h>
#include <stdint.h>
#include <string.h>

#include "ui/clipboard/exchange.h"
#include "ui/clock.h"
#include "ui/input/seat.h"
#include "ui/wayland/connection.h"
#include "ui/wayland/frame.h"
#include "ui/wayland/protocol.h"

enum
{
    MAX_WINDOW_LENGTH = 8192, /* keeps a frame's size in bytes within an int */

    /* The oldest versions that have every request we use. */
    COMPOSITOR_VERSION = 4,
    SHM_VERSION = 1,
    WM_BASE_VERSION = 1,
    SEAT_VERSION = 5,
    CURSOR_SHAPE_VERSION = 1,
    DATA_DEVICE_MANAGER_VERSION = 1,

    MS_PER_SECOND = 1000,
    MAX_PASTE_SIZE = 1024
};

struct window
{
    struct wayland_connection *connection;
    const struct ui_window_options *options;

    /* Services of the compositor. 0 until found. */
    uint32_t compositor;
    uint32_t shm;
    uint32_t wm_base;
    uint32_t data_device_manager;
    uint32_t seat_object;
    bool all_services_listed;

    uint32_t surface;
    uint32_t xdg_surface;

    struct ui_size size;          /* what we draw */
    struct ui_size offered_size;  /* becomes `size` at the next configure */
    struct ui_size restored_size; /* what to return to after being maximized */

    /*
     * The desktop sends a configure to announce a size, which we acknowledge
     * exactly once. We may not draw anything before the first one.
     */
    bool is_configured;
    bool must_acknowledge;
    uint32_t configure_serial;

    bool needs_frame;
    struct seat seat;
    struct clipboard_exchange clipboard;
    int64_t next_second_ms;

    bool close_requested;
};

/* --- Finding the compositor's services ---------------------------------- */

static void on_wm_base_event(void *owner, uint32_t wm_base, uint16_t event,
                             struct wire_reader *arguments)
{
    struct window *window = owner;

    if (event == XDG_WM_BASE_EVENT_PING)
    {
        /* Without an answer, the desktop would call the window frozen. */
        xdg_wm_base_pong(window->connection, wm_base, wire_read_uint(arguments));
    }
}

static void on_registry_event(void *owner, uint32_t registry, uint16_t event,
                              struct wire_reader *arguments)
{
    struct window *window = owner;
    struct wayland_listener ignore_events = {0};
    struct wayland_listener wm_base_listener = {on_wm_base_event, window};
    struct wayland_listener seat_listener = {seat_on_event, &window->seat};

    if (event != WL_REGISTRY_EVENT_GLOBAL)
    {
        return;
    }
    uint32_t name = wire_read_uint(arguments);
    const char *interface = wire_read_string(arguments);
    uint32_t version = wire_read_uint(arguments);

    if (strcmp(interface, "wl_compositor") == 0 && version >= COMPOSITOR_VERSION)
    {
        window->compositor =
            wl_registry_bind(window->connection, registry, name, interface,
                             COMPOSITOR_VERSION, ignore_events);
    }
    else if (strcmp(interface, "wl_shm") == 0 && version >= SHM_VERSION)
    {
        window->shm = wl_registry_bind(window->connection, registry, name, interface,
                                       SHM_VERSION, ignore_events);
    }
    else if (strcmp(interface, "xdg_wm_base") == 0 && version >= WM_BASE_VERSION)
    {
        window->wm_base = wl_registry_bind(window->connection, registry, name, interface,
                                           WM_BASE_VERSION, wm_base_listener);
    }
    else if (strcmp(interface, "wl_seat") == 0 && version >= SEAT_VERSION &&
             window->seat_object == 0)
    {
        window->seat_object = wl_registry_bind(window->connection, registry, name,
                                               interface, SEAT_VERSION, seat_listener);
    }
    else if (strcmp(interface, "wl_data_device_manager") == 0)
    {
        window->data_device_manager =
            wl_registry_bind(window->connection, registry, name, interface,
                             DATA_DEVICE_MANAGER_VERSION, ignore_events);
    }
    else if (strcmp(interface, "wp_cursor_shape_manager_v1") == 0)
    {
        window->seat.cursor_shape_manager =
            wl_registry_bind(window->connection, registry, name, interface,
                             CURSOR_SHAPE_VERSION, ignore_events);
    }
}

static void on_all_services_listed(void *owner, uint32_t callback, uint16_t event,
                                   struct wire_reader *arguments)
{
    struct window *window = owner;
    (void)callback;
    (void)event;
    (void)arguments;

    window->all_services_listed = true;
}

static void find_services(struct window *window)
{
    wl_display_get_registry(window->connection,
                            (struct wayland_listener){on_registry_event, window});
    wl_display_sync(window->connection,
                    (struct wayland_listener){on_all_services_listed, window});

    while (!window->all_services_listed && !wayland_has_failed(window->connection))
    {
        wayland_dispatch(window->connection, WAYLAND_WAIT_FOREVER);
    }

    if (window->compositor == 0 || window->shm == 0 || window->wm_base == 0 ||
        window->seat_object == 0 || window->data_device_manager == 0)
    {
        wayland_fail(window->connection, "the compositor lacks a service we need");
    }
}

/* --- Choosing a size ---------------------------------------------------- */

static int limit_length(int length)
{
    if (length < 1)
    {
        return 1;
    }
    return length < MAX_WINDOW_LENGTH ? length : MAX_WINDOW_LENGTH;
}

/* The desktop offers 0 when it leaves the choice to us. */
static int choose_length(int offered, int preferred)
{
    return limit_length(offered > 0 ? offered : preferred);
}

static bool fills_screen(const uint32_t *states, size_t state_count)
{
    for (size_t i = 0; i < state_count; i++)
    {
        if (states[i] == XDG_TOPLEVEL_STATE_MAXIMIZED ||
            states[i] == XDG_TOPLEVEL_STATE_FULLSCREEN)
        {
            return true;
        }
    }
    return false;
}

static void on_size_offered(struct window *window, struct wire_reader *arguments)
{
    int width = wire_read_int(arguments);
    int height = wire_read_int(arguments);
    size_t state_count;
    const uint32_t *states = wire_read_uint_array(arguments, &state_count);

    window->offered_size = (struct ui_size){
        .width = choose_length(width, window->restored_size.width),
        .height = choose_length(height, window->restored_size.height),
    };
    if (!fills_screen(states, state_count))
    {
        window->restored_size = window->offered_size;
    }
}

/* --- Window events ------------------------------------------------------ */

static void on_toplevel_event(void *owner, uint32_t toplevel, uint16_t event,
                              struct wire_reader *arguments)
{
    struct window *window = owner;
    (void)toplevel;

    if (event == XDG_TOPLEVEL_EVENT_CONFIGURE)
    {
        on_size_offered(window, arguments);
    }
    else if (event == XDG_TOPLEVEL_EVENT_CLOSE)
    {
        window->close_requested = true;
    }
}

/*
 * Only notes that a frame is needed. While a window is being resized many of
 * these arrive at once, and just the last one is worth drawing.
 */
static void on_xdg_surface_event(void *owner, uint32_t xdg_surface, uint16_t event,
                                 struct wire_reader *arguments)
{
    struct window *window = owner;
    (void)xdg_surface;

    if (event == XDG_SURFACE_EVENT_CONFIGURE)
    {
        window->configure_serial = wire_read_uint(arguments);
        window->size = window->offered_size;
        window->is_configured = true;
        window->must_acknowledge = true;
        window->needs_frame = true;
    }
}

/* --- Input for the application ------------------------------------------- */

static void send_to_application(struct window *window, struct ui_event event)
{
    const struct ui_window_options *options = window->options;
    event.time_ms = ui_now_ms();

    if (options->handle_event != NULL &&
        options->handle_event(&event, options->user_data))
    {
        window->needs_frame = true;
    }
    clipboard_exchange_update(&window->clipboard);
}

/* Pasted text arrives as if it was typed, so widgets need not know about pasting. */
static void paste(struct window *window)
{
    char text[MAX_PASTE_SIZE];
    if (clipboard_exchange_paste(&window->clipboard, text, sizeof text))
    {
        for (const char *next = text; *next != '\0'; next++)
        {
            struct ui_event event = {
                .kind = UI_KEY_PRESSED, .key = UI_KEY_CHARACTER, .character = *next};
            send_to_application(window, event);
        }
    }
    explicit_bzero(text, sizeof text);
}

static void on_input(void *owner, const struct ui_event *event)
{
    struct window *window = owner;
    if (event->kind == UI_KEY_PRESSED && event->key == UI_KEY_PASTE)
    {
        if (!event->repeated)
        {
            paste(window);
        }
        return;
    }
    send_to_application(window, *event);
}

/* --- Waiting ------------------------------------------------------------ */

static int ms_until_next_second(const struct window *window)
{
    int64_t remaining = window->next_second_ms - ui_now_ms();
    return remaining > 0 ? (int)remaining : 0;
}

static void send_due_second(struct window *window)
{
    if (ms_until_next_second(window) == 0)
    {
        window->next_second_ms = ui_now_ms() + MS_PER_SECOND;
        send_to_application(window, (struct ui_event){.kind = UI_SECOND_PASSED});
    }
}

/* Waits for the desktop, a repeating key, or the next second: what comes first. */
static void wait_for_something(struct window *window)
{
    struct keyboard *keyboard = &window->seat.keyboard;
    int timeout_ms = ms_until_next_second(window);
    int repeat_ms = keyboard_ms_until_repeat(keyboard);
    if (repeat_ms != WAYLAND_WAIT_FOREVER && repeat_ms < timeout_ms)
    {
        timeout_ms = repeat_ms;
    }
    wayland_dispatch(window->connection, timeout_ms);
    keyboard_send_due_repeat(keyboard);
    send_due_second(window);
}

/* --- The window's life -------------------------------------------------- */

static void create_window(struct window *window)
{
    struct wayland_connection *connection = window->connection;

    window->surface = wl_compositor_create_surface(connection, window->compositor);
    window->xdg_surface = xdg_wm_base_get_xdg_surface(
        connection, window->wm_base, window->surface,
        (struct wayland_listener){on_xdg_surface_event, window});
    uint32_t toplevel =
        xdg_surface_get_toplevel(connection, window->xdg_surface,
                                 (struct wayland_listener){on_toplevel_event, window});

    xdg_toplevel_set_title(connection, toplevel, window->options->title);
    xdg_toplevel_set_app_id(connection, toplevel, window->options->app_id);

    /* Committing without contents asks for the first configure event. */
    wl_surface_commit(connection, window->surface);
}

static void draw_frame(struct window *window)
{
    struct frame frame;

    if (!frame_create(&frame, window->size.width, window->size.height))
    {
        wayland_fail(window->connection, "could not get memory for a frame");
        return;
    }
    struct ui_canvas canvas = {frame.pixels, frame.width, frame.height};
    window->options->draw(&canvas, window->options->user_data);

    if (window->must_acknowledge)
    {
        xdg_surface_ack_configure(window->connection, window->xdg_surface,
                                  window->configure_serial);
        window->must_acknowledge = false;
    }
    frame_show(&frame, window->connection, window->shm, window->surface);
    frame_free(&frame);

    const struct ui_window_options *options = window->options;
    window->needs_frame =
        options->after_frame != NULL && options->after_frame(options->user_data);
}

static void run_until_closed(struct window *window)
{
    while (!window->close_requested && !wayland_has_failed(window->connection))
    {
        wait_for_something(window);
        while (window->needs_frame && window->is_configured &&
               !wayland_has_failed(window->connection))
        {
            draw_frame(window);
        }
    }
}

bool ui_run_window(const struct ui_window_options *options)
{
    struct ui_size initial_size = {
        .width = limit_length(options->initial_size.width),
        .height = limit_length(options->initial_size.height),
    };
    struct window window = {
        .connection = wayland_connect(),
        .options = options,
        .size = initial_size,
        .offered_size = initial_size,
        .restored_size = initial_size,
    };
    if (window.connection == NULL)
    {
        return false;
    }

    window.seat.connection = window.connection;
    window.seat.sink = (struct ui_event_sink){on_input, &window};
    window.next_second_ms = ui_now_ms() + MS_PER_SECOND;

    /* If a program stops reading what it pastes, writing to it should just fail. */
    signal(SIGPIPE, SIG_IGN);

    find_services(&window);
    clipboard_exchange_start(&window.clipboard, window.connection,
                             window.data_device_manager, window.seat_object,
                             options->clipboard);
    create_window(&window);
    run_until_closed(&window);

    bool succeeded = !wayland_has_failed(window.connection);
    wayland_disconnect(window.connection);
    return succeeded;
}
