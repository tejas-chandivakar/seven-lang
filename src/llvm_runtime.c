// ============================================================
// SEVEN Language — C Runtime Library Implementation
// Cross-platform: Linux, macOS, Windows (MSVC & MinGW)
// ============================================================

#include "llvm_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <setjmp.h>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <io.h>
    #include <direct.h>
    #include <sys/stat.h>
    #ifdef _MSC_VER
        #define strdup _strdup
    #endif
#else
    #include <unistd.h>
    #include <sys/stat.h>
#endif

// ---- Arena allocator ----
// Bump allocator for strings — avoids per-allocation free overhead.
// Arrays/dicts still use malloc/realloc since they grow dynamically.

#define ARENA_BLOCK_SIZE (1024 * 1024)  // 1 MB per block

typedef struct ArenaBlock {
    struct ArenaBlock *next;
    size_t used;
    size_t capacity;
    char data[];
} ArenaBlock;

static ArenaBlock *arena_head = NULL;

static ArenaBlock *arena_new_block(size_t min_size) {
    size_t cap = min_size > ARENA_BLOCK_SIZE ? min_size : ARENA_BLOCK_SIZE;
    ArenaBlock *b = (ArenaBlock *)malloc(sizeof(ArenaBlock) + cap);
    if (!b) { fprintf(stderr, "Out of memory\n"); exit(1); }
    b->next = arena_head;
    b->used = 0;
    b->capacity = cap;
    arena_head = b;
    return b;
}

static void *arena_alloc(size_t size) {
    size = (size + 7) & ~7;  // 8-byte align
    if (!arena_head || arena_head->used + size > arena_head->capacity) {
        arena_new_block(size);
    }
    void *p = arena_head->data + arena_head->used;
    arena_head->used += size;
    return p;
}

static char *arena_strdup(const char *s) {
    if (!s) return NULL;
    size_t len = strlen(s) + 1;
    char *p = (char *)arena_alloc(len);
    memcpy(p, s, len);
    return p;
}

void seven_arena_reset(void) {
    ArenaBlock *b = arena_head;
    while (b) {
        ArenaBlock *next = b->next;
        free(b);
        b = next;
    }
    arena_head = NULL;
}

// ---- String functions ----

char *seven_str_new(const char *s) {
    return arena_strdup(s ? s : "");
}

char *seven_str_concat(const char *a, const char *b) {
    if (!a) a = "";
    if (!b) b = "";
    size_t la = strlen(a), lb = strlen(b);
    char *r = malloc(la + lb + 1);
    memcpy(r, a, la);
    memcpy(r + la, b, lb);
    r[la + lb] = '\0';
    return r;
}

int64_t seven_str_len(const char *s) {
    return s ? (int64_t)strlen(s) : 0;
}

int64_t seven_str_equal(const char *a, const char *b) {
    if (!a || !b) return a == b;
    return strcmp(a, b) == 0 ? 1 : 0;
}

char *seven_str_from_int(int64_t n) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%" PRId64, n);
    return arena_strdup(buf);
}

char *seven_val_to_str(int64_t val) {
    if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)val, 1)) {
            const char *s = (const char *)(uintptr_t)val;
            int ok = 1;
            for (int i = 0; i < 4 && s[i] != '\0'; i++) {
                unsigned char c = (unsigned char)s[i];
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') { ok = 0; break; }
            }
            if (ok && s[0] != '\0') return (char *)(uintptr_t)val;
        }
#else
        return (char *)(uintptr_t)val;
#endif
    }
    return seven_str_from_int(val);
}

int64_t seven_str_to_int(const char *s) {
    return s ? atoll(s) : 0;
}

char *seven_str_upper(const char *s) {
    if (!s) return arena_strdup("");
    char *r = arena_strdup(s);
    for (int i = 0; r[i]; i++) r[i] = toupper(r[i]);
    return r;
}

char *seven_str_lower(const char *s) {
    if (!s) return arena_strdup("");
    char *r = arena_strdup(s);
    for (int i = 0; r[i]; i++) r[i] = tolower(r[i]);
    return r;
}

char *seven_str_trim(const char *s) {
    if (!s) return arena_strdup("");
    while (*s && isspace(*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace(s[len - 1])) len--;
    char *r = malloc(len + 1);
    memcpy(r, s, len);
    r[len] = '\0';
    return r;
}

int64_t seven_str_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle) return 0;
    return strstr(haystack, needle) ? 1 : 0;
}

char *seven_str_replace(const char *s, const char *old, const char *new_s) {
    if (!s || !old || !new_s) return arena_strdup(s ? s : "");
    size_t slen = strlen(s), olen = strlen(old), nlen = strlen(new_s);
    if (olen == 0) return arena_strdup(s);

    // Count occurrences
    int count = 0;
    const char *p = s;
    while ((p = strstr(p, old))) { count++; p += olen; }

    char *result = malloc(slen + count * (nlen - olen) + 1);
    char *dst = result;
    p = s;
    while (*p) {
        if (strncmp(p, old, olen) == 0) {
            memcpy(dst, new_s, nlen);
            dst += nlen;
            p += olen;
        } else {
            *dst++ = *p++;
        }
    }
    *dst = '\0';
    return result;
}

char *seven_str_substr(const char *s, int64_t start, int64_t len) {
    if (!s) return arena_strdup("");
    int64_t slen = strlen(s);
    if (start < 0) start = slen + start;
    if (start < 0) start = 0;
    if (start >= slen) return arena_strdup("");
    if (len < 0 || start + len > slen) len = slen - start;
    char *r = malloc(len + 1);
    memcpy(r, s + start, len);
    r[len] = '\0';
    return r;
}

int64_t seven_str_find(const char *s, const char *sub) {
    if (!s || !sub) return -1;
    const char *p = strstr(s, sub);
    return p ? (int64_t)(p - s) : -1;
}

int64_t seven_str_count(const char *s, const char *sub) {
    if (!s || !sub || !*sub) return 0;
    int64_t count = 0;
    size_t sublen = strlen(sub);
    const char *p = s;
    while ((p = strstr(p, sub))) { count++; p += sublen; }
    return count;
}

char *seven_str_pad(const char *s, int64_t width, const char *ch) {
    if (!s) s = "";
    if (!ch || !*ch) ch = " ";
    int64_t slen = strlen(s);
    if (slen >= width) return arena_strdup(s);
    int64_t pad = width - slen;
    char *r = malloc(width + 1);
    for (int64_t i = 0; i < pad; i++) r[i] = ch[0];
    memcpy(r + pad, s, slen);
    r[width] = '\0';
    return r;
}

int64_t seven_ord(const char *s) {
    return (s && *s) ? (int64_t)(unsigned char)s[0] : 0;
}

char *seven_chr(int64_t code) {
    char *r = malloc(2);
    r[0] = (char)code;
    r[1] = '\0';
    return r;
}

char *seven_str_char_at(const char *s, int64_t idx) {
    if (!s) return arena_strdup("");
    int64_t len = strlen(s);
    if (idx < 0) idx = len + idx;
    if (idx < 0 || idx >= len) return arena_strdup("");
    char *r = malloc(2);
    r[0] = s[idx];
    r[1] = '\0';
    return r;
}

// ---- Array functions ----
// Layout: [count, capacity, elem0, elem1, ...]

int64_t *seven_arr_new(void) {
    int64_t *arr = malloc(sizeof(int64_t) * 18);
    arr[0] = 0;   // count
    arr[1] = 16;  // capacity
    return arr;
}

int64_t seven_arr_len(int64_t *arr) {
    return arr ? arr[0] : 0;
}

int64_t *seven_arr_push(int64_t *arr, int64_t val) {
    if (!arr) return arr;
    int64_t count = arr[0];
    int64_t cap = arr[1];
    if (count >= cap) {
        cap = cap * 2;
        arr = realloc(arr, sizeof(int64_t) * (cap + 2));
        arr[1] = cap;
    }
    arr[2 + count] = val;
    arr[0] = count + 1;
    return arr;
}

int64_t seven_arr_pop(int64_t *arr) {
    if (!arr || arr[0] == 0) return 0;
    arr[0]--;
    return arr[2 + arr[0]];
}

int64_t seven_arr_get(int64_t *arr, int64_t idx) {
    if (!arr) { fprintf(stderr, "Warning: array index on null array\n"); return 0; }
    int64_t count = arr[0];
    if (idx < 0) idx = count + idx;
    if (idx < 0 || idx >= count) {
        fprintf(stderr, "Warning: array index %" PRId64 " out of bounds (length %" PRId64 ")\n", idx, count);
        return 0;
    }
    return arr[2 + idx];
}

void seven_arr_set(int64_t *arr, int64_t idx, int64_t val) {
    if (!arr) { fprintf(stderr, "Warning: array set on null array\n"); return; }
    int64_t count = arr[0];
    if (idx < 0) idx = count + idx;
    if (idx < 0 || idx >= count) {
        fprintf(stderr, "Warning: array set index %" PRId64 " out of bounds (length %" PRId64 ")\n", idx, count);
        return;
    }
    arr[2 + idx] = val;
}

int64_t *seven_arr_slice(int64_t *arr, int64_t start, int64_t end) {
    int64_t *r = seven_arr_new();
    if (!arr) return r;
    int64_t count = arr[0];
    if (start < 0) start = count + start;
    if (end < 0) end = count + end;
    if (start < 0) start = 0;
    if (end > count) end = count;
    for (int64_t i = start; i < end; i++)
        r = seven_arr_push(r, arr[2 + i]);
    return r;
}

int64_t *seven_arr_step(int64_t *arr, int64_t step) {
    int64_t *r = seven_arr_new();
    if (!arr || step <= 0) return r;
    for (int64_t i = 0; i < arr[0]; i += step)
        r = seven_arr_push(r, arr[2 + i]);
    return r;
}

char *seven_str_repeat(const char *s, int64_t n) {
    if (!s || n <= 0) return seven_str_new("");
    size_t len = strlen(s);
    char *r = (char *)malloc(len * n + 1);
    if (!r) return seven_str_new("");
    for (int64_t i = 0; i < n; i++)
        memcpy(r + i * len, s, len);
    r[len * n] = '\0';
    return r;
}

int64_t seven_arr_remove_ret(int64_t *arr, int64_t idx) {
    if (!arr || arr[0] == 0) return 0;
    if (idx < 0) idx = arr[0] + idx;
    if (idx < 0 || idx >= arr[0]) return 0;
    int64_t removed = arr[2 + idx];
    for (int64_t i = idx; i < arr[0] - 1; i++)
        arr[2 + i] = arr[2 + i + 1];
    arr[0]--;
    return removed;
}

int64_t *seven_arr_insert_ret(int64_t *arr, int64_t idx, int64_t val) {
    if (!arr) arr = seven_arr_new();
    seven_arr_insert(arr, idx, val);
    return arr;
}

int64_t *seven_arr_concat(int64_t *a, int64_t *b) {
    int64_t *r = seven_arr_new();
    if (a) for (int64_t i = 0; i < a[0]; i++) r = seven_arr_push(r, a[2 + i]);
    if (b) for (int64_t i = 0; i < b[0]; i++) r = seven_arr_push(r, b[2 + i]);
    return r;
}

static int cmp_int64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

void seven_arr_sort(int64_t *arr) {
    if (!arr || arr[0] < 2) return;
    qsort(&arr[2], arr[0], sizeof(int64_t), cmp_int64);
}

void seven_arr_reverse(int64_t *arr) {
    if (!arr || arr[0] < 2) return;
    int64_t n = arr[0];
    for (int64_t i = 0; i < n / 2; i++) {
        int64_t tmp = arr[2 + i];
        arr[2 + i] = arr[2 + n - 1 - i];
        arr[2 + n - 1 - i] = tmp;
    }
}

char *seven_arr_join(int64_t *arr, const char *sep) {
    if (!arr || arr[0] == 0) return arena_strdup("");
    if (!sep) sep = "";
    size_t seplen = strlen(sep);
    char buf[65536];
    int pos = 0;
    for (int64_t i = 0; i < arr[0]; i++) {
        if (i > 0 && seplen > 0) {
            memcpy(buf + pos, sep, seplen);
            pos += seplen;
        }
        int64_t val = arr[2 + i];
        // Heuristic: looks like a valid string pointer?
        int is_string = 0;
#ifdef _WIN32
        if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF &&
            !IsBadReadPtr((void*)(uintptr_t)val, 1)) {
            const char *s = (const char *)(uintptr_t)val;
            is_string = 1;
            for (int k = 0; k < 4 && s[k] != '\0'; k++) {
                unsigned char c = (unsigned char)s[k];
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') {
                    is_string = 0;
                    break;
                }
            }
        }
#endif
        if (is_string) {
            pos += snprintf(buf + pos, sizeof(buf) - pos, "%s", (const char *)(uintptr_t)val);
        } else {
            pos += snprintf(buf + pos, sizeof(buf) - pos, "%" PRId64, val);
        }
    }
    buf[pos] = '\0';
    return arena_strdup(buf);
}

int64_t *seven_arr_range(int64_t start, int64_t end, int64_t step) {
    int64_t *r = seven_arr_new();
    if (step == 0) step = 1;
    if (step > 0) {
        for (int64_t i = start; i < end; i += step) r = seven_arr_push(r, i);
    } else {
        for (int64_t i = start; i > end; i += step) r = seven_arr_push(r, i);
    }
    return r;
}

int64_t seven_arr_find(int64_t *arr, int64_t val) {
    if (!arr) return -1;
    for (int64_t i = 0; i < arr[0]; i++)
        if (arr[2 + i] == val) return i;
    return -1;
}

int64_t *seven_arr_unique(int64_t *arr) {
    int64_t *r = seven_arr_new();
    if (!arr) return r;
    for (int64_t i = 0; i < arr[0]; i++) {
        if (seven_arr_find(r, arr[2 + i]) == -1)
            r = seven_arr_push(r, arr[2 + i]);
    }
    return r;
}

int64_t *seven_arr_fill(int64_t count, int64_t val) {
    int64_t *r = seven_arr_new();
    for (int64_t i = 0; i < count; i++) r = seven_arr_push(r, val);
    return r;
}

void seven_arr_insert(int64_t *arr, int64_t idx, int64_t val) {
    if (!arr) return;
    int64_t count = arr[0];
    if (idx < 0 || idx > count || count >= arr[1]) return;
    for (int64_t i = count; i > idx; i--)
        arr[2 + i] = arr[2 + i - 1];
    arr[2 + idx] = val;
    arr[0]++;
}

void seven_arr_remove(int64_t *arr, int64_t idx) {
    if (!arr) return;
    int64_t count = arr[0];
    if (idx < 0) idx = count + idx;
    if (idx < 0 || idx >= count) return;
    for (int64_t i = idx; i < count - 1; i++)
        arr[2 + i] = arr[2 + i + 1];
    arr[0]--;
}

// ---- Dictionary functions ----
// Layout: [count, capacity, key0, val0, key1, val1, ...]
// Keys are char* cast to int64_t

int64_t *seven_dict_new(void) {
    int64_t cap = 16;
    int64_t *dict = malloc(sizeof(int64_t) * (2 + cap * 2));
    dict[0] = 0;    // count
    dict[1] = cap;  // capacity
    for (int64_t i = 0; i < cap * 2; i++) dict[2 + i] = 0;
    return dict;
}

static int64_t dict_find_slot(int64_t *dict, const char *key) {
    int64_t count = dict[0];
    for (int64_t i = 0; i < count; i++) {
        char *k = (char *)(uintptr_t)dict[2 + i * 2];
        if (k && strcmp(k, key) == 0) return i;
    }
    return -1;
}

int64_t seven_dict_len(int64_t *dict) {
    return dict ? dict[0] : 0;
}

int64_t *seven_dict_set(int64_t *dict, const char *key, int64_t val) {
    if (!dict || !key) return dict;
    int64_t slot = dict_find_slot(dict, key);
    if (slot >= 0) {
        dict[2 + slot * 2 + 1] = val;
        return dict;
    }
    int64_t count = dict[0];
    int64_t cap = dict[1];
    if (count >= cap) {
        int64_t new_cap = cap * 2;
        dict = realloc(dict, sizeof(int64_t) * (2 + new_cap * 2));
        if (!dict) return NULL;
        for (int64_t i = cap * 2; i < new_cap * 2; i++) dict[2 + i] = 0;
        dict[1] = new_cap;
    }
    dict[2 + count * 2] = (int64_t)(uintptr_t)arena_strdup(key);
    dict[2 + count * 2 + 1] = val;
    dict[0] = count + 1;
    return dict;
}

int64_t seven_dict_get(int64_t *dict, const char *key) {
    if (!dict || !key) return 0;
    int64_t slot = dict_find_slot(dict, key);
    if (slot < 0) return 0;
    return dict[2 + slot * 2 + 1];
}

int64_t seven_dict_has(int64_t *dict, const char *key) {
    if (!dict || !key) return 0;
    return dict_find_slot(dict, key) >= 0 ? 1 : 0;
}

void seven_dict_remove(int64_t *dict, const char *key) {
    if (!dict || !key) return;
    int64_t slot = dict_find_slot(dict, key);
    if (slot < 0) return;
    int64_t count = dict[0];
    // key is arena-allocated, no individual free needed
    for (int64_t i = slot; i < count - 1; i++) {
        dict[2 + i * 2] = dict[2 + (i + 1) * 2];
        dict[2 + i * 2 + 1] = dict[2 + (i + 1) * 2 + 1];
    }
    dict[0] = count - 1;
}

int64_t *seven_dict_keys(int64_t *dict) {
    int64_t *arr = seven_arr_new();
    if (!dict) return arr;
    int64_t count = dict[0];
    for (int64_t i = 0; i < count; i++) {
        arr = seven_arr_push(arr, dict[2 + i * 2]);
    }
    return arr;
}

int64_t *seven_dict_values(int64_t *dict) {
    int64_t *arr = seven_arr_new();
    if (!dict) return arr;
    int64_t count = dict[0];
    for (int64_t i = 0; i < count; i++) {
        arr = seven_arr_push(arr, dict[2 + i * 2 + 1]);
    }
    return arr;
}

int64_t *seven_dict_merge(int64_t *a, int64_t *b) {
    int64_t *r = seven_dict_new();
    if (a) {
        for (int64_t i = 0; i < a[0]; i++)
            r = seven_dict_set(r, (char *)(uintptr_t)a[2 + i * 2], a[2 + i * 2 + 1]);
    }
    if (b) {
        for (int64_t i = 0; i < b[0]; i++)
            r = seven_dict_set(r, (char *)(uintptr_t)b[2 + i * 2], b[2 + i * 2 + 1]);
    }
    return r;
}

char *seven_dict_to_str(int64_t *dict) {
    if (!dict || dict[0] == 0) return arena_strdup("{}");
    char buf[65536];
    int pos = 0;
    buf[pos++] = '{';
    int64_t count = dict[0];
    for (int64_t i = 0; i < count; i++) {
        if (i > 0) { buf[pos++] = ','; buf[pos++] = ' '; }
        char *k = (char *)(uintptr_t)dict[2 + i * 2];
        pos += snprintf(buf + pos, sizeof(buf) - pos, "\"%s\": %" PRId64, k ? k : "", dict[2 + i * 2 + 1]);
    }
    buf[pos++] = '}';
    buf[pos] = '\0';
    return arena_strdup(buf);
}

// ---- Math functions ----

int64_t seven_pow(int64_t base, int64_t exp) {
    if (exp < 0) return 0;
    int64_t result = 1;
    while (exp > 0) {
        if (exp & 1) result *= base;
        base *= base;
        exp >>= 1;
    }
    return result;
}

int64_t seven_clamp(int64_t val, int64_t lo, int64_t hi) {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

int64_t seven_sign(int64_t n) {
    if (n > 0) return 1;
    if (n < 0) return -1;
    return 0;
}

int64_t seven_gcd(int64_t a, int64_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { int64_t t = b; b = a % b; a = t; }
    return a;
}

int64_t seven_sum(int64_t *arr) {
    if (!arr) return 0;
    int64_t s = 0;
    for (int64_t i = 0; i < arr[0]; i++) s += arr[2 + i];
    return s;
}

int64_t seven_avg(int64_t *arr) {
    if (!arr || arr[0] == 0) return 0;
    return seven_sum(arr) / arr[0];
}

int64_t seven_abs_val(int64_t n) {
    return n < 0 ? -n : n;
}

// ---- Conversion ----

char *seven_hex(int64_t n) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%" PRIx64, n);
    return arena_strdup(buf);
}

char *seven_bin(int64_t n) {
    if (n == 0) return arena_strdup("0");
    char buf[65];
    int pos = 64;
    buf[pos] = '\0';
    uint64_t u = (uint64_t)n;
    while (u > 0) {
        buf[--pos] = '0' + (u & 1);
        u >>= 1;
    }
    return arena_strdup(&buf[pos]);
}

int64_t seven_bool(int64_t val) {
    return val ? 1 : 0;
}

int64_t seven_number(const char *s) {
    return s ? atoll(s) : 0;
}

// ---- File I/O ----

int64_t seven_file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 ? 1 : 0;
}

void seven_file_write(const char *path, const char *data) {
    FILE *f = fopen(path, "w");
    if (f) { fputs(data ? data : "", f); fclose(f); }
}

char *seven_file_read(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return arena_strdup("");
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(len + 1);
    size_t read = fread(buf, 1, len, f);
    buf[read] = '\0';
    fclose(f);
    return buf;
}

void seven_file_append(const char *path, const char *data) {
    FILE *f = fopen(path, "a");
    if (f) { fputs(data ? data : "", f); fclose(f); }
}

void seven_file_delete(const char *path) {
    remove(path);
}

// ---- OS/System ----

int64_t seven_time(void) {
    return (int64_t)time(NULL);
}

int64_t seven_clock_ns(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return (int64_t)((double)count.QuadPart / freq.QuadPart * 1000000000.0);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
#endif
}

void seven_sleep(int64_t seconds) {
#ifdef _WIN32
    Sleep((DWORD)(seconds * 1000));
#else
    sleep((unsigned)seconds);
#endif
}

char *seven_time_format(int64_t epoch, const char *fmt) {
    time_t t = (time_t)epoch;
    struct tm *tm = localtime(&t);
    if (!tm) return arena_strdup("");
    char buf[256];
    strftime(buf, sizeof(buf), fmt ? fmt : "%Y-%m-%d %H:%M:%S", tm);
    return arena_strdup(buf);
}

char *seven_env(const char *name) {
#ifdef _WIN32
    char buf[4096];
    DWORD len = GetEnvironmentVariableA(name, buf, sizeof(buf));
    if (len == 0 || len >= sizeof(buf)) return arena_strdup("");
    return arena_strdup(buf);
#else
    const char *val = getenv(name);
    return arena_strdup(val ? val : "");
#endif
}

int64_t seven_system(const char *cmd) {
    return (int64_t)system(cmd);
}

// ---- I/O ----

char *seven_ask(const char *prompt) {
    if (prompt) printf("%s", prompt);
    fflush(stdout);
    char buf[4096];
    if (!fgets(buf, sizeof(buf), stdin)) return arena_strdup("");
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
    return arena_strdup(buf);
}

void seven_show_int(int64_t val) {
    printf("%" PRId64 "\n", val);
}

void seven_show_str(const char *s) {
    printf("%s\n", s ? s : "");
}

void seven_show_err(const char *s) {
    fprintf(stderr, "%s\n", s ? s : "");
}

void seven_show_raw(const char *s) {
    printf("%s", s ? s : "");
}

void seven_show_raw_val(int64_t val) {
    // Same heuristic as seven_show_val but without a trailing newline
    if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)val, 1)) {
            const char *s = (const char *)(uintptr_t)val;
            int looks_like_string = 1;
            for (int i = 0; i < 4 && s[i] != '\0'; i++) {
                unsigned char c = (unsigned char)s[i];
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') { looks_like_string = 0; break; }
            }
            if (looks_like_string && s[0] != '\0') { printf("%s", s); return; }
        }
#endif
    }
    printf("%" PRId64, val);
}

void seven_show_float(double d) {
    // Print cleanly: integers-as-floats without trailing zeros, else up to 6 sig digits
    if (d == (long long)d && d < 1e15 && d > -1e15) {
        printf("%.1f\n", d);
    } else {
        printf("%g\n", d);
    }
}

char *seven_float_to_str(double d) {
    char buf[64];
    if (d == (long long)d && d < 1e15 && d > -1e15)
        snprintf(buf, sizeof(buf), "%.1f", d);
    else
        snprintf(buf, sizeof(buf), "%g", d);
    return arena_strdup(buf);
}

// Float math
double seven_fsqrt(double x) {
    if (x < 0) return 0;
    double g = x, prev = 0;
    for (int i = 0; i < 100 && g != prev; i++) { prev = g; g = (g + x / g) / 2.0; }
    return g;
}
double seven_ffloor(double x) { long long n = (long long)x; if (x < 0 && (double)n != x) n--; return (double)n; }
double seven_fceil(double x)  { long long n = (long long)x; if (x > 0 && (double)n != x) n++; return (double)n; }
double seven_fround(double x) { return (x >= 0) ? seven_ffloor(x + 0.5) : seven_fceil(x - 0.5); }
double seven_fabs_val(double x) { return x < 0 ? -x : x; }
double seven_fpow(double base, double exp) {
    // integer-exponent fast path; otherwise exp*log approximation
    if (exp == (long long)exp) {
        double r = 1.0; long long e = (long long)exp;
        int neg = e < 0; if (neg) e = -e;
        for (long long i = 0; i < e; i++) r *= base;
        return neg ? 1.0 / r : r;
    }
    return base; // non-integer exponent not supported without libm
}
double seven_int_to_float(int64_t n) { return (double)n; }
int64_t seven_float_to_int(double d) { return (int64_t)d; }
double seven_str_to_float(const char *s) { return s ? atof(s) : 0.0; }

void seven_show_val(int64_t val) {
    // Heuristic: if value looks like a valid heap pointer (> 0x10000), try as string
    if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)val, 1)) {
            const char *s = (const char *)(uintptr_t)val;
            // Check first few bytes look like printable ASCII or UTF-8
            int looks_like_string = 1;
            for (int i = 0; i < 4 && s[i] != '\0'; i++) {
                unsigned char c = (unsigned char)s[i];
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') {
                    looks_like_string = 0;
                    break;
                }
            }
            if (looks_like_string && s[0] != '\0') {
                printf("%s\n", s);
                return;
            }
        }
#endif
    }
    printf("%" PRId64 "\n", val);
}

// ---- Dynamic value length ----
// Heuristic: determine if value is array/dict/string and return length
int64_t seven_val_len(int64_t val) {
    if (val == 0) return 0;
    if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)val, 16)) {
#endif
            int64_t *arr = (int64_t *)(uintptr_t)val;
            int64_t count = arr[0];
            int64_t cap = arr[1];
            if (count >= 0 && count <= 1000000 && cap >= count && cap <= 10000000) {
                return count;
            }
            return seven_str_len((const char *)(uintptr_t)val);
#ifdef _WIN32
        }
#endif
    }
    return 0;
}

// ---- Dynamic value comparison ----
// Heuristic: if both values look like heap pointers, try string comparison
static int is_likely_ptr(int64_t val) {
    return val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF;
}

int64_t seven_val_eq(int64_t a, int64_t b) {
    if (a == b) return 1;
    if (is_likely_ptr(a) && is_likely_ptr(b)) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)a, 1) && !IsBadReadPtr((void*)(uintptr_t)b, 1)) {
            const char *sa = (const char *)(uintptr_t)a;
            const char *sb = (const char *)(uintptr_t)b;
            if (sa[0] != '\0' && sb[0] != '\0')
                return strcmp(sa, sb) == 0 ? 1 : 0;
        }
#else
        const char *sa = (const char *)(uintptr_t)a;
        const char *sb = (const char *)(uintptr_t)b;
        return strcmp(sa, sb) == 0 ? 1 : 0;
#endif
    }
    return 0;
}

// ---- Try/Catch support ----

#define MAX_TRY_DEPTH 32
static jmp_buf try_stack[MAX_TRY_DEPTH];
static int try_depth = 0;
static char last_error[256] = "";

jmp_buf *seven_try_enter(void) {
    if (try_depth >= MAX_TRY_DEPTH) return NULL;
    return &try_stack[try_depth++];
}

void seven_try_leave(void) {
    if (try_depth > 0) try_depth--;
}

void seven_throw(const char *msg) {
    if (try_depth > 0) {
        strncpy(last_error, msg ? msg : "error", sizeof(last_error) - 1);
        last_error[sizeof(last_error) - 1] = '\0';
        try_depth--;
        longjmp(try_stack[try_depth], 1);
    }
    fprintf(stderr, "Unhandled error: %s\n", msg ? msg : "error");
    exit(1);
}

const char *seven_get_error(void) {
    return last_error;
}

int seven_has_try(void) {
    return try_depth > 0;
}

// ---- Missing math builtins ----

int64_t seven_min(int64_t a, int64_t b) {
    return a < b ? a : b;
}

int64_t seven_max(int64_t a, int64_t b) {
    return a > b ? a : b;
}

int64_t seven_sqrt(int64_t n) {
    if (n <= 0) return 0;
    int64_t x = n, y = (x + 1) / 2;
    while (y < x) { x = y; y = (x + n / x) / 2; }
    return x;
}

int64_t seven_random(int64_t lo, int64_t hi) {
    static int seeded = 0;
    if (!seeded) { srand((unsigned)time(NULL)); seeded = 1; }
    if (hi <= lo) return lo;
    return lo + (int64_t)(rand() % (hi - lo + 1));
}

// ---- Missing string methods ----

int64_t seven_str_startswith(const char *s, const char *prefix) {
    if (!s || !prefix) return 0;
    size_t plen = strlen(prefix);
    return strncmp(s, prefix, plen) == 0 ? 1 : 0;
}

int64_t seven_str_endswith(const char *s, const char *suffix) {
    if (!s || !suffix) return 0;
    size_t slen = strlen(s), xlen = strlen(suffix);
    if (xlen > slen) return 0;
    return strcmp(s + slen - xlen, suffix) == 0 ? 1 : 0;
}

int64_t *seven_str_split(const char *s, const char *delim) {
    int64_t *arr = seven_arr_new();
    if (!s || !delim || !*delim) {
        arr = seven_arr_push(arr, (int64_t)(intptr_t)arena_strdup(s ? s : ""));
        return arr;
    }
    char *copy = malloc(strlen(s) + 1);
    strcpy(copy, s);
    size_t dlen = strlen(delim);
    char *p = copy;
    while (1) {
        char *found = strstr(p, delim);
        if (!found) {
            arr = seven_arr_push(arr, (int64_t)(intptr_t)arena_strdup(p));
            break;
        }
        *found = '\0';
        arr = seven_arr_push(arr, (int64_t)(intptr_t)arena_strdup(p));
        p = found + dlen;
    }
    free(copy);
    return arr;
}

// ---- type() ----

const char *seven_type(int64_t val, int kind) {
    (void)val;
    switch (kind) {
        case 0: return "int";
        case 1: return "string";
        case 2: return "array";
        case 3: return "dict";
        case 4: return "object";
        case 5: return "float";
        default: return "unknown";
    }
}

// ---- args() ----

static int s_argc = 0;
static char **s_argv = NULL;

void seven_set_args(int argc, char **argv) {
    s_argc = argc;
    s_argv = argv;
}

int64_t *seven_args(void) {
    int64_t *arr = seven_arr_new();
    for (int i = 0; i < s_argc; i++)
        arr = seven_arr_push(arr, (int64_t)(intptr_t)arena_strdup(s_argv[i]));
    return arr;
}

// ---- lines() ----

int64_t *seven_lines(const char *path) {
    int64_t *arr = seven_arr_new();
    FILE *f = fopen(path, "r");
    if (!f) return arr;
    char buf[4096];
    while (fgets(buf, sizeof(buf), f)) {
        size_t len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
        arr = seven_arr_push(arr, (int64_t)(intptr_t)arena_strdup(buf));
    }
    fclose(f);
    return arr;
}

void seven_arr_clear(int64_t *arr) {
    if (!arr) return;
    arr[0] = 0;
}

void seven_arr_shuffle(int64_t *arr) {
    if (!arr || arr[0] < 2) return;
    int64_t n = arr[0];
    for (int64_t i = n - 1; i > 0; i--) {
        int64_t j = rand() % (i + 1);
        int64_t tmp = arr[2 + i];
        arr[2 + i] = arr[2 + j];
        arr[2 + j] = tmp;
    }
}

// ---- JSON support ----

static const char *json_skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

static int64_t json_parse_value(const char **pp);

static int64_t json_parse_string(const char **pp) {
    const char *p = *pp;
    if (*p != '"') return (int64_t)(intptr_t)arena_strdup("");
    p++;
    char buf[4096];
    int i = 0;
    while (*p && *p != '"' && i < 4095) {
        if (*p == '\\' && p[1]) {
            p++;
            switch (*p) {
                case 'n': buf[i++] = '\n'; break;
                case 't': buf[i++] = '\t'; break;
                case 'r': buf[i++] = '\r'; break;
                case '"': buf[i++] = '"'; break;
                case '\\': buf[i++] = '\\'; break;
                default: buf[i++] = *p; break;
            }
        } else {
            buf[i++] = *p;
        }
        p++;
    }
    buf[i] = '\0';
    if (*p == '"') p++;
    *pp = p;
    return (int64_t)(intptr_t)arena_strdup(buf);
}

static int64_t json_parse_number(const char **pp) {
    const char *p = *pp;
    char buf[64];
    int i = 0;
    if (*p == '-') buf[i++] = *p++;
    while (*p >= '0' && *p <= '9' && i < 63) buf[i++] = *p++;
    buf[i] = '\0';
    *pp = p;
    return atoll(buf);
}

static int64_t json_parse_array(const char **pp) {
    const char *p = *pp;
    p++; // skip [
    int64_t *arr = seven_arr_new();
    p = json_skip_ws(p);
    if (*p == ']') { *pp = p + 1; return (int64_t)(intptr_t)arr; }
    while (*p) {
        p = json_skip_ws(p);
        int64_t val = json_parse_value(&p);
        arr = seven_arr_push(arr, val);
        p = json_skip_ws(p);
        if (*p == ',') p++;
        else break;
    }
    p = json_skip_ws(p);
    if (*p == ']') p++;
    *pp = p;
    return (int64_t)(intptr_t)arr;
}

static int64_t json_parse_object(const char **pp) {
    const char *p = *pp;
    p++; // skip {
    int64_t *dict = seven_dict_new();
    p = json_skip_ws(p);
    if (*p == '}') { *pp = p + 1; return (int64_t)(intptr_t)dict; }
    while (*p) {
        p = json_skip_ws(p);
        int64_t key = json_parse_string(&p);
        p = json_skip_ws(p);
        if (*p == ':') p++;
        p = json_skip_ws(p);
        int64_t val = json_parse_value(&p);
        dict = seven_dict_set(dict, (const char*)(uintptr_t)key, val);
        p = json_skip_ws(p);
        if (*p == ',') p++;
        else break;
    }
    p = json_skip_ws(p);
    if (*p == '}') p++;
    *pp = p;
    return (int64_t)(intptr_t)dict;
}

static int64_t json_parse_value(const char **pp) {
    const char *p = json_skip_ws(*pp);
    *pp = p;
    if (*p == '"') return json_parse_string(pp);
    if (*p == '[') return json_parse_array(pp);
    if (*p == '{') return json_parse_object(pp);
    if (*p == 't' && strncmp(p, "true", 4) == 0) { *pp = p + 4; return 1; }
    if (*p == 'f' && strncmp(p, "false", 5) == 0) { *pp = p + 5; return 0; }
    if (*p == 'n' && strncmp(p, "null", 4) == 0) { *pp = p + 4; return 0; }
    if (*p == '-' || (*p >= '0' && *p <= '9')) return json_parse_number(pp);
    return 0;
}

int64_t seven_json_parse(const char *s) {
    if (!s) return 0;
    const char *p = s;
    return json_parse_value(&p);
}

static void json_append(char **buf, int *len, int *cap, const char *s) {
    int slen = (int)strlen(s);
    while (*len + slen + 1 > *cap) {
        *cap *= 2;
        *buf = realloc(*buf, *cap);
    }
    memcpy(*buf + *len, s, slen);
    *len += slen;
    (*buf)[*len] = '\0';
}

static int is_json_string_ptr(int64_t val) {
    if (val <= 0x10000) return 0;
    if (val >= (int64_t)0x7FFFFFFFFFFF) return 0;
#ifdef _WIN32
    if (IsBadReadPtr((void*)(uintptr_t)val, 8)) return 0;
#endif
    int64_t *arr = (int64_t *)(uintptr_t)val;
    int64_t a = arr[0], b = arr[1];
    if (a >= 0 && a <= 1000000 && b >= a && b <= 10000000) return 0;
    const char *s = (const char *)(uintptr_t)val;
    for (int i = 0; i < 8 && s[i]; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 && c != '\n' && c != '\t' && c != '\r') return 0;
    }
    return 1;
}

static void json_stringify_val(int64_t val, char **buf, int *len, int *cap);

static void json_stringify_val(int64_t val, char **buf, int *len, int *cap) {
    if (val == 0) { json_append(buf, len, cap, "null"); return; }
    if (val > 0x10000 && val < (int64_t)0x7FFFFFFFFFFF) {
#ifdef _WIN32
        if (!IsBadReadPtr((void*)(uintptr_t)val, 16)) {
#endif
            int64_t *arr = (int64_t *)(uintptr_t)val;
            int64_t count = arr[0], acap = arr[1];
            if (count >= 0 && count <= 1000000 && acap >= count && acap <= 10000000) {
                if (count > 0 && (arr[2] > 0x10000) &&
#ifdef _WIN32
                    !IsBadReadPtr((void*)(uintptr_t)arr[2], 1) &&
#endif
                    is_json_string_ptr(arr[2])) {
                    json_append(buf, len, cap, "{");
                    for (int64_t i = 0; i < count; i++) {
                        if (i > 0) json_append(buf, len, cap, ",");
                        json_append(buf, len, cap, "\"");
                        json_append(buf, len, cap, (const char*)(uintptr_t)arr[2 + i * 2]);
                        json_append(buf, len, cap, "\":");
                        json_stringify_val(arr[2 + i * 2 + 1], buf, len, cap);
                    }
                    json_append(buf, len, cap, "}");
                } else {
                    json_append(buf, len, cap, "[");
                    for (int64_t i = 0; i < count; i++) {
                        if (i > 0) json_append(buf, len, cap, ",");
                        json_stringify_val(arr[2 + i], buf, len, cap);
                    }
                    json_append(buf, len, cap, "]");
                }
                return;
            }
            if (is_json_string_ptr(val)) {
                json_append(buf, len, cap, "\"");
                const char *s = (const char*)(uintptr_t)val;
                for (int i = 0; s[i]; i++) {
                    if (s[i] == '"') json_append(buf, len, cap, "\\\"");
                    else if (s[i] == '\\') json_append(buf, len, cap, "\\\\");
                    else if (s[i] == '\n') json_append(buf, len, cap, "\\n");
                    else if (s[i] == '\t') json_append(buf, len, cap, "\\t");
                    else { char c[2] = {s[i], 0}; json_append(buf, len, cap, c); }
                }
                json_append(buf, len, cap, "\"");
                return;
            }
#ifdef _WIN32
        }
#endif
    }
    char num[32];
    snprintf(num, sizeof(num), "%" PRId64, val);
    json_append(buf, len, cap, num);
}

char *seven_json_stringify(int64_t val) {
    int len = 0, cap = 256;
    char *buf = malloc(cap);
    buf[0] = '\0';
    json_stringify_val(val, &buf, &len, &cap);
    return buf;
}

// ============================================================
// Extended Math Library (P5: trig, log, exp)
// ============================================================
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E  2.71828182845904523536
#endif

double seven_fsin(double x)  { return sin(x); }
double seven_fcos(double x)  { return cos(x); }
double seven_ftan(double x)  { return tan(x); }
double seven_fasin(double x) { return asin(x); }
double seven_facos(double x) { return acos(x); }
double seven_fatan(double x) { return atan(x); }
double seven_fatan2(double y, double x) { return atan2(y, x); }
double seven_flog(double x)   { return log(x); }
double seven_flog2(double x)  { return log2(x); }
double seven_flog10(double x) { return log10(x); }
double seven_fexp(double x)   { return exp(x); }
double seven_fmod(double a, double b) { return fmod(a, b); }
double seven_fmin(double a, double b) { return a < b ? a : b; }
double seven_fmax(double a, double b) { return a > b ? a : b; }
double seven_pi(void) { return M_PI; }
double seven_e(void)  { return M_E; }
double seven_fhypot(double x, double y) { return sqrt(x*x + y*y); }
double seven_degrees(double rad) { return rad * (180.0 / M_PI); }
double seven_radians(double deg) { return deg * (M_PI / 180.0); }

// ============================================================
// Extended String Library (P5)
// ============================================================

char *seven_str_reverse(const char *s) {
    if (!s) return arena_strdup("");
    int len = (int)strlen(s);
    char *r = arena_alloc(len + 1);
    for (int i = 0; i < len; i++) r[i] = s[len - 1 - i];
    r[len] = '\0';
    return r;
}

char *seven_str_lstrip(const char *s) {
    if (!s) return arena_strdup("");
    while (*s && isspace((unsigned char)*s)) s++;
    return arena_strdup(s);
}

char *seven_str_rstrip(const char *s) {
    if (!s) return arena_strdup("");
    int len = (int)strlen(s);
    while (len > 0 && isspace((unsigned char)s[len-1])) len--;
    char *r = arena_alloc(len + 1);
    memcpy(r, s, len);
    r[len] = '\0';
    return r;
}

char *seven_str_center(const char *s, int64_t width, const char *fill) {
    if (!s) return arena_strdup("");
    int slen = (int)strlen(s);
    if (slen >= (int)width) return arena_strdup(s);
    char fc = (fill && fill[0]) ? fill[0] : ' ';
    int total = (int)width;
    int left = (total - slen) / 2;
    int right = total - slen - left;
    char *r = arena_alloc(total + 1);
    memset(r, fc, left);
    memcpy(r + left, s, slen);
    memset(r + left + slen, fc, right);
    r[total] = '\0';
    return r;
}

char *seven_str_zfill(const char *s, int64_t width) {
    if (!s) return arena_strdup("");
    int slen = (int)strlen(s);
    if (slen >= (int)width) return arena_strdup(s);
    int total = (int)width;
    char *r = arena_alloc(total + 1);
    int offset = 0;
    if (s[0] == '-' || s[0] == '+') {
        r[0] = s[0];
        offset = 1;
    }
    int zeros = total - slen;
    memset(r + offset, '0', zeros);
    memcpy(r + offset + zeros, s + offset, slen - offset);
    r[total] = '\0';
    return r;
}

int64_t seven_str_is_digit(const char *s) {
    if (!s || !*s) return 0;
    for (const char *p = s; *p; p++) {
        if (!isdigit((unsigned char)*p)) return 0;
    }
    return 1;
}

int64_t seven_str_is_alpha(const char *s) {
    if (!s || !*s) return 0;
    for (const char *p = s; *p; p++) {
        if (!isalpha((unsigned char)*p)) return 0;
    }
    return 1;
}

int64_t seven_str_is_space(const char *s) {
    if (!s || !*s) return 0;
    for (const char *p = s; *p; p++) {
        if (!isspace((unsigned char)*p)) return 0;
    }
    return 1;
}

// ============================================================
// Extended File/OS Library (P5)
// ============================================================

int64_t seven_file_size(const char *path) {
    if (!path) return -1;
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    return (int64_t)st.st_size;
}

int64_t seven_file_copy(const char *src, const char *dst) {
    if (!src || !dst) return 0;
    FILE *fin = fopen(src, "rb");
    if (!fin) return 0;
    FILE *fout = fopen(dst, "wb");
    if (!fout) { fclose(fin); return 0; }
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fin)) > 0)
        fwrite(buf, 1, n, fout);
    fclose(fin);
    fclose(fout);
    return 1;
}

int64_t seven_file_rename(const char *old_path, const char *new_path) {
    if (!old_path || !new_path) return 0;
    return rename(old_path, new_path) == 0 ? 1 : 0;
}

int64_t seven_dir_create(const char *path) {
    if (!path) return 0;
#ifdef _WIN32
    return _mkdir(path) == 0 ? 1 : 0;
#else
    return mkdir(path, 0755) == 0 ? 1 : 0;
#endif
}

int64_t seven_dir_exists(const char *path) {
    if (!path) return 0;
    struct stat st;
    if (stat(path, &st) != 0) return 0;
#ifdef _WIN32
    return (st.st_mode & _S_IFDIR) ? 1 : 0;
#else
    return S_ISDIR(st.st_mode) ? 1 : 0;
#endif
}

char *seven_cwd(void) {
    char buf[1024];
#ifdef _WIN32
    if (_getcwd(buf, sizeof(buf)))
        return arena_strdup(buf);
#else
    if (getcwd(buf, sizeof(buf)))
        return arena_strdup(buf);
#endif
    return arena_strdup("");
}

int64_t seven_pid(void) {
#ifdef _WIN32
    return (int64_t)GetCurrentProcessId();
#else
    return (int64_t)getpid();
#endif
}

char *seven_platform(void) {
#ifdef _WIN32
    return arena_strdup("windows");
#elif defined(__APPLE__)
    return arena_strdup("macos");
#elif defined(__linux__)
    return arena_strdup("linux");
#else
    return arena_strdup("unknown");
#endif
}

void seven_exit(int64_t code) {
    exit((int)code);
}

char *seven_str_title(const char *s) {
    if (!s) return arena_strdup("");
    int len = (int)strlen(s);
    char *r = arena_alloc(len + 1);
    int next_upper = 1;
    for (int i = 0; i < len; i++) {
        if (isspace((unsigned char)s[i]) || s[i] == '_' || s[i] == '-') {
            r[i] = s[i];
            next_upper = 1;
        } else if (next_upper) {
            r[i] = toupper((unsigned char)s[i]);
            next_upper = 0;
        } else {
            r[i] = tolower((unsigned char)s[i]);
        }
    }
    r[len] = '\0';
    return r;
}

char *seven_str_capitalize(const char *s) {
    if (!s || !*s) return arena_strdup("");
    int len = (int)strlen(s);
    char *r = arena_alloc(len + 1);
    r[0] = toupper((unsigned char)s[0]);
    for (int i = 1; i < len; i++) r[i] = tolower((unsigned char)s[i]);
    r[len] = '\0';
    return r;
}

int64_t *seven_dir_list(const char *path) {
    int64_t *arr = seven_arr_new();
    if (!path) return arr;
#ifdef _WIN32
    char pattern[1030];
    snprintf(pattern, sizeof(pattern), "%s\\*", path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return arr;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
            continue;
        char *name = arena_strdup(fd.cFileName);
        arr = seven_arr_push(arr, (int64_t)(uintptr_t)name);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    #include <dirent.h>
    DIR *d = opendir(path);
    if (!d) return arr;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
            continue;
        char *name = arena_strdup(ent->d_name);
        arr = seven_arr_push(arr, (int64_t)(uintptr_t)name);
    }
    closedir(d);
#endif
    return arr;
}
