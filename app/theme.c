#include "app/theme.h"

enum
{
    /* The palette. Everything below picks from it. */
    DARKEST = 0x181825,
    DARK = 0x1e1e2e,
    RAISED = 0x2a2b3d,
    LIGHTER = 0x3a3c52,
    LIGHTEST = 0x4a4d66,
    GRAY = 0x585b70,
    MIDDLE_GRAY = 0x8087a2,
    LIGHT_GRAY = 0xbac2de,
    WHITE = 0xcdd6f4,
    BLUE = 0x89b4fa,
    LIGHT_BLUE = 0xa6c8ff,
    DEEP_BLUE = 0x6c9bea,
    YELLOW = 0xf9e2af,

    NORMAL_TEXT = 2,
    MEDIUM_TEXT = 3,
    LARGE_TEXT = 4,
    BORDER_THICKNESS = 2
};

const ui_color THEME_BACKGROUND = DARK;
const ui_color THEME_PANEL = RAISED;
const ui_color THEME_SIDEBAR = DARKEST;
const ui_color THEME_LINE = RAISED;

const struct ui_text_style THEME_TITLE = {.color = WHITE, .scale = LARGE_TEXT};
const struct ui_text_style THEME_TEXT = {.color = WHITE, .scale = NORMAL_TEXT};
const struct ui_text_style THEME_LABEL = {.color = LIGHT_GRAY, .scale = NORMAL_TEXT};
const struct ui_text_style THEME_FAINT_TEXT = {.color = MIDDLE_GRAY,
                                               .scale = NORMAL_TEXT};
const struct ui_text_style THEME_HEADING = {.color = WHITE, .scale = MEDIUM_TEXT};
const struct ui_text_style THEME_NOTICE = {.color = YELLOW, .scale = NORMAL_TEXT};

const struct ui_button_style THEME_MAIN_BUTTON = {
    .background = BLUE,
    .hovered_background = LIGHT_BLUE,
    .held_background = DEEP_BLUE,
    .focus_border = WHITE,
    .border_thickness = BORDER_THICKNESS,
    .label = {.color = DARK, .scale = NORMAL_TEXT},
};

const struct ui_button_style THEME_OTHER_BUTTON = {
    .background = LIGHTER,
    .hovered_background = LIGHTEST,
    .held_background = GRAY,
    .focus_border = BLUE,
    .border_thickness = BORDER_THICKNESS,
    .label = {.color = WHITE, .scale = NORMAL_TEXT},
};

const struct ui_text_field_style THEME_TEXT_FIELD = {
    .background = DARKEST,
    .border = GRAY,
    .focused_border = BLUE,
    .border_thickness = BORDER_THICKNESS,
    .padding = 12,
    .text = {.color = WHITE, .scale = NORMAL_TEXT},
    .placeholder = {.color = MIDDLE_GRAY, .scale = NORMAL_TEXT},
};

const struct ui_list_style THEME_LIST = {
    .hovered_background = RAISED,
    .selected_background = LIGHTER,
    .scrollbar = GRAY,
    .scrollbar_width = 6,
};
