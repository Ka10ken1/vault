#include "store/backups.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "store/files.h"

static const char DIRECTORY_NAME[] = "backups";
static const char PREVIOUS_NAME[] = "previous.vault";
static const char DAILY_NAME[] = "vault-%Y-%m-%d.vault";

/* Must match every name made from DAILY_NAME and nothing else: those get deleted. */
static const char DAILY_PATTERN[] =
    "vault-[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9].vault";

/* --- Making backups ----------------------------------------------------- */

static bool open_backup_directory(int vault_directory, int *backups)
{
    if (mkdirat(vault_directory, DIRECTORY_NAME, 0700) < 0 && errno != EEXIST)
    {
        return false;
    }
    *backups =
        openat(vault_directory, DIRECTORY_NAME, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return *backups >= 0;
}

static int is_daily_backup(const struct dirent *file)
{
    return fnmatch(DAILY_PATTERN, file->d_name, 0) == 0;
}

/* Sorting by name also sorts by date. Failing here only leaves extra files. */
static void delete_old_backups(int backups)
{
    struct dirent **files;
    int count = scandirat(backups, ".", &files, is_daily_backup, alphasort);
    if (count < 0)
    {
        return;
    }
    for (int i = 0; i < count; i++)
    {
        if (i < count - BACKUP_DAYS_KEPT)
        {
            unlinkat(backups, files[i]->d_name, 0);
        }
        free(files[i]);
    }
    free(files);
}

static enum store_result make_daily_backup(int backups, struct byte_span vault_file,
                                           time_t now)
{
    char name[64];
    struct tm date;
    if (localtime_r(&now, &date) == NULL ||
        strftime(name, sizeof name, DAILY_NAME, &date) == 0)
    {
        return STORE_SYSTEM_ERROR;
    }

    bool already_made = faccessat(backups, name, F_OK, 0) == 0;
    if (already_made)
    {
        return STORE_OK;
    }
    enum store_result result = file_replace(backups, name, vault_file);
    if (result == STORE_OK)
    {
        delete_old_backups(backups);
    }
    return result;
}

enum store_result backup_make(int vault_directory, struct byte_span vault_file,
                              time_t now)
{
    int backups;
    if (!open_backup_directory(vault_directory, &backups))
    {
        return STORE_SYSTEM_ERROR;
    }
    enum store_result result = make_daily_backup(backups, vault_file, now);
    if (result == STORE_OK)
    {
        result = file_replace(backups, PREVIOUS_NAME, vault_file);
    }
    close(backups);
    return result;
}

/* --- Changing the password ---------------------------------------------- */

static int is_backup(const struct dirent *file)
{
    return is_daily_backup(file) || strcmp(file->d_name, PREVIOUS_NAME) == 0;
}

static enum store_result change_key(int backups, const char *name,
                                    const struct sealing_key *old_key,
                                    const struct sealing_key *new_key)
{
    struct secret_buffer sealed = {0};
    struct secret_buffer contents = {0};
    struct secret_buffer sealed_again = {0};

    enum store_result result = file_read(backups, name, &sealed);
    if (result == STORE_OK)
    {
        result = unseal(old_key, secret_buffer_span(&sealed), &contents);
    }
    if (result == STORE_OK)
    {
        result = seal(new_key, secret_buffer_span(&contents), &sealed_again);
    }
    if (result == STORE_OK)
    {
        result = file_replace(backups, name, secret_buffer_span(&sealed_again));
    }
    secret_buffer_free(&sealed);
    secret_buffer_free(&contents);
    secret_buffer_free(&sealed_again);
    return result;
}

enum store_result backups_change_key(int vault_directory,
                                     const struct sealing_key *old_key,
                                     const struct sealing_key *new_key)
{
    int backups;
    struct dirent **files;
    enum store_result result = STORE_OK;

    if (!open_backup_directory(vault_directory, &backups))
    {
        return STORE_OLD_BACKUPS_LEFT;
    }
    int count = scandirat(backups, ".", &files, is_backup, alphasort);
    if (count < 0)
    {
        close(backups);
        return STORE_OLD_BACKUPS_LEFT;
    }

    for (int i = 0; i < count; i++)
    {
        if (change_key(backups, files[i]->d_name, old_key, new_key) != STORE_OK)
        {
            result = STORE_OLD_BACKUPS_LEFT; /* go on with the others */
        }
        free(files[i]);
    }
    free(files);
    close(backups);
    return result;
}
