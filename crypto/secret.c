#include "crypto/secret.h"

#include <string.h>
#include <sys/mman.h>

void secret_wipe(void *memory, size_t size)
{
    explicit_bzero(memory, size);
}

bool secret_equals(const uint8_t *a, const uint8_t *b, size_t size)
{
    /* volatile stops the compiler from adding an early exit */
    volatile uint8_t difference = 0;

    for (size_t i = 0; i < size; i++)
    {
        difference |= a[i] ^ b[i];
    }
    return difference == 0;
}

void *secret_allocate(size_t size)
{
    void *memory =
        mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED)
    {
        return NULL;
    }
    /* These only add protection, so carry on if the system refuses them. */
    (void)mlock(memory, size);
    (void)madvise(memory, size, MADV_DONTDUMP);
    return memory;
}

void secret_free(void *memory, size_t size)
{
    if (memory != NULL)
    {
        secret_wipe(memory, size);
        munmap(memory, size);
    }
}

bool secret_buffer_allocate(struct secret_buffer *buffer, size_t size)
{
    /* The system cannot give 0 bytes, but having none is fine. */
    buffer->bytes = size == 0 ? NULL : secret_allocate(size);
    buffer->size = size;
    return size == 0 || buffer->bytes != NULL;
}

void secret_buffer_free(struct secret_buffer *buffer)
{
    secret_free(buffer->bytes, buffer->size);
    *buffer = (struct secret_buffer){0};
}

struct byte_span secret_buffer_span(const struct secret_buffer *buffer)
{
    return (struct byte_span){buffer->bytes, buffer->size};
}
