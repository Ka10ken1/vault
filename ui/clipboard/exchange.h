/* Exchanges the clipboard with other programs, by way of the desktop. */
#ifndef UI_CLIPBOARD_EXCHANGE_H
#define UI_CLIPBOARD_EXCHANGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui/clipboard/clipboard.h"
#include "ui/wayland/connection.h"

/* Something that another program offers to us. */
struct clipboard_offer
{
    uint32_t object;       /* 0 if there is no offer */
    const char *text_type; /* what to ask for to get text, or NULL if it has none */
};

struct clipboard_exchange
{
    struct wayland_connection *connection;
    uint32_t manager;
    uint32_t device;

    struct ui_clipboard *own; /* belongs to the application, or NULL */
    uint32_t source;          /* tells the desktop about it, or 0 */

    struct clipboard_offer newest; /* not known yet what it is for */
    struct clipboard_offer copied;
    struct clipboard_offer dragged;
};

/* `own` may be NULL if the application never copies anything. */
void clipboard_exchange_start(struct clipboard_exchange *exchange,
                              struct wayland_connection *connection, uint32_t manager,
                              uint32_t seat, struct ui_clipboard *own);

/* Tells the desktop if the application changed its clipboard. */
void clipboard_exchange_update(struct clipboard_exchange *exchange);

/*
 * Reads the text to paste. Line breaks become spaces. Returns false if there is no text,
 * or if it has characters that we do not support: a password without them would be wrong.
 */
bool clipboard_exchange_paste(struct clipboard_exchange *exchange, char *text,
                              size_t text_size);

#endif
