/* The texts of an entry by number, for code that treats them all alike. */
#ifndef APP_ENTRY_FIELDS_H
#define APP_ENTRY_FIELDS_H

#include "store/entries.h"

/* In the order in which the user sees them. */
enum entry_field
{
    FIELD_TITLE,
    FIELD_USERNAME,
    FIELD_PASSWORD,
    FIELD_WEBSITE,
    FIELD_NOTES,
    FIELD_COUNT
};

const char *entry_field_label(enum entry_field field);
const char *entry_field_text(const struct entry *entry, enum entry_field field);

/* Leaves nothing of the old text behind. */
void entry_field_set_text(struct entry *entry, enum entry_field field, const char *text);

#endif
