#include <string.h>

#include "crypto/argon2id.h"
#include "crypto/blake2b.h"
#include "crypto/random.h"
#include "tests/check.h"
#include "tests/hex.h"

static struct byte_span text(const char *characters)
{
    return (struct byte_span){(const uint8_t *)characters, strlen(characters)};
}

/* --- BLAKE2b ------------------------------------------------------------ */

static void test_blake2b_official_example(void)
{
    uint8_t result[BLAKE2B_MAX_HASH_SIZE];
    struct blake2b hash;

    blake2b_begin(&hash, sizeof result);
    blake2b_add(&hash, text("abc"));
    blake2b_finish(&hash, result);
    CHECK(matches_hex(result, /* RFC 7693, appendix A */
                      "ba 80 a5 3f 98 1c 4d 0d 6a 27 97 b6 9f 12 f6 e9 "
                      "4c 21 2f 14 68 5a c4 b7 4b 12 bb 6f db ff a2 d1 "
                      "7d 87 c5 39 2a ab 79 2d c2 52 d5 de 45 33 cc 95 "
                      "18 d3 8a a8 db f1 92 5a b9 23 86 ed d4 00 99 23"));
}

/* Hashes the hashes of every length of data, in every size, added in two parts. */
static void test_blake2b_all_sizes(void)
{
    enum
    {
        LENGTHS = 300
    };
    uint8_t data[LENGTHS];
    uint8_t result[BLAKE2B_MAX_HASH_SIZE];
    struct blake2b all;

    for (size_t i = 0; i < LENGTHS; i++)
    {
        data[i] = (uint8_t)i;
    }
    blake2b_begin(&all, BLAKE2B_MAX_HASH_SIZE);
    for (size_t hash_size = 1; hash_size <= BLAKE2B_MAX_HASH_SIZE; hash_size++)
    {
        for (size_t length = 0; length < LENGTHS; length++)
        {
            struct blake2b hash;
            size_t first_part = length / 3;
            blake2b_begin(&hash, hash_size);
            blake2b_add(&hash, (struct byte_span){data, first_part});
            blake2b_add(&hash,
                        (struct byte_span){data + first_part, length - first_part});
            blake2b_finish(&hash, result);
            blake2b_add(&all, (struct byte_span){result, hash_size});
        }
    }
    blake2b_finish(&all, result);
    CHECK(matches_hex(result, /* calculated with Python's hashlib */
                      "83 17 b2 cb 17 06 4f 15 f8 0e e8 11 32 5c c9 26 "
                      "6f bc da a3 2b 76 48 f7 c0 73 7b 1b e7 a8 6c bf "
                      "8a d8 07 40 de ad 9a 9b 0c 49 23 82 48 5c 78 ef "
                      "b1 66 0b b5 2a b7 45 a2 eb 3e eb ff 95 e0 12 5f"));
}

/* --- Argon2id ----------------------------------------------------------- */

static void test_argon2id_official_example(void)
{
    uint8_t password[32], salt[16], secret[8], associated_data[12], key[32];
    memset(password, 1, sizeof password);
    memset(salt, 2, sizeof salt);
    memset(secret, 3, sizeof secret);
    memset(associated_data, 4, sizeof associated_data);

    struct argon2id_input input = {
        .password = {password, sizeof password},
        .salt = {salt, sizeof salt},
        .secret = {secret, sizeof secret},
        .associated_data = {associated_data, sizeof associated_data},
    };
    struct argon2id_cost cost = {.memory_kib = 32, .passes = 3, .lanes = 4};
    CHECK(argon2id(&input, cost, key, sizeof key));
    CHECK(matches_hex(key, /* RFC 9106, 5.3 */
                      "0d 64 0d f5 8d 78 76 6c 08 c0 37 a3 4a 8b 53 c9 "
                      "d0 1e f0 45 2d 75 b6 5e b5 25 20 e9 6b 01 e6 59"));
}

static void test_argon2id_with_realistic_cost(void)
{
    struct argon2id_input input = {.password = text("password"),
                                   .salt = text("somesalt")};
    struct argon2id_cost cost = {.memory_kib = 64 * 1024, .passes = 2, .lanes = 1};
    uint8_t key[32];

    CHECK(argon2id(&input, cost, key, sizeof key));
    CHECK(matches_hex(
        key, /* calculated with libargon2, the reference implementation */
        "09 31 61 15 d5 cf 24 ed 5a 15 a3 1a 3b a3 26 e5 cf 32 ed c2 47 02 98 7c 02 b6 56 6f 61 91 3c f7"));
}

static void test_argon2id_refuses_bad_input(void)
{
    struct argon2id_input input = {.password = text("password"),
                                   .salt = text("somesalt")};
    struct argon2id_input short_salt = {.password = text("password"),
                                        .salt = text("salt")};
    struct argon2id_cost good = {.memory_kib = 32, .passes = 1, .lanes = 4};
    struct argon2id_cost no_passes = {.memory_kib = 32, .passes = 0, .lanes = 4};
    struct argon2id_cost no_lanes = {.memory_kib = 32, .passes = 1, .lanes = 0};
    struct argon2id_cost little_memory = {.memory_kib = 31, .passes = 1, .lanes = 4};
    uint8_t key[32];

    CHECK(argon2id(&input, good, key, sizeof key));
    CHECK(!argon2id(&input, no_passes, key, sizeof key));
    CHECK(!argon2id(&input, no_lanes, key, sizeof key));
    CHECK(!argon2id(&input, little_memory, key, sizeof key));
    CHECK(!argon2id(&short_salt, good, key, sizeof key));
    CHECK(!argon2id(&input, good, key, ARGON2ID_MIN_KEY_SIZE - 1));
}

/* --- Random ------------------------------------------------------------- */

static void test_random_fills_everything(void)
{
    uint8_t first[1000] = {0};
    uint8_t second[1000] = {0};
    int zeros = 0;

    CHECK(random_fill(first, sizeof first));
    CHECK(random_fill(second, sizeof second));
    CHECK(memcmp(first, second, sizeof first) != 0);
    for (size_t i = 0; i < sizeof first; i++)
    {
        zeros += first[i] == 0;
    }
    CHECK(zeros < 50); /* about 4 are expected */
}

int main(void)
{
    test_blake2b_official_example();
    test_blake2b_all_sizes();
    test_argon2id_official_example();
    test_argon2id_with_realistic_cost();
    test_argon2id_refuses_bad_input();
    test_random_fills_everything();
    return report_checks("argon2id");
}
