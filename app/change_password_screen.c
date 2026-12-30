#include "app/change_password_screen.h"

#include <stddef.h>

#include "app/new_password.h"

enum
{
    CURRENT,
    NEW,
    NEW_AGAIN,
    FIELD_COUNT
};

void change_password_screen_open(struct form *form)
{
    form_clear(form);
    *form = (struct form){
        .title = "Change password",
        .hint = "Nobody can recover the new one",
        .fields =
            {
                [CURRENT] = {.label = "Current password", .input = {.hides_text = true}},
                [NEW] = {.label = "New password", .input = {.hides_text = true}},
                [NEW_AGAIN] = {.label = "Again", .input = {.hides_text = true}},
            },
        .field_count = FIELD_COUNT,
        .buttons =
            {
                [CHANGE_PASSWORD_SCREEN_CHANGE] = {.label = "Change"},
                [CHANGE_PASSWORD_SCREEN_CANCEL] = {.label = "Cancel"},
            },
        .button_count = CHANGE_PASSWORD_SCREEN_CANCEL + 1,
    };
    form_focus_start(form);
}

enum ui_response change_password_screen_handle_event(struct form *form,
                                                     const struct ui_event *event)
{
    if (event->kind == UI_KEY_PRESSED && event->key == UI_KEY_ESCAPE)
    {
        form->used_button = CHANGE_PASSWORD_SCREEN_CANCEL;
        return UI_ACTIVATED;
    }
    enum ui_response response = form_handle_event(form, event);
    if (response != UI_ACTIVATED || form->used_button == CHANGE_PASSWORD_SCREEN_CANCEL)
    {
        return response;
    }

    const char *problem =
        new_password_problem(&form->fields[NEW].input, &form->fields[NEW_AGAIN].input);
    if (problem != NULL)
    {
        change_password_screen_open(form);
        form->notice = problem;
        return UI_CHANGED;
    }
    return UI_ACTIVATED;
}

struct byte_span change_password_screen_current(const struct form *form)
{
    return form_password(form, CURRENT);
}

struct byte_span change_password_screen_new(const struct form *form)
{
    return form_password(form, NEW);
}
