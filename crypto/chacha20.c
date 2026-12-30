#include "crypto/chacha20.h"

#include "crypto/secret.h"

enum
{
    WORDS = 16,
    KEY_WORDS = CHACHA20_KEY_SIZE / 4,
    NONCE_WORDS = CHACHA20_NONCE_SIZE / 4,

    /* Where each part of the state begins. */
    KEY_START = 4,
    BLOCK_NUMBER = 12,
    NONCE_START = 13,

    DOUBLE_ROUNDS = 10
};

static void mix(uint32_t *v, int a, int b, int c, int d)
{
    v[a] += v[b];
    v[d] = rotate_left_32(v[d] ^ v[a], 16);
    v[c] += v[d];
    v[b] = rotate_left_32(v[b] ^ v[c], 12);
    v[a] += v[b];
    v[d] = rotate_left_32(v[d] ^ v[a], 8);
    v[c] += v[d];
    v[b] = rotate_left_32(v[b] ^ v[c], 7);
}

static void make_stream_block(const uint32_t state[WORDS],
                              uint8_t stream[CHACHA20_BLOCK_SIZE])
{
    uint32_t v[WORDS];

    for (int i = 0; i < WORDS; i++)
    {
        v[i] = state[i];
    }
    for (int i = 0; i < DOUBLE_ROUNDS; i++)
    {
        /* the columns of v, seen as a 4 by 4 square */
        mix(v, 0, 4, 8, 12);
        mix(v, 1, 5, 9, 13);
        mix(v, 2, 6, 10, 14);
        mix(v, 3, 7, 11, 15);

        /* its diagonals */
        mix(v, 0, 5, 10, 15);
        mix(v, 1, 6, 11, 12);
        mix(v, 2, 7, 8, 13);
        mix(v, 3, 4, 9, 14);
    }
    for (int i = 0; i < WORDS; i++)
    {
        store_little_endian_32(stream + 4 * i, v[i] + state[i]);
    }
    secret_wipe(v, sizeof v);
}

void chacha20_apply(const uint8_t key[CHACHA20_KEY_SIZE],
                    const uint8_t nonce[CHACHA20_NONCE_SIZE], uint32_t first_block,
                    struct byte_span input, uint8_t *result)
{
    /* The first four words spell "expand 32-byte k". */
    uint32_t state[WORDS] = {0x61707865, 0x3320646e, 0x79622d32, 0x6b206574};
    uint8_t stream[CHACHA20_BLOCK_SIZE];

    for (int i = 0; i < KEY_WORDS; i++)
    {
        state[KEY_START + i] = load_little_endian_32(key + 4 * i);
    }
    state[BLOCK_NUMBER] = first_block;
    for (int i = 0; i < NONCE_WORDS; i++)
    {
        state[NONCE_START + i] = load_little_endian_32(nonce + 4 * i);
    }

    for (size_t i = 0; i < input.size; i++)
    {
        size_t position_in_block = i % CHACHA20_BLOCK_SIZE;
        if (position_in_block == 0)
        {
            make_stream_block(state, stream);
            state[BLOCK_NUMBER]++;
        }
        result[i] = input.bytes[i] ^ stream[position_in_block];
    }
    secret_wipe(state, sizeof state);
    secret_wipe(stream, sizeof stream);
}
