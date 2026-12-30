#include "ui/wayland/protocol.h"

#include <stddef.h>

/* A request's number is its position within its interface in the protocol. */
enum request_number
{
    WL_DISPLAY_SYNC = 0,
    WL_DISPLAY_GET_REGISTRY = 1,

    WL_REGISTRY_BIND = 0,

    WL_COMPOSITOR_CREATE_SURFACE = 0,

    WL_SURFACE_ATTACH = 1,
    WL_SURFACE_COMMIT = 6,
    WL_SURFACE_DAMAGE_BUFFER = 9,

    WL_SHM_CREATE_POOL = 0,
    WL_SHM_POOL_CREATE_BUFFER = 0,
    WL_SHM_POOL_DESTROY = 1,
    WL_BUFFER_DESTROY = 0,

    XDG_WM_BASE_GET_XDG_SURFACE = 2,
    XDG_WM_BASE_PONG = 3,
    XDG_SURFACE_GET_TOPLEVEL = 1,
    XDG_SURFACE_ACK_CONFIGURE = 4,
    XDG_TOPLEVEL_SET_TITLE = 2,
    XDG_TOPLEVEL_SET_APP_ID = 3,

    WL_SEAT_GET_POINTER = 0,
    WL_SEAT_GET_KEYBOARD = 1,
    WL_POINTER_RELEASE = 1,
    WL_KEYBOARD_RELEASE = 0,

    WL_DATA_DEVICE_MANAGER_CREATE_DATA_SOURCE = 0,
    WL_DATA_DEVICE_MANAGER_GET_DATA_DEVICE = 1,
    WL_DATA_SOURCE_OFFER = 0,
    WL_DATA_SOURCE_DESTROY = 1,
    WL_DATA_DEVICE_SET_SELECTION = 1,
    WL_DATA_OFFER_RECEIVE = 1,
    WL_DATA_OFFER_DESTROY = 2,

    WP_CURSOR_SHAPE_MANAGER_GET_POINTER = 1,
    WP_CURSOR_SHAPE_DEVICE_DESTROY = 0,
    WP_CURSOR_SHAPE_DEVICE_SET_SHAPE = 1
};

static const struct wayland_listener IGNORE_EVENTS = {NULL, NULL};

static void send_without_arguments(struct wayland_connection *connection, uint32_t object,
                                   enum request_number request)
{
    struct wire_message message;
    wire_message_begin(&message, object, request);
    wayland_send(connection, &message);
}

static void send_uint(struct wayland_connection *connection, uint32_t object,
                      enum request_number request, uint32_t value)
{
    struct wire_message message;
    wire_message_begin(&message, object, request);
    wire_put_uint(&message, value);
    wayland_send(connection, &message);
}

static void send_string(struct wayland_connection *connection, uint32_t object,
                        enum request_number request, const char *text)
{
    struct wire_message message;
    wire_message_begin(&message, object, request);
    wire_put_string(&message, text);
    wayland_send(connection, &message);
}

/* For requests whose only argument is the id of the object they create. */
static uint32_t send_create(struct wayland_connection *connection, uint32_t object,
                            enum request_number request, struct wayland_listener listener)
{
    uint32_t created = wayland_new_object(connection, listener);
    send_uint(connection, object, request, created);
    return created;
}

/* --- wl_display --------------------------------------------------------- */

uint32_t wl_display_sync(struct wayland_connection *connection,
                         struct wayland_listener listener)
{
    return send_create(connection, WL_DISPLAY_OBJECT, WL_DISPLAY_SYNC, listener);
}

uint32_t wl_display_get_registry(struct wayland_connection *connection,
                                 struct wayland_listener listener)
{
    return send_create(connection, WL_DISPLAY_OBJECT, WL_DISPLAY_GET_REGISTRY, listener);
}

/* --- wl_registry -------------------------------------------------------- */

uint32_t wl_registry_bind(struct wayland_connection *connection, uint32_t registry,
                          uint32_t name, const char *interface, uint32_t version,
                          struct wayland_listener listener)
{
    uint32_t bound = wayland_new_object(connection, listener);

    struct wire_message message;
    wire_message_begin(&message, registry, WL_REGISTRY_BIND);
    wire_put_uint(&message, name);
    wire_put_string(&message, interface);
    wire_put_uint(&message, version);
    wire_put_uint(&message, bound);
    wayland_send(connection, &message);
    return bound;
}

/* --- wl_compositor and wl_surface --------------------------------------- */

uint32_t wl_compositor_create_surface(struct wayland_connection *connection,
                                      uint32_t compositor)
{
    return send_create(connection, compositor, WL_COMPOSITOR_CREATE_SURFACE,
                       IGNORE_EVENTS);
}

void wl_surface_attach(struct wayland_connection *connection, uint32_t surface,
                       uint32_t buffer)
{
    const int offset_x = 0;
    const int offset_y = 0;

    struct wire_message message;
    wire_message_begin(&message, surface, WL_SURFACE_ATTACH);
    wire_put_uint(&message, buffer);
    wire_put_int(&message, offset_x);
    wire_put_int(&message, offset_y);
    wayland_send(connection, &message);
}

void wl_surface_damage_buffer(struct wayland_connection *connection, uint32_t surface,
                              int x, int y, int width, int height)
{
    struct wire_message message;
    wire_message_begin(&message, surface, WL_SURFACE_DAMAGE_BUFFER);
    wire_put_int(&message, x);
    wire_put_int(&message, y);
    wire_put_int(&message, width);
    wire_put_int(&message, height);
    wayland_send(connection, &message);
}

void wl_surface_commit(struct wayland_connection *connection, uint32_t surface)
{
    send_without_arguments(connection, surface, WL_SURFACE_COMMIT);
}

/* --- wl_shm ------------------------------------------------------------- */

uint32_t wl_shm_create_pool(struct wayland_connection *connection, uint32_t shm,
                            int memory_file, int byte_count)
{
    uint32_t pool = wayland_new_object(connection, IGNORE_EVENTS);

    struct wire_message message;
    wire_message_begin(&message, shm, WL_SHM_CREATE_POOL);
    wire_put_uint(&message, pool);
    wire_put_file(&message, memory_file);
    wire_put_int(&message, byte_count);
    wayland_send(connection, &message);
    return pool;
}

uint32_t wl_shm_pool_create_buffer(struct wayland_connection *connection, uint32_t pool,
                                   int width, int height, int bytes_per_row,
                                   uint32_t format, struct wayland_listener listener)
{
    const int offset_in_pool = 0;
    uint32_t buffer = wayland_new_object(connection, listener);

    struct wire_message message;
    wire_message_begin(&message, pool, WL_SHM_POOL_CREATE_BUFFER);
    wire_put_uint(&message, buffer);
    wire_put_int(&message, offset_in_pool);
    wire_put_int(&message, width);
    wire_put_int(&message, height);
    wire_put_int(&message, bytes_per_row);
    wire_put_uint(&message, format);
    wayland_send(connection, &message);
    return buffer;
}

void wl_shm_pool_destroy(struct wayland_connection *connection, uint32_t pool)
{
    send_without_arguments(connection, pool, WL_SHM_POOL_DESTROY);
    wayland_forget_object(connection, pool);
}

void wl_buffer_destroy(struct wayland_connection *connection, uint32_t buffer)
{
    send_without_arguments(connection, buffer, WL_BUFFER_DESTROY);
    wayland_forget_object(connection, buffer);
}

/* --- xdg_shell ---------------------------------------------------------- */

void xdg_wm_base_pong(struct wayland_connection *connection, uint32_t wm_base,
                      uint32_t serial)
{
    send_uint(connection, wm_base, XDG_WM_BASE_PONG, serial);
}

uint32_t xdg_wm_base_get_xdg_surface(struct wayland_connection *connection,
                                     uint32_t wm_base, uint32_t surface,
                                     struct wayland_listener listener)
{
    uint32_t xdg_surface = wayland_new_object(connection, listener);

    struct wire_message message;
    wire_message_begin(&message, wm_base, XDG_WM_BASE_GET_XDG_SURFACE);
    wire_put_uint(&message, xdg_surface);
    wire_put_uint(&message, surface);
    wayland_send(connection, &message);
    return xdg_surface;
}

uint32_t xdg_surface_get_toplevel(struct wayland_connection *connection,
                                  uint32_t xdg_surface, struct wayland_listener listener)
{
    return send_create(connection, xdg_surface, XDG_SURFACE_GET_TOPLEVEL, listener);
}

void xdg_surface_ack_configure(struct wayland_connection *connection,
                               uint32_t xdg_surface, uint32_t serial)
{
    send_uint(connection, xdg_surface, XDG_SURFACE_ACK_CONFIGURE, serial);
}

void xdg_toplevel_set_title(struct wayland_connection *connection, uint32_t toplevel,
                            const char *title)
{
    send_string(connection, toplevel, XDG_TOPLEVEL_SET_TITLE, title);
}

void xdg_toplevel_set_app_id(struct wayland_connection *connection, uint32_t toplevel,
                             const char *app_id)
{
    send_string(connection, toplevel, XDG_TOPLEVEL_SET_APP_ID, app_id);
}

/* --- wl_seat ------------------------------------------------------------ */

uint32_t wl_seat_get_pointer(struct wayland_connection *connection, uint32_t seat,
                             struct wayland_listener listener)
{
    return send_create(connection, seat, WL_SEAT_GET_POINTER, listener);
}

uint32_t wl_seat_get_keyboard(struct wayland_connection *connection, uint32_t seat,
                              struct wayland_listener listener)
{
    uint32_t keyboard = send_create(connection, seat, WL_SEAT_GET_KEYBOARD, listener);
    wayland_expect_file(connection, keyboard, WL_KEYBOARD_EVENT_KEYMAP);
    return keyboard;
}

void wl_pointer_release(struct wayland_connection *connection, uint32_t pointer)
{
    send_without_arguments(connection, pointer, WL_POINTER_RELEASE);
    wayland_forget_object(connection, pointer);
}

void wl_keyboard_release(struct wayland_connection *connection, uint32_t keyboard)
{
    send_without_arguments(connection, keyboard, WL_KEYBOARD_RELEASE);
    wayland_forget_object(connection, keyboard);
}

/* --- wl_data_device ----------------------------------------------------- */

uint32_t wl_data_device_manager_create_data_source(struct wayland_connection *connection,
                                                   uint32_t manager,
                                                   struct wayland_listener listener)
{
    uint32_t source = send_create(connection, manager,
                                  WL_DATA_DEVICE_MANAGER_CREATE_DATA_SOURCE, listener);
    wayland_expect_file(connection, source, WL_DATA_SOURCE_EVENT_SEND);
    return source;
}

uint32_t wl_data_device_manager_get_data_device(struct wayland_connection *connection,
                                                uint32_t manager, uint32_t seat,
                                                struct wayland_listener listener)
{
    uint32_t device = wayland_new_object(connection, listener);

    struct wire_message message;
    wire_message_begin(&message, manager, WL_DATA_DEVICE_MANAGER_GET_DATA_DEVICE);
    wire_put_uint(&message, device);
    wire_put_uint(&message, seat);
    wayland_send(connection, &message);
    return device;
}

void wl_data_source_offer(struct wayland_connection *connection, uint32_t source,
                          const char *type)
{
    send_string(connection, source, WL_DATA_SOURCE_OFFER, type);
}

void wl_data_source_destroy(struct wayland_connection *connection, uint32_t source)
{
    send_without_arguments(connection, source, WL_DATA_SOURCE_DESTROY);
    wayland_forget_object(connection, source);
}

void wl_data_device_set_selection(struct wayland_connection *connection, uint32_t device,
                                  uint32_t source, uint32_t serial)
{
    struct wire_message message;
    wire_message_begin(&message, device, WL_DATA_DEVICE_SET_SELECTION);
    wire_put_uint(&message, source);
    wire_put_uint(&message, serial);
    wayland_send(connection, &message);
}

void wl_data_offer_receive(struct wayland_connection *connection, uint32_t offer,
                           const char *type, int file)
{
    struct wire_message message;
    wire_message_begin(&message, offer, WL_DATA_OFFER_RECEIVE);
    wire_put_string(&message, type);
    wire_put_file(&message, file);
    wayland_send(connection, &message);
}

void wl_data_offer_destroy(struct wayland_connection *connection, uint32_t offer)
{
    send_without_arguments(connection, offer, WL_DATA_OFFER_DESTROY);
    wayland_forget_object(connection, offer);
}

/* --- wp_cursor_shape ---------------------------------------------------- */

uint32_t wp_cursor_shape_manager_get_pointer(struct wayland_connection *connection,
                                             uint32_t manager, uint32_t pointer)
{
    uint32_t device = wayland_new_object(connection, IGNORE_EVENTS);

    struct wire_message message;
    wire_message_begin(&message, manager, WP_CURSOR_SHAPE_MANAGER_GET_POINTER);
    wire_put_uint(&message, device);
    wire_put_uint(&message, pointer);
    wayland_send(connection, &message);
    return device;
}

void wp_cursor_shape_device_set_shape(struct wayland_connection *connection,
                                      uint32_t device, uint32_t serial, uint32_t shape)
{
    struct wire_message message;
    wire_message_begin(&message, device, WP_CURSOR_SHAPE_DEVICE_SET_SHAPE);
    wire_put_uint(&message, serial);
    wire_put_uint(&message, shape);
    wayland_send(connection, &message);
}

void wp_cursor_shape_device_destroy(struct wayland_connection *connection,
                                    uint32_t device)
{
    send_without_arguments(connection, device, WP_CURSOR_SHAPE_DEVICE_DESTROY);
    wayland_forget_object(connection, device);
}
