/*
 * What each key of a US English keyboard means.
 *
 * The desktop's own layout is ignored on purpose. The application only supports
 * English, so typing works the same whichever layout the desktop is using.
 */
#ifndef UI_INPUT_US_LAYOUT_H
#define UI_INPUT_US_LAYOUT_H

#include <stdint.h>

#include "ui/input/event.h"

/* The bits in which Wayland reports held and locked modifiers. */
enum keyboard_modifier
{
    MODIFIER_SHIFT = 1 << 0,
    MODIFIER_CAPS_LOCK = 1 << 1,
    MODIFIER_CONTROL = 1 << 2,
    MODIFIER_ALT = 1 << 3,
    MODIFIER_NUM_LOCK = 1 << 4,
    MODIFIER_SUPER = 1 << 6
};

struct key_meaning
{
    enum ui_key key;
    char character; /* 0 unless `key` is UI_KEY_CHARACTER */
};

/*
 * `key_code` is a KEY_ constant from <linux/input-event-codes.h>. Gives
 * UI_KEY_NONE for keys and shortcuts without a meaning here.
 */
struct key_meaning us_layout_translate(uint32_t key_code, uint32_t modifiers);

#endif
