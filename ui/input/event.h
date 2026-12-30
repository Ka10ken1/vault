/* What the user did with the mouse or keyboard. */
#ifndef UI_INPUT_EVENT_H
#define UI_INPUT_EVENT_H

#include <stdbool.h>
#include <stdint.h>

enum ui_event_kind
{
    UI_POINTER_MOVED,
    UI_POINTER_LEFT, /* it is no longer over the window */
    UI_POINTER_PRESSED,
    UI_POINTER_RELEASED,
    UI_POINTER_SCROLLED, /* see `scroll` */
    UI_KEY_PRESSED,
    UI_SECOND_PASSED /* sent every second, for things that take time */
};

enum ui_key
{
    UI_KEY_NONE,
    UI_KEY_CHARACTER, /* see `character` */
    UI_KEY_ENTER,
    UI_KEY_TAB,
    UI_KEY_ESCAPE,
    UI_KEY_BACKSPACE,
    UI_KEY_DELETE,
    UI_KEY_LEFT,
    UI_KEY_RIGHT,
    UI_KEY_UP,
    UI_KEY_DOWN,
    UI_KEY_PAGE_UP,
    UI_KEY_PAGE_DOWN,
    UI_KEY_HOME,
    UI_KEY_END,
    UI_KEY_COPY, /* Ctrl+C */
    UI_KEY_PASTE /* Ctrl+V; applications get the pasted text as characters instead */
};

struct ui_event
{
    enum ui_event_kind kind;
    int64_t time_ms; /* see ui_now_ms() */

    /* Pointer events, except UI_POINTER_LEFT. Only the main button is reported. */
    int x;
    int y;
    int scroll; /* in pixels; more than 0 is down */

    /* UI_KEY_PRESSED */
    enum ui_key key;
    char character; /* printable ASCII */
    bool shift;
    bool repeated; /* the key is being held down */
};

/* Where events go. `owner` is passed to `receive` unchanged. */
struct ui_event_sink
{
    void (*receive)(void *owner, const struct ui_event *event);
    void *owner;
};

#endif
