#include "ui/drawing/utf8.h"

#include <stdbool.h>

enum
{
    LAST_CHARACTER = 0x10FFFF,
    FIRST_SURROGATE = 0xD800, /* reserved by UTF-16, never valid in UTF-8 */
    LAST_SURROGATE = 0xDFFF
};

static bool is_continuation(unsigned char byte)
{
    return (byte & 0xC0) == 0x80;
}

/*
 * The first byte says how many continuation bytes follow, and holds the highest
 * bits. Each continuation byte adds six more.
 */
uint32_t utf8_next(const char **text)
{
    const unsigned char *bytes = (const unsigned char *)*text;
    uint32_t character;
    uint32_t smallest_allowed; /* anything less should have used fewer bytes */
    int continuation_count;

    if (bytes[0] == 0)
    {
        return 0;
    }
    if (bytes[0] < 0x80)
    {
        *text += 1;
        return bytes[0];
    }

    if ((bytes[0] & 0xE0) == 0xC0)
    {
        character = bytes[0] & 0x1F;
        continuation_count = 1;
        smallest_allowed = 0x80;
    }
    else if ((bytes[0] & 0xF0) == 0xE0)
    {
        character = bytes[0] & 0x0F;
        continuation_count = 2;
        smallest_allowed = 0x800;
    }
    else if ((bytes[0] & 0xF8) == 0xF0)
    {
        character = bytes[0] & 0x07;
        continuation_count = 3;
        smallest_allowed = 0x10000;
    }
    else
    {
        *text += 1;
        return UTF8_INVALID;
    }

    for (int i = 1; i <= continuation_count; i++)
    {
        if (!is_continuation(bytes[i]))
        {
            *text += i; /* the final NUL also stops here, so we never pass it */
            return UTF8_INVALID;
        }
        character = (character << 6) | (bytes[i] & 0x3F);
    }
    *text += 1 + continuation_count;

    bool is_surrogate = character >= FIRST_SURROGATE && character <= LAST_SURROGATE;
    if (character < smallest_allowed || character > LAST_CHARACTER || is_surrogate)
    {
        return UTF8_INVALID;
    }
    return character;
}
