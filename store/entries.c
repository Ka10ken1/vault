#include "store/entries.h"

#include <string.h>

#include "crypto/secret.h"

enum
{
    FIRST_CAPACITY = 16
};

/* Unlike realloc, this leaves no copy of the passwords behind. */
static bool grow(struct entry_list *list)
{
    size_t capacity = list->capacity == 0 ? FIRST_CAPACITY : 2 * list->capacity;
    struct entry *entries = secret_allocate(capacity * sizeof *entries);
    if (entries == NULL)
    {
        return false;
    }

    if (list->count > 0)
    {
        memcpy(entries, list->entries, list->count * sizeof *entries);
    }
    secret_free(list->entries, list->capacity * sizeof *entries);
    list->entries = entries;
    list->capacity = capacity;
    return true;
}

bool entry_list_add(struct entry_list *list, const struct entry *entry)
{
    return entry_list_insert(list, list->count, entry);
}

bool entry_list_insert(struct entry_list *list, size_t index, const struct entry *entry)
{
    if (list->count == list->capacity && !grow(list))
    {
        return false;
    }
    struct entry *inserted = &list->entries[index];
    memmove(inserted + 1, inserted, (list->count - index) * sizeof *inserted);
    *inserted = *entry;
    list->count++;
    return true;
}

void entry_list_remove(struct entry_list *list, size_t index)
{
    size_t entries_after = list->count - index - 1;
    struct entry *removed = &list->entries[index];

    memmove(removed, removed + 1, entries_after * sizeof *removed);
    list->count--;
    secret_wipe(&list->entries[list->count], sizeof *removed);
}

void entry_list_free(struct entry_list *list)
{
    secret_free(list->entries, list->capacity * sizeof *list->entries);
    *list = (struct entry_list){0};
}
