#include "store/result.h"

const char *store_result_text(enum store_result result)
{
    switch (result)
    {
    case STORE_OK:
        return "Done";
    case STORE_NOT_FOUND:
        return "There is no vault yet";
    case STORE_ALREADY_EXISTS:
        return "There is already a vault";
    case STORE_IN_USE:
        return "The vault is already open";
    case STORE_WRONG_PASSWORD:
        /* Encryption cannot tell a wrong password from a changed file. */
        return "Wrong password, or changed file";
    case STORE_DAMAGED:
        return "The vault file is damaged";
    case STORE_TOO_NEW:
        return "Made by a newer version";
    case STORE_OLD_BACKUPS_LEFT:
        return "Some backups keep the old password";
    case STORE_OUT_OF_MEMORY:
        return "Not enough memory";
    case STORE_SYSTEM_ERROR:
        return "Could not read or write files";
    }
    return "Unknown problem";
}
