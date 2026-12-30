#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "store/backups.h"
#include "store/files.h"
#include "store/vault.h"
#include "tests/check.h"
#include "tests/hex.h"
#include "tests/temporary_directory.h"

/* Far too weak for real use, but fast. */
static const struct argon2id_cost TEST_COST = {.memory_kib = 64, .passes = 1, .lanes = 1};

static struct byte_span password(const char *text)
{
    return (struct byte_span){(const uint8_t *)text, strlen(text)};
}

static enum store_result open_with(struct vault *vault, const char *path,
                                   const char *text)
{
    return vault_open(vault, path, password(text));
}

static void add_entry(struct vault *vault, const char *title, const char *secret)
{
    struct entry entry = {.modified_at = 1};
    snprintf(entry.title, sizeof entry.title, "%s", title);
    snprintf(entry.password, sizeof entry.password, "%s", secret);
    CHECK(entry_list_add(&vault->entries, &entry));
}

/* Makes a vault with the password "master" and one entry, and closes it. */
static void make_example(const char *path)
{
    struct vault vault;
    CHECK(vault_create(&vault, path, password("master"), TEST_COST) == STORE_OK);
    add_entry(&vault, "Mail", "correct horse");
    CHECK(vault_save(&vault) == STORE_OK);
    vault_close(&vault);
}

static struct secret_buffer read_file(const char *directory, const char *name)
{
    struct secret_buffer contents = {0};
    int opened = open(directory, O_RDONLY | O_DIRECTORY);
    CHECK(file_read(opened, name, &contents) == STORE_OK);
    close(opened);
    return contents;
}

static void write_file(const char *directory, const char *name, struct byte_span contents)
{
    int opened = open(directory, O_RDONLY | O_DIRECTORY);
    CHECK(file_replace(opened, name, contents) == STORE_OK);
    close(opened);
}

static bool buffers_are_equal(const struct secret_buffer *a,
                              const struct secret_buffer *b)
{
    return a->size == b->size && memcmp(a->bytes, b->bytes, a->size) == 0;
}

/* --- Everyday use ------------------------------------------------------- */

static void test_entries_are_there_after_reopening(const char *path)
{
    struct vault vault;
    CHECK(!vault_exists(path));
    CHECK(open_with(&vault, path, "master") == STORE_NOT_FOUND);
    make_example(path);
    CHECK(vault_exists(path));

    CHECK(open_with(&vault, path, "master") == STORE_OK);
    CHECK(vault.entries.count == 1);
    CHECK(strcmp(vault.entries.entries[0].password, "correct horse") == 0);
    vault_close(&vault);
    vault_close(&vault); /* harmless */
}

static void test_creates_missing_directories(const char *path)
{
    char nested[128];
    struct stat information;
    snprintf(nested, sizeof nested, "%s/a/b/vault", path);
    make_example(nested);

    CHECK(stat(nested, &information) == 0 && (information.st_mode & 0777) == 0700);
    strcat(nested, "/vault.vault");
    CHECK(stat(nested, &information) == 0 && (information.st_mode & 0777) == 0600);
}

static void test_file_reveals_nothing(const char *path)
{
    make_example(path);
    struct secret_buffer file = read_file(path, "vault.vault");
    CHECK(memmem(file.bytes, file.size, "Mail", 4) == NULL);
    CHECK(memmem(file.bytes, file.size, "horse", 5) == NULL);
    secret_buffer_free(&file);
}

static void test_each_save_looks_different(const char *path)
{
    struct vault vault;
    make_example(path);
    struct secret_buffer first = read_file(path, "vault.vault");

    CHECK(open_with(&vault, path, "master") == STORE_OK);
    CHECK(vault_save(&vault) == STORE_OK);
    vault_close(&vault);
    struct secret_buffer second = read_file(path, "vault.vault");
    CHECK(!buffers_are_equal(&first, &second));

    secret_buffer_free(&first);
    secret_buffer_free(&second);
}

/* --- When things go wrong ----------------------------------------------- */

static void test_wrong_password(const char *path)
{
    struct vault vault;
    make_example(path);
    CHECK(open_with(&vault, path, "Master") == STORE_WRONG_PASSWORD);
    CHECK(open_with(&vault, path, "") == STORE_WRONG_PASSWORD);
    CHECK(vault.entries.entries == NULL);
}

static void test_never_replaces_an_existing_vault(const char *path)
{
    struct vault vault;
    make_example(path);
    struct secret_buffer before = read_file(path, "vault.vault");
    CHECK(vault_create(&vault, path, password("other"), TEST_COST) ==
          STORE_ALREADY_EXISTS);

    struct secret_buffer after = read_file(path, "vault.vault");
    CHECK(buffers_are_equal(&before, &after));
    secret_buffer_free(&before);
    secret_buffer_free(&after);
}

static void test_only_one_at_a_time(const char *path)
{
    struct vault first, second;
    make_example(path);
    CHECK(open_with(&first, path, "master") == STORE_OK);
    CHECK(open_with(&second, path, "master") == STORE_IN_USE);
    vault_close(&first);
    CHECK(open_with(&second, path, "master") == STORE_OK);
    vault_close(&second);
}

/* Changes each byte of the file, and cuts it at each length. */
static void test_damaged_files_are_refused(const char *path)
{
    struct vault vault;
    make_example(path);
    struct secret_buffer file = read_file(path, "vault.vault");

    for (size_t i = 0; i < file.size; i++)
    {
        file.bytes[i] ^= 0x01;
        write_file(path, "vault.vault", secret_buffer_span(&file));
        file.bytes[i] ^= 0x01;
        CHECK(open_with(&vault, path, "master") != STORE_OK);

        write_file(path, "vault.vault", (struct byte_span){file.bytes, i});
        CHECK(open_with(&vault, path, "master") != STORE_OK);
    }

    write_file(path, "vault.vault", secret_buffer_span(&file));
    CHECK(open_with(&vault, path, "master") == STORE_OK);
    vault_close(&vault);
    secret_buffer_free(&file);
}

static void test_strange_headers_are_refused(const char *path)
{
    enum
    {
        VERSION_START = 8,
        MEMORY_START = 12
    };
    struct vault vault;
    make_example(path);
    struct secret_buffer file = read_file(path, "vault.vault");

    store_little_endian_32(file.bytes + MEMORY_START, UINT32_MAX); /* 4 TiB */
    write_file(path, "vault.vault", secret_buffer_span(&file));
    CHECK(open_with(&vault, path, "master") == STORE_DAMAGED);

    store_little_endian_32(file.bytes + VERSION_START, 2);
    write_file(path, "vault.vault", secret_buffer_span(&file));
    CHECK(open_with(&vault, path, "master") == STORE_TOO_NEW);
    secret_buffer_free(&file);
}

/* Limits the size of files we may write, which fails like a full disk. */
static void set_full_disk(bool is_full)
{
    struct rlimit limit;
    getrlimit(RLIMIT_FSIZE, &limit);
    limit.rlim_cur = is_full ? 50 : limit.rlim_max;
    CHECK(setrlimit(RLIMIT_FSIZE, &limit) == 0);
}

static void test_full_disk_keeps_the_old_file(const char *path)
{
    struct vault vault;
    make_example(path);
    struct secret_buffer before = read_file(path, "vault.vault");
    CHECK(open_with(&vault, path, "master") == STORE_OK);
    add_entry(&vault, "Bank", "1234");

    set_full_disk(true);
    CHECK(vault_save(&vault) == STORE_SYSTEM_ERROR);
    CHECK(file_replace(vault.directory, "vault.vault", secret_buffer_span(&before)) ==
          STORE_SYSTEM_ERROR);
    set_full_disk(false);

    struct secret_buffer after = read_file(path, "vault.vault");
    CHECK(buffers_are_equal(&before, &after));
    CHECK(faccessat(vault.directory, "vault.vault.new", F_OK, 0) != 0);

    CHECK(vault_save(&vault) == STORE_OK); /* once there is room again */
    vault_close(&vault);
    CHECK(open_with(&vault, path, "master") == STORE_OK && vault.entries.count == 2);
    vault_close(&vault);
    secret_buffer_free(&before);
    secret_buffer_free(&after);
}

static struct entry entry_with_title(const char *title)
{
    struct entry entry = {.modified_at = 1};
    snprintf(entry.title, sizeof entry.title, "%s", title);
    return entry;
}

/* The titles, for example "ABC", of the vault in memory. */
static bool titles_are(const struct vault *vault, const char *titles)
{
    bool is_equal = vault->entries.count == strlen(titles);
    for (size_t i = 0; is_equal && i < vault->entries.count; i++)
    {
        const char *title = vault->entries.entries[i].title;
        is_equal = title[0] == titles[i] && title[1] == '\0';
    }
    return is_equal;
}

static void test_changes_save_themselves(const char *path)
{
    const struct entry a = entry_with_title("A");
    const struct entry b = entry_with_title("B");
    const struct entry c = entry_with_title("C");
    const struct entry x = entry_with_title("X");
    struct vault vault;

    CHECK(vault_create(&vault, path, password("master"), TEST_COST) == STORE_OK);
    CHECK(vault_add_entry(&vault, &a) == STORE_OK);
    CHECK(vault_add_entry(&vault, &b) == STORE_OK);
    CHECK(vault_add_entry(&vault, &c) == STORE_OK);
    CHECK(vault_change_entry(&vault, 1, &x) == STORE_OK);
    CHECK(vault_remove_entry(&vault, 0) == STORE_OK);
    vault_close(&vault);
    CHECK(open_with(&vault, path, "master") == STORE_OK && titles_are(&vault, "XC"));

    set_full_disk(true);
    CHECK(vault_add_entry(&vault, &a) == STORE_SYSTEM_ERROR);
    CHECK(titles_are(&vault, "XC"));
    CHECK(vault_change_entry(&vault, 0, &a) == STORE_SYSTEM_ERROR);
    CHECK(titles_are(&vault, "XC"));
    CHECK(vault_remove_entry(&vault, 0) == STORE_SYSTEM_ERROR);
    CHECK(titles_are(&vault, "XC"));
    set_full_disk(false);
    vault_close(&vault);
    CHECK(open_with(&vault, path, "master") == STORE_OK && titles_are(&vault, "XC"));
    vault_close(&vault);
}

/* A crash while saving leaves the temporary file behind. */
static void test_leftover_temporary_file_is_harmless(const char *path)
{
    static const uint8_t leftover[5000] = {1, 2, 3};
    struct vault vault;
    make_example(path);
    write_file(path, "vault.vault.new", (struct byte_span){leftover, sizeof leftover});

    CHECK(open_with(&vault, path, "master") == STORE_OK);
    CHECK(vault_save(&vault) == STORE_OK);
    vault_close(&vault);
    CHECK(open_with(&vault, path, "master") == STORE_OK && vault.entries.count == 1);
    vault_close(&vault);
}

/* --- Changing the master password --------------------------------------- */

static bool opens(const char *path, const char *text)
{
    struct vault vault;
    bool succeeded = open_with(&vault, path, text) == STORE_OK;
    vault_close(&vault);
    return succeeded;
}

/* Tells whether a backup can be restored with this password. */
static bool backup_opens(const char *path, const char *name, const char *text)
{
    struct temporary_directory restored = temporary_directory_create();
    struct secret_buffer contents = read_file(path, name);
    write_file(restored.path, "vault.vault", secret_buffer_span(&contents));
    secret_buffer_free(&contents);
    bool succeeded = opens(restored.path, text);
    temporary_directory_delete(&restored);
    return succeeded;
}

static void test_changing_the_password(const char *path)
{
    struct vault vault;
    make_example(path);
    CHECK(open_with(&vault, path, "master") == STORE_OK);
    CHECK(vault_change_password(&vault, password("better"), TEST_COST) == STORE_OK);

    /* It goes on working without opening it again. */
    add_entry(&vault, "Bank", "secret");
    CHECK(vault_save(&vault) == STORE_OK);
    vault_close(&vault);

    CHECK(!opens(path, "master"));
    CHECK(open_with(&vault, path, "better") == STORE_OK && vault.entries.count == 2);
    CHECK(strcmp(vault.entries.entries[0].password, "correct horse") == 0);
    vault_close(&vault);
}

static void test_backups_get_the_new_password(const char *path)
{
    char daily[64];
    time_t now = time(NULL);
    strftime(daily, sizeof daily, "backups/vault-%Y-%m-%d.vault", localtime(&now));
    struct vault vault;
    make_example(path);
    CHECK(backup_opens(path, daily, "master"));

    CHECK(open_with(&vault, path, "master") == STORE_OK);
    CHECK(vault_change_password(&vault, password("better"), TEST_COST) == STORE_OK);
    CHECK(backup_opens(path, daily, "better") && !backup_opens(path, daily, "master"));
    CHECK(backup_opens(path, "backups/previous.vault", "better"));
    CHECK(!backup_opens(path, "backups/previous.vault", "master"));

    /* A backup that is damaged, or has yet another password, is left as it is. */
    static const uint8_t strange[] = "not a vault";
    struct byte_span strange_bytes = {strange, sizeof strange};
    write_file(path, "backups/vault-2020-01-01.vault", strange_bytes);
    CHECK(vault_change_password(&vault, password("best"), TEST_COST) ==
          STORE_OLD_BACKUPS_LEFT);
    vault_close(&vault);
    CHECK(opens(path, "best") && backup_opens(path, daily, "best"));
    struct secret_buffer left = read_file(path, "backups/vault-2020-01-01.vault");
    CHECK(left.size == sizeof strange && memcmp(left.bytes, strange, left.size) == 0);
    secret_buffer_free(&left);
}

static void test_failed_change_keeps_the_old_password(const char *path)
{
    struct vault vault;
    make_example(path);
    CHECK(open_with(&vault, path, "master") == STORE_OK);
    set_full_disk(true);
    CHECK(vault_change_password(&vault, password("better"), TEST_COST) ==
          STORE_SYSTEM_ERROR);
    set_full_disk(false);
    CHECK(vault_save(&vault) == STORE_OK); /* still with the old one */
    vault_close(&vault);
    CHECK(opens(path, "master") && !opens(path, "better"));
}

/* --- Older versions ----------------------------------------------------- */

/*
 * A file from December 2026, the first version that real passwords were kept in. If this
 * fails, the user cannot open their vault any more. Never change the file: make the code
 * read it.
 */
static const char OLD_FILE[] =
    "4d595641554c5400010000004000000001000000010000003079f7dd053b2cf9"
    "cf048bc842f49da4fc1f369efe8f6d3507f6bc53e656e0d70121c24e18308b55"
    "44cf3ef1f7aa44d3ba3751e442f9ebebcb3a1e2053a1965aa993aa57d96284bf"
    "e4563c6e69e16061cfc4c4794ad145ee2b064ef97741341e93dfce0d6682d48d"
    "cfb414b4946d87854526253f78e95d545be1";

static void test_old_files_still_open(const char *path)
{
    struct hex_bytes old_file = from_hex(OLD_FILE);
    write_file(path, "vault.vault", span_of(&old_file));

    struct vault vault;
    CHECK(open_with(&vault, path, "master") == STORE_OK && vault.entries.count == 1);
    if (vault.entries.count == 1)
    {
        const struct entry *entry = &vault.entries.entries[0];
        CHECK(strcmp(entry->title, "GitHub") == 0);
        CHECK(strcmp(entry->username, "octocat") == 0);
        CHECK(strcmp(entry->password, "Tr0ub4dor&3") == 0);
        CHECK(strcmp(entry->website, "https://github.com") == 0);
        CHECK(strcmp(entry->notes, "work") == 0);
        CHECK(entry->modified_at == 1767094200);
    }
    vault_close(&vault);
}

/* --- Backups ------------------------------------------------------------ */

static void test_previous_version_can_be_restored(const char *path)
{
    char backups[128];
    struct vault vault;
    snprintf(backups, sizeof backups, "%s/backups", path);
    make_example(path);

    CHECK(open_with(&vault, path, "master") == STORE_OK);
    entry_list_remove(&vault.entries, 0); /* by accident */
    CHECK(vault_save(&vault) == STORE_OK);
    vault_close(&vault);

    struct secret_buffer previous = read_file(backups, "previous.vault");
    write_file(path, "vault.vault", secret_buffer_span(&previous));
    CHECK(open_with(&vault, path, "master") == STORE_OK && vault.entries.count == 1);
    vault_close(&vault);
    secret_buffer_free(&previous);
}

static int count_files(const char *path, const char *beginning)
{
    int count = 0;
    DIR *directory = opendir(path);
    for (struct dirent *file; (file = readdir(directory)) != NULL;)
    {
        count += strncmp(file->d_name, beginning, strlen(beginning)) == 0;
    }
    closedir(directory);
    return count;
}

static void test_one_backup_a_day_and_old_ones_go(const char *path)
{
    const time_t noon = 1700049600;
    const time_t day = 24 * 60 * 60;
    const struct byte_span morning = password("before the first save");
    const struct byte_span evening = password("before the second save");
    char backups[128];
    int directory = open(path, O_RDONLY | O_DIRECTORY);
    snprintf(backups, sizeof backups, "%s/backups", path);

    CHECK(backup_make(directory, morning, noon) == STORE_OK);
    CHECK(backup_make(directory, evening, noon + 60) == STORE_OK);
    CHECK(count_files(backups, "vault-") == 1);
    struct secret_buffer kept = read_file(backups, "vault-2023-11-15.vault");
    CHECK(kept.size == morning.size && memcmp(kept.bytes, morning.bytes, kept.size) == 0);
    secret_buffer_free(&kept);

    /* Files with other names are not ours to delete. */
    write_file(backups, "vault-2001-01-01.vault.mine", morning);
    for (int i = 1; i <= BACKUP_DAYS_KEPT; i++)
    {
        CHECK(backup_make(directory, morning, noon + i * day) == STORE_OK);
    }
    CHECK(count_files(backups, "vault-20") == BACKUP_DAYS_KEPT + 1);
    CHECK(count_files(backups, "vault-2001-01-01.vault.mine") == 1);
    CHECK(count_files(backups, "vault-2023-11-15.vault") == 0);
    CHECK(count_files(backups, "vault-2023-11-16.vault") == 1);
    CHECK(count_files(backups, "previous.vault") == 1);
    close(directory);
}

/* --- Running them ------------------------------------------------------- */

static void run(void (*test)(const char *path))
{
    struct temporary_directory directory = temporary_directory_create();
    test(directory.path);
    temporary_directory_delete(&directory);
}

int main(void)
{
    signal(SIGXFSZ, SIG_IGN); /* sent when a file gets larger than allowed */
    setenv("TZ", "UTC", 1);

    run(test_entries_are_there_after_reopening);
    run(test_creates_missing_directories);
    run(test_file_reveals_nothing);
    run(test_each_save_looks_different);
    run(test_wrong_password);
    run(test_never_replaces_an_existing_vault);
    run(test_only_one_at_a_time);
    run(test_damaged_files_are_refused);
    run(test_strange_headers_are_refused);
    run(test_full_disk_keeps_the_old_file);
    run(test_changes_save_themselves);
    run(test_leftover_temporary_file_is_harmless);
    run(test_changing_the_password);
    run(test_backups_get_the_new_password);
    run(test_failed_change_keeps_the_old_password);
    run(test_old_files_still_open);
    run(test_previous_version_can_be_restored);
    run(test_one_backup_a_day_and_old_ones_go);
    return report_checks("vault");
}
