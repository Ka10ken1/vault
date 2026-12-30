/* The official examples of RFC 8439, and what must happen when data was changed. */
#include <string.h>

#include "crypto/chacha20.h"
#include "crypto/chacha20_poly1305.h"
#include "crypto/poly1305.h"
#include "tests/check.h"
#include "tests/hex.h"

/* --- ChaCha20 ----------------------------------------------------------- */

static void test_chacha20_stream(void)
{
    struct hex_bytes key = from_hex("00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f "
                                    "10 11 12 13 14 15 16 17 18 19 1a 1b 1c 1d 1e 1f");
    struct hex_bytes nonce = from_hex("00 00 00 09 00 00 00 4a 00 00 00 00");
    uint8_t stream[CHACHA20_BLOCK_SIZE] = {0};

    chacha20_apply(key.bytes, nonce.bytes, 1, (struct byte_span){stream, sizeof stream},
                   stream);
    CHECK(matches_hex(stream, "10 f1 e7 e4 d1 3b 59 15 50 0f dd 1f a3 20 71 c4 "
                              "c7 d1 f4 c7 33 c0 68 03 04 22 aa 9a c3 d4 6c 4e "
                              "d2 82 64 46 07 9f aa 09 14 c2 d7 05 d9 8b 02 a2 "
                              "b5 12 9c d1 de 16 4e b9 cb d0 83 e8 a2 50 3c 4e"));
}

static void test_chacha20_encryption(void)
{
    const char text[] = "Ladies and Gentlemen of the class of '99: If I could offer you"
                        " only one tip for the future, sunscreen would be it.";
    struct hex_bytes key = from_hex("00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f "
                                    "10 11 12 13 14 15 16 17 18 19 1a 1b 1c 1d 1e 1f");
    struct hex_bytes nonce = from_hex("00 00 00 00 00 00 00 4a 00 00 00 00");
    uint8_t result[sizeof text - 1];

    chacha20_apply(key.bytes, nonce.bytes, 1,
                   (struct byte_span){(const uint8_t *)text, sizeof result}, result);
    CHECK(matches_hex(result, "6e 2e 35 9a 25 68 f9 80 41 ba 07 28 dd 0d 69 81 "
                              "e9 7e 7a ec 1d 43 60 c2 0a 27 af cc fd 9f ae 0b "
                              "f9 1b 65 c5 52 47 33 ab 8f 59 3d ab cd 62 b3 57 "
                              "16 39 d6 24 e6 51 52 ab 8f 53 0c 35 9f 08 61 d8 "
                              "07 ca 0d bf 50 0d 6a 61 56 a3 8e 08 8a 22 b6 5e "
                              "52 bc 51 4d 16 cc f8 06 81 8c e9 1a b7 79 37 36 "
                              "5a f9 0b bf 74 a3 5b e6 b4 0b 8e ed f2 78 5e 42 "
                              "87 4d"));
}

/* --- Poly1305 ----------------------------------------------------------- */

struct poly1305_example
{
    const char *source;
    const char *key;
    const char *message;
    const char *tag;
};

/* Tests 5 to 11 are special numbers that expose mistakes in the calculation. */
static const struct poly1305_example POLY1305_EXAMPLES[] = {
    {"RFC 8439, 2.5.2",
     "85 d6 be 78 57 55 6d 33 7f 44 52 fe 42 d5 06 a8 "
     "01 03 80 8a fb 0d b2 fd 4a bf f6 af 41 49 f5 1b",
     "43 72 79 70 74 6f 67 72 61 70 68 69 63 20 46 6f "
     "72 75 6d 20 52 65 73 65 61 72 63 68 20 47 72 6f "
     "75 70",
     "a8 06 1d c1 30 51 36 c6 c2 2b 8b af 0c 01 27 a9"},
    {"RFC 8439, A.3, test 1",
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 2",
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "36 e5 f6 b5 c5 e0 60 70 f0 ef ca 96 22 7a 86 3e",
     "41 6e 79 20 73 75 62 6d 69 73 73 69 6f 6e 20 74 "
     "6f 20 74 68 65 20 49 45 54 46 20 69 6e 74 65 6e "
     "64 65 64 20 62 79 20 74 68 65 20 43 6f 6e 74 72 "
     "69 62 75 74 6f 72 20 66 6f 72 20 70 75 62 6c 69 "
     "63 61 74 69 6f 6e 20 61 73 20 61 6c 6c 20 6f 72 "
     "20 70 61 72 74 20 6f 66 20 61 6e 20 49 45 54 46 "
     "20 49 6e 74 65 72 6e 65 74 2d 44 72 61 66 74 20 "
     "6f 72 20 52 46 43 20 61 6e 64 20 61 6e 79 20 73 "
     "74 61 74 65 6d 65 6e 74 20 6d 61 64 65 20 77 69 "
     "74 68 69 6e 20 74 68 65 20 63 6f 6e 74 65 78 74 "
     "20 6f 66 20 61 6e 20 49 45 54 46 20 61 63 74 69 "
     "76 69 74 79 20 69 73 20 63 6f 6e 73 69 64 65 72 "
     "65 64 20 61 6e 20 22 49 45 54 46 20 43 6f 6e 74 "
     "72 69 62 75 74 69 6f 6e 22 2e 20 53 75 63 68 20 "
     "73 74 61 74 65 6d 65 6e 74 73 20 69 6e 63 6c 75 "
     "64 65 20 6f 72 61 6c 20 73 74 61 74 65 6d 65 6e "
     "74 73 20 69 6e 20 49 45 54 46 20 73 65 73 73 69 "
     "6f 6e 73 2c 20 61 73 20 77 65 6c 6c 20 61 73 20 "
     "77 72 69 74 74 65 6e 20 61 6e 64 20 65 6c 65 63 "
     "74 72 6f 6e 69 63 20 63 6f 6d 6d 75 6e 69 63 61 "
     "74 69 6f 6e 73 20 6d 61 64 65 20 61 74 20 61 6e "
     "79 20 74 69 6d 65 20 6f 72 20 70 6c 61 63 65 2c "
     "20 77 68 69 63 68 20 61 72 65 20 61 64 64 72 65 "
     "73 73 65 64 20 74 6f",
     "36 e5 f6 b5 c5 e0 60 70 f0 ef ca 96 22 7a 86 3e"},
    {"RFC 8439, A.3, test 3",
     "36 e5 f6 b5 c5 e0 60 70 f0 ef ca 96 22 7a 86 3e "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "41 6e 79 20 73 75 62 6d 69 73 73 69 6f 6e 20 74 "
     "6f 20 74 68 65 20 49 45 54 46 20 69 6e 74 65 6e "
     "64 65 64 20 62 79 20 74 68 65 20 43 6f 6e 74 72 "
     "69 62 75 74 6f 72 20 66 6f 72 20 70 75 62 6c 69 "
     "63 61 74 69 6f 6e 20 61 73 20 61 6c 6c 20 6f 72 "
     "20 70 61 72 74 20 6f 66 20 61 6e 20 49 45 54 46 "
     "20 49 6e 74 65 72 6e 65 74 2d 44 72 61 66 74 20 "
     "6f 72 20 52 46 43 20 61 6e 64 20 61 6e 79 20 73 "
     "74 61 74 65 6d 65 6e 74 20 6d 61 64 65 20 77 69 "
     "74 68 69 6e 20 74 68 65 20 63 6f 6e 74 65 78 74 "
     "20 6f 66 20 61 6e 20 49 45 54 46 20 61 63 74 69 "
     "76 69 74 79 20 69 73 20 63 6f 6e 73 69 64 65 72 "
     "65 64 20 61 6e 20 22 49 45 54 46 20 43 6f 6e 74 "
     "72 69 62 75 74 69 6f 6e 22 2e 20 53 75 63 68 20 "
     "73 74 61 74 65 6d 65 6e 74 73 20 69 6e 63 6c 75 "
     "64 65 20 6f 72 61 6c 20 73 74 61 74 65 6d 65 6e "
     "74 73 20 69 6e 20 49 45 54 46 20 73 65 73 73 69 "
     "6f 6e 73 2c 20 61 73 20 77 65 6c 6c 20 61 73 20 "
     "77 72 69 74 74 65 6e 20 61 6e 64 20 65 6c 65 63 "
     "74 72 6f 6e 69 63 20 63 6f 6d 6d 75 6e 69 63 61 "
     "74 69 6f 6e 73 20 6d 61 64 65 20 61 74 20 61 6e "
     "79 20 74 69 6d 65 20 6f 72 20 70 6c 61 63 65 2c "
     "20 77 68 69 63 68 20 61 72 65 20 61 64 64 72 65 "
     "73 73 65 64 20 74 6f",
     "f3 47 7e 7c d9 54 17 af 89 a6 b8 79 4c 31 0c f0"},
    {"RFC 8439, A.3, test 4",
     "1c 92 40 a5 eb 55 d3 8a f3 33 88 86 04 f6 b5 f0 "
     "47 39 17 c1 40 2b 80 09 9d ca 5c bc 20 70 75 c0",
     "27 54 77 61 73 20 62 72 69 6c 6c 69 67 2c 20 61 "
     "6e 64 20 74 68 65 20 73 6c 69 74 68 79 20 74 6f "
     "76 65 73 0a 44 69 64 20 67 79 72 65 20 61 6e 64 "
     "20 67 69 6d 62 6c 65 20 69 6e 20 74 68 65 20 77 "
     "61 62 65 3a 0a 41 6c 6c 20 6d 69 6d 73 79 20 77 "
     "65 72 65 20 74 68 65 20 62 6f 72 6f 67 6f 76 65 "
     "73 2c 0a 41 6e 64 20 74 68 65 20 6d 6f 6d 65 20 "
     "72 61 74 68 73 20 6f 75 74 67 72 61 62 65 2e",
     "45 41 66 9a 7e aa ee 61 e7 08 dc 7c bc c5 eb 62"},
    {"RFC 8439, A.3, test 5",
     "02 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff",
     "03 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 6",
     "02 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff",
     "02 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "03 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 7",
     "01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff "
     "f0 ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff "
     "11 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "05 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 8",
     "01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff "
     "fb fe fe fe fe fe fe fe fe fe fe fe fe fe fe fe "
     "01 01 01 01 01 01 01 01 01 01 01 01 01 01 01 01",
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 9",
     "02 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "fd ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff",
     "fa ff ff ff ff ff ff ff ff ff ff ff ff ff ff ff"},
    {"RFC 8439, A.3, test 10",
     "01 00 00 00 00 00 00 00 04 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "e3 35 94 d7 50 5e 43 b9 00 00 00 00 00 00 00 00 "
     "33 94 d7 50 5e 43 79 cd 01 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 "
     "01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "14 00 00 00 00 00 00 00 55 00 00 00 00 00 00 00"},
    {"RFC 8439, A.3, test 11",
     "01 00 00 00 00 00 00 00 04 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "e3 35 94 d7 50 5e 43 b9 00 00 00 00 00 00 00 00 "
     "33 94 d7 50 5e 43 79 cd 01 00 00 00 00 00 00 00 "
     "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "13 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"},
};

static void test_poly1305(void)
{
    for (size_t i = 0; i < sizeof POLY1305_EXAMPLES / sizeof POLY1305_EXAMPLES[0]; i++)
    {
        const struct poly1305_example *example = &POLY1305_EXAMPLES[i];
        struct hex_bytes key = from_hex(example->key);
        struct hex_bytes message = from_hex(example->message);
        uint8_t tag[POLY1305_TAG_SIZE];
        struct poly1305 mac;

        poly1305_begin(&mac, key.bytes);
        poly1305_add(&mac, span_of(&message));
        poly1305_finish(&mac, tag);
        CHECK_FOR(example->source, matches_hex(tag, example->tag));
    }
}

/* --- Both together ------------------------------------------------------ */

struct sealed_example
{
    const char *key;
    const char *nonce;
    const char *associated_data;
    const char *plaintext;
    const char *ciphertext;
    const char *tag;
};

static const struct sealed_example SECTION_2_8_2 = {
    .key = "80 81 82 83 84 85 86 87 88 89 8a 8b 8c 8d 8e 8f "
           "90 91 92 93 94 95 96 97 98 99 9a 9b 9c 9d 9e 9f",
    .nonce = "07 00 00 00 40 41 42 43 44 45 46 47",
    .associated_data = "50 51 52 53 c0 c1 c2 c3 c4 c5 c6 c7",
    .plaintext = "4c 61 64 69 65 73 20 61 6e 64 20 47 65 6e 74 6c "
                 "65 6d 65 6e 20 6f 66 20 74 68 65 20 63 6c 61 73 "
                 "73 20 6f 66 20 27 39 39 3a 20 49 66 20 49 20 63 "
                 "6f 75 6c 64 20 6f 66 66 65 72 20 79 6f 75 20 6f "
                 "6e 6c 79 20 6f 6e 65 20 74 69 70 20 66 6f 72 20 "
                 "74 68 65 20 66 75 74 75 72 65 2c 20 73 75 6e 73 "
                 "63 72 65 65 6e 20 77 6f 75 6c 64 20 62 65 20 69 "
                 "74 2e",
    .ciphertext = "d3 1a 8d 34 64 8e 60 db 7b 86 af bc 53 ef 7e c2 "
                  "a4 ad ed 51 29 6e 08 fe a9 e2 b5 a7 36 ee 62 d6 "
                  "3d be a4 5e 8c a9 67 12 82 fa fb 69 da 92 72 8b "
                  "1a 71 de 0a 9e 06 0b 29 05 d6 a5 b6 7e cd 3b 36 "
                  "92 dd bd 7f 2d 77 8b 8c 98 03 ae e3 28 09 1b 58 "
                  "fa b3 24 e4 fa d6 75 94 55 85 80 8b 48 31 d7 bc "
                  "3f f4 de f0 8e 4b 7a 9d e5 76 d2 65 86 ce c6 4b "
                  "61 16",
    .tag = "1a e1 0b 59 4f 09 e2 6a 7e 90 2e cb d0 60 06 91",
};

static const struct sealed_example APPENDIX_A_5 = {
    .key = "1c 92 40 a5 eb 55 d3 8a f3 33 88 86 04 f6 b5 f0 "
           "47 39 17 c1 40 2b 80 09 9d ca 5c bc 20 70 75 c0",
    .nonce = "00 00 00 00 01 02 03 04 05 06 07 08",
    .associated_data = "f3 33 88 86 00 00 00 00 00 00 4e 91",
    .plaintext = "49 6e 74 65 72 6e 65 74 2d 44 72 61 66 74 73 20 "
                 "61 72 65 20 64 72 61 66 74 20 64 6f 63 75 6d 65 "
                 "6e 74 73 20 76 61 6c 69 64 20 66 6f 72 20 61 20 "
                 "6d 61 78 69 6d 75 6d 20 6f 66 20 73 69 78 20 6d "
                 "6f 6e 74 68 73 20 61 6e 64 20 6d 61 79 20 62 65 "
                 "20 75 70 64 61 74 65 64 2c 20 72 65 70 6c 61 63 "
                 "65 64 2c 20 6f 72 20 6f 62 73 6f 6c 65 74 65 64 "
                 "20 62 79 20 6f 74 68 65 72 20 64 6f 63 75 6d 65 "
                 "6e 74 73 20 61 74 20 61 6e 79 20 74 69 6d 65 2e "
                 "20 49 74 20 69 73 20 69 6e 61 70 70 72 6f 70 72 "
                 "69 61 74 65 20 74 6f 20 75 73 65 20 49 6e 74 65 "
                 "72 6e 65 74 2d 44 72 61 66 74 73 20 61 73 20 72 "
                 "65 66 65 72 65 6e 63 65 20 6d 61 74 65 72 69 61 "
                 "6c 20 6f 72 20 74 6f 20 63 69 74 65 20 74 68 65 "
                 "6d 20 6f 74 68 65 72 20 74 68 61 6e 20 61 73 20 "
                 "2f e2 80 9c 77 6f 72 6b 20 69 6e 20 70 72 6f 67 "
                 "72 65 73 73 2e 2f e2 80 9d",
    .ciphertext = "64 a0 86 15 75 86 1a f4 60 f0 62 c7 9b e6 43 bd "
                  "5e 80 5c fd 34 5c f3 89 f1 08 67 0a c7 6c 8c b2 "
                  "4c 6c fc 18 75 5d 43 ee a0 9e e9 4e 38 2d 26 b0 "
                  "bd b7 b7 3c 32 1b 01 00 d4 f0 3b 7f 35 58 94 cf "
                  "33 2f 83 0e 71 0b 97 ce 98 c8 a8 4a bd 0b 94 81 "
                  "14 ad 17 6e 00 8d 33 bd 60 f9 82 b1 ff 37 c8 55 "
                  "97 97 a0 6e f4 f0 ef 61 c1 86 32 4e 2b 35 06 38 "
                  "36 06 90 7b 6a 7c 02 b0 f9 f6 15 7b 53 c8 67 e4 "
                  "b9 16 6c 76 7b 80 4d 46 a5 9b 52 16 cd e7 a4 e9 "
                  "90 40 c5 a4 04 33 22 5e e2 82 a1 b0 a0 6c 52 3e "
                  "af 45 34 d7 f8 3f a1 15 5b 00 47 71 8c bc 54 6a "
                  "0d 07 2b 04 b3 56 4e ea 1b 42 22 73 f5 48 27 1a "
                  "0b b2 31 60 53 fa 76 99 19 55 eb d6 31 59 43 4e "
                  "ce bb 4e 46 6d ae 5a 10 73 a6 72 76 27 09 7a 10 "
                  "49 e6 17 d9 1d 36 10 94 fa 68 f0 ff 77 98 71 30 "
                  "30 5b ea ba 2e da 04 df 99 7b 71 4d 6c 6f 2c 29 "
                  "a6 ad 5c b4 02 2b 02 70 9b",
    .tag = "ee ad 9d 67 89 0c bb 22 39 23 36 fe a1 85 1f 38",
};

static void test_sealed_example(const struct sealed_example *example)
{
    struct hex_bytes key = from_hex(example->key);
    struct hex_bytes nonce = from_hex(example->nonce);
    struct hex_bytes associated_data = from_hex(example->associated_data);
    struct hex_bytes plaintext = from_hex(example->plaintext);
    uint8_t buffer[HEX_MAX_BYTES];
    uint8_t tag[POLY1305_TAG_SIZE];

    CHECK(chacha20_poly1305_encrypt(key.bytes, nonce.bytes, span_of(&associated_data),
                                    span_of(&plaintext), buffer, tag));
    CHECK(matches_hex(buffer, example->ciphertext));
    CHECK(matches_hex(tag, example->tag));

    /* also decrypts in place */
    struct byte_span ciphertext = {buffer, plaintext.size};
    CHECK(chacha20_poly1305_decrypt(key.bytes, nonce.bytes, span_of(&associated_data),
                                    ciphertext, tag, buffer));
    CHECK(memcmp(buffer, plaintext.bytes, plaintext.size) == 0);
}

/* Flips every single bit in turn. Each must be noticed. */
static void check_every_change_is_noticed(struct hex_bytes *changed,
                                          const struct hex_bytes *key,
                                          const struct hex_bytes *nonce,
                                          const struct hex_bytes *associated_data,
                                          const struct hex_bytes *ciphertext,
                                          const struct hex_bytes *tag)
{
    uint8_t plaintext[HEX_MAX_BYTES] = {0};
    const uint8_t untouched[HEX_MAX_BYTES] = {0};

    for (size_t bit = 0; bit < changed->size * 8; bit++)
    {
        uint8_t mask = (uint8_t)(1 << bit % 8);
        changed->bytes[bit / 8] ^= mask;
        CHECK(!chacha20_poly1305_decrypt(key->bytes, nonce->bytes,
                                         span_of(associated_data), span_of(ciphertext),
                                         tag->bytes, plaintext));
        changed->bytes[bit / 8] ^= mask;
    }
    CHECK(memcmp(plaintext, untouched, sizeof plaintext) == 0);
}

static void test_changes_are_noticed(void)
{
    struct hex_bytes key = from_hex(SECTION_2_8_2.key);
    struct hex_bytes nonce = from_hex(SECTION_2_8_2.nonce);
    struct hex_bytes data = from_hex(SECTION_2_8_2.associated_data);
    struct hex_bytes ciphertext = from_hex(SECTION_2_8_2.ciphertext);
    struct hex_bytes tag = from_hex(SECTION_2_8_2.tag);
    struct hex_bytes *const parts[] = {&key, &nonce, &data, &ciphertext, &tag};

    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++)
    {
        check_every_change_is_noticed(parts[i], &key, &nonce, &data, &ciphertext, &tag);
    }
}

int main(void)
{
    test_chacha20_stream();
    test_chacha20_encryption();
    test_poly1305();
    test_sealed_example(&SECTION_2_8_2);
    test_sealed_example(&APPENDIX_A_5);
    test_changes_are_noticed();
    return report_checks("chacha20_poly1305");
}
