/*
 * Poly1305 (RFC 8439, 2.5): makes a tag that proves data was not changed.
 * Only someone with the key can make the right tag.
 *
 * Each key may be used for one message only. chacha20_poly1305.h takes care of
 * that, so use it instead.
 */
#ifndef CRYPTO_POLY1305_H
#define CRYPTO_POLY1305_H

#include <stddef.h>
#include <stdint.h>

#include "crypto/bytes.h"

enum
{
    POLY1305_KEY_SIZE = 32,
    POLY1305_TAG_SIZE = 16,
    POLY1305_BLOCK_SIZE = 16,
    POLY1305_LIMBS = 5
};

struct poly1305
{
    /* Large numbers, in five parts of 26 bits, lowest first. */
    uint32_t total[POLY1305_LIMBS];
    uint32_t multiplier[POLY1305_LIMBS];

    uint8_t final_addend[POLY1305_TAG_SIZE];
    uint8_t block[POLY1305_BLOCK_SIZE];
    size_t block_used;
};

void poly1305_begin(struct poly1305 *mac, const uint8_t key[POLY1305_KEY_SIZE]);
void poly1305_add(struct poly1305 *mac, struct byte_span data);

/* Writes the tag and wipes the state. */
void poly1305_finish(struct poly1305 *mac, uint8_t tag[POLY1305_TAG_SIZE]);

#endif
