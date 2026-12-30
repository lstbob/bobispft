#include "storage.h"
#include "plan.h"
#include "date_utils.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdint.h>
#include <dirent.h>
#include <sys/stat.h>

static int tests_run = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  %s ... ", name); tests_run++; } while(0)
#define PASS() printf("ok\n")
#define FAIL(msg) do { printf("FAIL (%s)\n", msg); tests_failed++; } while(0)
#define ASSERT(cond, msg) do { if (!(cond)) { FAIL(msg); return; } } while(0)
#define ASSERT_EQ(a, b, msg) do { if ((a) != (b)) { FAIL(msg); return; } } while(0)
#define ASSERT_STR_EQ(a, b, msg) do { if (strcmp(a, b) != 0) { FAIL(msg); return; } } while(0)

static void test_init(void) {
    TEST("storage_init");
    ASSERT(storage_init(), "init should succeed");
    PASS();
}

static void test_save_load_day(void) {
    TEST("save and load day plan roundtrip");
    Plan p;
    plan_clear(&p);
    p.key = plan_key_normalize(SCOPE_DAY, (Date){2026, 7, 4});
    snprintf(p.title, MAX_TITLE_LEN, "Independence Day");
    p.content = strdup("BBQ and fireworks.");
    p.content_len = strlen(p.content);

    ASSERT(save_plan(&p), "save");
    plan_free(&p);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_DAY, (Date){2026, 7, 4});
    ASSERT(load_plan(key, &loaded), "load");

    ASSERT_EQ(loaded.key.scope, SCOPE_DAY, "scope");
    ASSERT_EQ(loaded.key.anchor.year, 2026, "year");
    ASSERT_EQ(loaded.key.anchor.month, 7, "month");
    ASSERT_EQ(loaded.key.anchor.day, 4, "day");
    ASSERT_STR_EQ(loaded.title, "Independence Day", "title");
    ASSERT_STR_EQ(loaded.content, "BBQ and fireworks.", "content");

    plan_free(&loaded);
    PASS();
}

static void test_save_load_week(void) {
    TEST("save and load week plan roundtrip");
    Plan p;
    plan_clear(&p);
    p.key = plan_key_normalize(SCOPE_WEEK, (Date){2026, 6, 19});
    snprintf(p.title, MAX_TITLE_LEN, "Build Week");
    p.content = strdup("Ship the planner app.");
    p.content_len = strlen(p.content);

    ASSERT(save_plan(&p), "save");
    plan_free(&p);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_WEEK, (Date){2026, 6, 19});
    ASSERT(load_plan(key, &loaded), "load");

    ASSERT_EQ(loaded.key.scope, SCOPE_WEEK, "scope");
    ASSERT_EQ(loaded.key.anchor.day, 14, "sunday anchor");
    ASSERT_STR_EQ(loaded.title, "Build Week", "title");
    ASSERT_STR_EQ(loaded.content, "Ship the planner app.", "content");

    plan_free(&loaded);
    PASS();
}

static void test_save_load_month(void) {
    TEST("save and load month plan roundtrip");
    Plan p;
    plan_clear(&p);
    p.key = plan_key_normalize(SCOPE_MONTH, (Date){2026, 6, 15});
    snprintf(p.title, MAX_TITLE_LEN, "June Goals");
    p.content = strdup("Finish C course.");
    p.content_len = strlen(p.content);

    ASSERT(save_plan(&p), "save");
    plan_free(&p);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_MONTH, (Date){2026, 6, 15});
    ASSERT(load_plan(key, &loaded), "load");

    ASSERT_EQ(loaded.key.scope, SCOPE_MONTH, "scope");
    ASSERT_EQ(loaded.key.anchor.month, 6, "month");
    ASSERT_EQ(loaded.key.anchor.day, 1, "day normalized");
    ASSERT_STR_EQ(loaded.title, "June Goals", "title");
    ASSERT_STR_EQ(loaded.content, "Finish C course.", "content");

    plan_free(&loaded);
    PASS();
}

static void test_save_load_year(void) {
    TEST("save and load year plan roundtrip");
    Plan p;
    plan_clear(&p);
    p.key = plan_key_normalize(SCOPE_YEAR, (Date){2026, 6, 15});
    snprintf(p.title, MAX_TITLE_LEN, "2026 Vision");
    p.content = strdup("Learn Go and C.");
    p.content_len = strlen(p.content);

    ASSERT(save_plan(&p), "save");
    plan_free(&p);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_YEAR, (Date){2026, 6, 15});
    ASSERT(load_plan(key, &loaded), "load");

    ASSERT_EQ(loaded.key.scope, SCOPE_YEAR, "scope");
    ASSERT_EQ(loaded.key.anchor.year, 2026, "year");
    ASSERT_EQ(loaded.key.anchor.month, 1, "month normalized");
    ASSERT_STR_EQ(loaded.title, "2026 Vision", "title");
    ASSERT_STR_EQ(loaded.content, "Learn Go and C.", "content");

    plan_free(&loaded);
    PASS();
}

static void test_plan_exists(void) {
    TEST("plan_key_exists");
    PlanKey day_key = plan_key_normalize(SCOPE_DAY, (Date){2026, 7, 4});
    ASSERT(plan_key_exists(day_key), "day exists");
    PlanKey missing = plan_key_normalize(SCOPE_DAY, (Date){2026, 1, 1});
    ASSERT(!plan_key_exists(missing), "not exists");
    PlanKey week_key = plan_key_normalize(SCOPE_WEEK, (Date){2026, 6, 19});
    ASSERT(plan_key_exists(week_key), "week exists");
    PASS();
}

static void test_list_day_plans(void) {
    TEST("list_day_plans_in_range");
    Date start = {2026, 7, 1};
    Date end = {2026, 7, 31};
    Date dates[31];
    int count = list_day_plans_in_range(start, end, dates, 31);
    ASSERT(count >= 1, "should find at least 1");
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (dates[i].day == 4) found = 1;
    }
    ASSERT(found, "should find July 4");
    PASS();
}

static void test_checksum_corruption(void) {
    TEST("checksum rejects corruption");
    FILE *f = fopen("data/d-2026-07-04.bobip", "r+b");
    ASSERT(f, "open");
    fseek(f, 100, SEEK_SET);
    fputc(0xFF, f);
    fclose(f);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_DAY, (Date){2026, 7, 4});
    ASSERT(!load_plan(key, &loaded), "rejected");
    PASS();
}

static void write_raw_plan(const char *path, PlanScope scope, Date date,
                           const char *title, uint32_t content_len,
                           const void *content, size_t content_nbytes) {
    uint8_t data[1 + 12 + MAX_TITLE_LEN + 4 + 4096];
    size_t pos = 0;
    data[pos++] = (uint8_t)scope;
    memcpy(data + pos, &date.year, sizeof(int));  pos += sizeof(int);
    memcpy(data + pos, &date.month, sizeof(int)); pos += sizeof(int);
    memcpy(data + pos, &date.day, sizeof(int));   pos += sizeof(int);

    char title_buf[MAX_TITLE_LEN];
    memset(title_buf, 0, sizeof(title_buf));
    snprintf(title_buf, sizeof(title_buf), "%s", title ? title : "");
    memcpy(data + pos, title_buf, MAX_TITLE_LEN); pos += MAX_TITLE_LEN;

    memcpy(data + pos, &content_len, sizeof(content_len)); pos += sizeof(content_len);
    if (content && content_nbytes > 0) {
        memcpy(data + pos, content, content_nbytes);
        pos += content_nbytes;
    }

    uint8_t sum = 0;
    for (size_t k = 0; k < pos; k++) sum ^= data[k];

    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t magic = 0x504C414E;
    uint8_t version = 1;
    fwrite(&magic, sizeof(magic), 1, f);
    fwrite(&version, sizeof(version), 1, f);
    fputc((int)sum, f);
    fwrite(data, 1, pos, f);
    fclose(f);
}

static void test_forged_content_len(void) {
    TEST("rejects forged content_len");
    Date d = {2026, 8, 15};
    const char actual[] = "hi";
    write_raw_plan("data/d-2026-08-15.bobip", SCOPE_DAY, d, "Title",
                   0x10000u, actual, sizeof(actual) - 1);

    Plan loaded;
    plan_clear(&loaded);
    ASSERT(!load_plan(plan_key_normalize(SCOPE_DAY, d), &loaded),
           "forged content_len must be rejected");
    plan_free(&loaded);
    PASS();
}

static void test_wrong_scope_rejected(void) {
    TEST("rejects wrong scope");
    Date d = {2026, 8, 16};
    const char body[] = "day content";
    write_raw_plan("data/d-2026-08-16.bobip", SCOPE_DAY, d, "Day",
                   (uint32_t)(sizeof(body) - 1), body, sizeof(body) - 1);

    Plan loaded;
    plan_clear(&loaded);
    PlanKey wrong = plan_key_normalize(SCOPE_WEEK, d);
    ASSERT(!load_plan(wrong, &loaded), "wrong scope must be rejected");
    plan_free(&loaded);
    PASS();
}

static void test_bogus_date_rejected(void) {
    TEST("rejects out-of-range date");
    Date stored = {2026, 0, 15};
    write_raw_plan("data/d-2026-08-17.bobip", SCOPE_DAY, stored, "T", 0u, NULL, 0);

    Date lookup = {2026, 8, 17};
    Plan loaded;
    plan_clear(&loaded);
    ASSERT(!load_plan(plan_key_normalize(SCOPE_DAY, lookup), &loaded),
           "bogus stored date must be rejected");
    plan_free(&loaded);
    PASS();
}

static void test_raw_roundtrip(void) {
    TEST("hand-forged honest record loads");
    Date d = {2026, 8, 18};
    const char body[] = "valid body";
    write_raw_plan("data/d-2026-08-18.bobip", SCOPE_DAY, d, "Hello",
                   (uint32_t)(sizeof(body) - 1), body, sizeof(body) - 1);

    Plan loaded;
    plan_clear(&loaded);
    ASSERT(load_plan(plan_key_normalize(SCOPE_DAY, d), &loaded),
           "consistent record should load");
    ASSERT_STR_EQ(loaded.title, "Hello", "title");
    ASSERT_STR_EQ(loaded.content, "valid body", "content");
    plan_free(&loaded);
    PASS();
}

static void test_file_mode(void) {
    TEST("saved file mode is 0600");
    struct stat st;
    ASSERT(stat("data/d-2026-07-04.bobip", &st) == 0, "stat");
    ASSERT_EQ((int)(st.st_mode & 0777), 0600, "mode");
    PASS();
}

static void test_no_temp_left(void) {
    TEST("no temp file stays after save");
    DIR *dir = opendir("data");
    ASSERT(dir, "opendir");
    int found = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, ".tmp-", 5) == 0) found = 1;
    }
    closedir(dir);
    ASSERT(!found, "temp file left behind");
    PASS();
}

static void test_title_escape_stripped(void) {
    TEST("title escape bytes are stripped on load");
    Date d = {2026, 8, 19};
    write_raw_plan("data/d-2026-08-19.bobip", SCOPE_DAY, d, "A\033[2JB", 0u, NULL, 0);

    Plan loaded;
    plan_clear(&loaded);
    ASSERT(load_plan(plan_key_normalize(SCOPE_DAY, d), &loaded), "load");
    ASSERT_STR_EQ(loaded.title, "A[2JB", "title");
    plan_free(&loaded);
    PASS();
}

static void test_content_escape_stripped(void) {
    TEST("content control bytes are stripped on load");
    Date d = {2026, 8, 20};
    const char body[] = "x\033]0;pwn\007y\n";
    write_raw_plan("data/d-2026-08-20.bobip", SCOPE_DAY, d, "T",
                   (uint32_t)(sizeof(body) - 1), body, sizeof(body) - 1);

    Plan loaded;
    plan_clear(&loaded);
    ASSERT(load_plan(plan_key_normalize(SCOPE_DAY, d), &loaded), "load");
    ASSERT(strchr(loaded.content, 0x1B) == NULL, "no ESC");
    ASSERT(strchr(loaded.content, 0x07) == NULL, "no BEL");
    ASSERT(strchr(loaded.content, '\n') != NULL, "newline kept");
    ASSERT_EQ(loaded.content_len, strlen(loaded.content), "length");
    plan_free(&loaded);
    PASS();
}

static void test_date_name_mismatch(void) {
    TEST("rejects stored date that differs from file name");
    Date stored = {2026, 8, 22};
    write_raw_plan("data/d-2026-08-21.bobip", SCOPE_DAY, stored, "T", 0u, NULL, 0);

    Plan loaded;
    plan_clear(&loaded);
    ASSERT(!load_plan(plan_key_normalize(SCOPE_DAY, (Date){2026, 8, 21}), &loaded),
           "mismatch must be rejected");
    plan_free(&loaded);
    PASS();
}

static void test_symlink_rejected(void) {
    TEST("rejects symlink at plan path");
    Date d = {2026, 8, 23};
    write_raw_plan("data/d-2026-08-23-real.tmp", SCOPE_DAY, d, "T", 0u, NULL, 0);
    ASSERT(symlink("d-2026-08-23-real.tmp", "data/d-2026-08-23.bobip") == 0, "symlink");

    Plan loaded;
    plan_clear(&loaded);
    PlanKey key = plan_key_normalize(SCOPE_DAY, d);
    bool loaded_ok = load_plan(key, &loaded);
    bool exists = plan_key_exists(key);
    plan_free(&loaded);
    unlink("data/d-2026-08-23.bobip");
    unlink("data/d-2026-08-23-real.tmp");
    ASSERT(!loaded_ok, "symlink must be rejected");
    ASSERT(!exists, "symlink is not an existing plan");
    PASS();
}

static void test_save_rejects_oversize(void) {
    TEST("save rejects content_len above MAX_CONTENT_LEN");
    Plan p;
    plan_clear(&p);
    p.key = plan_key_normalize(SCOPE_DAY, (Date){2026, 8, 24});
    snprintf(p.title, MAX_TITLE_LEN, "Big");
    p.content = (char *)calloc(1, 8);
    p.content_len = (size_t)MAX_CONTENT_LEN + 1;
    bool saved = save_plan(&p);
    p.content_len = 0;
    plan_free(&p);
    ASSERT(!saved, "oversize must be rejected");
    ASSERT(!plan_key_exists(plan_key_normalize(SCOPE_DAY, (Date){2026, 8, 24})), "no file");
    PASS();
}

static void test_cleanup(void) {
    TEST("cleanup");
    unlink("data/d-2026-07-04.bobip");
    unlink("data/w-2026-06-14.bobip");
    unlink("data/m-2026-06.bobip");
    unlink("data/y-2026.bobip");
    unlink("data/d-2026-08-15.bobip");
    unlink("data/d-2026-08-16.bobip");
    unlink("data/d-2026-08-17.bobip");
    unlink("data/d-2026-08-18.bobip");
    unlink("data/d-2026-08-19.bobip");
    unlink("data/d-2026-08-20.bobip");
    unlink("data/d-2026-08-21.bobip");
    rmdir("data");
    PASS();
}

int main(void) {
    setenv("BOBISPFT_DATA_DIR", "data", 1);
    printf("storage tests:\n");
    test_init();
    test_save_load_day();
    test_save_load_week();
    test_save_load_month();
    test_save_load_year();
    test_plan_exists();
    test_list_day_plans();
    test_checksum_corruption();
    test_forged_content_len();
    test_wrong_scope_rejected();
    test_bogus_date_rejected();
    test_raw_roundtrip();
    test_file_mode();
    test_no_temp_left();
    test_title_escape_stripped();
    test_content_escape_stripped();
    test_date_name_mismatch();
    test_symlink_rejected();
    test_save_rejects_oversize();
    test_cleanup();

    printf("\n%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
