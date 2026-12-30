/* Asks for the current master password, and twice for a new one. */
#ifndef APP_CHANGE_PASSWORD_SCREEN_H
#define APP_CHANGE_PASSWORD_SCREEN_H

#include "app/form.h"

/* The form's `used_button`. */
enum
{
    CHANGE_PASSWORD_SCREEN_CHANGE = FORM_MAIN_BUTTON,
    CHANGE_PASSWORD_SCREEN_CANCEL
};

void change_password_screen_open(struct form *form);

/* UI_ACTIVATED means that a button was used. To change it, the new one is good. */
enum ui_response change_password_screen_handle_event(struct form *form,
                                                     const struct ui_event *event);
struct byte_span change_password_screen_current(const struct form *form);
struct byte_span change_password_screen_new(const struct form *form);

#endif
