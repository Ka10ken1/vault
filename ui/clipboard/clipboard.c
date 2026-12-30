#include "ui/clipboard/clipboard.h"

#include <string.h>

void ui_clipboard_set(struct ui_clipboard *clipboard, const char *text)
{
    ui_clipboard_clear(clipboard);
    memcpy(clipboard->text, text, strnlen(text, UI_CLIPBOARD_SIZE - 1));
    clipboard->changed = true;
}

void ui_clipboard_clear(struct ui_clipboard *clipboard)
{
    if (!ui_clipboard_is_empty(clipboard))
    {
        clipboard->changed = true;
    }
    /* Unlike memset, the compiler may not skip this. */
    explicit_bzero(clipboard->text, sizeof clipboard->text);
}

bool ui_clipboard_is_empty(const struct ui_clipboard *clipboard)
{
    return clipboard->text[0] == '\0';
}
