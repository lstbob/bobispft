#include "storage.h"
#include "date_utils.h"
#include "sanitize.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define MAGIC 0x504C414Eu
#define VERSION 1
#define PATH_MAX_LEN 4096

#define OFF_CHECKSUM 5
#define OFF_SUM_START 6
#define HEADER_SIZE (4 + 1 + 1 + 1 + 12 + MAX_TITLE_LEN + 4)
#define OFF_SCOPE 6
#define OFF_YEAR 7
#define OFF_TITLE 19
#define OFF_CONTENT_LEN (OFF_TITLE + MAX_TITLE_LEN)

static char g_dir[PATH_MAX_LEN];

static void put_u32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put_i32le(uint8_t *p, int v) { put_u32le(p, (uint32_t)v); }
static int get_i32le(const uint8_t *p) { return (int)get_u32le(p); }

static uint8_t compute_checksum(const uint8_t *data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum ^= data[i];
    }
    return sum;
}

static bool file_path(PlanKey key, char *buf, size_t size) {
    if (!plan_key_valid(key)) return false;
    int n;
    switch (key.scope) {
        case SCOPE_DAY:
        case SCOPE_WEEK:
            n = snprintf(buf, size, "%s/%c-%04d-%02d-%02d.bobip", g_dir,
                         SCOPE_PREFIXES[key.scope],
                         key.anchor.year, key.anchor.month, key.anchor.day);
            break;
        case SCOPE_MONTH:
            n = snprintf(buf, size, "%s/%c-%04d-%02d.bobip", g_dir,
                         SCOPE_PREFIXES[key.scope],
                         key.anchor.year, key.anchor.month);
            break;
        case SCOPE_YEAR:
            n = snprintf(buf, size, "%s/%c-%04d.bobip", g_dir,
                         SCOPE_PREFIXES[key.scope], key.anchor.year);
            break;
        default:
            return false;
    }
    return n >= 0 && (size_t)n < size;
}

static bool make_dirs(const char *path) {
    char tmp[PATH_MAX_LEN];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return false;
    memcpy(tmp, path, len + 1);
    for (size_t i = 1; i < len; i++) {
        if (tmp[i] != '/') continue;
        tmp[i] = '\0';
        if (mkdir(tmp, 0700) == -1 && errno != EEXIST) return false;
        tmp[i] = '/';
    }
    if (mkdir(tmp, 0700) == -1 && errno != EEXIST) return false;
    return true;
}

bool storage_init(void) {
    const char *env = getenv("BOBISPFT_DATA_DIR");
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int n;

    if (env && env[0]) {
        n = snprintf(g_dir, sizeof(g_dir), "%s", env);
    } else if (xdg && xdg[0] == '/') {
        n = snprintf(g_dir, sizeof(g_dir), "%s/bobispft", xdg);
    } else if (home && home[0] == '/') {
        n = snprintf(g_dir, sizeof(g_dir), "%s/.local/share/bobispft", home);
    } else {
        return false;
    }
    if (n < 0 || (size_t)n >= sizeof(g_dir)) return false;

    if (!make_dirs(g_dir)) return false;

    struct stat st;
    if (stat(g_dir, &st) == -1) return false;
    return S_ISDIR(st.st_mode) && st.st_uid == geteuid();
}

const char *storage_dir(void) {
    return g_dir;
}

static bool write_all(int fd, const uint8_t *data, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, data, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        data += n;
        len -= (size_t)n;
    }
    return true;
}

static bool write_atomic(const char *path, const uint8_t *data, size_t len) {
    char tmp[PATH_MAX_LEN];
    int n = snprintf(tmp, sizeof(tmp), "%s/.tmp-XXXXXX", g_dir);
    if (n < 0 || (size_t)n >= sizeof(tmp)) return false;

    int fd = mkstemp(tmp);
    if (fd == -1) return false;

    if (!write_all(fd, data, len) || fsync(fd) == -1) {
        close(fd);
        unlink(tmp);
        return false;
    }
    if (close(fd) == -1) {
        unlink(tmp);
        return false;
    }
    if (rename(tmp, path) == -1) {
        unlink(tmp);
        return false;
    }
    return true;
}

bool save_plan(const Plan *plan) {
    if (!plan || !plan_key_valid(plan->key)) return false;
    if (plan->content_len > MAX_CONTENT_LEN) return false;
    if (plan->content_len > 0 && !plan->content) return false;

    char path[PATH_MAX_LEN];
    if (!file_path(plan->key, path, sizeof(path))) return false;

    size_t total = HEADER_SIZE + plan->content_len;
    uint8_t *buf = (uint8_t *)calloc(1, total + 1);
    if (!buf) return false;

    put_u32le(buf, MAGIC);
    buf[4] = VERSION;
    buf[OFF_SCOPE] = (uint8_t)plan->key.scope;
    put_i32le(buf + OFF_YEAR, plan->key.anchor.year);
    put_i32le(buf + OFF_YEAR + 4, plan->key.anchor.month);
    put_i32le(buf + OFF_YEAR + 8, plan->key.anchor.day);

    snprintf((char *)buf + OFF_TITLE, MAX_TITLE_LEN, "%s", plan->title);
    sanitize_string((char *)buf + OFF_TITLE, MAX_TITLE_LEN);

    size_t clen = plan->content_len;
    if (clen > 0) {
        memcpy(buf + HEADER_SIZE, plan->content, clen);
        clen = sanitize_text((char *)buf + HEADER_SIZE, clen);
    }
    put_u32le(buf + OFF_CONTENT_LEN, (uint32_t)clen);
    total = HEADER_SIZE + clen;

    buf[OFF_CHECKSUM] = compute_checksum(buf + OFF_SUM_START, total - OFF_SUM_START);

    bool ok = write_atomic(path, buf, total);
    free(buf);
    return ok;
}

static bool read_file(const char *path, uint8_t **out, size_t *out_size) {
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd == -1) return false;

    struct stat st;
    if (fstat(fd, &st) == -1 || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        (size_t)st.st_size < HEADER_SIZE ||
        (size_t)st.st_size > (size_t)HEADER_SIZE + MAX_CONTENT_LEN) {
        close(fd);
        return false;
    }

    size_t size = (size_t)st.st_size;
    uint8_t *buf = (uint8_t *)malloc(size);
    if (!buf) {
        close(fd);
        return false;
    }

    size_t got = 0;
    while (got < size) {
        ssize_t n = read(fd, buf + got, size - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        got += (size_t)n;
    }
    close(fd);
    if (got != size) {
        free(buf);
        return false;
    }
    *out = buf;
    *out_size = size;
    return true;
}

bool load_plan(PlanKey key, Plan *out) {
    plan_clear(out);

    char path[PATH_MAX_LEN];
    if (!file_path(key, path, sizeof(path))) return false;

    uint8_t *buf = NULL;
    size_t size = 0;
    if (!read_file(path, &buf, &size)) return false;

    bool ok = false;
    do {
        if (get_u32le(buf) != MAGIC) break;
        if (buf[4] != VERSION) break;
        if (compute_checksum(buf + OFF_SUM_START, size - OFF_SUM_START) != buf[OFF_CHECKSUM]) break;

        uint8_t scope = buf[OFF_SCOPE];
        if (scope >= SCOPE_COUNT || (PlanScope)scope != key.scope) break;

        Date stored = {get_i32le(buf + OFF_YEAR), get_i32le(buf + OFF_YEAR + 4),
                       get_i32le(buf + OFF_YEAR + 8)};
        if (!date_valid(stored) || date_cmp(stored, key.anchor) != 0) break;

        uint32_t content_len = get_u32le(buf + OFF_CONTENT_LEN);
        if (content_len != size - HEADER_SIZE) break;

        out->key.scope = (PlanScope)scope;
        out->key.anchor = stored;
        memcpy(out->title, buf + OFF_TITLE, MAX_TITLE_LEN);
        out->title[MAX_TITLE_LEN - 1] = '\0';
        sanitize_string(out->title, MAX_TITLE_LEN);

        if (content_len > 0) {
            out->content = (char *)malloc((size_t)content_len + 1);
            if (!out->content) break;
            memcpy(out->content, buf + HEADER_SIZE, content_len);
            out->content_len = sanitize_text(out->content, content_len);
        }
        ok = true;
    } while (0);

    free(buf);
    if (!ok) {
        plan_free(out);
        plan_clear(out);
    }
    return ok;
}

bool plan_key_exists(PlanKey key) {
    char path[PATH_MAX_LEN];
    if (!file_path(key, path, sizeof(path))) return false;
    struct stat st;
    return lstat(path, &st) == 0 && S_ISREG(st.st_mode);
}

int list_day_plans_in_range(Date start, Date end, Date *out, size_t max_count) {
    int count = 0;
    Date current = start;

    while (date_cmp(current, end) <= 0 && (size_t)count < max_count) {
        PlanKey key = {SCOPE_DAY, current};
        if (plan_key_exists(key)) {
            out[count] = current;
            count++;
        }
        current = add_days(current, 1);
    }

    return count;
}
