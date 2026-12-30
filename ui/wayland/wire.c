#include "ui/wayland/wire.h"

#include <string.h>

static size_t words_needed_for(size_t byte_count)
{
    return (byte_count + WIRE_WORD_BYTES - 1) / WIRE_WORD_BYTES;
}

void wire_message_begin(struct wire_message *message, uint32_t object, uint16_t opcode)
{
    message->words[0] = object;
    message->word_count = WIRE_HEADER_WORDS;
    message->opcode = opcode;
    message->file = WIRE_NO_FILE;
    message->too_long = false;
}

void wire_put_uint(struct wire_message *message, uint32_t value)
{
    if (message->word_count >= WIRE_MAX_MESSAGE_WORDS)
    {
        message->too_long = true;
        return;
    }
    message->words[message->word_count++] = value;
}

void wire_put_int(struct wire_message *message, int32_t value)
{
    wire_put_uint(message, (uint32_t)value);
}

/* A string is its size including the final NUL, then the bytes, then padding. */
void wire_put_string(struct wire_message *message, const char *text)
{
    size_t byte_count = strlen(text) + 1;
    size_t text_words = words_needed_for(byte_count);
    size_t words_free = WIRE_MAX_MESSAGE_WORDS - message->word_count;

    if (text_words + 1 > words_free)
    {
        message->too_long = true;
        return;
    }

    wire_put_uint(message, (uint32_t)byte_count);
    uint32_t *destination = &message->words[message->word_count];
    memset(destination, 0, text_words * WIRE_WORD_BYTES);
    memcpy(destination, text, byte_count);
    message->word_count += text_words;
}

void wire_put_file(struct wire_message *message, int file)
{
    message->file = file;
}

size_t wire_message_finish(struct wire_message *message)
{
    if (message->too_long)
    {
        return 0;
    }
    size_t byte_count = message->word_count * WIRE_WORD_BYTES;
    message->words[1] = (uint32_t)(byte_count << 16) | message->opcode;
    return byte_count;
}

bool wire_read_header(const uint32_t *words, struct wire_header *header)
{
    header->object = words[0];
    header->opcode = (uint16_t)(words[1] & 0xffff);
    header->byte_count = (uint16_t)(words[1] >> 16);

    return header->byte_count >= WIRE_HEADER_BYTES &&
           header->byte_count <= WIRE_MAX_MESSAGE_BYTES &&
           header->byte_count % WIRE_WORD_BYTES == 0;
}

uint32_t wire_read_uint(struct wire_reader *reader)
{
    if (reader->position >= reader->word_count)
    {
        reader->malformed = true;
        return 0;
    }
    return reader->words[reader->position++];
}

int32_t wire_read_int(struct wire_reader *reader)
{
    return (int32_t)wire_read_uint(reader);
}

int wire_read_fixed(struct wire_reader *reader)
{
    int32_t value = wire_read_int(reader);
    int whole = value / WIRE_PARTS_PER_PIXEL;
    bool rounded_up = value < 0 && value % WIRE_PARTS_PER_PIXEL != 0;

    return rounded_up ? whole - 1 : whole;
}

/*
 * Strings and arrays are both a size in bytes, then the bytes, then padding.
 * Returns NULL if the message ends too early.
 */
static const uint32_t *read_block(struct wire_reader *reader, size_t *byte_count)
{
    *byte_count = wire_read_uint(reader);
    size_t block_words = words_needed_for(*byte_count);

    if (block_words > reader->word_count - reader->position)
    {
        reader->malformed = true;
        return NULL;
    }
    const uint32_t *block = &reader->words[reader->position];
    reader->position += block_words;
    return block;
}

const char *wire_read_string(struct wire_reader *reader)
{
    size_t byte_count;
    const char *text = (const char *)read_block(reader, &byte_count);

    if (text == NULL || byte_count == 0 || text[byte_count - 1] != '\0')
    {
        reader->malformed = true;
        return "";
    }
    return text;
}

int wire_read_file(struct wire_reader *reader)
{
    int file = reader->file;
    reader->file = WIRE_NO_FILE;
    return file;
}

const uint32_t *wire_read_uint_array(struct wire_reader *reader, size_t *count)
{
    size_t byte_count;
    const uint32_t *values = read_block(reader, &byte_count);

    *count = values == NULL ? 0 : byte_count / WIRE_WORD_BYTES;
    return values;
}
