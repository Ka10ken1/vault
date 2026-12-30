/*
 * ChaCha20 (RFC 8439, 2.4): encrypts data by combining it with a stream of
 * unpredictable bytes made from the key. Doing the same again decrypts it.
 *
 * On its own it does not notice when someone changes the data. Use
 * chacha20_poly1305.h instead, which does.
 */
#ifndef CRYPTO_CHACHA20_H
#define CRYPTO_CHACHA20_H

#include <stdint.h>

#include "crypto/bytes.h"

enum
{
    CHACHA20_KEY_SIZE = 32,
    CHACHA20_NONCE_SIZE = 12,
    CHACHA20_BLOCK_SIZE = 64
};

/* `result` needs input.size bytes, and may be the input itself. */
void chacha20_apply(const uint8_t key[CHACHA20_KEY_SIZE],
                    const uint8_t nonce[CHACHA20_NONCE_SIZE], uint32_t first_block,
                    struct byte_span input, uint8_t *result);

#endif
