#include "store/entry_format.h"

#include <string.h>

enum
{
    NUMBER_SIZE = 4,
    TIME_SIZE = 8
};

/* The texts of an entry, in the order they have in the file. */
static const struct
{
    size_t offset;
    size_t size; /* including the final NUL */
} TEXTS[] = {
    {offsetof(struct entry, title), ENTRY_TEXT_SIZE},
    {offsetof(struct entry, username), ENTRY_TEXT_SIZE},
    {offsetof(struct entry, password), ENTRY_TEXT_SIZE},
    {offsetof(struct entry, website), ENTRY_TEXT_SIZE},
    {offsetof(struct entry, notes), ENTRY_TEXT_SIZE},
};

enum
{
    TEXT_COUNT = sizeof TEXTS / sizeof TEXTS[0]
};

/* --- Writing ------------------------------------------------------------ */

static size_t text_length(const struct entry *entry, int text)
{
    const char *start = (const char *)entry + TEXTS[text].offset;
    return strnlen(start, TEXTS[text].size - 1);
}

static size_t size_in_file(const struct entry *entry)
{
    size_t size = TIME_SIZE;
    for (int text = 0; text < TEXT_COUNT; text++)
    {
        size += NUMBER_SIZE + text_length(entry, text);
    }
    return size;
}

static uint8_t *write_entry(uint8_t *next, const struct entry *entry)
{
    for (int text = 0; text < TEXT_COUNT; text++)
    {
        size_t length = text_length(entry, text);
        store_little_endian_32(next, (uint32_t)length);
        memcpy(next + NUMBER_SIZE, (const char *)entry + TEXTS[text].offset, length);
        next += NUMBER_SIZE + length;
    }
    store_little_endian_64(next, (uint64_t)entry->modified_at);
    return next + TIME_SIZE;
}

enum store_result entries_to_bytes(const struct entry_list *list,
                                   struct secret_buffer *bytes)
{
    size_t total_size = NUMBER_SIZE;
    for (size_t i = 0; i < list->count; i++)
    {
        total_size += size_in_file(&list->entries[i]);
    }
    if (!secret_buffer_allocate(bytes, total_size))
    {
        return STORE_OUT_OF_MEMORY;
    }

    store_little_endian_32(bytes->bytes, (uint32_t)list->count);
    uint8_t *next = bytes->bytes + NUMBER_SIZE;
    for (size_t i = 0; i < list->count; i++)
    {
        next = write_entry(next, &list->entries[i]);
    }
    return STORE_OK;
}

/* --- Reading ------------------------------------------------------------ */

/* Gives the next `size` bytes, or NULL if there are not that many. */
static const uint8_t *take(struct byte_span *rest, size_t size)
{
    if (size > rest->size)
    {
        return NULL;
    }
    const uint8_t *taken = rest->bytes;
    rest->bytes += size;
    rest->size -= size;
    return taken;
}

static bool read_text(struct byte_span *rest, char *destination, size_t destination_size)
{
    const uint8_t *length_bytes = take(rest, NUMBER_SIZE);
    if (length_bytes == NULL)
    {
        return false;
    }
    uint32_t length = load_little_endian_32(length_bytes);
    if (length >= destination_size)
    {
        return false;
    }
    const uint8_t *text = take(rest, length);
    if (text == NULL || memchr(text, '\0', length) != NULL)
    {
        return false;
    }
    memcpy(destination, text, length);
    destination[length] = '\0';
    return true;
}

static bool read_entry(struct byte_span *rest, struct entry *entry)
{
    for (int text = 0; text < TEXT_COUNT; text++)
    {
        char *destination = (char *)entry + TEXTS[text].offset;
        if (!read_text(rest, destination, TEXTS[text].size))
        {
            return false;
        }
    }
    const uint8_t *time_bytes = take(rest, TIME_SIZE);
    if (time_bytes == NULL)
    {
        return false;
    }
    entry->modified_at = (int64_t)load_little_endian_64(time_bytes);
    return true;
}

static enum store_result read_all(struct byte_span rest, struct entry_list *list)
{
    const uint8_t *count_bytes = take(&rest, NUMBER_SIZE);
    if (count_bytes == NULL)
    {
        return STORE_DAMAGED;
    }

    enum store_result result = STORE_OK;
    struct entry entry = {0};
    uint32_t count = load_little_endian_32(count_bytes);
    for (uint32_t i = 0; i < count && result == STORE_OK; i++)
    {
        if (!read_entry(&rest, &entry))
        {
            result = STORE_DAMAGED;
        }
        else if (!entry_list_add(list, &entry))
        {
            result = STORE_OUT_OF_MEMORY;
        }
        secret_wipe(&entry, sizeof entry);
    }
    if (result == STORE_OK && rest.size > 0)
    {
        return STORE_DAMAGED;
    }
    return result;
}

enum store_result entries_from_bytes(struct byte_span bytes, struct entry_list *list)
{
    *list = (struct entry_list){0};
    enum store_result result = read_all(bytes, list);
    if (result != STORE_OK)
    {
        entry_list_free(list);
    }
    return result;
}
