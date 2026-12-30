#include "store/vault.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "crypto/secret.h"
#include "store/backups.h"
#include "store/entry_format.h"
#include "store/files.h"

static const char FILE_NAME[] = "vault.vault";

/* --- Where it is -------------------------------------------------------- */

bool vault_default_directory(char *path, size_t path_size)
{
    const char *data_home = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int length;

    if (data_home != NULL && data_home[0] == '/')
    {
        length = snprintf(path, path_size, "%s/vault", data_home);
    }
    else if (home != NULL && home[0] == '/')
    {
        length = snprintf(path, path_size, "%s/.local/share/vault", home);
    }
    else
    {
        return false;
    }
    return length > 0 && (size_t)length < path_size;
}

bool vault_exists(const char *directory)
{
    char path[PATH_MAX];
    struct stat information;
    int length = snprintf(path, sizeof path, "%s/%s", directory, FILE_NAME);

    return length > 0 && (size_t)length < sizeof path && stat(path, &information) == 0;
}

/* --- Saving ------------------------------------------------------------- */

static enum store_result seal_entries(const struct vault *vault,
                                      struct secret_buffer *sealed)
{
    struct secret_buffer contents;
    enum store_result result = entries_to_bytes(&vault->entries, &contents);
    if (result != STORE_OK)
    {
        return result;
    }
    result = seal(&vault->key, secret_buffer_span(&contents), sealed);
    secret_buffer_free(&contents);
    return result;
}

static enum store_result back_up_current_file(int directory)
{
    struct secret_buffer current;
    enum store_result result = file_read(directory, FILE_NAME, &current);
    if (result == STORE_NOT_FOUND)
    {
        return STORE_OK; /* a new vault has nothing to back up */
    }
    if (result != STORE_OK)
    {
        return result;
    }
    result = backup_make(directory, secret_buffer_span(&current), time(NULL));
    secret_buffer_free(&current);
    return result;
}

enum store_result vault_save(struct vault *vault)
{
    struct secret_buffer sealed;
    enum store_result result = seal_entries(vault, &sealed);
    if (result != STORE_OK)
    {
        return result;
    }

    result = back_up_current_file(vault->directory);
    if (result == STORE_OK)
    {
        result = file_replace(vault->directory, FILE_NAME, secret_buffer_span(&sealed));
    }
    secret_buffer_free(&sealed);
    return result;
}

/* --- Changing entries --------------------------------------------------- */

enum store_result vault_add_entry(struct vault *vault, const struct entry *entry)
{
    if (!entry_list_add(&vault->entries, entry))
    {
        return STORE_OUT_OF_MEMORY;
    }
    enum store_result result = vault_save(vault);
    if (result != STORE_OK)
    {
        entry_list_remove(&vault->entries, vault->entries.count - 1);
    }
    return result;
}

/* A copy to undo with. Not a plain variable, because it holds a password. */
static struct entry *copy_entry(const struct entry *entry)
{
    struct entry *copy = secret_allocate(sizeof *copy);
    if (copy != NULL)
    {
        *copy = *entry;
    }
    return copy;
}

enum store_result vault_change_entry(struct vault *vault, size_t index,
                                     const struct entry *entry)
{
    struct entry *changed = &vault->entries.entries[index];
    struct entry *before = copy_entry(changed);
    if (before == NULL)
    {
        return STORE_OUT_OF_MEMORY;
    }

    *changed = *entry;
    enum store_result result = vault_save(vault);
    if (result != STORE_OK)
    {
        *changed = *before;
    }
    secret_free(before, sizeof *before);
    return result;
}

enum store_result vault_remove_entry(struct vault *vault, size_t index)
{
    struct entry *removed = copy_entry(&vault->entries.entries[index]);
    if (removed == NULL)
    {
        return STORE_OUT_OF_MEMORY;
    }

    entry_list_remove(&vault->entries, index);
    enum store_result result = vault_save(vault);
    if (result != STORE_OK)
    {
        /* This cannot fail: there is room for as many entries as before. */
        entry_list_insert(&vault->entries, index, removed);
    }
    secret_free(removed, sizeof *removed);
    return result;
}

/* --- Changing the master password --------------------------------------- */

enum store_result vault_change_password(struct vault *vault, struct byte_span password,
                                        struct argon2id_cost cost)
{
    struct sealing_key *old_key = secret_allocate(sizeof *old_key);
    if (old_key == NULL)
    {
        return STORE_OUT_OF_MEMORY;
    }
    *old_key = vault->key;

    enum store_result result = sealing_key_create(&vault->key, password, cost);
    if (result == STORE_OK)
    {
        result = vault_save(vault);
    }
    if (result == STORE_OK)
    {
        result = backups_change_key(vault->directory, old_key, &vault->key);
    }
    else
    {
        vault->key = *old_key;
    }
    secret_free(old_key, sizeof *old_key);
    return result;
}

/* --- Creating, opening and closing -------------------------------------- */

static enum store_result fill_new_vault(struct vault *vault, const char *directory,
                                        struct byte_span password,
                                        struct argon2id_cost cost)
{
    /* Check only now that it is locked, so that nobody can create one meanwhile. */
    if (vault_exists(directory))
    {
        return STORE_ALREADY_EXISTS;
    }
    enum store_result result = sealing_key_create(&vault->key, password, cost);
    return result == STORE_OK ? vault_save(vault) : result;
}

enum store_result vault_create(struct vault *vault, const char *directory,
                               struct byte_span password, struct argon2id_cost cost)
{
    *vault = VAULT_CLOSED;
    enum store_result result = directory_create(directory);
    if (result == STORE_OK)
    {
        result = directory_open_and_lock(directory, &vault->directory);
    }
    if (result != STORE_OK)
    {
        return result;
    }

    result = fill_new_vault(vault, directory, password, cost);
    if (result != STORE_OK)
    {
        vault_close(vault);
    }
    return result;
}

static enum store_result load_entries(struct vault *vault, struct byte_span password)
{
    struct secret_buffer sealed;
    struct secret_buffer contents = {0};

    enum store_result result = file_read(vault->directory, FILE_NAME, &sealed);
    if (result != STORE_OK)
    {
        return result;
    }
    struct byte_span sealed_bytes = secret_buffer_span(&sealed);

    result = sealing_key_recreate(&vault->key, password, sealed_bytes);
    if (result == STORE_OK)
    {
        result = unseal(&vault->key, sealed_bytes, &contents);
    }
    if (result == STORE_OK)
    {
        result = entries_from_bytes(secret_buffer_span(&contents), &vault->entries);
    }
    secret_buffer_free(&contents);
    secret_buffer_free(&sealed);
    return result;
}

enum store_result vault_open(struct vault *vault, const char *directory,
                             struct byte_span password)
{
    *vault = VAULT_CLOSED;
    enum store_result result = directory_open_and_lock(directory, &vault->directory);
    if (result != STORE_OK)
    {
        return result;
    }

    result = load_entries(vault, password);
    if (result != STORE_OK)
    {
        vault_close(vault);
    }
    return result;
}

void vault_close(struct vault *vault)
{
    entry_list_free(&vault->entries);
    if (vault->directory >= 0)
    {
        close(vault->directory); /* also unlocks it */
    }
    secret_wipe(vault, sizeof *vault);
    *vault = VAULT_CLOSED;
}
