/*
 * Encrypts the contents of the vault file with the master password. A sealed file
 * looks like this:
 *
 *   "MYVAULT" and a NUL      8 bytes
 *   format version           32 bits
 *   cost of the password     3 * 32 bits: memory in KiB, passes, lanes
 *   salt                     16 bytes, random, made once for each vault
 *   nonce                    12 bytes, random, new each time it is saved
 *   the encrypted contents
 *   tag                      16 bytes
 *
 * All numbers are little endian. What comes before the contents can be read
 * without the password, but the tag protects all of it from changes.
 */
#ifndef STORE_SEALING_H
#define STORE_SEALING_H

#include <stdint.h>

#include "crypto/argon2id.h"
#include "crypto/bytes.h"
#include "crypto/chacha20.h"
#include "crypto/secret.h"
#include "store/result.h"

enum
{
    SEALING_SALT_SIZE = 16
};

/* Made from the password, which is slow, so keep it while the vault is open. */
struct sealing_key
{
    uint8_t key[CHACHA20_KEY_SIZE];
    uint8_t salt[SEALING_SALT_SIZE];
    struct argon2id_cost cost;
};

/* For a new vault. */
enum store_result sealing_key_create(struct sealing_key *key, struct byte_span password,
                                     struct argon2id_cost cost);

/* For an existing vault. Whether the password is right only shows in unseal(). */
enum store_result sealing_key_recreate(struct sealing_key *key, struct byte_span password,
                                       struct byte_span sealed);

/*
 * The caller frees the results. On failure there is nothing to free. After sealing, it
 * unseals the result again, in case something went wrong.
 */
enum store_result seal(const struct sealing_key *key, struct byte_span contents,
                       struct secret_buffer *sealed);
enum store_result unseal(const struct sealing_key *key, struct byte_span sealed,
                         struct secret_buffer *contents);

#endif
