/*
 * The Wayland requests we send and the events we listen to, by name.
 *
 * Names match the official protocol, so each can be looked up on
 * https://wayland.app. For example, wl_surface_attach() sends the `attach`
 * request of the `wl_surface` interface.
 *
 * Functions that create an object return its id.
 */
#ifndef UI_WAYLAND_PROTOCOL_H
#define UI_WAYLAND_PROTOCOL_H

#include <stdint.h>

#include "ui/wayland/connection.h"

/* --- wl_display: the connection itself ---------------------------------- */

/* The listener hears one event, once all earlier requests were handled. */
uint32_t wl_display_sync(struct wayland_connection *connection,
                         struct wayland_listener listener);
uint32_t wl_display_get_registry(struct wayland_connection *connection,
                                 struct wayland_listener listener);

/* --- wl_registry: the list of services the compositor offers ------------ */

enum
{
    WL_REGISTRY_EVENT_GLOBAL = 0 /* name, interface, version */
};

uint32_t wl_registry_bind(struct wayland_connection *connection, uint32_t registry,
                          uint32_t name, const char *interface, uint32_t version,
                          struct wayland_listener listener);

/* --- wl_compositor and wl_surface: something that shows pixels ---------- */

uint32_t wl_compositor_create_surface(struct wayland_connection *connection,
                                      uint32_t compositor);

void wl_surface_attach(struct wayland_connection *connection, uint32_t surface,
                       uint32_t buffer);
void wl_surface_damage_buffer(struct wayland_connection *connection, uint32_t surface,
                              int x, int y, int width, int height);
void wl_surface_commit(struct wayland_connection *connection, uint32_t surface);

/* --- wl_shm: pixels in memory shared with the compositor ---------------- */

enum
{
    WL_SHM_FORMAT_XRGB8888 = 1,

    WL_BUFFER_EVENT_RELEASE = 0 /* the compositor no longer reads the buffer */
};

uint32_t wl_shm_create_pool(struct wayland_connection *connection, uint32_t shm,
                            int memory_file, int byte_count);
uint32_t wl_shm_pool_create_buffer(struct wayland_connection *connection, uint32_t pool,
                                   int width, int height, int bytes_per_row,
                                   uint32_t format, struct wayland_listener listener);
void wl_shm_pool_destroy(struct wayland_connection *connection, uint32_t pool);
void wl_buffer_destroy(struct wayland_connection *connection, uint32_t buffer);

/* --- xdg_shell: turning a surface into a desktop window ----------------- */

enum
{
    XDG_WM_BASE_EVENT_PING = 0, /* serial */

    XDG_SURFACE_EVENT_CONFIGURE = 0, /* serial */

    XDG_TOPLEVEL_EVENT_CONFIGURE = 0, /* width, height, states */
    XDG_TOPLEVEL_EVENT_CLOSE = 1,

    XDG_TOPLEVEL_STATE_MAXIMIZED = 1,
    XDG_TOPLEVEL_STATE_FULLSCREEN = 2
};

void xdg_wm_base_pong(struct wayland_connection *connection, uint32_t wm_base,
                      uint32_t serial);
uint32_t xdg_wm_base_get_xdg_surface(struct wayland_connection *connection,
                                     uint32_t wm_base, uint32_t surface,
                                     struct wayland_listener listener);
uint32_t xdg_surface_get_toplevel(struct wayland_connection *connection,
                                  uint32_t xdg_surface, struct wayland_listener listener);
void xdg_surface_ack_configure(struct wayland_connection *connection,
                               uint32_t xdg_surface, uint32_t serial);
void xdg_toplevel_set_title(struct wayland_connection *connection, uint32_t toplevel,
                            const char *title);
void xdg_toplevel_set_app_id(struct wayland_connection *connection, uint32_t toplevel,
                             const char *app_id);

/* --- wl_seat: the user's mouse and keyboard ----------------------------- */

enum
{
    WL_SEAT_EVENT_CAPABILITIES = 0, /* capabilities */

    WL_SEAT_CAPABILITY_POINTER = 1 << 0,
    WL_SEAT_CAPABILITY_KEYBOARD = 1 << 1
};

uint32_t wl_seat_get_pointer(struct wayland_connection *connection, uint32_t seat,
                             struct wayland_listener listener);
uint32_t wl_seat_get_keyboard(struct wayland_connection *connection, uint32_t seat,
                              struct wayland_listener listener);

enum
{
    WL_POINTER_EVENT_ENTER = 0, /* serial, surface, x, y */
    WL_POINTER_EVENT_LEAVE = 1,
    WL_POINTER_EVENT_MOTION = 2, /* time, x, y */
    WL_POINTER_EVENT_BUTTON = 3, /* serial, time, button, state */

    WL_POINTER_EVENT_AXIS = 4, /* time, axis, distance */

    WL_POINTER_BUTTON_STATE_PRESSED = 1,
    WL_POINTER_AXIS_VERTICAL_SCROLL = 0
};

void wl_pointer_release(struct wayland_connection *connection, uint32_t pointer);

enum
{
    WL_KEYBOARD_EVENT_KEYMAP = 0, /* comes with a file */
    WL_KEYBOARD_EVENT_LEAVE = 2,
    WL_KEYBOARD_EVENT_KEY = 3,         /* serial, time, key, state */
    WL_KEYBOARD_EVENT_MODIFIERS = 4,   /* serial, held, latched, locked, layout */
    WL_KEYBOARD_EVENT_REPEAT_INFO = 5, /* repeats per second, delay */

    WL_KEYBOARD_KEY_STATE_PRESSED = 1
};

void wl_keyboard_release(struct wayland_connection *connection, uint32_t keyboard);

/* --- wl_data_device: the clipboard -------------------------------------- */

/*
 * A source is something we offer to other programs. An offer is something that another
 * program offers to us. The contents travel through a pipe between the two programs.
 */
enum
{
    WL_DATA_SOURCE_EVENT_SEND = 1,      /* type, and a file to write to */
    WL_DATA_SOURCE_EVENT_CANCELLED = 2, /* another source took its place */

    WL_DATA_OFFER_EVENT_OFFER = 0, /* type */

    WL_DATA_DEVICE_EVENT_DATA_OFFER = 0, /* the id of a new offer */
    WL_DATA_DEVICE_EVENT_ENTER = 1,      /* serial, surface, x, y, offer: dragging */
    WL_DATA_DEVICE_EVENT_LEAVE = 2,
    WL_DATA_DEVICE_EVENT_DROP = 4,
    WL_DATA_DEVICE_EVENT_SELECTION = 5 /* offer, or 0: what the clipboard holds */
};

uint32_t wl_data_device_manager_create_data_source(struct wayland_connection *connection,
                                                   uint32_t manager,
                                                   struct wayland_listener listener);
uint32_t wl_data_device_manager_get_data_device(struct wayland_connection *connection,
                                                uint32_t manager, uint32_t seat,
                                                struct wayland_listener listener);
void wl_data_source_offer(struct wayland_connection *connection, uint32_t source,
                          const char *type);
void wl_data_source_destroy(struct wayland_connection *connection, uint32_t source);
void wl_data_device_set_selection(struct wayland_connection *connection, uint32_t device,
                                  uint32_t source, uint32_t serial);
void wl_data_offer_receive(struct wayland_connection *connection, uint32_t offer,
                           const char *type, int file);
void wl_data_offer_destroy(struct wayland_connection *connection, uint32_t offer);

/* --- wp_cursor_shape: how the mouse cursor looks ------------------------ */

enum
{
    WP_CURSOR_SHAPE_DEFAULT = 1
};

uint32_t wp_cursor_shape_manager_get_pointer(struct wayland_connection *connection,
                                             uint32_t manager, uint32_t pointer);
void wp_cursor_shape_device_set_shape(struct wayland_connection *connection,
                                      uint32_t device, uint32_t serial, uint32_t shape);
void wp_cursor_shape_device_destroy(struct wayland_connection *connection,
                                    uint32_t device);

#endif
