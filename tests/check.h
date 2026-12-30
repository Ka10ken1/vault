/* A tiny test helper: CHECK prints what failed and where, then carries on. */
#ifndef TESTS_CHECK_H
#define TESTS_CHECK_H

#include <stdio.h>

static int failed_checks;

#define CHECK(condition) CHECK_FOR("", condition)

/* Also prints which example of several failed. */
#define CHECK_FOR(example, condition)                                                    \
    do                                                                                   \
    {                                                                                    \
        if (!(condition))                                                                \
        {                                                                                \
            fprintf(stderr, "%s:%d: failed: %s %s\n", __FILE__, __LINE__, #condition,    \
                    example);                                                            \
            failed_checks++;                                                             \
        }                                                                                \
    } while (0)

/* Use as the last line of main. */
static inline int report_checks(const char *name)
{
    printf("%s: %s\n", name, failed_checks == 0 ? "ok" : "FAILED");
    return failed_checks == 0 ? 0 : 1;
}

#endif
