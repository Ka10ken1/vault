#include <string.h>

#include "store/entry_format.h"
#include "tests/check.h"

static struct entry example(int number)
{
    struct entry entry = {.modified_at = 1700000000 + number};
    snprintf(entry.title, sizeof entry.title, "Site %d", number);
    snprintf(entry.username, sizeof entry.username, "user%d@example.com", number);
    snprintf(entry.password, sizeof entry.password, "p4ss\xC3\xA9%d", number);
    snprintf(entry.notes, sizeof entry.notes, "line one\nline two");
    return entry; /* the website stays empty */
}

static struct entry_list example_list(int count)
{
    struct entry_list list = {0};
    for (int i = 0; i < count; i++)
    {
        struct entry entry = example(i);
        CHECK(entry_list_add(&list, &entry));
    }
    return list;
}

static bool lists_are_equal(const struct entry_list *a, const struct entry_list *b)
{
    return a->count == b->count &&
           (a->count == 0 ||
            memcmp(a->entries, b->entries, a->count * sizeof *a->entries) == 0);
}

static void test_entries_survive(void)
{
    const int counts[] = {0, 1, 16, 17, 100};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++)
    {
        struct entry_list list = example_list(counts[i]);
        struct entry_list read_back;
        struct secret_buffer bytes;

        CHECK(entries_to_bytes(&list, &bytes) == STORE_OK);
        CHECK(entries_from_bytes(secret_buffer_span(&bytes), &read_back) == STORE_OK);
        CHECK(lists_are_equal(&list, &read_back));

        secret_buffer_free(&bytes);
        entry_list_free(&read_back);
        entry_list_free(&list);
    }
}

static void test_longest_texts_survive(void)
{
    struct entry entry = {.modified_at = INT64_MIN};
    memset(entry.title, 't', sizeof entry.title - 1);
    memset(entry.password, 0xff, sizeof entry.password - 1);
    memset(entry.notes, 'n', sizeof entry.notes - 1);

    struct entry_list list = {0};
    struct entry_list read_back;
    struct secret_buffer bytes;
    entry_list_add(&list, &entry);
    CHECK(entries_to_bytes(&list, &bytes) == STORE_OK);
    CHECK(entries_from_bytes(secret_buffer_span(&bytes), &read_back) == STORE_OK);
    CHECK(lists_are_equal(&list, &read_back));

    secret_buffer_free(&bytes);
    entry_list_free(&read_back);
    entry_list_free(&list);
}

static void test_growing_keeps_all_entries(void)
{
    struct entry_list list = example_list(100);
    for (int i = 0; i < 100; i++)
    {
        struct entry expected = example(i);
        CHECK(memcmp(&list.entries[i], &expected, sizeof expected) == 0);
    }
    entry_list_free(&list);
}

static void test_removing(void)
{
    struct entry_list list = example_list(3);
    const struct entry nothing = {0};

    entry_list_remove(&list, 1);
    CHECK(list.count == 2);
    CHECK(strcmp(list.entries[0].title, "Site 0") == 0);
    CHECK(strcmp(list.entries[1].title, "Site 2") == 0);
    CHECK(memcmp(&list.entries[2], &nothing, sizeof nothing) == 0);

    entry_list_remove(&list, 1);
    entry_list_remove(&list, 0);
    CHECK(list.count == 0);
    entry_list_free(&list);
}

static bool is_damaged(const uint8_t *bytes, size_t size)
{
    struct entry_list list;
    enum store_result result = entries_from_bytes((struct byte_span){bytes, size}, &list);
    return result == STORE_DAMAGED && list.entries == NULL;
}

static void test_damaged_bytes_are_refused(void)
{
    struct entry_list list = example_list(2);
    struct secret_buffer bytes;
    CHECK(entries_to_bytes(&list, &bytes) == STORE_OK);

    for (size_t size = 0; size < bytes.size; size++)
    {
        CHECK(is_damaged(bytes.bytes, size));
    }

    struct secret_buffer longer;
    CHECK(secret_buffer_allocate(&longer, bytes.size + 1));
    memcpy(longer.bytes, bytes.bytes, bytes.size);
    CHECK(is_damaged(longer.bytes, longer.size));

    const size_t first_text = 8;
    bytes.bytes[first_text] = 0; /* a NUL inside a text */
    CHECK(is_damaged(bytes.bytes, bytes.size));

    const uint8_t many_entries[] = {0xff, 0xff, 0xff, 0xff};
    const uint8_t long_text[] = {1, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 'a'};
    CHECK(is_damaged(many_entries, sizeof many_entries));
    CHECK(is_damaged(long_text, sizeof long_text));

    secret_buffer_free(&longer);
    secret_buffer_free(&bytes);
    entry_list_free(&list);
}

/* One entry whose title has the given length, and whose other texts are empty. */
static bool title_length_is_accepted(uint32_t title_length)
{
    enum
    {
        NUMBERS_SIZE = 6 * 4, /* the entry count and five text lengths */
        TIME_SIZE = 8
    };
    struct secret_buffer bytes;
    struct entry_list list;
    CHECK(secret_buffer_allocate(&bytes, NUMBERS_SIZE + title_length + TIME_SIZE));
    store_little_endian_32(bytes.bytes, 1);
    store_little_endian_32(bytes.bytes + 4, title_length);
    memset(bytes.bytes + 8, 't', title_length);

    enum store_result result = entries_from_bytes(secret_buffer_span(&bytes), &list);
    secret_buffer_free(&bytes);
    entry_list_free(&list);
    return result == STORE_OK;
}

static void test_too_long_text_is_refused(void)
{
    CHECK(title_length_is_accepted(ENTRY_TEXT_SIZE - 1));
    CHECK(!title_length_is_accepted(ENTRY_TEXT_SIZE));
}

int main(void)
{
    test_growing_keeps_all_entries();
    test_too_long_text_is_refused();
    test_entries_survive();
    test_longest_texts_survive();
    test_removing();
    test_damaged_bytes_are_refused();
    return report_checks("entry_format");
}
