#include "ui/clipboard/exchange.h"

#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "ui/clock.h"
#include "ui/wayland/protocol.h"

enum
{
    /* How long another program may take to give us its text. We stand still meanwhile. */
    PASTE_TIMEOUT_MS = 500
};

/* Names that programs use for plain text, the best first. */
static const char *const TEXT_TYPES[] = {
    "text/plain;charset=utf-8",
    "UTF8_STRING",
    "text/plain",
};
static const size_t TEXT_TYPE_COUNT = sizeof TEXT_TYPES / sizeof TEXT_TYPES[0];

/* Clipboard histories that know this type do not remember what comes with it. */
static const char PASSWORD_HINT_TYPE[] = "x-kde-passwordManagerHint";
static const char PASSWORD_HINT[] = "secret";

/* --- Offering our text to others ---------------------------------------- */

/* The text is short enough to fit in the pipe, so this never has to wait. */
static void write_text(int file, const char *text)
{
    fcntl(file, F_SETFL, fcntl(file, F_GETFL) | O_NONBLOCK);
    ssize_t written = write(file, text, strlen(text));
    (void)written; /* if the other program gave up, that is its choice */
}

static void on_source_event(void *owner, uint32_t source, uint16_t event,
                            struct wire_reader *arguments)
{
    struct clipboard_exchange *exchange = owner;

    if (event == WL_DATA_SOURCE_EVENT_SEND)
    {
        const char *type = wire_read_string(arguments);
        int file = wire_read_file(arguments);
        if (file != WIRE_NO_FILE)
        {
            bool is_hint = strcmp(type, PASSWORD_HINT_TYPE) == 0;
            write_text(file, is_hint ? PASSWORD_HINT : exchange->own->text);
            close(file);
        }
    }
    else if (event == WL_DATA_SOURCE_EVENT_CANCELLED)
    {
        /* The user copied something else, so ours is not needed any more. */
        wl_data_source_destroy(exchange->connection, source);
        exchange->source = 0;
        ui_clipboard_clear(exchange->own);
        exchange->own->changed = false;
    }
}

static uint32_t create_source(struct clipboard_exchange *exchange)
{
    uint32_t source = wl_data_device_manager_create_data_source(
        exchange->connection, exchange->manager,
        (struct wayland_listener){on_source_event, exchange});
    for (size_t i = 0; i < TEXT_TYPE_COUNT; i++)
    {
        wl_data_source_offer(exchange->connection, source, TEXT_TYPES[i]);
    }
    wl_data_source_offer(exchange->connection, source, PASSWORD_HINT_TYPE);
    return source;
}

void clipboard_exchange_update(struct clipboard_exchange *exchange)
{
    if (exchange->own == NULL || !exchange->own->changed)
    {
        return;
    }
    exchange->own->changed = false;

    uint32_t old_source = exchange->source;
    exchange->source = 0;
    if (!ui_clipboard_is_empty(exchange->own))
    {
        exchange->source = create_source(exchange);
        wl_data_device_set_selection(exchange->connection, exchange->device,
                                     exchange->source,
                                     wayland_input_serial(exchange->connection));
    }
    if (old_source != 0)
    {
        /* If there is no new one, this also empties the desktop's clipboard. */
        wl_data_source_destroy(exchange->connection, old_source);
    }
}

/* --- What others offer to us -------------------------------------------- */

static void drop_offer(struct clipboard_exchange *exchange, struct clipboard_offer *offer)
{
    if (offer->object != 0)
    {
        wl_data_offer_destroy(exchange->connection, offer->object);
    }
    *offer = (struct clipboard_offer){0};
}

static void on_offer_event(void *owner, uint32_t offer, uint16_t event,
                           struct wire_reader *arguments)
{
    struct clipboard_exchange *exchange = owner;
    if (event != WL_DATA_OFFER_EVENT_OFFER || offer != exchange->newest.object)
    {
        return;
    }

    const char *type = wire_read_string(arguments);
    for (size_t i = 0; i < TEXT_TYPE_COUNT; i++)
    {
        if (exchange->newest.text_type == TEXT_TYPES[i])
        {
            return; /* what we have is better */
        }
        if (strcmp(type, TEXT_TYPES[i]) == 0)
        {
            exchange->newest.text_type = TEXT_TYPES[i];
            return;
        }
    }
}

/* Now we know what the newest offer is for. It replaces the old one. */
static void assign_newest(struct clipboard_exchange *exchange,
                          struct clipboard_offer *purpose, uint32_t object)
{
    drop_offer(exchange, purpose);
    if (object != 0 && object == exchange->newest.object)
    {
        *purpose = exchange->newest;
        exchange->newest = (struct clipboard_offer){0};
    }
}

static void on_device_event(void *owner, uint32_t device, uint16_t event,
                            struct wire_reader *arguments)
{
    struct clipboard_exchange *exchange = owner;
    (void)device;

    if (event == WL_DATA_DEVICE_EVENT_DATA_OFFER)
    {
        drop_offer(exchange, &exchange->newest);
        exchange->newest.object = wire_read_uint(arguments);
        wayland_adopt_object(exchange->connection, exchange->newest.object,
                             (struct wayland_listener){on_offer_event, exchange});
    }
    else if (event == WL_DATA_DEVICE_EVENT_SELECTION)
    {
        assign_newest(exchange, &exchange->copied, wire_read_uint(arguments));
    }
    else if (event == WL_DATA_DEVICE_EVENT_ENTER)
    {
        wire_read_uint(arguments); /* serial */
        wire_read_uint(arguments); /* surface */
        wire_read_uint(arguments); /* x */
        wire_read_uint(arguments); /* y */
        assign_newest(exchange, &exchange->dragged, wire_read_uint(arguments));
    }
    else if (event == WL_DATA_DEVICE_EVENT_LEAVE || event == WL_DATA_DEVICE_EVENT_DROP)
    {
        drop_offer(exchange, &exchange->dragged); /* we do not support dropping */
    }
}

/* --- Pasting ------------------------------------------------------------ */

/* Reads until the other program closes its end, there is no more room, or it is late. */
static bool read_text(int file, char *text, size_t text_size)
{
    int64_t deadline = ui_now_ms() + PASTE_TIMEOUT_MS;
    size_t length = 0;

    while (length < text_size - 1)
    {
        int64_t remaining = deadline - ui_now_ms();
        struct pollfd readable = {.fd = file, .events = POLLIN};
        if (remaining <= 0 || poll(&readable, 1, (int)remaining) <= 0)
        {
            return false;
        }
        ssize_t count = read(file, text + length, text_size - 1 - length);
        if (count < 0)
        {
            return false;
        }
        if (count == 0)
        {
            break;
        }
        length += (size_t)count;
    }
    text[length] = '\0';
    return length > 0 && strlen(text) == length;
}

static bool receive_text(struct clipboard_exchange *exchange, char *text,
                         size_t text_size)
{
    int pipe_ends[2];
    if (exchange->copied.text_type == NULL || pipe2(pipe_ends, O_CLOEXEC) < 0)
    {
        return false;
    }
    wl_data_offer_receive(exchange->connection, exchange->copied.object,
                          exchange->copied.text_type, pipe_ends[1]);
    close(pipe_ends[1]);
    bool succeeded = read_text(pipe_ends[0], text, text_size);
    close(pipe_ends[0]);
    return succeeded;
}

static bool make_typable(char *text)
{
    /* Programs that print a password often end it with a line break. */
    size_t length = strlen(text);
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r'))
    {
        text[--length] = '\0';
    }

    for (size_t i = 0; i < length; i++)
    {
        if (text[i] == '\n' || text[i] == '\r' || text[i] == '\t')
        {
            text[i] = ' ';
        }
        else if (text[i] < ' ' || text[i] > '~')
        {
            return false;
        }
    }
    return length > 0;
}

bool clipboard_exchange_paste(struct clipboard_exchange *exchange, char *text,
                              size_t text_size)
{
    bool is_ours = exchange->own != NULL && !ui_clipboard_is_empty(exchange->own);
    if (is_ours)
    {
        /* Asking ourselves through the desktop would mean waiting for ourselves. */
        size_t length = strnlen(exchange->own->text, text_size - 1);
        memcpy(text, exchange->own->text, length);
        text[length] = '\0';
        return true;
    }
    return receive_text(exchange, text, text_size) && make_typable(text);
}

/* --- Starting ----------------------------------------------------------- */

void clipboard_exchange_start(struct clipboard_exchange *exchange,
                              struct wayland_connection *connection, uint32_t manager,
                              uint32_t seat, struct ui_clipboard *own)
{
    *exchange = (struct clipboard_exchange){
        .connection = connection,
        .manager = manager,
        .own = own,
    };
    exchange->device = wl_data_device_manager_get_data_device(
        connection, manager, seat, (struct wayland_listener){on_device_event, exchange});
}
