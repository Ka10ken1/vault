/*
 * Runs a real window against a fake compositor, which lives in a second thread
 * and plays a fixed script. No desktop is needed.
 */
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "tests/check.h"
#include "ui/ui.h"
#include "ui/wayland/protocol.h"
#include "ui/wayland/wire.h"

/* The window takes the lowest free id for each object, so we know them all. */
enum
{
    REGISTRY = 2,
    ALL_SERVICES_LISTED = 3,
    SEAT = 7,
    DATA_DEVICE_MANAGER = 8,
    DATA_DEVICE = 9,
    SURFACE = 10,
    XDG_SURFACE = 11,
    TOPLEVEL = 12,
    POINTER = 13,
    KEYBOARD = 14,

    SURFACE_COMMIT_REQUEST = 6,
    XDG_SURFACE_ACK_CONFIGURE_REQUEST = 4,
    CREATE_DATA_SOURCE_REQUEST = 0,
    DATA_SOURCE_DESTROY_REQUEST = 1,
    DATA_DEVICE_SET_SELECTION_REQUEST = 1,
    DATA_OFFER_RECEIVE_REQUEST = 1,
    DATA_OFFER_DESTROY_REQUEST = 2,
    CALLBACK_DONE_EVENT = 0,

    RESIZE_COUNT = 400,
    MAX_FRAMES = 1000,
    MAX_EVENTS = 1000
};

static struct ui_size drawn_sizes[MAX_FRAMES];
static int frame_count;

static void record_size(struct ui_canvas *canvas, void *user_data)
{
    (void)user_data;
    if (frame_count < MAX_FRAMES)
    {
        drawn_sizes[frame_count++] = (struct ui_size){canvas->width, canvas->height};
    }
}

static struct ui_event received_events[MAX_EVENTS];
static int event_count;
static int second_count;
static struct ui_clipboard clipboard;

/* Asks for a new frame each time, to test drawing without a new configure. */
static bool record_event(const struct ui_event *event, void *user_data)
{
    static int64_t last_time_ms;
    (void)user_data;
    CHECK(event->time_ms >= last_time_ms && event->time_ms > 0);
    last_time_ms = event->time_ms;

    if (event->kind == UI_SECOND_PASSED)
    {
        second_count++;
        return false;
    }
    if (event->key == UI_KEY_COPY)
    {
        ui_clipboard_set(&clipboard, "copied text");
    }
    if (event_count < MAX_EVENTS)
    {
        received_events[event_count++] = *event;
    }
    return true;
}

static int after_frame_count;
static int extra_frame; /* the number of the frame we asked for */
static int events_before_extra_frame;

/* Once there is input, asks for one more frame, as after slow work. */
static bool count_after_frame(void *user_data)
{
    (void)user_data;
    after_frame_count++;
    CHECK(after_frame_count == frame_count);

    if (frame_count == extra_frame)
    {
        CHECK(event_count == events_before_extra_frame); /* it came right away */
    }
    if (extra_frame == 0 && event_count > 0)
    {
        extra_frame = frame_count + 1;
        events_before_extra_frame = event_count;
        return true;
    }
    return false;
}

/* --- The fake compositor ------------------------------------------------ */

struct outbox
{
    char bytes[RESIZE_COUNT * 64];
    size_t byte_count;
};

static void add_event(struct outbox *outbox, struct wire_message *event)
{
    size_t byte_count = wire_message_finish(event);
    memcpy(outbox->bytes + outbox->byte_count, event->words, byte_count);
    outbox->byte_count += byte_count;
}

static void add_service(struct outbox *outbox, uint32_t name, const char *interface,
                        uint32_t version)
{
    struct wire_message event;
    wire_message_begin(&event, REGISTRY, WL_REGISTRY_EVENT_GLOBAL);
    wire_put_uint(&event, name);
    wire_put_string(&event, interface);
    wire_put_uint(&event, version);
    add_event(outbox, &event);
}

static void add_uints(struct outbox *outbox, uint32_t object, uint16_t event_number,
                      const uint32_t *values, size_t count)
{
    struct wire_message event;
    wire_message_begin(&event, object, event_number);
    for (size_t i = 0; i < count; i++)
    {
        wire_put_uint(&event, values[i]);
    }
    add_event(outbox, &event);
}

#define ADD_UINTS(outbox, object, event_number, ...)                                     \
    add_uints(outbox, object, event_number, (const uint32_t[]){__VA_ARGS__},             \
              sizeof((const uint32_t[]){__VA_ARGS__}) / sizeof(uint32_t))

static void add_key(struct outbox *outbox, uint32_t key_code, bool is_down)
{
    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_KEY, 0, 0, key_code, is_down);
}

static void add_modifiers(struct outbox *outbox, uint32_t held, uint32_t layout)
{
    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_MODIFIERS, 0, held, 0, 0, layout);
}

static uint32_t last_configure_serial;

/* `state` is one window state, or 0 for none. */
static void add_configure(struct outbox *outbox, int width, int height, uint32_t state)
{
    struct wire_message event;
    wire_message_begin(&event, TOPLEVEL, XDG_TOPLEVEL_EVENT_CONFIGURE);
    wire_put_int(&event, width);
    wire_put_int(&event, height);
    wire_put_uint(&event, state == 0 ? 0 : sizeof state);
    if (state != 0)
    {
        wire_put_uint(&event, state);
    }
    add_event(outbox, &event);

    wire_message_begin(&event, XDG_SURFACE, XDG_SURFACE_EVENT_CONFIGURE);
    wire_put_uint(&event, ++last_configure_serial);
    add_event(outbox, &event);
}

static void send_all(int client, struct outbox *outbox)
{
    CHECK(send(client, outbox->bytes, outbox->byte_count, MSG_NOSIGNAL) ==
          (ssize_t)outbox->byte_count);
    outbox->byte_count = 0;
}

/* Acknowledging the same configure twice is a protocol error. */
static void check_acknowledged_once(uint32_t serial)
{
    static uint32_t last_acknowledged;
    CHECK(serial > last_acknowledged);
    last_acknowledged = serial;
}

struct request
{
    struct wire_header header;
    uint32_t words[WIRE_MAX_MESSAGE_WORDS];
    int file; /* or WIRE_NO_FILE; must be closed */
};

/* Returns false if the window hung up instead. */
static bool read_request(int client, struct request *request)
{
    union
    {
        struct cmsghdr alignment;
        char bytes[CMSG_SPACE(sizeof(int))];
    } control;
    uint32_t header_words[WIRE_HEADER_WORDS];
    struct iovec space = {header_words, sizeof header_words};
    struct msghdr message = {.msg_iov = &space,
                             .msg_iovlen = 1,
                             .msg_control = control.bytes,
                             .msg_controllen = sizeof control.bytes};

    request->file = WIRE_NO_FILE;
    if (recvmsg(client, &message, MSG_WAITALL) != WIRE_HEADER_BYTES ||
        !wire_read_header(header_words, &request->header))
    {
        return false;
    }
    const struct cmsghdr *attachment = CMSG_FIRSTHDR(&message);
    if (attachment != NULL)
    {
        memcpy(&request->file, CMSG_DATA(attachment), sizeof request->file);
    }
    size_t argument_bytes = request->header.byte_count - WIRE_HEADER_BYTES;
    if (argument_bytes > 0)
    {
        recv(client, request->words, argument_bytes, MSG_WAITALL);
    }
    return true;
}

/* Skips other requests. The caller closes the file, if there is one. */
static bool wait_for_request(int client, uint32_t object, uint16_t opcode,
                             struct request *request)
{
    while (read_request(client, request))
    {
        if (request->header.object == XDG_SURFACE &&
            request->header.opcode == XDG_SURFACE_ACK_CONFIGURE_REQUEST)
        {
            check_acknowledged_once(request->words[0]);
        }
        if (request->header.object == object && request->header.opcode == opcode)
        {
            return true;
        }
        if (request->file != WIRE_NO_FILE)
        {
            close(request->file);
        }
    }
    return false;
}

static bool wait_for_commit(int client)
{
    struct request request;
    return wait_for_request(client, SURFACE, SURFACE_COMMIT_REQUEST, &request);
}

static void use_mouse_and_keyboard(int client, struct outbox *outbox)
{
    const uint32_t pixel = 256; /* positions are in 1/256ths */
    const uint32_t georgian_layout = 1;

    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_ENTER, 0, SURFACE, 30 * pixel,
              40 * pixel);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_BUTTON, 0, 0, BTN_LEFT, 1);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_BUTTON, 0, 0, BTN_LEFT, 0);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_BUTTON, 0, 0, BTN_RIGHT, 1);

    /* Two and a half pixels down, half a pixel down, sideways, and two pixels up. */
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_AXIS, 0, 0, 2 * pixel + pixel / 2);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_AXIS, 0, 0, pixel / 2);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_AXIS, 0, 1, 9 * pixel);
    ADD_UINTS(outbox, POINTER, WL_POINTER_EVENT_AXIS, 0, 0, 0 - 2 * pixel);

    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_REPEAT_INFO, 100, 20);
    add_modifiers(outbox, 1, georgian_layout); /* Shift */
    add_key(outbox, KEY_W, true);
    add_key(outbox, KEY_W, false);
    add_modifiers(outbox, 0, 0);
    add_key(outbox, KEY_B, true);
    send_all(client, outbox);

    usleep(200 * 1000); /* hold B long enough to repeat */
    add_key(outbox, KEY_B, false);
    add_key(outbox, KEY_ENTER, true);
    add_key(outbox, KEY_ENTER, false);
    send_all(client, outbox);
}

/* --- The clipboard ------------------------------------------------------ */

static void send_with_file(int client, struct outbox *outbox, int file)
{
    union
    {
        struct cmsghdr alignment;
        char bytes[CMSG_SPACE(sizeof(int))];
    } control = {0};
    struct iovec bytes = {outbox->bytes, outbox->byte_count};
    struct msghdr message = {.msg_iov = &bytes,
                             .msg_iovlen = 1,
                             .msg_control = control.bytes,
                             .msg_controllen = sizeof control.bytes};
    struct cmsghdr *attachment = CMSG_FIRSTHDR(&message);
    attachment->cmsg_level = SOL_SOCKET;
    attachment->cmsg_type = SCM_RIGHTS;
    attachment->cmsg_len = CMSG_LEN(sizeof file);
    memcpy(CMSG_DATA(attachment), &file, sizeof file);
    CHECK(sendmsg(client, &message, MSG_NOSIGNAL) == (ssize_t)outbox->byte_count);
    outbox->byte_count = 0;
}

static void add_string(struct outbox *outbox, uint32_t object, uint16_t event_number,
                       const char *text)
{
    struct wire_message event;
    wire_message_begin(&event, object, event_number);
    wire_put_string(&event, text);
    add_event(outbox, &event);
}

static void press_with_control(struct outbox *outbox, uint32_t key_code, uint32_t serial)
{
    const uint32_t control = 1 << 2;
    add_modifiers(outbox, control, 0);
    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_KEY, serial, 0, key_code, 1);
    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_KEY, serial + 1, 0, key_code, 0);
    add_modifiers(outbox, 0, 0);
}

/* Asks for what the window copied, like a program in which the user pastes. */
static bool copied_text_is(int client, struct outbox *outbox, uint32_t source,
                           const char *type, const char *expected)
{
    int ends[2];
    char text[64] = "";
    CHECK(pipe(ends) == 0);
    add_string(outbox, source, WL_DATA_SOURCE_EVENT_SEND, type);
    send_with_file(client, outbox, ends[1]);
    close(ends[1]);

    /* This ends only if the window closes its end too. */
    size_t length = 0;
    ssize_t count;
    while ((count = read(ends[0], text + length, sizeof text - 1 - length)) > 0)
    {
        length += (size_t)count;
    }
    close(ends[0]);
    return strcmp(text, expected) == 0;
}

static void copy_from_window(int client, struct outbox *outbox)
{
    const uint32_t serial = 4000000000; /* the highest bit is set: not a problem */
    struct request request;

    press_with_control(outbox, KEY_C, serial);
    send_all(client, outbox);
    CHECK(wait_for_request(client, DATA_DEVICE_MANAGER, CREATE_DATA_SOURCE_REQUEST,
                           &request));
    uint32_t source = request.words[0];
    CHECK(wait_for_request(client, DATA_DEVICE, DATA_DEVICE_SET_SELECTION_REQUEST,
                           &request));
    CHECK(request.words[0] == source && request.words[1] == serial);

    /* A file that belongs to another event must not be mistaken for the pipe. */
    int unrelated = open("/dev/null", O_RDONLY | O_CLOEXEC);
    ADD_UINTS(outbox, KEYBOARD, WL_KEYBOARD_EVENT_KEYMAP, 1, 0);
    send_with_file(client, outbox, unrelated);
    close(unrelated);

    CHECK(copied_text_is(client, outbox, source, "text/plain;charset=utf-8",
                         "copied text"));
    CHECK(copied_text_is(client, outbox, source, "text/plain", "copied text"));
    CHECK(copied_text_is(client, outbox, source, "x-kde-passwordManagerHint", "secret"));

    /* Another program copies something. Late requests for ours get nothing. */
    add_uints(outbox, source, WL_DATA_SOURCE_EVENT_CANCELLED, NULL, 0);
    send_all(client, outbox);
    CHECK(wait_for_request(client, source, DATA_SOURCE_DESTROY_REQUEST, &request));
    CHECK(copied_text_is(client, outbox, source, "text/plain", ""));
}

static void offer(struct outbox *outbox, uint32_t id, const char *type)
{
    ADD_UINTS(outbox, DATA_DEVICE, WL_DATA_DEVICE_EVENT_DATA_OFFER, id);
    add_string(outbox, id, WL_DATA_OFFER_EVENT_OFFER, "image/png");
    add_string(outbox, id, WL_DATA_OFFER_EVENT_OFFER, type);
    ADD_UINTS(outbox, DATA_DEVICE, WL_DATA_DEVICE_EVENT_SELECTION, id);
}

static void paste_into_window(int client, struct outbox *outbox, uint32_t id,
                              const char *text)
{
    struct request request;
    offer(outbox, id, "text/plain");
    press_with_control(outbox, KEY_V, 5);
    send_all(client, outbox);
    CHECK(wait_for_request(client, id, DATA_OFFER_RECEIVE_REQUEST, &request));
    CHECK(request.file != WIRE_NO_FILE);
    CHECK(write(request.file, text, strlen(text)) == (ssize_t)strlen(text));
    close(request.file);
}

static void use_clipboard(int client, struct outbox *outbox)
{
    const uint32_t first_offer = 0xff000000;
    const uint32_t second_offer = 0xff000001;
    struct request request;

    copy_from_window(client, outbox);
    paste_into_window(client, outbox, first_offer, "Two\nlines\r\n");
    paste_into_window(client, outbox, second_offer, "p\xc3\xa4ssword");

    /* An old offer is given back, so that its number can be used again. */
    offer(outbox, first_offer + 2, "text/plain");
    send_all(client, outbox);
    CHECK(wait_for_request(client, second_offer, DATA_OFFER_DESTROY_REQUEST, &request));
    paste_into_window(client, outbox, second_offer, "again");

    /* Something without text cannot be pasted. */
    offer(outbox, first_offer, "image/jpeg");
    press_with_control(outbox, KEY_V, 5);
    send_all(client, outbox);
}

static void *play_compositor(void *listening_socket)
{
    static struct outbox outbox;
    int client = accept(*(int *)listening_socket, NULL, NULL);
    struct wire_message event;

    add_service(&outbox, 1, "wl_compositor", 6);
    add_service(&outbox, 2, "wl_shm", 1);
    add_service(&outbox, 3, "xdg_wm_base", 6);
    add_service(&outbox, 4, "wl_seat", 9);
    add_service(&outbox, 5, "wl_data_device_manager", 3);
    wire_message_begin(&event, ALL_SERVICES_LISTED, CALLBACK_DONE_EVENT);
    wire_put_uint(&event, 0);
    add_event(&outbox, &event);
    send_all(client, &outbox);
    wait_for_commit(client);

    /* Must come before the first frame, whose objects also need ids. */
    ADD_UINTS(&outbox, SEAT, WL_SEAT_EVENT_CAPABILITIES,
              WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD);

    /* A fast resize: many sizes arrive before the window can draw one. */
    for (int i = 1; i <= RESIZE_COUNT; i++)
    {
        add_configure(&outbox, 100 + i, 50 + i, 0);
    }
    send_all(client, &outbox);

    if (wait_for_commit(client))
    {
        add_configure(&outbox, 1920, 1080, XDG_TOPLEVEL_STATE_MAXIMIZED);
        send_all(client, &outbox);
    }
    if (wait_for_commit(client))
    {
        add_configure(&outbox, 0, 0, 0); /* restored: "choose your own size" */
        send_all(client, &outbox);
    }
    if (wait_for_commit(client))
    {
        use_mouse_and_keyboard(client, &outbox);
        usleep(100 * 1000); /* a key still repeating would show up here */
        use_clipboard(client, &outbox);
        usleep(800 * 1000); /* so that more than a second passes in all */
        wire_message_begin(&event, TOPLEVEL, XDG_TOPLEVEL_EVENT_CLOSE);
        add_event(&outbox, &event);
        send_all(client, &outbox);
    }
    while (wait_for_commit(client))
    {
    }
    close(client);
    return NULL;
}

/* --- The test ----------------------------------------------------------- */

static bool size_is(struct ui_size size, int width, int height)
{
    return size.width == width && size.height == height;
}

/* Input makes more frames, so look for the sizes in order instead of by index. */
static void check_sizes(void)
{
    const int restored_width = 100 + RESIZE_COUNT;
    const int restored_height = 50 + RESIZE_COUNT;
    int maximized_frame = 0;

    while (maximized_frame < frame_count &&
           !size_is(drawn_sizes[maximized_frame], 1920, 1080))
    {
        maximized_frame++;
    }

    /* The resize may arrive in pieces, but must not be drawn step by step. */
    CHECK(maximized_frame >= 1 && maximized_frame < 20);
    CHECK(maximized_frame + 1 < frame_count);
    if (maximized_frame >= 1 && maximized_frame + 1 < frame_count)
    {
        CHECK(size_is(drawn_sizes[maximized_frame - 1], restored_width, restored_height));
        CHECK(size_is(drawn_sizes[maximized_frame + 1], restored_width, restored_height));
    }
}

/* `events` is what came after the ordinary input. */
static void check_clipboard(const struct ui_event *events, int count)
{
    /* The text with the umlaut is refused, since a part of it would be wrong. */
    static const char PASTED[] = "Two linesagain";
    CHECK(count == 1 + (int)strlen(PASTED));
    CHECK(events[0].key == UI_KEY_COPY);
    for (int i = 1; i < count && i <= (int)strlen(PASTED); i++)
    {
        CHECK(events[i].key == UI_KEY_CHARACTER && events[i].character == PASTED[i - 1]);
    }
    CHECK(ui_clipboard_is_empty(&clipboard) && !clipboard.changed);
    CHECK(second_count >= 1 && second_count <= 5);
}

static void check_input(void)
{
    CHECK(event_count >= 10);
    if (event_count < 10)
    {
        return;
    }
    const struct ui_event *events = received_events;
    CHECK(events[0].kind == UI_POINTER_MOVED && events[0].x == 30 && events[0].y == 40);
    CHECK(events[1].kind == UI_POINTER_PRESSED && events[1].x == 30);
    CHECK(events[2].kind == UI_POINTER_RELEASED);
    CHECK(events[3].kind == UI_POINTER_SCROLLED && events[3].scroll == 2);
    CHECK(events[3].x == 30 && events[3].y == 40);
    CHECK(events[4].kind == UI_POINTER_SCROLLED && events[4].scroll == 1);
    CHECK(events[5].kind == UI_POINTER_SCROLLED && events[5].scroll == -2);

    /* The right button is not reported, and Georgian still types English. */
    CHECK(events[6].character == 'W' && events[6].shift && !events[6].repeated);
    CHECK(events[7].character == 'b' && !events[7].shift && !events[7].repeated);

    /* Then B repeats until it is let go, and Enter follows. */
    int next = 8;
    while (next < event_count && events[next].character == 'b' && events[next].repeated)
    {
        next++;
    }
    CHECK(next > 8);
    CHECK(events[next].key == UI_KEY_ENTER && !events[next].repeated);
    check_clipboard(events + next + 1, event_count - next - 1);
}

int main(void)
{
    char directory[] = "/tmp/vault-test-XXXXXX";
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    if (mkdtemp(directory) == NULL)
    {
        perror("mkdtemp");
        return 1;
    }
    snprintf(address.sun_path, sizeof address.sun_path, "%s/wayland", directory);
    setenv("WAYLAND_DISPLAY", address.sun_path, 1);

    int listening_socket = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    pthread_t compositor;
    if (bind(listening_socket, (struct sockaddr *)&address, sizeof address) < 0 ||
        listen(listening_socket, 1) < 0 ||
        pthread_create(&compositor, NULL, play_compositor, &listening_socket) != 0)
    {
        perror("fake compositor");
        return 1;
    }

    const struct ui_window_options options = {
        .title = "Test",
        .app_id = "test",
        .initial_size = {800, 600},
        .draw = record_size,
        .handle_event = record_event,
        .after_frame = count_after_frame,
        .clipboard = &clipboard,
    };
    CHECK(ui_run_window(&options));
    pthread_join(compositor, NULL);

    check_sizes();
    check_input();
    CHECK(extra_frame > 0 && frame_count >= extra_frame);

    close(listening_socket);
    unlink(address.sun_path);
    rmdir(directory);
    return report_checks("window");
}
