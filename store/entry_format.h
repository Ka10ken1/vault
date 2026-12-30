/*
 * Turns entries into bytes for the vault file, and back:
 *
 *   number of entries    32 bits
 *   for each entry:
 *     title, username, password, website, notes
 *                        each a 32 bit length, then that many bytes
 *     modified at        64 bits
 *
 * All numbers are little endian.
 */
#ifndef STORE_ENTRY_FORMAT_H
#define STORE_ENTRY_FORMAT_H

#include "crypto/bytes.h"
#include "crypto/secret.h"
#include "store/entries.h"
#include "store/result.h"

/* The caller frees the bytes. */
enum store_result entries_to_bytes(const struct entry_list *list,
                                   struct secret_buffer *bytes);

/* The caller frees the list. On failure there is nothing to free. */
enum store_result entries_from_bytes(struct byte_span bytes, struct entry_list *list);

#endif
