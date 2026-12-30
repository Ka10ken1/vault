/* Reading UTF-8, the encoding of all text in the UI. */
#ifndef UI_DRAWING_UTF8_H
#define UI_DRAWING_UTF8_H

#include <stdint.h>

enum
{
    UTF8_INVALID = 0xFFFD /* the Unicode replacement character */
};

/*
 * Returns the character at *text and moves *text past it. At the end of the
 * text it returns 0 and does not move. Invalid bytes give UTF8_INVALID.
 */
uint32_t utf8_next(const char **text);

#endif
