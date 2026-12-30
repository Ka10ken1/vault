#include "crypto/random.h"

#include <errno.h>
#include <stdint.h>
#include <sys/random.h>

bool random_fill(void *memory, size_t size)
{
    uint8_t *next_byte = memory;

    while (size > 0)
    {
        ssize_t received = getrandom(next_byte, size, 0);
        if (received < 0 && errno == EINTR)
        {
            continue;
        }
        if (received <= 0)
        {
            return false;
        }
        next_byte += received;
        size -= (size_t)received;
    }
    return true;
}
