#include "ui/wayland/connection.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

enum
{
    WL_DISPLAY_EVENT_ERROR = 0,     /* object, code, explanation */
    WL_DISPLAY_EVENT_DELETE_ID = 1, /* id */

    MAX_OBJECTS = 256,
    FIRST_FREE_OBJECT = WL_DISPLAY_OBJECT + 1,
    INBOX_WORDS = 4 * WIRE_MAX_MESSAGE_WORDS,

    MAX_COMPOSITOR_OBJECTS = 64,
    MAX_FILES = 64 /* received, but their event was not delivered yet */
};

/* The compositor numbers the objects that it creates from here. */
static const uint32_t FIRST_COMPOSITOR_OBJECT = 0xff000000;

/*
 * An id cannot be reused as soon as we destroy its object, because events about
 * it may still be on their way. The compositor tells us when it is free again.
 */
enum object_state
{
    OBJECT_FREE,
    OBJECT_ALIVE,
    OBJECT_AWAITING_DELETION
};

struct object
{
    enum object_state state;
    struct wayland_listener listener;
    bool has_file_event;
    uint16_t file_event;
};

struct wayland_connection
{
    int socket;
    bool failed;
    bool send_closed;
    struct object objects[MAX_OBJECTS];
    struct object compositor_objects[MAX_COMPOSITOR_OBJECTS];
    uint32_t inbox[INBOX_WORDS];
    size_t inbox_bytes;
    int files[MAX_FILES]; /* in the order in which they came */
    int file_count;
    uint32_t input_serial;
};

void wayland_fail(struct wayland_connection *connection, const char *reason)
{
    if (!connection->failed)
    {
        fprintf(stderr, "ui: %s\n", reason);
    }
    connection->failed = true;
}

bool wayland_has_failed(const struct wayland_connection *connection)
{
    return connection->failed;
}

void wayland_set_input_serial(struct wayland_connection *connection, uint32_t serial)
{
    connection->input_serial = serial;
}

uint32_t wayland_input_serial(const struct wayland_connection *connection)
{
    return connection->input_serial;
}

/* --- Connecting --------------------------------------------------------- */

static bool find_socket_path(char *path, size_t path_size)
{
    const char *display = getenv("WAYLAND_DISPLAY");
    const char *runtime_directory = getenv("XDG_RUNTIME_DIR");
    int length;

    if (display == NULL || display[0] == '\0')
    {
        display = "wayland-0";
    }

    if (display[0] == '/')
    {
        length = snprintf(path, path_size, "%s", display);
    }
    else if (runtime_directory != NULL)
    {
        length = snprintf(path, path_size, "%s/%s", runtime_directory, display);
    }
    else
    {
        return false;
    }
    return length > 0 && (size_t)length < path_size;
}

static int open_socket(void)
{
    struct sockaddr_un address = {.sun_family = AF_UNIX};

    if (!find_socket_path(address.sun_path, sizeof address.sun_path))
    {
        return -1;
    }
    int descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (descriptor < 0)
    {
        return -1;
    }
    if (connect(descriptor, (struct sockaddr *)&address, sizeof address) < 0)
    {
        close(descriptor);
        return -1;
    }
    return descriptor;
}

static void on_display_event(void *owner, uint32_t object, uint16_t event,
                             struct wire_reader *arguments);

struct wayland_connection *wayland_connect(void)
{
    struct wayland_connection *connection = calloc(1, sizeof *connection);
    if (connection == NULL)
    {
        fprintf(stderr, "ui: out of memory\n");
        return NULL;
    }

    connection->socket = open_socket();
    if (connection->socket < 0)
    {
        fprintf(stderr, "ui: cannot connect to a Wayland compositor\n");
        free(connection);
        return NULL;
    }

    connection->objects[WL_DISPLAY_OBJECT] = (struct object){
        .state = OBJECT_ALIVE,
        .listener = {on_display_event, connection},
    };
    return connection;
}

void wayland_disconnect(struct wayland_connection *connection)
{
    for (int i = 0; i < connection->file_count; i++)
    {
        close(connection->files[i]);
    }
    close(connection->socket);
    free(connection);
}

/* --- Objects ------------------------------------------------------------ */

/* Returns NULL for ids that no object can have. */
static struct object *find_object(struct wayland_connection *connection, uint32_t id)
{
    if (id < MAX_OBJECTS)
    {
        return &connection->objects[id];
    }
    if (id >= FIRST_COMPOSITOR_OBJECT &&
        id - FIRST_COMPOSITOR_OBJECT < MAX_COMPOSITOR_OBJECTS)
    {
        return &connection->compositor_objects[id - FIRST_COMPOSITOR_OBJECT];
    }
    return NULL;
}

uint32_t wayland_new_object(struct wayland_connection *connection,
                            struct wayland_listener listener)
{
    for (uint32_t id = FIRST_FREE_OBJECT; id < MAX_OBJECTS; id++)
    {
        struct object *object = &connection->objects[id];
        if (object->state == OBJECT_FREE)
        {
            *object = (struct object){.state = OBJECT_ALIVE, .listener = listener};
            return id;
        }
    }
    wayland_fail(connection, "too many Wayland objects");
    return 0;
}

void wayland_forget_object(struct wayland_connection *connection, uint32_t object)
{
    struct object *forgotten = find_object(connection, object);
    if (forgotten != NULL)
    {
        forgotten->state = OBJECT_AWAITING_DELETION;
    }
}

void wayland_adopt_object(struct wayland_connection *connection, uint32_t object,
                          struct wayland_listener listener)
{
    struct object *adopted = find_object(connection, object);
    if (adopted == NULL || object < FIRST_COMPOSITOR_OBJECT)
    {
        wayland_fail(connection, "the compositor created an object we cannot follow");
        return;
    }
    *adopted = (struct object){.state = OBJECT_ALIVE, .listener = listener};
}

void wayland_expect_file(struct wayland_connection *connection, uint32_t object,
                         uint16_t event)
{
    struct object *expecting = find_object(connection, object);
    if (expecting != NULL)
    {
        expecting->has_file_event = true;
        expecting->file_event = event;
    }
}

static void on_display_event(void *owner, uint32_t object, uint16_t event,
                             struct wire_reader *arguments)
{
    struct wayland_connection *connection = owner;
    (void)object;

    if (event == WL_DISPLAY_EVENT_ERROR)
    {
        uint32_t culprit = wire_read_uint(arguments);
        uint32_t code = wire_read_uint(arguments);
        const char *explanation = wire_read_string(arguments);

        fprintf(stderr, "ui: compositor error %u on object %u: %s\n", code, culprit,
                explanation);
        wayland_fail(connection, "the compositor rejected a request");
    }
    else if (event == WL_DISPLAY_EVENT_DELETE_ID)
    {
        uint32_t id = wire_read_uint(arguments);
        if (id >= FIRST_FREE_OBJECT && id < MAX_OBJECTS)
        {
            connection->objects[id].state = OBJECT_FREE;
        }
    }
}

/* --- Sending ------------------------------------------------------------ */

/* Sends some of the bytes, and the file if there is one. Returns like sendmsg. */
static ssize_t send_some(int socket, const char *bytes, size_t byte_count, int file)
{
    union
    {
        struct cmsghdr alignment;
        char bytes[CMSG_SPACE(sizeof(int))];
    } control = {0};
    struct iovec payload = {.iov_base = (void *)bytes, .iov_len = byte_count};
    struct msghdr header = {.msg_iov = &payload, .msg_iovlen = 1};

    if (file != WIRE_NO_FILE)
    {
        header.msg_control = control.bytes;
        header.msg_controllen = sizeof control.bytes;

        struct cmsghdr *attachment = CMSG_FIRSTHDR(&header);
        attachment->cmsg_level = SOL_SOCKET;
        attachment->cmsg_type = SCM_RIGHTS;
        attachment->cmsg_len = CMSG_LEN(sizeof file);
        memcpy(CMSG_DATA(attachment), &file, sizeof file);
    }
    return sendmsg(socket, &header, MSG_NOSIGNAL);
}

void wayland_send(struct wayland_connection *connection, struct wire_message *message)
{
    if (connection->failed || connection->send_closed)
    {
        return;
    }

    size_t bytes_left = wire_message_finish(message);
    if (bytes_left == 0)
    {
        wayland_fail(connection, "a request was too long to send");
        return;
    }

    const char *next_byte = (const char *)message->words;
    int file = message->file;
    while (bytes_left > 0)
    {
        ssize_t sent = send_some(connection->socket, next_byte, bytes_left, file);
        if (sent < 0 && errno == EINTR)
        {
            continue;
        }
        if (sent <= 0)
        {
            /*
             * The compositor hung up. It usually says why first, so let the
             * next dispatch read that explanation instead of failing here.
             */
            connection->send_closed = true;
            return;
        }
        next_byte += sent;
        bytes_left -= (size_t)sent;
        file = WIRE_NO_FILE; /* it went with the first bytes */
    }
}

/* --- Receiving ---------------------------------------------------------- */

static void keep_files(struct wayland_connection *connection, struct msghdr *header)
{
    for (struct cmsghdr *attachment = CMSG_FIRSTHDR(header); attachment != NULL;
         attachment = CMSG_NXTHDR(header, attachment))
    {
        if (attachment->cmsg_level != SOL_SOCKET || attachment->cmsg_type != SCM_RIGHTS)
        {
            continue;
        }
        size_t count = (attachment->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        for (size_t i = 0; i < count; i++)
        {
            int file;
            memcpy(&file, CMSG_DATA(attachment) + i * sizeof file, sizeof file);
            if (connection->file_count < MAX_FILES)
            {
                connection->files[connection->file_count++] = file;
            }
            else
            {
                close(file);
                wayland_fail(connection, "the compositor sent too many files");
            }
        }
    }
}

static int take_file(struct wayland_connection *connection)
{
    if (connection->file_count == 0)
    {
        return WIRE_NO_FILE;
    }
    int file = connection->files[0];
    connection->file_count--;
    memmove(connection->files, connection->files + 1,
            (size_t)connection->file_count * sizeof file);
    return file;
}

static bool receive_bytes(struct wayland_connection *connection)
{
    union
    {
        struct cmsghdr alignment;
        char bytes[CMSG_SPACE(MAX_FILES * sizeof(int))];
    } control;
    struct iovec free_space = {
        .iov_base = (char *)connection->inbox + connection->inbox_bytes,
        .iov_len = sizeof connection->inbox - connection->inbox_bytes,
    };
    struct msghdr header = {
        .msg_iov = &free_space,
        .msg_iovlen = 1,
        .msg_control = control.bytes,
        .msg_controllen = sizeof control.bytes,
    };
    ssize_t received;

    do
    {
        received = recvmsg(connection->socket, &header, MSG_CMSG_CLOEXEC);
    } while (received < 0 && errno == EINTR);

    if (received <= 0)
    {
        wayland_fail(connection, "lost the connection to the compositor");
        return false;
    }
    keep_files(connection, &header);
    connection->inbox_bytes += (size_t)received;
    return true;
}

static void deliver_event(struct wayland_connection *connection,
                          const struct wire_header *header, const uint32_t *arguments)
{
    struct object *object = find_object(connection, header->object);
    if (object == NULL)
    {
        return;
    }

    struct wire_reader reader = {
        .words = arguments,
        .word_count = header->byte_count / WIRE_WORD_BYTES - WIRE_HEADER_WORDS,
        .file = WIRE_NO_FILE,
    };
    /* Even if nobody listens any more: the next file belongs to another event. */
    if (object->has_file_event && header->opcode == object->file_event)
    {
        reader.file = take_file(connection);
    }

    if (object->state == OBJECT_ALIVE && object->listener.on_event != NULL)
    {
        object->listener.on_event(object->listener.owner, header->object, header->opcode,
                                  &reader);
    }
    if (reader.file != WIRE_NO_FILE)
    {
        close(reader.file);
    }
    if (reader.malformed)
    {
        wayland_fail(connection, "the compositor sent a malformed event");
    }
}

/* Delivers the complete messages in the inbox and keeps any unfinished one. */
static void deliver_inbox(struct wayland_connection *connection)
{
    size_t delivered_bytes = 0;

    while (!connection->failed &&
           connection->inbox_bytes - delivered_bytes >= WIRE_HEADER_BYTES)
    {
        const uint32_t *words = &connection->inbox[delivered_bytes / WIRE_WORD_BYTES];
        struct wire_header header;

        if (!wire_read_header(words, &header))
        {
            wayland_fail(connection, "the compositor sent a malformed message");
            return;
        }
        if (connection->inbox_bytes - delivered_bytes < header.byte_count)
        {
            break;
        }
        deliver_event(connection, &header, words + WIRE_HEADER_WORDS);
        delivered_bytes += header.byte_count;
    }

    connection->inbox_bytes -= delivered_bytes;
    memmove(connection->inbox, (char *)connection->inbox + delivered_bytes,
            connection->inbox_bytes);

    /* The user may have typed a secret, so do not keep old key presses around. */
    explicit_bzero((char *)connection->inbox + connection->inbox_bytes, delivered_bytes);
}

static bool wait_for_bytes(const struct wayland_connection *connection, int timeout_ms)
{
    struct pollfd readable = {.fd = connection->socket, .events = POLLIN};
    return poll(&readable, 1, timeout_ms) > 0;
}

void wayland_dispatch(struct wayland_connection *connection, int timeout_ms)
{
    if (!connection->failed && wait_for_bytes(connection, timeout_ms) &&
        receive_bytes(connection))
    {
        deliver_inbox(connection);
    }
}
