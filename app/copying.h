/* Copies something for pasting elsewhere, and takes it back after a while. */
#ifndef APP_COPYING_H
#define APP_COPYING_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/ui.h"

enum
{
    COPYING_SECONDS = 20
};

/* Starts as {0}. */
struct copying
{
    struct ui_clipboard clipboard;
    const char *label; /* what was copied, for example "Password" */
    int64_t end_ms;
    char notice[64];
};

void copying_start(struct copying *copying, const char *label, const char *text,
                   int64_t now_ms);

/* Call every second. Returns true if the notice changed. */
bool copying_update(struct copying *copying, int64_t now_ms);

/* Tells the user what is going on, or NULL if nothing is. */
const char *copying_notice(const struct copying *copying);

#endif
