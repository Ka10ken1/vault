#include "app/search.h"

#include <stdlib.h>
#include <string.h>

static bool matches(const struct entry *entry, const char *text)
{
    return strcasestr(entry->title, text) != NULL ||
           strcasestr(entry->username, text) != NULL ||
           strcasestr(entry->website, text) != NULL;
}

/* Entries with the same title stay in the order in which they were added. */
static int compare_titles(const void *a, const void *b, void *entry_list)
{
    const struct entry_list *list = entry_list;
    size_t first = *(const size_t *)a;
    size_t second = *(const size_t *)b;

    int order = strcasecmp(list->entries[first].title, list->entries[second].title);
    if (order != 0)
    {
        return order;
    }
    return (first > second) - (first < second);
}

bool search_entries(struct search_results *results, const struct entry_list *list,
                    const char *text)
{
    search_results_free(results);
    if (list->count == 0)
    {
        return true;
    }
    results->entries = calloc(list->count, sizeof *results->entries);
    if (results->entries == NULL)
    {
        return false;
    }

    for (size_t i = 0; i < list->count; i++)
    {
        if (matches(&list->entries[i], text))
        {
            results->entries[results->count++] = i;
        }
    }
    qsort_r(results->entries, results->count, sizeof *results->entries, compare_titles,
            (void *)list);
    return true;
}

void search_results_free(struct search_results *results)
{
    free(results->entries);
    *results = (struct search_results){0};
}
