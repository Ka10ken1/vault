#include "app/new_password.h"

#include <stddef.h>
#include <stdint.h>

#include "crypto/secret.h"

const char *new_password_problem(const struct ui_text_field *first,
                                 const struct ui_text_field *second)
{
    if (first->length < MASTER_PASSWORD_MIN_LENGTH)
    {
        return "Use at least 8 characters";
    }
    if (!secret_equals((const uint8_t *)first->text, (const uint8_t *)second->text,
                       sizeof first->text))
    {
        return "The passwords are not the same";
    }
    return NULL;
}
