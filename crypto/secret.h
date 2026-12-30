/* Handling secret bytes without leaving traces of them. */
#ifndef CRYPTO_SECRET_H
#define CRYPTO_SECRET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "crypto/bytes.h"

/* Overwrites memory with zeros. Unlike memset, the compiler may not skip it. */
void secret_wipe(void *memory, size_t size);

/*
 * Compares all bytes, however early a difference is found. Otherwise the time
 * taken would tell an attacker how much of a guess was right.
 */
bool secret_equals(const uint8_t *a, const uint8_t *b, size_t size);

/*
 * Memory for secrets, filled with zeros. It is kept out of crash dumps, and out of
 * the swap file as far as the system allows. Freeing it wipes it first.
 */
void *secret_allocate(size_t size);
void secret_free(void *memory, size_t size);

/* Bytes in such memory. An empty one, {0}, may be freed too. */
struct secret_buffer
{
    uint8_t *bytes;
    size_t size;
};

bool secret_buffer_allocate(struct secret_buffer *buffer, size_t size);
void secret_buffer_free(struct secret_buffer *buffer);
struct byte_span secret_buffer_span(const struct secret_buffer *buffer);

#endif
