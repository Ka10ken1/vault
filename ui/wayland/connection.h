/*
 * The connection to the compositor: the socket, and who owns which object id.
 *
 * Errors are sticky. After the first one, sending does nothing and
 * wayland_has_failed() stays true, so callers can check once after a series of
 * requests instead of after each one.
 */
#ifndef UI_WAYLAND_CONNECTION_H
#define UI_WAYLAND_CONNECTION_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/wayland/wire.h"

struct wayland_connection;

enum
{
    WL_DISPLAY_OBJECT = 1, /* the connection itself; always exists under this id */
    WAYLAND_WAIT_FOREVER = -1
};

/* Called for each event about an object. `owner` is what the listener was given. */
typedef void (*wayland_event_handler)(void *owner, uint32_t object, uint16_t event,
                                      struct wire_reader *arguments);

struct wayland_listener
{
    wayland_event_handler on_event; /* NULL ignores the object's events */
    void *owner;
};

/* Returns NULL, after printing why, if there is no compositor to talk to. */
struct wayland_connection *wayland_connect(void);
void wayland_disconnect(struct wayland_connection *connection);

/* Picks an unused id for an object that the next request will create. */
uint32_t wayland_new_object(struct wayland_connection *connection,
                            struct wayland_listener listener);

/* Listens to an object that the compositor created, and whose id it told us. */
void wayland_adopt_object(struct wayland_connection *connection, uint32_t object,
                          struct wayland_listener listener);

/* Says that this event of the object comes with a file: see wire_read_file(). */
void wayland_expect_file(struct wayland_connection *connection, uint32_t object,
                         uint16_t event);

/* Stops listening to an object, once a request has destroyed it. */
void wayland_forget_object(struct wayland_connection *connection, uint32_t object);

void wayland_send(struct wayland_connection *connection, struct wire_message *message);

/*
 * Waits for events, then calls the listener of each one. Gives up waiting after
 * `timeout_ms`, unless it is WAYLAND_WAIT_FOREVER.
 */
void wayland_dispatch(struct wayland_connection *connection, int timeout_ms);

/*
 * The number of the user's last click or key press. The compositor wants it as proof that
 * the user is behind certain requests.
 */
void wayland_set_input_serial(struct wayland_connection *connection, uint32_t serial);
uint32_t wayland_input_serial(const struct wayland_connection *connection);

void wayland_fail(struct wayland_connection *connection, const char *reason);
bool wayland_has_failed(const struct wayland_connection *connection);

#endif
