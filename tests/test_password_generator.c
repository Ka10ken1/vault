#include <string.h>

#include "app/password_generator.h"
#include "tests/check.h"

static bool contains_any(const char *password, const char *characters)
{
    return strpbrk(password, characters) != NULL;
}

static void test_rules_are_followed(void)
{
    static const char SYMBOLS[] = "!#$%&*+-=?@_";
    for (int i = 0; i < 2000; i++)
    {
        struct password_rules rules = {
            .length = PASSWORD_SHORTEST + i % (PASSWORD_LONGEST - PASSWORD_SHORTEST + 1),
            .has_symbols = i % 3 == 0,
        };
        char password[PASSWORD_LONGEST + 1];
        CHECK(password_generate(password, rules));
        CHECK((int)strlen(password) == rules.length);
        CHECK(contains_any(password, "abcdefghijklmnopqrstuvwxyz"));
        CHECK(contains_any(password, "ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
        CHECK(contains_any(password, "0123456789"));
        CHECK(contains_any(password, SYMBOLS) == rules.has_symbols);
    }
}

/*
 * Each of the 74 characters should come up about equally often. In 600,000 characters
 * that is 8108 times, give or take 90. Being off by 8 times as much never just happens.
 */
static void test_characters_are_equally_likely(void)
{
    enum
    {
        PASSWORDS = 600000 / PASSWORD_LONGEST,
        KINDS_OF_CHARACTERS = 74
    };
    struct password_rules rules = {.length = PASSWORD_LONGEST, .has_symbols = true};
    char password[PASSWORD_LONGEST + 1];
    int counts[256] = {0};
    int different = 0;

    for (int i = 0; i < PASSWORDS; i++)
    {
        password_generate(password, rules);
        for (const char *next = password; *next != '\0'; next++)
        {
            counts[(unsigned char)*next]++;
        }
    }

    int expected = PASSWORDS * PASSWORD_LONGEST / KINDS_OF_CHARACTERS;
    for (int i = 0; i < 256; i++)
    {
        if (counts[i] > 0)
        {
            char name[] = {(char)i, '\0'};
            CHECK_FOR(name, counts[i] > expected - 720 && counts[i] < expected + 720);
            different++;
        }
    }
    CHECK(different == KINDS_OF_CHARACTERS);
}

int main(void)
{
    test_rules_are_followed();
    test_characters_are_equally_likely();
    return report_checks("password_generator");
}
