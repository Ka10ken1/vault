/* The time that events carry, and that waiting is measured with. */
#ifndef UI_CLOCK_H
#define UI_CLOCK_H

#include <stdint.h>

/* Milliseconds since the computer started, including the time it was asleep. */
int64_t ui_now_ms(void);

#endif
