#include "store/sealing.h"

#include <string.h>

#include "crypto/chacha20_poly1305.h"
#include "crypto/random.h"

static const char FILE_MARK[8] = "MYVAULT";

enum
{
    FORMAT_VERSION = 1,

    /* Where each part of the header begins. */
    MARK_START = 0,
    VERSION_START = MARK_START + sizeof FILE_MARK,
    MEMORY_START = VERSION_START + 4,
    PASSES_START = MEMORY_START + 4,
    LANES_START = PASSES_START + 4,
    SALT_START = LANES_START + 4,
    NONCE_START = SALT_START + SEALING_SALT_SIZE,
    HEADER_SIZE = NONCE_START + CHACHA20_NONCE_SIZE,

    /* A changed file could ask for more, to freeze the computer. */
    MAX_MEMORY_KIB = 4 * 1024 * 1024,
    MAX_PASSES = 64,
    MAX_LANES = 64
};

struct header
{
    struct argon2id_cost cost;
    uint8_t salt[SEALING_SALT_SIZE];
    uint8_t nonce[CHACHA20_NONCE_SIZE];
};

static void write_header(const struct header *header, uint8_t bytes[HEADER_SIZE])
{
    memcpy(bytes + MARK_START, FILE_MARK, sizeof FILE_MARK);
    store_little_endian_32(bytes + VERSION_START, FORMAT_VERSION);
    store_little_endian_32(bytes + MEMORY_START, header->cost.memory_kib);
    store_little_endian_32(bytes + PASSES_START, header->cost.passes);
    store_little_endian_32(bytes + LANES_START, header->cost.lanes);
    memcpy(bytes + SALT_START, header->salt, sizeof header->salt);
    memcpy(bytes + NONCE_START, header->nonce, sizeof header->nonce);
}

static enum store_result read_header(struct byte_span sealed, struct header *header)
{
    if (sealed.size < HEADER_SIZE + POLY1305_TAG_SIZE ||
        memcmp(sealed.bytes + MARK_START, FILE_MARK, sizeof FILE_MARK) != 0)
    {
        return STORE_DAMAGED;
    }
    uint32_t version = load_little_endian_32(sealed.bytes + VERSION_START);
    if (version != FORMAT_VERSION)
    {
        return version > FORMAT_VERSION ? STORE_TOO_NEW : STORE_DAMAGED;
    }

    header->cost.memory_kib = load_little_endian_32(sealed.bytes + MEMORY_START);
    header->cost.passes = load_little_endian_32(sealed.bytes + PASSES_START);
    header->cost.lanes = load_little_endian_32(sealed.bytes + LANES_START);
    memcpy(header->salt, sealed.bytes + SALT_START, sizeof header->salt);
    memcpy(header->nonce, sealed.bytes + NONCE_START, sizeof header->nonce);

    bool is_reasonable =
        header->cost.memory_kib <= MAX_MEMORY_KIB && header->cost.passes <= MAX_PASSES &&
        header->cost.lanes <= MAX_LANES && argon2id_allows_cost(header->cost);
    return is_reasonable ? STORE_OK : STORE_DAMAGED;
}

static enum store_result compute_key(struct sealing_key *key, struct byte_span password)
{
    struct argon2id_input input = {
        .password = password,
        .salt = {key->salt, sizeof key->salt},
    };
    if (!argon2id(&input, key->cost, key->key, sizeof key->key))
    {
        return STORE_OUT_OF_MEMORY;
    }
    return STORE_OK;
}

enum store_result sealing_key_create(struct sealing_key *key, struct byte_span password,
                                     struct argon2id_cost cost)
{
    *key = (struct sealing_key){.cost = cost};
    if (!random_fill(key->salt, sizeof key->salt))
    {
        return STORE_SYSTEM_ERROR;
    }
    return compute_key(key, password);
}

enum store_result sealing_key_recreate(struct sealing_key *key, struct byte_span password,
                                       struct byte_span sealed)
{
    struct header header;
    enum store_result result = read_header(sealed, &header);
    if (result != STORE_OK)
    {
        return result;
    }
    *key = (struct sealing_key){.cost = header.cost};
    memcpy(key->salt, header.salt, sizeof key->salt);
    return compute_key(key, password);
}

enum store_result unseal(const struct sealing_key *key, struct byte_span sealed,
                         struct secret_buffer *contents)
{
    struct header header;
    enum store_result result = read_header(sealed, &header);
    if (result != STORE_OK)
    {
        return result;
    }

    struct byte_span ciphertext = {
        .bytes = sealed.bytes + HEADER_SIZE,
        .size = sealed.size - HEADER_SIZE - POLY1305_TAG_SIZE,
    };
    const uint8_t *tag = ciphertext.bytes + ciphertext.size;
    if (!secret_buffer_allocate(contents, ciphertext.size))
    {
        return STORE_OUT_OF_MEMORY;
    }
    if (!chacha20_poly1305_decrypt(key->key, header.nonce,
                                   (struct byte_span){sealed.bytes, HEADER_SIZE},
                                   ciphertext, tag, contents->bytes))
    {
        secret_buffer_free(contents);
        return STORE_WRONG_PASSWORD;
    }
    return STORE_OK;
}

static enum store_result encrypt(const struct sealing_key *key, struct byte_span contents,
                                 struct secret_buffer *sealed)
{
    struct header header = {.cost = key->cost};
    memcpy(header.salt, key->salt, sizeof header.salt);
    if (!random_fill(header.nonce, sizeof header.nonce))
    {
        return STORE_SYSTEM_ERROR;
    }
    if (!secret_buffer_allocate(sealed, HEADER_SIZE + contents.size + POLY1305_TAG_SIZE))
    {
        return STORE_OUT_OF_MEMORY;
    }

    uint8_t *ciphertext = sealed->bytes + HEADER_SIZE;
    uint8_t *tag = ciphertext + contents.size;
    write_header(&header, sealed->bytes);
    if (!chacha20_poly1305_encrypt(key->key, header.nonce,
                                   (struct byte_span){sealed->bytes, HEADER_SIZE},
                                   contents, ciphertext, tag))
    {
        secret_buffer_free(sealed);
        return STORE_SYSTEM_ERROR;
    }
    return STORE_OK;
}

static bool unseals_to(const struct sealing_key *key, struct byte_span sealed,
                       struct byte_span expected)
{
    struct secret_buffer contents;
    if (unseal(key, sealed, &contents) != STORE_OK)
    {
        return false;
    }
    bool is_same = contents.size == expected.size &&
                   memcmp(contents.bytes, expected.bytes, expected.size) == 0;
    secret_buffer_free(&contents);
    return is_same;
}

enum store_result seal(const struct sealing_key *key, struct byte_span contents,
                       struct secret_buffer *sealed)
{
    enum store_result result = encrypt(key, contents, sealed);
    if (result == STORE_OK && !unseals_to(key, secret_buffer_span(sealed), contents))
    {
        secret_buffer_free(sealed);
        return STORE_DAMAGED;
    }
    return result;
}
