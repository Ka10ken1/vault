#include "app/password_generator.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "crypto/random.h"

/* The symbols are ones that nearly all websites accept. */
static const char *const KINDS[] = {
    "abcdefghijklmnopqrstuvwxyz",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
    "0123456789",
    "!#$%&*+-=?@_",
};

enum
{
    KIND_COUNT = sizeof KINDS / sizeof KINDS[0],
    KIND_COUNT_WITHOUT_SYMBOLS = KIND_COUNT - 1,
    ALPHABET_SIZE = 128,
    BYTE_VALUES = 256
};

/*
 * Just using byte % count would make the first characters more likely. So bytes from
 * the incomplete last round are thrown away.
 */
static bool pick_character(const char *alphabet, char *picked)
{
    size_t count = strlen(alphabet);
    size_t usable_values = BYTE_VALUES - BYTE_VALUES % count;
    uint8_t byte;
    do
    {
        if (!random_fill(&byte, sizeof byte))
        {
            return false;
        }
    } while (byte >= usable_values);
    *picked = alphabet[byte % count];
    return true;
}

static bool has_every_kind(const char *password, int kind_count)
{
    for (int i = 0; i < kind_count; i++)
    {
        if (strpbrk(password, KINDS[i]) == NULL)
        {
            return false;
        }
    }
    return true;
}

bool password_generate(char *password, struct password_rules rules)
{
    int kind_count = rules.has_symbols ? KIND_COUNT : KIND_COUNT_WITHOUT_SYMBOLS;
    char alphabet[ALPHABET_SIZE] = "";
    for (int i = 0; i < kind_count; i++)
    {
        strcat(alphabet, KINDS[i]);
    }

    do
    {
        password[rules.length] = '\0';
        for (int i = 0; i < rules.length; i++)
        {
            if (!pick_character(alphabet, &password[i]))
            {
                password[0] = '\0';
                return false;
            }
        }
    } while (!has_every_kind(password, kind_count));
    return true;
}
