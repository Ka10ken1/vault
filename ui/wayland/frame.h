/*
 * One picture of the window's contents, in memory shared with the compositor.
 *
 *   frame_create()   get blank pixels to draw on
 *   frame_show()     hand them to the compositor
 *   frame_free()     let go of our side; the compositor keeps what it needs
 */
#ifndef UI_WAYLAND_FRAME_H
#define UI_WAYLAND_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui/wayland/connection.h"

struct frame
{
    uint32_t *pixels; /* 0x00RRGGBB, row by row, with no gaps between rows */
    int width;
    int height;
    size_t byte_count;
    int memory_file;
};

bool frame_create(struct frame *frame, int width, int height);
void frame_show(const struct frame *frame, struct wayland_connection *connection,
                uint32_t shm, uint32_t surface);
void frame_free(struct frame *frame);

#endif
