/* Finds entries by what the user types, and sorts them by title. */
#ifndef APP_SEARCH_H
#define APP_SEARCH_H

#include <stdbool.h>
#include <stddef.h>

#include "store/entries.h"

/* Starts as {0}. */
struct search_results
{
    size_t *entries; /* positions in the entry list */
    size_t count;
};

/*
 * Finds the entries whose title, username or website contains the text, in capitals or
 * not. An empty text finds all. Returns false if there is no memory for the results.
 */
bool search_entries(struct search_results *results, const struct entry_list *list,
                    const char *text);
void search_results_free(struct search_results *results);

#endif
