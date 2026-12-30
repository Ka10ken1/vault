#include "crypto/poly1305.h"

#include <string.h>

#include "crypto/secret.h"

/*
 * The tag is calculated with numbers of up to 130 bits, as remainders of dividing
 * by the prime 2^130 - 5:
 *
 *   for each block:  total = (total + block) * multiplier
 *   tag            = total + final addend
 *
 * With 26 bits in each of five limbs, products and their sums fit in 64 bits.
 * There are no branches on the numbers, because timing would then reveal them.
 */
enum
{
    LIMBS = POLY1305_LIMBS,
    LIMB_BITS = 26,
    LIMB_MASK = (1 << LIMB_BITS) - 1,

    /* 2^130 leaves the remainder 5, so what overflows comes back times 5. */
    WRAP_FACTOR = 5
};

/* `bit_128` is added on top of the 16 bytes, as bit number 128. */
static void split_into_limbs(const uint8_t bytes[POLY1305_BLOCK_SIZE], uint32_t bit_128,
                             uint32_t limbs[LIMBS])
{
    limbs[0] = load_little_endian_32(bytes) & LIMB_MASK;
    limbs[1] = load_little_endian_32(bytes + 3) >> 2 & LIMB_MASK;
    limbs[2] = load_little_endian_32(bytes + 6) >> 4 & LIMB_MASK;
    limbs[3] = load_little_endian_32(bytes + 9) >> 6 & LIMB_MASK;
    limbs[4] = load_little_endian_32(bytes + 12) >> 8 | bit_128 << 24;
}

static void multiply_total(struct poly1305 *mac)
{
    uint64_t product[LIMBS] = {0};

    for (int i = 0; i < LIMBS; i++)
    {
        for (int j = 0; j < LIMBS; j++)
        {
            uint64_t part = (uint64_t)mac->total[i] * mac->multiplier[j];
            int limb = i + j;
            if (limb >= LIMBS)
            {
                limb -= LIMBS;
                part *= WRAP_FACTOR;
            }
            product[limb] += part;
        }
    }

    uint64_t carry = 0;
    for (int i = 0; i < LIMBS; i++)
    {
        product[i] += carry;
        carry = product[i] >> LIMB_BITS;
        mac->total[i] = product[i] & LIMB_MASK;
    }
    carry = mac->total[0] + carry * WRAP_FACTOR;
    mac->total[0] = carry & LIMB_MASK;
    mac->total[1] += (uint32_t)(carry >> LIMB_BITS);
    secret_wipe(product, sizeof product);
}

static void process_block(struct poly1305 *mac, uint32_t bit_128)
{
    uint32_t block[LIMBS];

    split_into_limbs(mac->block, bit_128, block);
    for (int i = 0; i < LIMBS; i++)
    {
        mac->total[i] += block[i];
    }
    multiply_total(mac);
    mac->block_used = 0;
    secret_wipe(block, sizeof block);
}

void poly1305_begin(struct poly1305 *mac, const uint8_t key[POLY1305_KEY_SIZE])
{
    uint8_t multiplier[16];
    memcpy(multiplier, key, sizeof multiplier);

    /* RFC 8439 requires some bits of the multiplier to be 0. */
    for (int i = 3; i < 16; i += 4)
    {
        multiplier[i] &= 0x0f;
    }
    for (int i = 4; i < 16; i += 4)
    {
        multiplier[i] &= 0xfc;
    }

    *mac = (struct poly1305){0};
    split_into_limbs(multiplier, 0, mac->multiplier);
    memcpy(mac->final_addend, key + 16, sizeof mac->final_addend);
    secret_wipe(multiplier, sizeof multiplier);
}

void poly1305_add(struct poly1305 *mac, struct byte_span data)
{
    while (data.size > 0)
    {
        size_t room = POLY1305_BLOCK_SIZE - mac->block_used;
        size_t taken = data.size < room ? data.size : room;
        memcpy(mac->block + mac->block_used, data.bytes, taken);
        mac->block_used += taken;
        data.bytes += taken;
        data.size -= taken;

        if (mac->block_used == POLY1305_BLOCK_SIZE)
        {
            process_block(mac, 1);
        }
    }
}

static void carry_fully(uint32_t limbs[LIMBS])
{
    uint32_t carry = 0;

    /* The carry out of the top can ripple up once more. */
    for (int round = 0; round < 2; round++)
    {
        for (int i = 0; i < LIMBS; i++)
        {
            limbs[i] += carry;
            carry = limbs[i] >> LIMB_BITS;
            limbs[i] &= LIMB_MASK;
        }
        carry *= WRAP_FACTOR;
    }
    limbs[0] += carry;
}

/* Subtracts the prime if the total is not less than it. */
static void reduce_fully(uint32_t total[LIMBS])
{
    uint32_t reduced[LIMBS];

    /* total - (2^130 - 5) is total + 5 without bit 130. */
    uint32_t carry = WRAP_FACTOR;
    for (int i = 0; i < LIMBS; i++)
    {
        reduced[i] = total[i] + carry;
        carry = reduced[i] >> LIMB_BITS;
        reduced[i] &= LIMB_MASK;
    }

    /* The carry is 1 if the total was large enough, making the mask all ones. */
    uint32_t use_reduced = 0 - carry;
    for (int i = 0; i < LIMBS; i++)
    {
        total[i] = (reduced[i] & use_reduced) | (total[i] & ~use_reduced);
    }
    secret_wipe(reduced, sizeof reduced);
}

void poly1305_finish(struct poly1305 *mac, uint8_t tag[POLY1305_TAG_SIZE])
{
    if (mac->block_used > 0)
    {
        /* A short last block ends with a 1 instead of having bit 128 set. */
        size_t used = mac->block_used;
        memset(mac->block + used, 0, POLY1305_BLOCK_SIZE - used);
        mac->block[used] = 1;
        process_block(mac, 0);
    }

    uint32_t *total = mac->total;
    carry_fully(total);
    reduce_fully(total);

    const uint32_t words[4] = {
        total[0] | total[1] << 26,
        total[1] >> 6 | total[2] << 20,
        total[2] >> 12 | total[3] << 14,
        total[3] >> 18 | total[4] << 8,
    };
    uint64_t sum = 0;
    for (int i = 0; i < 4; i++)
    {
        sum += (uint64_t)words[i] + load_little_endian_32(mac->final_addend + 4 * i);
        store_little_endian_32(tag + 4 * i, (uint32_t)sum);
        sum >>= 32;
    }
    secret_wipe(mac, sizeof *mac);
}
