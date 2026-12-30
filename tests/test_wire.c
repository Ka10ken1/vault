#include <string.h>

#include "tests/check.h"
#include "ui/wayland/wire.h"

static struct wire_reader read_arguments_of(const struct wire_message *message)
{
    return (struct wire_reader){
        .words = message->words + WIRE_HEADER_WORDS,
        .word_count = message->word_count - WIRE_HEADER_WORDS,
    };
}

static void test_what_is_written_can_be_read(void)
{
    struct wire_message message;
    wire_message_begin(&message, 7, 3);
    wire_put_uint(&message, 42);
    wire_put_int(&message, -5);
    wire_put_string(&message, "vault");
    wire_put_uint(&message, 99);

    /* header 8, numbers 3 * 4, string 4 + "vault\0" padded to 8 */
    CHECK(wire_message_finish(&message) == 32);

    struct wire_header header;
    CHECK(wire_read_header(message.words, &header));
    CHECK(header.object == 7);
    CHECK(header.opcode == 3);
    CHECK(header.byte_count == 32);

    struct wire_reader reader = read_arguments_of(&message);
    CHECK(wire_read_uint(&reader) == 42);
    CHECK(wire_read_int(&reader) == -5);
    CHECK(strcmp(wire_read_string(&reader), "vault") == 0);
    CHECK(wire_read_uint(&reader) == 99);
    CHECK(!reader.malformed);
}

static void test_too_long_message_is_refused(void)
{
    char text[WIRE_MAX_MESSAGE_BYTES + 1];
    memset(text, 'a', sizeof text - 1);
    text[sizeof text - 1] = '\0';

    struct wire_message message;
    wire_message_begin(&message, 1, 0);
    wire_put_string(&message, text);
    CHECK(wire_message_finish(&message) == 0);
}

static void test_reading_past_the_end_is_malformed(void)
{
    const uint32_t words[] = {1};
    struct wire_reader reader = {.words = words, .word_count = 1};

    wire_read_uint(&reader);
    CHECK(!reader.malformed);
    CHECK(wire_read_uint(&reader) == 0);
    CHECK(reader.malformed);
}

static void test_broken_strings_are_malformed(void)
{
    const uint32_t longer_than_message[] = {100, 0};
    const uint32_t huge[] = {UINT32_MAX, 0};
    const uint32_t without_final_nul[] = {4, 0x61616161};
    const uint32_t *const broken[] = {longer_than_message, huge, without_final_nul};

    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; i++)
    {
        struct wire_reader reader = {.words = broken[i], .word_count = 2};
        CHECK(strcmp(wire_read_string(&reader), "") == 0);
        CHECK(reader.malformed);
    }
}

static void test_arrays(void)
{
    const uint32_t words[] = {8, 1, 4, 77};
    struct wire_reader reader = {.words = words, .word_count = 4};
    size_t count;

    const uint32_t *values = wire_read_uint_array(&reader, &count);
    CHECK(count == 2);
    CHECK(values[0] == 1 && values[1] == 4);
    CHECK(wire_read_uint(&reader) == 77);
    CHECK(!reader.malformed);
}

static void test_bad_headers_are_refused(void)
{
    const uint32_t too_small[] = {1, 4u << 16};
    const uint32_t unaligned[] = {1, 10u << 16};
    const uint32_t too_big[] = {1, 8192u << 16};
    struct wire_header header;

    CHECK(!wire_read_header(too_small, &header));
    CHECK(!wire_read_header(unaligned, &header));
    CHECK(!wire_read_header(too_big, &header));
}

int main(void)
{
    test_what_is_written_can_be_read();
    test_too_long_message_is_refused();
    test_reading_past_the_end_is_malformed();
    test_broken_strings_are_malformed();
    test_arrays();
    test_bad_headers_are_refused();
    return report_checks("wire");
}
