// ============================================================
// SEVEN Language — C Runtime Library (for LLVM backend)
// Handles strings, arrays, and stdlib functions
// ============================================================
#ifndef SEVEN_RUNTIME_H
#define SEVEN_RUNTIME_H

#include <stdint.h>
#include <inttypes.h>

// Tagged value: bit 0 = 1 means pointer (string/array), 0 means integer
// We use a simpler approach: all values are int64_t
// Strings are heap-allocated, tracked separately

// ---- Arena allocator ----
void seven_arena_reset(void);

// ---- String functions ----
char *seven_str_new(const char *s);
char *seven_str_concat(const char *a, const char *b);
int64_t seven_str_len(const char *s);
int64_t seven_str_equal(const char *a, const char *b);
char *seven_str_from_int(int64_t n);
char *seven_val_to_str(int64_t val);
int64_t seven_str_to_int(const char *s);
char *seven_str_upper(const char *s);
char *seven_str_lower(const char *s);
char *seven_str_trim(const char *s);
int64_t seven_str_contains(const char *haystack, const char *needle);
char *seven_str_replace(const char *s, const char *old, const char *new_s);
char *seven_str_substr(const char *s, int64_t start, int64_t len);
int64_t seven_str_find(const char *s, const char *sub);
int64_t seven_str_count(const char *s, const char *sub);
char *seven_str_pad(const char *s, int64_t width, const char *ch);
int64_t seven_ord(const char *s);
char *seven_chr(int64_t code);
char *seven_str_char_at(const char *s, int64_t idx);

// ---- Array functions ----
// Arrays: [count, capacity, elem0, elem1, ...]
// Stored as int64_t* on heap
int64_t *seven_arr_new(void);
int64_t seven_arr_len(int64_t *arr);
int64_t seven_arr_contains(int64_t *arr, int64_t val);
int64_t *seven_arr_push(int64_t *arr, int64_t val);
int64_t seven_arr_pop(int64_t *arr);
int64_t seven_arr_get(int64_t *arr, int64_t idx);
void seven_arr_set(int64_t *arr, int64_t idx, int64_t val);
int64_t *seven_arr_slice(int64_t *arr, int64_t start, int64_t end);
int64_t *seven_arr_concat(int64_t *a, int64_t *b);
void seven_arr_sort(int64_t *arr);
void seven_arr_reverse(int64_t *arr);
char *seven_arr_join(int64_t *arr, const char *sep);
int64_t *seven_arr_range(int64_t start, int64_t end, int64_t step);
int64_t seven_arr_find(int64_t *arr, int64_t val);
int64_t *seven_arr_unique(int64_t *arr);
int64_t *seven_arr_fill(int64_t count, int64_t val);
void seven_arr_insert(int64_t *arr, int64_t idx, int64_t val);
void seven_arr_remove(int64_t *arr, int64_t idx);

// ---- Dictionary functions ----
// Dicts: [count, capacity, key0, val0, key1, val1, ...]
// Keys are char* cast to int64_t, values are int64_t
int64_t *seven_dict_new(void);
int64_t seven_dict_len(int64_t *dict);
int64_t *seven_dict_set(int64_t *dict, const char *key, int64_t val);
int64_t seven_dict_get(int64_t *dict, const char *key);
int64_t seven_dict_has(int64_t *dict, const char *key);
void seven_dict_remove(int64_t *dict, const char *key);
int64_t *seven_dict_keys(int64_t *dict);
int64_t *seven_dict_values(int64_t *dict);
int64_t *seven_dict_merge(int64_t *a, int64_t *b);
char *seven_dict_to_str(int64_t *dict);

// ---- Math functions ----
int64_t seven_pow(int64_t base, int64_t exp);
int64_t seven_clamp(int64_t val, int64_t lo, int64_t hi);
int64_t seven_sign(int64_t n);
int64_t seven_gcd(int64_t a, int64_t b);
int64_t seven_sum(int64_t *arr);
int64_t seven_avg(int64_t *arr);
int64_t seven_abs_val(int64_t n);

// ---- Conversion ----
char *seven_hex(int64_t n);
char *seven_bin(int64_t n);
int64_t seven_bool(int64_t val);
int64_t seven_number(const char *s);

// ---- File I/O ----
int64_t seven_file_exists(const char *path);
void seven_file_write(const char *path, const char *data);
char *seven_file_read(const char *path);
void seven_file_append(const char *path, const char *data);
void seven_file_delete(const char *path);

// ---- OS/System ----
int64_t seven_time(void);
int64_t seven_clock_ns(void);
void seven_sleep(int64_t seconds);
char *seven_time_format(int64_t epoch, const char *fmt);
char *seven_env(const char *name);
int64_t seven_system(const char *cmd);

// ---- I/O ----
char *seven_ask(const char *prompt);
void seven_show_int(int64_t val);
void seven_show_str(const char *s);
void seven_show_val(int64_t val);
void seven_show_float(double d);
void seven_show_err(const char *s);
void seven_show_raw(const char *s);
void seven_show_raw_val(int64_t val);

// ---- JSON ----
int64_t seven_json_parse(const char *s);
char *seven_json_stringify(int64_t val);

// ---- Dynamic value helpers ----
int64_t seven_val_eq(int64_t a, int64_t b);
int64_t seven_val_len(int64_t val);

// ---- Float support ----
char *seven_float_to_str(double d);
double seven_fsqrt(double x);
double seven_ffloor(double x);
double seven_fceil(double x);
double seven_fround(double x);
double seven_fabs_val(double x);
double seven_fpow(double base, double exp);
double seven_int_to_float(int64_t n);
int64_t seven_float_to_int(double d);
double seven_str_to_float(const char *s);

// ---- Try/Catch ----
#include <setjmp.h>
jmp_buf *seven_try_enter(void);
void seven_try_leave(void);
void seven_throw(const char *msg);
const char *seven_get_error(void);
int seven_has_try(void);

// ---- Missing math ----
int64_t seven_min(int64_t a, int64_t b);
int64_t seven_max(int64_t a, int64_t b);
int64_t seven_sqrt(int64_t n);
int64_t seven_random(int64_t lo, int64_t hi);

// ---- Missing string methods ----
int64_t seven_str_startswith(const char *s, const char *prefix);
int64_t seven_str_endswith(const char *s, const char *suffix);
int64_t *seven_str_split(const char *s, const char *delim);

// ---- type, args, lines ----
const char *seven_type(int64_t val, int kind);
void seven_set_args(int argc, char **argv);
int64_t *seven_args(void);
int64_t *seven_lines(const char *path);

// ---- Extra array/string helpers ----
int64_t *seven_arr_step(int64_t *arr, int64_t step);
char *seven_str_repeat(const char *s, int64_t n);
int64_t seven_arr_remove_ret(int64_t *arr, int64_t idx);
int64_t *seven_arr_insert_ret(int64_t *arr, int64_t idx, int64_t val);
void seven_arr_clear(int64_t *arr);
void seven_arr_shuffle(int64_t *arr);

// ---- Extended Math (trig, log, exp) ----
double seven_fsin(double x);
double seven_fcos(double x);
double seven_ftan(double x);
double seven_fasin(double x);
double seven_facos(double x);
double seven_fatan(double x);
double seven_fatan2(double y, double x);
double seven_flog(double x);
double seven_flog2(double x);
double seven_flog10(double x);
double seven_fexp(double x);
double seven_fmod(double a, double b);
double seven_fmin(double a, double b);
double seven_fmax(double a, double b);
double seven_pi(void);
double seven_e(void);
double seven_fhypot(double x, double y);
double seven_degrees(double rad);
double seven_radians(double deg);

// ---- Extended String ----
char *seven_str_reverse(const char *s);
char *seven_str_lstrip(const char *s);
char *seven_str_rstrip(const char *s);
char *seven_str_center(const char *s, int64_t width, const char *fill);
char *seven_str_zfill(const char *s, int64_t width);
int64_t seven_str_is_digit(const char *s);
int64_t seven_str_is_alpha(const char *s);
int64_t seven_str_is_space(const char *s);
char *seven_str_title(const char *s);
char *seven_str_capitalize(const char *s);

// ---- Extended File/OS ----
int64_t seven_file_size(const char *path);
int64_t seven_file_copy(const char *src, const char *dst);
int64_t seven_file_rename(const char *old_path, const char *new_path);
int64_t seven_dir_create(const char *path);
int64_t seven_dir_exists(const char *path);
char *seven_cwd(void);
int64_t seven_pid(void);
char *seven_platform(void);
void seven_exit(int64_t code);
int64_t *seven_dir_list(const char *path);

// ---- Process ----
char *seven_exec_cmd(const char *cmd);

// ---- Crypto ----
char *seven_sha256(const char *input);
char *seven_md5(const char *input);
char *seven_base64_encode(const char *input);
char *seven_base64_decode(const char *input);
int64_t seven_hash(const char *input);

// ---- Collections: Set ----
int64_t *seven_set_new(void);
int64_t *seven_set_add(int64_t *set, const char *val);
int64_t seven_set_has(int64_t *set, const char *val);
void seven_set_remove(int64_t *set, const char *val);
int64_t seven_set_size(int64_t *set);
int64_t *seven_set_to_arr(int64_t *set);
int64_t *seven_set_union(int64_t *a, int64_t *b);
int64_t *seven_set_intersect(int64_t *a, int64_t *b);
int64_t *seven_set_diff(int64_t *a, int64_t *b);

// ---- Network ----
char *seven_http_get(const char *url);
char *seven_http_post(const char *url, const char *data);
char *seven_url_encode(const char *input);
char *seven_url_decode(const char *input);

// ---- Threading ----
int64_t seven_thread_run(int64_t func_id, int64_t arg);
int64_t seven_thread_wait(int64_t thread_id);
int64_t seven_mutex_new(void);
void seven_mutex_lock(int64_t mutex_id);
void seven_mutex_unlock(int64_t mutex_id);
void seven_mutex_free(int64_t mutex_id);

// ---- Math constants & checks ----
double seven_inf(void);
double seven_nan_val(void);
int64_t seven_is_nan(double x);
int64_t seven_is_inf(double x);

// ---- Map helpers ----
int64_t *seven_map_from_arrays(int64_t *keys, int64_t *values);

// ---- String extra ----
char *seven_str_join_arr(int64_t *arr, const char *sep);
int64_t seven_str_match(const char *s, const char *pattern);
char *seven_str_slice(const char *s, int64_t start, int64_t end);

// ---- Math extra ----
int64_t seven_factorial(int64_t n);
int64_t seven_fib(int64_t n);
int64_t seven_is_prime(int64_t n);
int64_t seven_lcm(int64_t a, int64_t b);
int64_t seven_map_val(int64_t x, int64_t in_min, int64_t in_max, int64_t out_min, int64_t out_max);

// ---- Array extra ----
int64_t seven_arr_min(int64_t *arr);
int64_t seven_arr_max(int64_t *arr);
int64_t *seven_arr_zip(int64_t *a, int64_t *b);
int64_t *seven_arr_flat(int64_t *arr);
int64_t seven_arr_every(int64_t *arr, int64_t val);
int64_t seven_arr_some(int64_t *arr, int64_t val);
int64_t seven_arr_count(int64_t *arr, int64_t val);

// ---- Optional types (none) ----
#define SEVEN_NONE_SENTINEL ((int64_t)0x7DEADBEEFCAFE00LL)
int64_t seven_none(void);
int64_t seven_is_none(int64_t val);
int64_t seven_is_some(int64_t val);

// ---- Result type ----
int64_t seven_ok(int64_t val);
int64_t seven_err_result(int64_t msg);
int64_t seven_is_ok(int64_t result);
int64_t seven_is_err_result(int64_t result);
int64_t seven_unwrap(int64_t result);
int64_t seven_unwrap_err(int64_t result);

// ---- Interface checking ----
int64_t seven_check_interface(const char *iface_name, int64_t obj);

// ---- Async Runtime ----
typedef int64_t (*seven_async_fn)(int64_t arg);
int64_t seven_async_spawn(seven_async_fn fn, int64_t arg);
int64_t seven_async_await(int64_t task_id);
void seven_async_run_all(void);
int64_t seven_async_sleep(int64_t ms);

#endif
