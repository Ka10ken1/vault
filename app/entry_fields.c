#include "app/entry_fields.h"

#include <stddef.h>
#include <string.h>

#include "crypto/secret.h"

static const struct
{
    const char *label;
    size_t position; /* within struct entry */
} FIELDS[FIELD_COUNT] = {
    [FIELD_TITLE] = {"Title", offsetof(struct entry, title)},
    [FIELD_USERNAME] = {"Username", offsetof(struct entry, username)},
    [FIELD_PASSWORD] = {"Password", offsetof(struct entry, password)},
    [FIELD_WEBSITE] = {"Website", offsetof(struct entry, website)},
    [FIELD_NOTES] = {"Notes", offsetof(struct entry, notes)},
};

const char *entry_field_label(enum entry_field field)
{
    return FIELDS[field].label;
}

const char *entry_field_text(const struct entry *entry, enum entry_field field)
{
    return (const char *)entry + FIELDS[field].position;
}

void entry_field_set_text(struct entry *entry, enum entry_field field, const char *text)
{
    char *old_text = (char *)entry + FIELDS[field].position;
    secret_wipe(old_text, ENTRY_TEXT_SIZE);
    memcpy(old_text, text, strnlen(text, ENTRY_TEXT_SIZE - 1));
}
