#include "store/files.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

enum
{
    ONLY_OWNER_DIRECTORY = 0700,
    ONLY_OWNER_FILE = 0600,
    MAX_FILE_SIZE = 256 * 1024 * 1024
};

/* --- Directories -------------------------------------------------------- */

static bool create_one_directory(const char *path)
{
    return mkdir(path, ONLY_OWNER_DIRECTORY) == 0 || errno == EEXIST;
}

enum store_result directory_create(const char *path)
{
    char partial[PATH_MAX];
    size_t length = strlen(path);
    if (length == 0 || length >= sizeof partial)
    {
        return STORE_SYSTEM_ERROR;
    }
    memcpy(partial, path, length + 1);

    /* Cut the path at each slash in turn, to create the directories above. */
    for (char *slash = strchr(partial + 1, '/'); slash != NULL;
         slash = strchr(slash + 1, '/'))
    {
        *slash = '\0';
        if (!create_one_directory(partial))
        {
            return STORE_SYSTEM_ERROR;
        }
        *slash = '/';
    }
    return create_one_directory(partial) ? STORE_OK : STORE_SYSTEM_ERROR;
}

enum store_result directory_open_and_lock(const char *path, int *directory)
{
    int opened = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (opened < 0)
    {
        return errno == ENOENT ? STORE_NOT_FOUND : STORE_SYSTEM_ERROR;
    }
    if (flock(opened, LOCK_EX | LOCK_NB) < 0)
    {
        enum store_result result =
            errno == EWOULDBLOCK ? STORE_IN_USE : STORE_SYSTEM_ERROR;
        close(opened);
        return result;
    }
    *directory = opened;
    return STORE_OK;
}

/* --- Reading ------------------------------------------------------------ */

static bool read_all(int file, uint8_t *bytes, size_t size)
{
    while (size > 0)
    {
        ssize_t received = read(file, bytes, size);
        if (received < 0 && errno == EINTR)
        {
            continue;
        }
        if (received <= 0)
        {
            return false;
        }
        bytes += received;
        size -= (size_t)received;
    }
    return true;
}

static enum store_result read_open_file(int file, struct secret_buffer *contents)
{
    struct stat information;
    if (fstat(file, &information) < 0)
    {
        return STORE_SYSTEM_ERROR;
    }
    if (!S_ISREG(information.st_mode) || information.st_size > MAX_FILE_SIZE)
    {
        return STORE_DAMAGED;
    }
    if (!secret_buffer_allocate(contents, (size_t)information.st_size))
    {
        return STORE_OUT_OF_MEMORY;
    }
    if (!read_all(file, contents->bytes, contents->size))
    {
        secret_buffer_free(contents);
        return STORE_SYSTEM_ERROR;
    }
    return STORE_OK;
}

enum store_result file_read(int directory, const char *name,
                            struct secret_buffer *contents)
{
    int file = openat(directory, name, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (file < 0)
    {
        return errno == ENOENT ? STORE_NOT_FOUND : STORE_SYSTEM_ERROR;
    }
    enum store_result result = read_open_file(file, contents);
    close(file);
    return result;
}

/* --- Writing ------------------------------------------------------------ */

static bool write_all(int file, struct byte_span contents)
{
    while (contents.size > 0)
    {
        ssize_t written = write(file, contents.bytes, contents.size);
        if (written < 0 && errno == EINTR)
        {
            continue;
        }
        if (written <= 0)
        {
            return false;
        }
        contents.bytes += written;
        contents.size -= (size_t)written;
    }
    return true;
}

/* fsync waits until the contents are really on the disk. */
static bool write_new_file(int directory, const char *name, struct byte_span contents)
{
    int file =
        openat(directory, name, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW,
               ONLY_OWNER_FILE);
    if (file < 0)
    {
        return false;
    }
    bool written = write_all(file, contents) && fsync(file) == 0;
    bool closed = close(file) == 0;
    return written && closed;
}

enum store_result file_replace(int directory, const char *name, struct byte_span contents)
{
    char temporary_name[NAME_MAX + 1];
    int length = snprintf(temporary_name, sizeof temporary_name, "%s.new", name);
    if (length < 0 || (size_t)length >= sizeof temporary_name)
    {
        return STORE_SYSTEM_ERROR;
    }

    /* Renaming swaps the files in one step, so there is never half a file. */
    if (!write_new_file(directory, temporary_name, contents) ||
        renameat(directory, temporary_name, directory, name) < 0)
    {
        unlinkat(directory, temporary_name, 0);
        return STORE_SYSTEM_ERROR;
    }
    return fsync(directory) == 0 ? STORE_OK : STORE_SYSTEM_ERROR;
}
