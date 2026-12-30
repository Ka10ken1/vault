#include "app/create_screen.h"

#include <stddef.h>

#include "app/new_password.h"

enum
{
    PASSWORD,
    PASSWORD_AGAIN,
    FIELD_COUNT
};

void create_screen_open(struct form *form)
{
    form_clear(form);
    *form = (struct form){
        .title = "Create a vault",
        .hint = "Nobody can recover this password",
        .fields =
            {
                [PASSWORD] = {.label = "Master password", .input = {.hides_text = true}},
                [PASSWORD_AGAIN] = {.label = "Again", .input = {.hides_text = true}},
            },
        .field_count = FIELD_COUNT,
        .buttons = {{.label = "Create"}},
        .button_count = 1,
    };
    form_focus_start(form);
}

enum ui_response create_screen_handle_event(struct form *form,
                                            const struct ui_event *event)
{
    enum ui_response response = form_handle_event(form, event);
    if (response != UI_ACTIVATED)
    {
        return response;
    }

    const char *problem = new_password_problem(&form->fields[PASSWORD].input,
                                               &form->fields[PASSWORD_AGAIN].input);
    if (problem != NULL)
    {
        create_screen_open(form);
        form->notice = problem;
        return UI_CHANGED;
    }
    return UI_ACTIVATED;
}

struct byte_span create_screen_password(const struct form *form)
{
    return form_password(form, PASSWORD);
}
