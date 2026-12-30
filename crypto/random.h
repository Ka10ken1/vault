/* Unpredictable bytes from the kernel, for salts, nonces and passwords. */
#ifndef CRYPTO_RANDOM_H
#define CRYPTO_RANDOM_H

#include <stdbool.h>
#include <stddef.h>

/* If this returns false, the bytes must not be used. */
bool random_fill(void *memory, size_t size);

#endif
