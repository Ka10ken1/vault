/*
 * Checks that timing cannot reveal secrets. Run with: make check-timing
 *
 * Code leaks through timing when a secret decides which way a branch goes, or
 * which memory is read. Two of Clang's tools can each find one of those, so this
 * file is built and run once with each:
 *
 *   DataFlowSanitizer   follows labeled data, and reports branches that use it
 *   MemorySanitizer     reports lookups that use unset memory, so we tell it that
 *                       our secrets are unset
 *
 * Argon2id is left out. It reads memory depending on the password by design, in
 * all but its first half pass (RFC 9106, 3.4.1.3).
 */
#include <sanitizer/common_interface_defs.h>
#include <stdio.h>

#include "crypto/blake2b.h"
#include "crypto/chacha20_poly1305.h"
#include "crypto/secret.h"

static int leaks_found;

#if __has_feature(dataflow_sanitizer)

#include <sanitizer/dfsan_interface.h>

static const char TOOL[] = "branches";

static void on_secret_branch(dfsan_label label, dfsan_origin origin)
{
    (void)label;
    (void)origin;
    if (leaks_found == 0)
    {
        fprintf(stderr, "a branch depends on a secret:\n");
        __sanitizer_print_stack_trace();
    }
    leaks_found++;
}

static void start_tool(void)
{
    dfsan_set_conditional_callback(on_secret_branch);
}

static void mark_secret(void *memory, size_t size)
{
    dfsan_set_label(1, memory, size);
}

static void mark_public(void *memory, size_t size)
{
    dfsan_set_label(0, memory, size);
}

#else

#include <sanitizer/msan_interface.h>

static const char TOOL[] = "lookups";

/* This tool ends the program itself when it finds something. */
static void start_tool(void)
{
}

static void mark_secret(void *memory, size_t size)
{
    __msan_allocated_memory(memory, size);
}

static void mark_public(void *memory, size_t size)
{
    __msan_unpoison(memory, size);
}

#endif

enum
{
    LONGEST_MESSAGE = 300
};

static void check_encryption(void)
{
    uint8_t key[CHACHA20_KEY_SIZE] = {1};
    uint8_t message[LONGEST_MESSAGE] = {2};
    const uint8_t nonce[CHACHA20_NONCE_SIZE] = {3};
    const uint8_t associated_data[20] = {4};
    uint8_t ciphertext[LONGEST_MESSAGE];
    uint8_t tag[POLY1305_TAG_SIZE];

    mark_secret(key, sizeof key);
    mark_secret(message, sizeof message);
    for (size_t size = 0; size <= LONGEST_MESSAGE; size++)
    {
        chacha20_poly1305_encrypt(
            key, nonce, (struct byte_span){associated_data, sizeof associated_data},
            (struct byte_span){message, size}, ciphertext, tag);
    }
}

static void check_hashing(void)
{
    uint8_t password[LONGEST_MESSAGE] = {5};
    uint8_t result[BLAKE2B_MAX_HASH_SIZE];
    struct blake2b hash;

    mark_secret(password, sizeof password);
    for (size_t size = 0; size <= LONGEST_MESSAGE; size++)
    {
        blake2b_begin(&hash, sizeof result);
        blake2b_add(&hash, (struct byte_span){password, size});
        blake2b_finish(&hash, result);
    }
}

static void check_comparing(void)
{
    uint8_t expected[POLY1305_TAG_SIZE] = {6};
    const uint8_t received[POLY1305_TAG_SIZE] = {7};

    mark_secret(expected, sizeof expected);
    bool are_equal = secret_equals(expected, received, sizeof expected);

    /* Only where they differ is secret, not whether they do. */
    mark_public(&are_equal, sizeof are_equal);
    if (are_equal)
    {
        fprintf(stderr, "the test data should differ\n");
        leaks_found++;
    }
}

int main(void)
{
    start_tool();
    check_encryption();
    check_hashing();
    check_comparing();
    printf("timing, %s: %s\n", TOOL, leaks_found == 0 ? "ok" : "FAILED");
    return leaks_found == 0 ? 0 : 1;
}
