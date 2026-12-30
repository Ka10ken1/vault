/* A new empty directory for a test, deleted with everything in it afterwards. */
#ifndef TESTS_TEMPORARY_DIRECTORY_H
#define TESTS_TEMPORARY_DIRECTORY_H

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>

struct temporary_directory
{
    char path[32];
};

static inline struct temporary_directory temporary_directory_create(void)
{
    struct temporary_directory directory = {"/tmp/vault-test-XXXXXX"};
    if (mkdtemp(directory.path) == NULL)
    {
        perror("mkdtemp");
        exit(1);
    }
    return directory;
}

static inline int delete_one(const char *path, const struct stat *information, int type,
                             struct FTW *position)
{
    (void)information;
    (void)type;
    (void)position;
    return remove(path);
}

static inline void temporary_directory_delete(const struct temporary_directory *directory)
{
    nftw(directory->path, delete_one, 8, FTW_DEPTH | FTW_PHYS);
}

#endif
