/* Bytes with a length, and converting between bytes and numbers. */
#ifndef CRYPTO_BYTES_H
#define CRYPTO_BYTES_H

#include <stddef.h>
#include <stdint.h>

/* Some bytes that belong to someone else. */
struct byte_span
{
    const uint8_t *bytes;
    size_t size;
};

/* "Little endian" means that the lowest byte comes first. */

static inline uint32_t load_little_endian_32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static inline uint64_t load_little_endian_64(const uint8_t *bytes)
{
    return (uint64_t)load_little_endian_32(bytes) |
           (uint64_t)load_little_endian_32(bytes + 4) << 32;
}

static inline void store_little_endian_32(uint8_t *bytes, uint32_t value)
{
    for (int i = 0; i < 4; i++)
    {
        bytes[i] = (uint8_t)(value >> (8 * i));
    }
}

static inline void store_little_endian_64(uint8_t *bytes, uint64_t value)
{
    for (int i = 0; i < 8; i++)
    {
        bytes[i] = (uint8_t)(value >> (8 * i));
    }
}

static inline uint32_t rotate_left_32(uint32_t value, int bits)
{
    return value << bits | value >> (32 - bits);
}

static inline uint64_t rotate_right_64(uint64_t value, int bits)
{
    return value >> bits | value << (64 - bits);
}

#endif
