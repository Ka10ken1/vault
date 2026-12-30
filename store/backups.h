/*
 * Copies of older versions of the vault file, in the directory "backups" beside it:
 *
 *   previous.vault             the version before the last save
 *   vault-2026-12-30.vault     the version before the first save of that day
 *
 * The newest 30 days with a save are kept. The copies are encrypted like the vault, and
 * get a new password together with it.
 */
#ifndef STORE_BACKUPS_H
#define STORE_BACKUPS_H

#include <time.h>

#include "crypto/bytes.h"
#include "store/result.h"
#include "store/sealing.h"

enum
{
    BACKUP_DAYS_KEPT = 30
};

/* Call before replacing the vault file, with what it contains now. */
enum store_result backup_make(int vault_directory, struct byte_span vault_file,
                              time_t now);

/*
 * Makes the backups open with the new key instead of the old one. Each is replaced
 * safely, like the vault itself. Returns STORE_OLD_BACKUPS_LEFT if any could not be.
 */
enum store_result backups_change_key(int vault_directory,
                                     const struct sealing_key *old_key,
                                     const struct sealing_key *new_key);

#endif
