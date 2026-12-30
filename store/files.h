/*
 * Reading and writing files without ever losing the old version.
 *
 * Files are named relative to an open directory, which also serves as the lock
 * that keeps a second copy of the application out.
 */
#ifndef STORE_FILES_H
#define STORE_FILES_H

#include "crypto/bytes.h"
#include "crypto/secret.h"
#include "store/result.h"

/* Creates the directory, and those above it, if missing. Only we may read it. */
enum store_result directory_create(const char *path);

/* Gives STORE_IN_USE if someone has it open already. Close it with close(). */
enum store_result directory_open_and_lock(const char *path, int *directory);

/* The caller frees the contents. */
enum store_result file_read(int directory, const char *name,
                            struct secret_buffer *contents);

/*
 * Writes a whole file. If anything goes wrong, even a power cut, the file still
 * has either all of its old contents or all of the new.
 */
enum store_result file_replace(int directory, const char *name,
                               struct byte_span contents);

#endif
