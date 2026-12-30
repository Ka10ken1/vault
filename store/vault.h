/*
 * The vault: everything the application needs to keep passwords in a file.
 *
 *   vault_create() or vault_open()
 *   vault_add_entry(), vault_change_entry(), vault_remove_entry()
 *   vault_change_password()
 *   vault_close()
 */
#ifndef STORE_VAULT_H
#define STORE_VAULT_H

#include <stdbool.h>
#include <stddef.h>

#include "crypto/argon2id.h"
#include "crypto/bytes.h"
#include "store/entries.h"
#include "store/result.h"
#include "store/sealing.h"

/* Takes about a second. The file remembers it, so changing it is safe. */
static const struct argon2id_cost VAULT_COST = {
    .memory_kib = 512 * 1024,
    .passes = 3,
    .lanes = 1,
};

struct vault
{
    struct entry_list entries;

    int directory; /* open and locked */
    struct sealing_key key;
};

/* The value of a vault that is not open. 0 would be a real file: standard input. */
static const struct vault VAULT_CLOSED = {.directory = -1};

/* Usually ~/.local/share/vault. Returns false if the path is too long or unknown. */
bool vault_default_directory(char *path, size_t path_size);
bool vault_exists(const char *directory);

/* Makes and saves an empty vault. Never replaces an existing one. */
enum store_result vault_create(struct vault *vault, const char *directory,
                               struct byte_span password, struct argon2id_cost cost);
enum store_result vault_open(struct vault *vault, const char *directory,
                             struct byte_span password);

/*
 * These change the entries and save the vault. If saving fails, they undo the change,
 * so that the user never sees a change that was not saved.
 */
enum store_result vault_add_entry(struct vault *vault, const struct entry *entry);
enum store_result vault_change_entry(struct vault *vault, size_t index,
                                     const struct entry *entry);
enum store_result vault_remove_entry(struct vault *vault, size_t index);

/*
 * Takes as long as opening. The backups get the new password too, because an old one that
 * someone knows should be of no use to them. STORE_OLD_BACKUPS_LEFT means that this
 * failed for some of them, but the vault itself has the new password.
 */
enum store_result vault_change_password(struct vault *vault, struct byte_span password,
                                        struct argon2id_cost cost);

/* First makes a backup. If saving fails, the file keeps its old contents. */
enum store_result vault_save(struct vault *vault);

/* Wipes the entries and the key from memory. Does not save. Closing twice is fine. */
void vault_close(struct vault *vault);

#endif
