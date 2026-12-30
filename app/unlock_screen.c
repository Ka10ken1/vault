#include "app/unlock_screen.h"

enum
{
    PASSWORD,
    FIELD_COUNT
};

void unlock_screen_open(struct form *form)
{
    form_clear(form);
    *form = (struct form){
        .title = "Vault",
        .fields =
            {
                [PASSWORD] = {.label = "Master password", .input = {.hides_text = true}},
            },
        .field_count = FIELD_COUNT,
        .buttons =
            {
                [UNLOCK_SCREEN_UNLOCK] = {.label = "Unlock"},
                [UNLOCK_SCREEN_CHANGE_PASSWORD] = {.label = "Change password"},
            },
        .button_count = UNLOCK_SCREEN_CHANGE_PASSWORD + 1,
    };
    form_focus_start(form);
}

enum ui_response unlock_screen_handle_event(struct form *form,
                                            const struct ui_event *event)
{
    enum ui_response response = form_handle_event(form, event);
    if (response == UI_ACTIVATED && form->used_button == UNLOCK_SCREEN_UNLOCK &&
        form->fields[PASSWORD].input.length == 0)
    {
        form->notice = "Enter your master password";
        form_focus_start(form);
        return UI_CHANGED;
    }
    return response;
}

struct byte_span unlock_screen_password(const struct form *form)
{
    return form_password(form, PASSWORD);
}
