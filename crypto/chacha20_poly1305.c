#include "crypto/chacha20_poly1305.h"

#include "crypto/secret.h"

/* Block 0 of the stream makes the Poly1305 key, and the rest encrypts. */
enum
{
    TAG_KEY_BLOCK = 0,
    FIRST_DATA_BLOCK = 1
};

/* Block numbers have 32 bits, and one block is taken. */
static const uint64_t MAX_MESSAGE_SIZE = (uint64_t)UINT32_MAX * CHACHA20_BLOCK_SIZE;

static void add_padded(struct poly1305 *mac, struct byte_span data)
{
    static const uint8_t zeros[POLY1305_BLOCK_SIZE];
    size_t bytes_in_last_block = data.size % POLY1305_BLOCK_SIZE;

    poly1305_add(mac, data);
    if (bytes_in_last_block > 0)
    {
        size_t padding = POLY1305_BLOCK_SIZE - bytes_in_last_block;
        poly1305_add(mac, (struct byte_span){zeros, padding});
    }
}

static void compute_tag(const uint8_t key[CHACHA20_KEY_SIZE],
                        const uint8_t nonce[CHACHA20_NONCE_SIZE],
                        struct byte_span associated_data, struct byte_span ciphertext,
                        uint8_t tag[POLY1305_TAG_SIZE])
{
    uint8_t tag_key[POLY1305_KEY_SIZE] = {0};
    chacha20_apply(key, nonce, TAG_KEY_BLOCK, (struct byte_span){tag_key, sizeof tag_key},
                   tag_key);

    uint8_t sizes[16];
    store_little_endian_64(sizes, associated_data.size);
    store_little_endian_64(sizes + 8, ciphertext.size);

    struct poly1305 mac;
    poly1305_begin(&mac, tag_key);
    add_padded(&mac, associated_data);
    add_padded(&mac, ciphertext);
    poly1305_add(&mac, (struct byte_span){sizes, sizeof sizes});
    poly1305_finish(&mac, tag);
    secret_wipe(tag_key, sizeof tag_key);
}

bool chacha20_poly1305_encrypt(const uint8_t key[CHACHA20_KEY_SIZE],
                               const uint8_t nonce[CHACHA20_NONCE_SIZE],
                               struct byte_span associated_data,
                               struct byte_span plaintext, uint8_t *ciphertext,
                               uint8_t tag[POLY1305_TAG_SIZE])
{
    if (plaintext.size > MAX_MESSAGE_SIZE)
    {
        return false;
    }
    chacha20_apply(key, nonce, FIRST_DATA_BLOCK, plaintext, ciphertext);
    compute_tag(key, nonce, associated_data,
                (struct byte_span){ciphertext, plaintext.size}, tag);
    return true;
}

bool chacha20_poly1305_decrypt(const uint8_t key[CHACHA20_KEY_SIZE],
                               const uint8_t nonce[CHACHA20_NONCE_SIZE],
                               struct byte_span associated_data,
                               struct byte_span ciphertext,
                               const uint8_t tag[POLY1305_TAG_SIZE], uint8_t *plaintext)
{
    uint8_t expected_tag[POLY1305_TAG_SIZE];

    if (ciphertext.size > MAX_MESSAGE_SIZE)
    {
        return false;
    }
    compute_tag(key, nonce, associated_data, ciphertext, expected_tag);
    bool is_authentic = secret_equals(expected_tag, tag, POLY1305_TAG_SIZE);
    secret_wipe(expected_tag, sizeof expected_tag);

    if (is_authentic)
    {
        chacha20_apply(key, nonce, FIRST_DATA_BLOCK, ciphertext, plaintext);
    }
    return is_authentic;
}
