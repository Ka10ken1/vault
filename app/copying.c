#include "app/copying.h"

#include <stddef.h>
#include <stdio.h>

enum
{
    MS_PER_SECOND = 1000
};

static void write_notice(struct copying *copying, int64_t now_ms)
{
    int64_t remaining_ms = copying->end_ms - now_ms;
    int seconds = (int)((remaining_ms + MS_PER_SECOND - 1) / MS_PER_SECOND);
    snprintf(copying->notice, sizeof copying->notice, "%s copied, for %d more second%s",
             copying->label, seconds, seconds == 1 ? "" : "s");
}

void copying_start(struct copying *copying, const char *label, const char *text,
                   int64_t now_ms)
{
    ui_clipboard_set(&copying->clipboard, text);
    copying->label = label;
    copying->end_ms = now_ms + COPYING_SECONDS * MS_PER_SECOND;
    write_notice(copying, now_ms);
}

bool copying_update(struct copying *copying, int64_t now_ms)
{
    if (copying_notice(copying) == NULL)
    {
        return false;
    }
    /* It is also over when the user copied something else in another program. */
    if (now_ms >= copying->end_ms || ui_clipboard_is_empty(&copying->clipboard))
    {
        ui_clipboard_clear(&copying->clipboard);
        copying->notice[0] = '\0';
        return true;
    }
    write_notice(copying, now_ms);
    return true;
}

const char *copying_notice(const struct copying *copying)
{
    return copying->notice[0] == '\0' ? NULL : copying->notice;
}
