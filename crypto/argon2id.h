/*
 * Argon2id (RFC 9106): turns a password into an encryption key.
 *
 * It is slow and needs a lot of memory on purpose. Unlocking a vault does this
 * once, but someone guessing passwords must do it for every guess.
 */
#ifndef CRYPTO_ARGON2ID_H
#define CRYPTO_ARGON2ID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "crypto/bytes.h"

enum
{
    ARGON2ID_MIN_SALT_SIZE = 8,
    ARGON2ID_MIN_KEY_SIZE = 4,
    ARGON2ID_MIN_MEMORY_KIB_PER_LANE = 8
};

struct argon2id_cost
{
    uint32_t memory_kib;
    uint32_t passes; /* how many times to go over the memory */
    uint32_t lanes;  /* parts the memory is split into */
};

struct argon2id_input
{
    struct byte_span password;
    struct byte_span salt; /* random, but not secret */

    /* Optional, and unused by the vault. The official test needs them. */
    struct byte_span secret;
    struct byte_span associated_data;
};

bool argon2id_allows_cost(struct argon2id_cost cost);

/* Returns false if the cost or a size is not allowed, or memory runs out. */
bool argon2id(const struct argon2id_input *input, struct argon2id_cost cost, uint8_t *key,
              size_t key_size);

#endif
