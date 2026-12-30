#include "ui/clock.h"

#include <time.h>

int64_t ui_now_ms(void)
{
    enum
    {
        MS_PER_SECOND = 1000,
        NS_PER_MS = 1000000
    };
    struct timespec now;
    clock_gettime(CLOCK_BOOTTIME, &now);
    return (int64_t)now.tv_sec * MS_PER_SECOND + now.tv_nsec / NS_PER_MS;
}
