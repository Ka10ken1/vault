/*
 * What all widgets have in common.
 *
 * A widget is a struct that the application owns. Each kind has a function that
 * handles an event and one that draws it. The application sets `bounds` and
 * `focused`; the widget looks after the rest.
 */
#ifndef UI_WIDGETS_WIDGET_H
#define UI_WIDGETS_WIDGET_H

/* What an event did to a widget. */
enum ui_response
{
    UI_UNCHANGED,
    UI_CHANGED,  /* it looks different now, so draw it again */
    UI_ACTIVATED /* the user clicked it or pressed Enter; also draw it again */
};

#endif
