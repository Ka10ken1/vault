#include <stdio.h>
#include <string.h>

#include "app/search.h"
#include "tests/check.h"

static struct entry_list list;

static void add(const char *title, const char *username, const char *website)
{
    struct entry entry = {0};
    snprintf(entry.title, sizeof entry.title, "%s", title);
    snprintf(entry.username, sizeof entry.username, "%s", username);
    snprintf(entry.website, sizeof entry.website, "%s", website);
    snprintf(entry.password, sizeof entry.password, "hunter2");
    CHECK(entry_list_add(&list, &entry));
}

/* `expected` has one digit for each entry that should be found, in order. */
static bool finds(const char *text, const char *expected)
{
    struct search_results results = {0};
    char found[16] = "";
    CHECK(search_entries(&results, &list, text));
    for (size_t i = 0; i < results.count && i < sizeof found - 1; i++)
    {
        found[i] = (char)('0' + results.entries[i]);
    }
    search_results_free(&results);
    return strcmp(found, expected) == 0;
}

int main(void)
{
    CHECK(finds("", ""));
    CHECK(finds("mail", ""));

    add("mail", "anna", "https://mail.example");
    add("Bank", "anna@mail.example", "");
    add("GitHub", "octo", "https://github.com");
    add("Mail", "bob", "");
    add("apple", "bob", "https://apple.com");

    CHECK(finds("", "41203")); /* sorted, whatever the capitals */
    CHECK(finds("MAIL", "103"));
    CHECK(finds("bob", "43"));
    CHECK(finds(".com", "42"));
    CHECK(finds("git", "2"));
    CHECK(finds("nothing", ""));
    CHECK(finds("hunter2", "")); /* passwords are not searched */

    entry_list_free(&list);
    return report_checks("search");
}
