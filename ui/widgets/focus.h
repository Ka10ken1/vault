/* Which widget the keyboard belongs to. At most one of a group is focused. */
#ifndef UI_WIDGETS_FOCUS_H
#define UI_WIDGETS_FOCUS_H

#include <stdbool.h>

enum
{
    UI_FOCUS_NONE = -1,
    UI_FOCUS_MAX_MEMBERS = 16
};

/* Starts as {0}. Add the widgets in the order in which Tab should go through them. */
struct ui_focus_group
{
    bool *members[UI_FOCUS_MAX_MEMBERS]; /* the `focused` member of each widget */
    int count;
};

void ui_focus_add(struct ui_focus_group *group, bool *focused);
void ui_focus_only(const struct ui_focus_group *group, int chosen);
int ui_focus_find(const struct ui_focus_group *group);

/* What Tab does, and Shift+Tab if `backwards`. After the last comes the first. */
void ui_focus_next(const struct ui_focus_group *group, bool backwards);

#endif
