#include "crypto/argon2id.h"

#include <stdlib.h>
#include <string.h>

#include "crypto/blake2b.h"
#include "crypto/secret.h"

/*
 * The memory is a grid of 1 KiB blocks. Each lane is a row. Each row is split
 * into four slices, and the part of a slice in one lane is a segment.
 *
 * Every new block mixes the one before it with an earlier block, picked in a way
 * that is hard to predict. So all of the memory must be kept to compute the rest.
 */
enum
{
    VERSION = 0x13,
    TYPE_ARGON2ID = 2,
    SLICES = 4,
    BLOCK_SIZE = 1024,
    WORDS_PER_BLOCK = BLOCK_SIZE / 8,
    SEED_SIZE = 64,
    MAX_LANES = 0xffffff
};

struct block
{
    uint64_t words[WORDS_PER_BLOCK];
};

struct grid
{
    struct block *blocks;
    uint32_t block_count;
    uint32_t lanes;
    uint32_t lane_length;
    uint32_t segment_length;
    uint32_t passes;
};

struct position
{
    uint32_t pass;
    uint32_t slice;
    uint32_t lane;
    uint32_t index; /* within the segment */
};

static struct block *block_at(const struct grid *grid, uint32_t lane, uint32_t column)
{
    return &grid->blocks[(size_t)lane * grid->lane_length + column];
}

/* --- Hashing to any length (RFC 9106, 3.3) ------------------------------ */

static void add_number(struct blake2b *hash, uint32_t number)
{
    uint8_t bytes[4];
    store_little_endian_32(bytes, number);
    blake2b_add(hash, (struct byte_span){bytes, sizeof bytes});
}

static void add_with_length(struct blake2b *hash, struct byte_span data)
{
    add_number(hash, (uint32_t)data.size);
    blake2b_add(hash, data);
}

/* Chains 64 byte hashes and uses half of each, except all of the last one. */
static void hash_to_length(struct byte_span data, uint8_t *result, size_t result_size)
{
    enum
    {
        FULL = BLAKE2B_MAX_HASH_SIZE,
        HALF = FULL / 2
    };
    uint8_t link[FULL];
    struct blake2b hash;
    size_t link_size = result_size < FULL ? result_size : FULL;

    blake2b_begin(&hash, link_size);
    add_number(&hash, (uint32_t)result_size);
    blake2b_add(&hash, data);
    blake2b_finish(&hash, link);

    while (result_size > FULL)
    {
        memcpy(result, link, HALF);
        result += HALF;
        result_size -= HALF;

        link_size = result_size < FULL ? result_size : FULL;
        blake2b_begin(&hash, link_size);
        blake2b_add(&hash, (struct byte_span){link, FULL});
        blake2b_finish(&hash, link);
    }
    memcpy(result, link, link_size);
    secret_wipe(link, sizeof link);
}

/* --- Mixing two blocks (RFC 9106, 3.5 and 3.6) -------------------------- */

static inline uint64_t add_and_multiply(uint64_t a, uint64_t b)
{
    return a + b + 2 * (uint64_t)(uint32_t)a * (uint32_t)b;
}

static inline void mix(uint64_t *a, uint64_t *b, uint64_t *c, uint64_t *d)
{
    *a = add_and_multiply(*a, *b);
    *d = rotate_right_64(*d ^ *a, 32);
    *c = add_and_multiply(*c, *d);
    *b = rotate_right_64(*b ^ *c, 24);
    *a = add_and_multiply(*a, *b);
    *d = rotate_right_64(*d ^ *a, 16);
    *c = add_and_multiply(*c, *d);
    *b = rotate_right_64(*b ^ *c, 63);
}

/* Mixes 16 words: eight neighboring pairs, each `stride` words after the last. */
static inline void mix_pairs(uint64_t *first, size_t stride)
{
    uint64_t v[16];

    for (size_t pair = 0; pair < 8; pair++)
    {
        v[2 * pair] = first[pair * stride];
        v[2 * pair + 1] = first[pair * stride + 1];
    }

    mix(&v[0], &v[4], &v[8], &v[12]);
    mix(&v[1], &v[5], &v[9], &v[13]);
    mix(&v[2], &v[6], &v[10], &v[14]);
    mix(&v[3], &v[7], &v[11], &v[15]);

    mix(&v[0], &v[5], &v[10], &v[15]);
    mix(&v[1], &v[6], &v[11], &v[12]);
    mix(&v[2], &v[7], &v[8], &v[13]);
    mix(&v[3], &v[4], &v[9], &v[14]);

    for (size_t pair = 0; pair < 8; pair++)
    {
        first[pair * stride] = v[2 * pair];
        first[pair * stride + 1] = v[2 * pair + 1];
    }
}

static void mix_blocks(const struct block *x, const struct block *y, struct block *result)
{
    struct block combined;
    struct block mixed;

    for (int i = 0; i < WORDS_PER_BLOCK; i++)
    {
        combined.words[i] = x->words[i] ^ y->words[i];
    }
    mixed = combined;

    /* The block is a square of eight by eight pairs. */
    for (size_t row = 0; row < 8; row++)
    {
        mix_pairs(&mixed.words[16 * row], 2);
    }
    for (size_t column = 0; column < 8; column++)
    {
        mix_pairs(&mixed.words[2 * column], 16);
    }

    for (int i = 0; i < WORDS_PER_BLOCK; i++)
    {
        result->words[i] = mixed.words[i] ^ combined.words[i];
    }
}

/* --- Picking the earlier block (RFC 9106, 3.4) -------------------------- */

/*
 * The first half of the first pass picks blocks without looking at the password,
 * so watching memory accesses reveals nothing. After that, the picks depend on
 * the data, which makes it costly to compute with less memory.
 */
static bool picks_are_independent(struct position at)
{
    return at.pass == 0 && at.slice < SLICES / 2;
}

/* Gives the picks for WORDS_PER_BLOCK blocks, from the one at `at.index` on. */
static void compute_independent_picks(const struct grid *grid, struct position at,
                                      struct block *picks)
{
    static const struct block zeros;
    struct block input = {
        .words = {at.pass, at.lane, at.slice, grid->block_count, grid->passes,
                  TYPE_ARGON2ID, at.index / WORDS_PER_BLOCK + 1},
    };

    mix_blocks(&zeros, &input, picks);
    mix_blocks(&zeros, picks, picks);
}

/* How many earlier blocks of `lane` may be picked. */
static uint32_t count_candidates(const struct grid *grid, struct position at,
                                 uint32_t lane)
{
    uint32_t finished_slices = at.pass == 0 ? at.slice : SLICES - 1;
    uint32_t candidates = finished_slices * grid->segment_length;

    if (lane == at.lane)
    {
        return candidates + at.index - 1; /* not the block just before */
    }
    return at.index == 0 ? candidates - 1 : candidates;
}

static const struct block *pick_block(const struct grid *grid, struct position at,
                                      uint64_t pick)
{
    uint64_t distance = (uint32_t)pick;
    uint32_t lane = (uint32_t)(pick >> 32) % grid->lanes;
    if (at.pass == 0 && at.slice == 0)
    {
        lane = at.lane; /* the other lanes have nothing finished yet */
    }

    /* Favors recent blocks. */
    uint64_t candidates = count_candidates(grid, at, lane);
    uint64_t squared = distance * distance >> 32;
    uint64_t chosen = candidates - 1 - (candidates * squared >> 32);

    /* The oldest candidate is just after the current slice, one pass ago. */
    uint64_t oldest = 0;
    if (at.pass > 0)
    {
        oldest = (uint64_t)(at.slice + 1) * grid->segment_length;
    }
    return block_at(grid, lane, (uint32_t)((oldest + chosen) % grid->lane_length));
}

/* --- Filling the memory (RFC 9106, 3.2) --------------------------------- */

static void fill_segment(const struct grid *grid, struct position at)
{
    const uint32_t blocks_already_filled = at.pass == 0 && at.slice == 0 ? 2 : 0;
    struct block picks;

    if (picks_are_independent(at))
    {
        compute_independent_picks(grid, at, &picks);
    }

    for (at.index = blocks_already_filled; at.index < grid->segment_length; at.index++)
    {
        uint32_t column = at.slice * grid->segment_length + at.index;
        uint32_t previous_column = column == 0 ? grid->lane_length - 1 : column - 1;
        const struct block *previous = block_at(grid, at.lane, previous_column);
        struct block *current = block_at(grid, at.lane, column);
        uint64_t pick = previous->words[0];

        if (picks_are_independent(at))
        {
            uint32_t pick_index = at.index % WORDS_PER_BLOCK;
            if (pick_index == 0)
            {
                compute_independent_picks(grid, at, &picks);
            }
            pick = picks.words[pick_index];
        }

        struct block mixed;
        mix_blocks(previous, pick_block(grid, at, pick), &mixed);
        for (int i = 0; i < WORDS_PER_BLOCK; i++)
        {
            uint64_t old_word = at.pass == 0 ? 0 : current->words[i];
            current->words[i] = mixed.words[i] ^ old_word;
        }
    }
}

static void compute_seed(const struct argon2id_input *input, struct argon2id_cost cost,
                         size_t key_size, uint8_t seed[SEED_SIZE])
{
    struct blake2b hash;
    blake2b_begin(&hash, SEED_SIZE);
    add_number(&hash, cost.lanes);
    add_number(&hash, (uint32_t)key_size);
    add_number(&hash, cost.memory_kib);
    add_number(&hash, cost.passes);
    add_number(&hash, VERSION);
    add_number(&hash, TYPE_ARGON2ID);
    add_with_length(&hash, input->password);
    add_with_length(&hash, input->salt);
    add_with_length(&hash, input->secret);
    add_with_length(&hash, input->associated_data);
    blake2b_finish(&hash, seed);
}

/* The first two blocks of each lane come straight from the seed. */
static void fill_first_blocks(const struct grid *grid, const uint8_t seed[SEED_SIZE])
{
    uint8_t input[SEED_SIZE + 4 + 4];
    uint8_t bytes[BLOCK_SIZE];

    memcpy(input, seed, SEED_SIZE);
    for (uint32_t lane = 0; lane < grid->lanes; lane++)
    {
        for (uint32_t column = 0; column < 2; column++)
        {
            store_little_endian_32(input + SEED_SIZE, column);
            store_little_endian_32(input + SEED_SIZE + 4, lane);
            hash_to_length((struct byte_span){input, sizeof input}, bytes, sizeof bytes);

            struct block *block = block_at(grid, lane, column);
            for (int i = 0; i < WORDS_PER_BLOCK; i++)
            {
                block->words[i] = load_little_endian_64(bytes + 8 * i);
            }
        }
    }
    secret_wipe(input, sizeof input);
    secret_wipe(bytes, sizeof bytes);
}

static void fill_grid(const struct grid *grid)
{
    for (uint32_t pass = 0; pass < grid->passes; pass++)
    {
        for (uint32_t slice = 0; slice < SLICES; slice++)
        {
            for (uint32_t lane = 0; lane < grid->lanes; lane++)
            {
                fill_segment(grid, (struct position){pass, slice, lane, 0});
            }
        }
    }
}

/* The key is a hash of the last blocks of all lanes combined. */
static void extract_key(const struct grid *grid, uint8_t *key, size_t key_size)
{
    uint8_t bytes[BLOCK_SIZE];

    for (int i = 0; i < WORDS_PER_BLOCK; i++)
    {
        uint64_t combined = 0;
        for (uint32_t lane = 0; lane < grid->lanes; lane++)
        {
            combined ^= block_at(grid, lane, grid->lane_length - 1)->words[i];
        }
        store_little_endian_64(bytes + 8 * i, combined);
    }
    hash_to_length((struct byte_span){bytes, sizeof bytes}, key, key_size);
    secret_wipe(bytes, sizeof bytes);
}

/* --- Putting it together ------------------------------------------------ */

bool argon2id_allows_cost(struct argon2id_cost cost)
{
    return cost.passes >= 1 && cost.lanes >= 1 && cost.lanes <= MAX_LANES &&
           cost.memory_kib / ARGON2ID_MIN_MEMORY_KIB_PER_LANE >= cost.lanes;
}

static bool sizes_are_allowed(const struct argon2id_input *input, size_t key_size)
{
    return key_size >= ARGON2ID_MIN_KEY_SIZE && key_size <= UINT32_MAX &&
           input->salt.size >= ARGON2ID_MIN_SALT_SIZE && input->salt.size <= UINT32_MAX &&
           input->password.size <= UINT32_MAX && input->secret.size <= UINT32_MAX &&
           input->associated_data.size <= UINT32_MAX;
}

bool argon2id(const struct argon2id_input *input, struct argon2id_cost cost, uint8_t *key,
              size_t key_size)
{
    if (!argon2id_allows_cost(cost) || !sizes_are_allowed(input, key_size))
    {
        return false;
    }

    uint32_t segment_length = cost.memory_kib / (SLICES * cost.lanes);
    struct grid grid = {
        .block_count = SLICES * segment_length * cost.lanes,
        .lanes = cost.lanes,
        .lane_length = SLICES * segment_length,
        .segment_length = segment_length,
        .passes = cost.passes,
    };
    size_t grid_size = (size_t)grid.block_count * sizeof(struct block);
    grid.blocks = malloc(grid_size);
    if (grid.blocks == NULL)
    {
        return false;
    }

    uint8_t seed[SEED_SIZE];
    compute_seed(input, cost, key_size, seed);
    fill_first_blocks(&grid, seed);
    fill_grid(&grid);
    extract_key(&grid, key, key_size);

    secret_wipe(seed, sizeof seed);
    secret_wipe(grid.blocks, grid_size);
    free(grid.blocks);
    return true;
}
