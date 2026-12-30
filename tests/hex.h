/* Test data written as hexadecimal, for example "01 ff a0". */
#ifndef TESTS_HEX_H
#define TESTS_HEX_H

#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crypto/bytes.h"

enum
{
    HEX_MAX_BYTES = 512
};

struct hex_bytes
{
    uint8_t bytes[HEX_MAX_BYTES];
    size_t size;
};

static inline struct hex_bytes from_hex(const char *text)
{
    struct hex_bytes result = {0};
    unsigned int byte;
    int length;

    while (sscanf(text, " %2x%n", &byte, &length) == 1)
    {
        if (result.size == HEX_MAX_BYTES)
        {
            fprintf(stderr, "test data is too long\n");
            abort();
        }
        result.bytes[result.size++] = (uint8_t)byte;
        text += length;
    }
    return result;
}

static inline struct byte_span span_of(const struct hex_bytes *data)
{
    return (struct byte_span){data->bytes, data->size};
}

static inline bool matches_hex(const uint8_t *actual, const char *expected_text)
{
    struct hex_bytes expected = from_hex(expected_text);
    return memcmp(actual, expected.bytes, expected.size) == 0;
}

#endif
