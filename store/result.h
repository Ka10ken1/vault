/* What can happen when working with the vault. */
#ifndef STORE_RESULT_H
#define STORE_RESULT_H

enum store_result
{
    STORE_OK,
    STORE_NOT_FOUND,
    STORE_ALREADY_EXISTS,
    STORE_IN_USE,
    STORE_WRONG_PASSWORD,
    STORE_DAMAGED,
    STORE_TOO_NEW,
    STORE_OLD_BACKUPS_LEFT, /* see vault_change_password() */
    STORE_OUT_OF_MEMORY,
    STORE_SYSTEM_ERROR /* reading, writing or random numbers failed */
};

/* A short explanation for the user. */
const char *store_result_text(enum store_result result);

#endif
