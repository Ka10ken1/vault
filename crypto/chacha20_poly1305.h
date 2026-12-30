/*
 * ChaCha20-Poly1305 (RFC 8439, 2.8): encrypts data so that nobody can read it or
 * change it without the key. This is what the vault uses.
 */
#ifndef CRYPTO_CHACHA20_POLY1305_H
#define CRYPTO_CHACHA20_POLY1305_H

#include <stdbool.h>
#include <stdint.h>

#include "crypto/bytes.h"
#include "crypto/chacha20.h"
#include "crypto/poly1305.h"

/*
 * Never encrypt two different messages with the same key and nonce: both could
 * then be read. A random nonce for each message is enough.
 *
 * `associated_data` is protected from changes but not hidden. Decrypting needs
 * exactly the same. `ciphertext` needs plaintext.size bytes.
 *
 * Returns false if the plaintext is too long (over 256 GiB).
 */
bool chacha20_poly1305_encrypt(const uint8_t key[CHACHA20_KEY_SIZE],
                               const uint8_t nonce[CHACHA20_NONCE_SIZE],
                               struct byte_span associated_data,
                               struct byte_span plaintext, uint8_t *ciphertext,
                               uint8_t tag[POLY1305_TAG_SIZE]);

/*
 * Returns false, and writes nothing, if the key is wrong or anything was changed.
 * `plaintext` needs ciphertext.size bytes.
 */
bool chacha20_poly1305_decrypt(const uint8_t key[CHACHA20_KEY_SIZE],
                               const uint8_t nonce[CHACHA20_NONCE_SIZE],
                               struct byte_span associated_data,
                               struct byte_span ciphertext,
                               const uint8_t tag[POLY1305_TAG_SIZE], uint8_t *plaintext);

#endif
