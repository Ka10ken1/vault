/* Makes random passwords. */
#ifndef APP_PASSWORD_GENERATOR_H
#define APP_PASSWORD_GENERATOR_H

#include <stdbool.h>

enum
{
    PASSWORD_SHORTEST = 8,
    PASSWORD_LONGEST = 64
};

struct password_rules
{
    int length;
    bool has_symbols;
};

/*
 * Every password that has at least one lowercase letter, capital, digit and, if wanted,
 * symbol is equally likely. `password` needs room for the length and a NUL. If this
 * returns false, there are no random numbers and `password` is empty.
 */
bool password_generate(char *password, struct password_rules rules);

#endif
