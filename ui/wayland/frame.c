#include "ui/wayland/frame.h"

#include <sys/mman.h>
#include <unistd.h>

#include "ui/wayland/protocol.h"

enum
{
    BYTES_PER_PIXEL = sizeof(uint32_t)
};

bool frame_create(struct frame *frame, int width, int height)
{
    size_t byte_count = (size_t)width * (size_t)height * BYTES_PER_PIXEL;

    int memory_file = memfd_create("ui-frame", MFD_CLOEXEC);
    if (memory_file < 0)
    {
        return false;
    }
    if (ftruncate(memory_file, (off_t)byte_count) < 0)
    {
        close(memory_file);
        return false;
    }
    void *pixels =
        mmap(NULL, byte_count, PROT_READ | PROT_WRITE, MAP_SHARED, memory_file, 0);
    if (pixels == MAP_FAILED)
    {
        close(memory_file);
        return false;
    }

    *frame = (struct frame){
        .pixels = pixels,
        .width = width,
        .height = height,
        .byte_count = byte_count,
        .memory_file = memory_file,
    };
    return true;
}

static void on_buffer_event(void *owner, uint32_t buffer, uint16_t event,
                            struct wire_reader *arguments)
{
    struct wayland_connection *connection = owner;
    (void)arguments;

    if (event == WL_BUFFER_EVENT_RELEASE)
    {
        wl_buffer_destroy(connection, buffer);
    }
}

void frame_show(const struct frame *frame, struct wayland_connection *connection,
                uint32_t shm, uint32_t surface)
{
    struct wayland_listener buffer_listener = {on_buffer_event, connection};

    uint32_t pool =
        wl_shm_create_pool(connection, shm, frame->memory_file, (int)frame->byte_count);
    uint32_t buffer = wl_shm_pool_create_buffer(
        connection, pool, frame->width, frame->height, frame->width * BYTES_PER_PIXEL,
        WL_SHM_FORMAT_XRGB8888, buffer_listener);
    wl_shm_pool_destroy(connection, pool); /* the buffer keeps the memory alive */

    wl_surface_attach(connection, surface, buffer);
    wl_surface_damage_buffer(connection, surface, 0, 0, frame->width, frame->height);
    wl_surface_commit(connection, surface);
}

void frame_free(struct frame *frame)
{
    munmap(frame->pixels, frame->byte_count);
    close(frame->memory_file);
}
