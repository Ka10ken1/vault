/*
 * What the application offers for pasting in other programs.
 *
 * The application owns this struct and names it in its window options. The window tells
 * the desktop whenever it changed. The text is only here, and other programs ask us for
 * it when the user pastes. So after clearing it, there is nothing left to paste.
 */
#ifndef UI_CLIPBOARD_CLIPBOARD_H
#define UI_CLIPBOARD_CLIPBOARD_H

#include <stdbool.h>

enum
{
    UI_CLIPBOARD_SIZE = 256 /* including the final NUL */
};

/* Starts as {0}. */
struct ui_clipboard
{
    char text[UI_CLIPBOARD_SIZE]; /* empty when we offer nothing */
    bool changed;                 /* and the desktop does not know yet */
};

/* Text that is too long is cut. Clipboard histories are asked not to remember it. */
void ui_clipboard_set(struct ui_clipboard *clipboard, const char *text);

/* Overwrites the text in memory. Does nothing to what other programs copied. */
void ui_clipboard_clear(struct ui_clipboard *clipboard);

bool ui_clipboard_is_empty(const struct ui_clipboard *clipboard);

#endif
