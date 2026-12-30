/* The application's colors and styles, in one place. */
#ifndef APP_THEME_H
#define APP_THEME_H

#include "ui/ui.h"

extern const ui_color THEME_BACKGROUND;
extern const ui_color THEME_PANEL;
extern const ui_color THEME_SIDEBAR;
extern const ui_color THEME_LINE;

enum
{
    THEME_CONTROL_HEIGHT = 40, /* of buttons and text fields */
    THEME_LABEL_WIDTH = 116    /* of the names beside the texts of an entry */
};

extern const struct ui_text_style THEME_TITLE;
extern const struct ui_text_style THEME_TEXT;
extern const struct ui_text_style THEME_LABEL;
extern const struct ui_text_style THEME_FAINT_TEXT;
extern const struct ui_text_style THEME_HEADING;
extern const struct ui_text_style THEME_NOTICE;

extern const struct ui_button_style THEME_MAIN_BUTTON;
extern const struct ui_button_style THEME_OTHER_BUTTON;
extern const struct ui_text_field_style THEME_TEXT_FIELD;
extern const struct ui_list_style THEME_LIST;

#endif
