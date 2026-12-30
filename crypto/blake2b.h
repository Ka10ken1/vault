/*
 * BLAKE2b (RFC 7693): a hash function. It turns any amount of data into a short
 * fingerprint. Argon2id is built on it.
 */
#ifndef CRYPTO_BLAKE2B_H
#define CRYPTO_BLAKE2B_H

#include <stddef.h>
#include <stdint.h>

#include "crypto/bytes.h"

enum
{
    BLAKE2B_BLOCK_SIZE = 128,
    BLAKE2B_MAX_HASH_SIZE = 64
};

struct blake2b
{
    uint64_t state[8];
    uint64_t bytes_hashed; /* RFC 7693 allows 2^128, but 2^64 is plenty */
    uint8_t block[BLAKE2B_BLOCK_SIZE];
    size_t block_used;
    size_t hash_size;
};

/* `hash_size` is from 1 to BLAKE2B_MAX_HASH_SIZE. */
void blake2b_begin(struct blake2b *hash, size_t hash_size);
void blake2b_add(struct blake2b *hash, struct byte_span data);

/* Writes `hash_size` bytes and wipes the state. */
void blake2b_finish(struct blake2b *hash, uint8_t *result);

#endif
