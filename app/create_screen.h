/* Asks for a master password, twice, to create the vault with. */
#ifndef APP_CREATE_SCREEN_H
#define APP_CREATE_SCREEN_H

#include "app/form.h"

void create_screen_open(struct form *form);

/* UI_ACTIVATED means that a good password was chosen. */
enum ui_response create_screen_handle_event(struct form *form,
                                            const struct ui_event *event);
struct byte_span create_screen_password(const struct form *form);

#endif
