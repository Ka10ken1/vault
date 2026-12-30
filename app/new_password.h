/* Checks a new master password, which the user has to type twice. */
#ifndef APP_NEW_PASSWORD_H
#define APP_NEW_PASSWORD_H

#include "ui/ui.h"

enum
{
    MASTER_PASSWORD_MIN_LENGTH = 8
};

/* Returns what is wrong with it, or NULL if it is good. */
const char *new_password_problem(const struct ui_text_field *first,
                                 const struct ui_text_field *second);

#endif
