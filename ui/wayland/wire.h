/*
 * The Wayland wire format: turning messages into bytes and back.
 *
 * Every message, in both directions, looks like this:
 *
 *   object id                      32 bits   who the message is about
 *   size in bytes | opcode         16 + 16   how long it is, and which message
 *   arguments                      each padded to 32 bits, in host byte order
 *
 * Nothing here knows about sockets or windows, so it can be tested on its own.
 */
#ifndef UI_WAYLAND_WIRE_H
#define UI_WAYLAND_WIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    WIRE_WORD_BYTES = 4,
    WIRE_HEADER_WORDS = 2,
    WIRE_HEADER_BYTES = WIRE_HEADER_WORDS * WIRE_WORD_BYTES,
    WIRE_MAX_MESSAGE_BYTES = 4096,
    WIRE_MAX_MESSAGE_WORDS = WIRE_MAX_MESSAGE_BYTES / WIRE_WORD_BYTES,
    WIRE_NO_FILE = -1,
    WIRE_PARTS_PER_PIXEL = 256 /* positions are sent in such parts */
};

/* A message being built. Fill it in with the wire_put functions, in order. */
struct wire_message
{
    uint32_t words[WIRE_MAX_MESSAGE_WORDS];
    size_t word_count;
    uint16_t opcode;
    int file; /* sent beside the bytes, or WIRE_NO_FILE */
    bool too_long;
};

void wire_message_begin(struct wire_message *message, uint32_t object, uint16_t opcode);
void wire_put_uint(struct wire_message *message, uint32_t value);
void wire_put_int(struct wire_message *message, int32_t value);
void wire_put_string(struct wire_message *message, const char *text);
void wire_put_file(struct wire_message *message, int file);

/* Writes the header. Returns the size in bytes, or 0 if the message was too long. */
size_t wire_message_finish(struct wire_message *message);

struct wire_header
{
    uint32_t object;
    uint16_t opcode;
    uint16_t byte_count; /* of the whole message, including this header */
};

/* Reads WIRE_HEADER_WORDS words. Returns false if no valid message starts so. */
bool wire_read_header(const uint32_t *words, struct wire_header *header);

/*
 * Reads the arguments of a received message, in order. Reading past the end, or
 * reading a broken string, sets `malformed` and gives 0 or "" instead.
 */
struct wire_reader
{
    const uint32_t *words;
    size_t word_count;
    size_t position;
    int file; /* came beside the bytes, or WIRE_NO_FILE */
    bool malformed;
};

uint32_t wire_read_uint(struct wire_reader *reader);
int32_t wire_read_int(struct wire_reader *reader);

/* Reads a position in parts of a pixel, and rounds it down to a whole one. */
int wire_read_fixed(struct wire_reader *reader);

/* The text belongs to the message, so copy it to keep it. */
const char *wire_read_string(struct wire_reader *reader);

/* The caller closes the file. Returns WIRE_NO_FILE if there is none (any more). */
int wire_read_file(struct wire_reader *reader);

/* Returns the first of `count` values. They too belong to the message. */
const uint32_t *wire_read_uint_array(struct wire_reader *reader, size_t *count);

#endif
