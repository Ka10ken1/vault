#include "ui/widgets/focus.h"

#include <assert.h>

void ui_focus_add(struct ui_focus_group *group, bool *focused)
{
    assert(group->count < UI_FOCUS_MAX_MEMBERS);
    group->members[group->count++] = focused;
}

void ui_focus_only(const struct ui_focus_group *group, int chosen)
{
    for (int i = 0; i < group->count; i++)
    {
        *group->members[i] = i == chosen;
    }
}

int ui_focus_find(const struct ui_focus_group *group)
{
    for (int i = 0; i < group->count; i++)
    {
        if (*group->members[i])
        {
            return i;
        }
    }
    return UI_FOCUS_NONE;
}

void ui_focus_next(const struct ui_focus_group *group, bool backwards)
{
    int focused = ui_focus_find(group);
    int next = backwards ? focused - 1 : focused + 1;

    if (next < 0)
    {
        next = group->count - 1;
    }
    else if (next >= group->count)
    {
        next = 0;
    }
    ui_focus_only(group, next);
}
