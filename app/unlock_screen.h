/* Asks for the master password of the existing vault. */
#ifndef APP_UNLOCK_SCREEN_H
#define APP_UNLOCK_SCREEN_H

#include "app/form.h"

/* The form's `used_button`. */
enum
{
    UNLOCK_SCREEN_UNLOCK = FORM_MAIN_BUTTON,
    UNLOCK_SCREEN_CHANGE_PASSWORD
};

void unlock_screen_open(struct form *form);

/* UI_ACTIVATED means that a button was used. To unlock, a password was entered. */
enum ui_response unlock_screen_handle_event(struct form *form,
                                            const struct ui_event *event);
struct byte_span unlock_screen_password(const struct form *form);

#endif
