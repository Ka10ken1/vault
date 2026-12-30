/* The passwords in an open vault, and what belongs to them. */
#ifndef STORE_ENTRIES_H
#define STORE_ENTRIES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    ENTRY_TEXT_SIZE = 256 /* including the final NUL */
};

struct entry
{
    char title[ENTRY_TEXT_SIZE];
    char username[ENTRY_TEXT_SIZE];
    char password[ENTRY_TEXT_SIZE];
    char website[ENTRY_TEXT_SIZE];
    char notes[ENTRY_TEXT_SIZE];
    int64_t modified_at; /* seconds since 1970 */
};

/* Starts as {0}. Entries may be edited in place. */
struct entry_list
{
    struct entry *entries;
    size_t count;
    size_t capacity;
};

/* These add a copy. They return false if there is no memory for it. */
bool entry_list_add(struct entry_list *list, const struct entry *entry);
bool entry_list_insert(struct entry_list *list, size_t index, const struct entry *entry);

void entry_list_remove(struct entry_list *list, size_t index);

/* Wipes all entries from memory and leaves an empty list. */
void entry_list_free(struct entry_list *list);

#endif
