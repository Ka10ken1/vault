#include "ui/input/us_layout.h"

#include <linux/input-event-codes.h>
#include <stddef.h>

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

struct character_key
{
    char plain;
    char shifted;
};

static const struct character_key CHARACTER_KEYS[] = {
    [KEY_GRAVE] = {'`', '~'},       [KEY_1] = {'1', '!'},
    [KEY_2] = {'2', '@'},           [KEY_3] = {'3', '#'},
    [KEY_4] = {'4', '$'},           [KEY_5] = {'5', '%'},
    [KEY_6] = {'6', '^'},           [KEY_7] = {'7', '&'},
    [KEY_8] = {'8', '*'},           [KEY_9] = {'9', '('},
    [KEY_0] = {'0', ')'},           [KEY_MINUS] = {'-', '_'},
    [KEY_EQUAL] = {'=', '+'},

    [KEY_Q] = {'q', 'Q'},           [KEY_W] = {'w', 'W'},
    [KEY_E] = {'e', 'E'},           [KEY_R] = {'r', 'R'},
    [KEY_T] = {'t', 'T'},           [KEY_Y] = {'y', 'Y'},
    [KEY_U] = {'u', 'U'},           [KEY_I] = {'i', 'I'},
    [KEY_O] = {'o', 'O'},           [KEY_P] = {'p', 'P'},
    [KEY_LEFTBRACE] = {'[', '{'},   [KEY_RIGHTBRACE] = {']', '}'},
    [KEY_BACKSLASH] = {'\\', '|'},

    [KEY_A] = {'a', 'A'},           [KEY_S] = {'s', 'S'},
    [KEY_D] = {'d', 'D'},           [KEY_F] = {'f', 'F'},
    [KEY_G] = {'g', 'G'},           [KEY_H] = {'h', 'H'},
    [KEY_J] = {'j', 'J'},           [KEY_K] = {'k', 'K'},
    [KEY_L] = {'l', 'L'},           [KEY_SEMICOLON] = {';', ':'},
    [KEY_APOSTROPHE] = {'\'', '"'},

    [KEY_Z] = {'z', 'Z'},           [KEY_X] = {'x', 'X'},
    [KEY_C] = {'c', 'C'},           [KEY_V] = {'v', 'V'},
    [KEY_B] = {'b', 'B'},           [KEY_N] = {'n', 'N'},
    [KEY_M] = {'m', 'M'},           [KEY_COMMA] = {',', '<'},
    [KEY_DOT] = {'.', '>'},         [KEY_SLASH] = {'/', '?'},

    [KEY_102ND] = {'<', '>'}, /* beside the left Shift on some keyboards */
    [KEY_SPACE] = {' ', ' '},

    [KEY_KPASTERISK] = {'*', '*'},  [KEY_KPSLASH] = {'/', '/'},
    [KEY_KPPLUS] = {'+', '+'},      [KEY_KPMINUS] = {'-', '-'},
    [KEY_KPEQUAL] = {'=', '='},
};

/* These only type while Num Lock is on. */
static const char NUMBER_PAD_KEYS[] = {
    [KEY_KP7] = '7', [KEY_KP8] = '8', [KEY_KP9] = '9',   [KEY_KP4] = '4',
    [KEY_KP5] = '5', [KEY_KP6] = '6', [KEY_KP1] = '1',   [KEY_KP2] = '2',
    [KEY_KP3] = '3', [KEY_KP0] = '0', [KEY_KPDOT] = '.',
};

static const enum ui_key ACTION_KEYS[] = {
    [KEY_ENTER] = UI_KEY_ENTER,
    [KEY_KPENTER] = UI_KEY_ENTER,
    [KEY_TAB] = UI_KEY_TAB,
    [KEY_ESC] = UI_KEY_ESCAPE,
    [KEY_BACKSPACE] = UI_KEY_BACKSPACE,
    [KEY_DELETE] = UI_KEY_DELETE,
    [KEY_LEFT] = UI_KEY_LEFT,
    [KEY_RIGHT] = UI_KEY_RIGHT,
    [KEY_UP] = UI_KEY_UP,
    [KEY_DOWN] = UI_KEY_DOWN,
    [KEY_PAGEUP] = UI_KEY_PAGE_UP,
    [KEY_PAGEDOWN] = UI_KEY_PAGE_DOWN,

    [KEY_HOME] = UI_KEY_HOME,
    [KEY_END] = UI_KEY_END,
};

static bool is_letter(char character)
{
    return character >= 'a' && character <= 'z';
}

static char character_for(uint32_t key_code, uint32_t modifiers)
{
    bool shift = modifiers & MODIFIER_SHIFT;
    bool caps_lock = modifiers & MODIFIER_CAPS_LOCK;
    bool num_lock = modifiers & MODIFIER_NUM_LOCK;

    if (num_lock && key_code < COUNT(NUMBER_PAD_KEYS) && NUMBER_PAD_KEYS[key_code] != 0)
    {
        return NUMBER_PAD_KEYS[key_code];
    }
    if (key_code >= COUNT(CHARACTER_KEYS))
    {
        return 0;
    }

    struct character_key key = CHARACTER_KEYS[key_code];
    /* Caps Lock only affects letters, and Shift then undoes it. */
    bool use_shifted = is_letter(key.plain) ? shift != caps_lock : shift;
    return use_shifted ? key.shifted : key.plain;
}

static enum ui_key shortcut_for(uint32_t key_code)
{
    switch (key_code)
    {
    case KEY_C:
        return UI_KEY_COPY;
    case KEY_V:
        return UI_KEY_PASTE;
    default:
        return UI_KEY_NONE;
    }
}

struct key_meaning us_layout_translate(uint32_t key_code, uint32_t modifiers)
{
    if (modifiers & (MODIFIER_ALT | MODIFIER_SUPER))
    {
        return (struct key_meaning){UI_KEY_NONE, 0};
    }
    if (modifiers & MODIFIER_CONTROL)
    {
        return (struct key_meaning){shortcut_for(key_code), 0};
    }
    if (key_code < COUNT(ACTION_KEYS) && ACTION_KEYS[key_code] != UI_KEY_NONE)
    {
        return (struct key_meaning){ACTION_KEYS[key_code], 0};
    }

    char character = character_for(key_code, modifiers);
    return (struct key_meaning){character == 0 ? UI_KEY_NONE : UI_KEY_CHARACTER,
                                character};
}
