#include "crypto/blake2b.h"

#include <stdbool.h>
#include <string.h>

#include "crypto/secret.h"

enum
{
    ROUNDS = 12,
    WORDS_PER_BLOCK = 16
};

static const uint64_t INITIAL_STATE[8] = {
    0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
    0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179,
};

/* The order in which each round uses the words of the block. */
static const uint8_t WORD_ORDER[10][WORDS_PER_BLOCK] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
    {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
    {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4},
    {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
    {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13},
    {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
    {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11},
    {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
    {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5},
    {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0},
};

static void mix(uint64_t *v, int a, int b, int c, int d, uint64_t x, uint64_t y)
{
    v[a] += v[b] + x;
    v[d] = rotate_right_64(v[d] ^ v[a], 32);
    v[c] += v[d];
    v[b] = rotate_right_64(v[b] ^ v[c], 24);
    v[a] += v[b] + y;
    v[d] = rotate_right_64(v[d] ^ v[a], 16);
    v[c] += v[d];
    v[b] = rotate_right_64(v[b] ^ v[c], 63);
}

static void hash_block(struct blake2b *hash, bool is_last)
{
    uint64_t words[WORDS_PER_BLOCK];
    uint64_t v[16];

    for (int i = 0; i < WORDS_PER_BLOCK; i++)
    {
        words[i] = load_little_endian_64(hash->block + 8 * i);
    }
    memcpy(v, hash->state, sizeof hash->state);
    memcpy(v + 8, INITIAL_STATE, sizeof INITIAL_STATE);
    v[12] ^= hash->bytes_hashed;
    if (is_last)
    {
        v[14] = ~v[14];
    }

    for (int round = 0; round < ROUNDS; round++)
    {
        const uint8_t *order = WORD_ORDER[round % 10];

        /* the columns of v, seen as a 4 by 4 square */
        mix(v, 0, 4, 8, 12, words[order[0]], words[order[1]]);
        mix(v, 1, 5, 9, 13, words[order[2]], words[order[3]]);
        mix(v, 2, 6, 10, 14, words[order[4]], words[order[5]]);
        mix(v, 3, 7, 11, 15, words[order[6]], words[order[7]]);

        /* its diagonals */
        mix(v, 0, 5, 10, 15, words[order[8]], words[order[9]]);
        mix(v, 1, 6, 11, 12, words[order[10]], words[order[11]]);
        mix(v, 2, 7, 8, 13, words[order[12]], words[order[13]]);
        mix(v, 3, 4, 9, 14, words[order[14]], words[order[15]]);
    }

    for (int i = 0; i < 8; i++)
    {
        hash->state[i] ^= v[i] ^ v[i + 8];
    }
    secret_wipe(words, sizeof words);
    secret_wipe(v, sizeof v);
}

void blake2b_begin(struct blake2b *hash, size_t hash_size)
{
    const uint64_t fanout_and_depth = 0x01010000;

    *hash = (struct blake2b){.hash_size = hash_size};
    memcpy(hash->state, INITIAL_STATE, sizeof INITIAL_STATE);
    hash->state[0] ^= fanout_and_depth ^ hash_size;
}

void blake2b_add(struct blake2b *hash, struct byte_span data)
{
    while (data.size > 0)
    {
        /* The last block is hashed differently, so wait until more data comes. */
        if (hash->block_used == BLAKE2B_BLOCK_SIZE)
        {
            hash->bytes_hashed += BLAKE2B_BLOCK_SIZE;
            hash_block(hash, false);
            hash->block_used = 0;
        }

        size_t room = BLAKE2B_BLOCK_SIZE - hash->block_used;
        size_t taken = data.size < room ? data.size : room;
        memcpy(hash->block + hash->block_used, data.bytes, taken);
        hash->block_used += taken;
        data.bytes += taken;
        data.size -= taken;
    }
}

void blake2b_finish(struct blake2b *hash, uint8_t *result)
{
    uint8_t full_hash[BLAKE2B_MAX_HASH_SIZE];

    memset(hash->block + hash->block_used, 0, BLAKE2B_BLOCK_SIZE - hash->block_used);
    hash->bytes_hashed += hash->block_used;
    hash_block(hash, true);

    for (int i = 0; i < 8; i++)
    {
        store_little_endian_64(full_hash + 8 * i, hash->state[i]);
    }
    memcpy(result, full_hash, hash->hash_size);
    secret_wipe(full_hash, sizeof full_hash);
    secret_wipe(hash, sizeof *hash);
}
