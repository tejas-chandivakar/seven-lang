// ============================================================
// SEVEN Language — LLVM Code Generator Implementation
// Phase 13: Full LLVM backend with strings, arrays, stdlib
// ============================================================

#include "llvm_codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <io.h>
    #define PATH_SEP '\\'
#else
    #include <unistd.h>
    #define PATH_SEP '/'
#endif

// Runtime function refs (declared in declare_externals)
static LLVMValueRef rt_str_concat, rt_str_len, rt_str_equal;
static LLVMValueRef rt_str_upper, rt_str_lower, rt_str_trim;
static LLVMValueRef rt_str_contains, rt_str_replace, rt_str_substr;
static LLVMValueRef rt_str_find, rt_str_count, rt_str_pad;
static LLVMValueRef rt_str_from_int, rt_str_to_int, rt_val_to_str;
static LLVMValueRef rt_ord, rt_chr, rt_str_char_at;
static LLVMValueRef rt_arr_new, rt_arr_len, rt_arr_push, rt_arr_pop;
static LLVMValueRef rt_arr_get, rt_arr_set, rt_arr_sort, rt_arr_reverse;
static LLVMValueRef rt_arr_join, rt_arr_range, rt_arr_find, rt_arr_unique;
static LLVMValueRef rt_arr_fill, rt_arr_slice, rt_arr_concat;
static LLVMValueRef rt_arr_insert, rt_arr_remove, rt_arr_contains;
static LLVMValueRef rt_arr_step, rt_str_repeat, rt_arr_remove_ret, rt_arr_insert_ret;
static LLVMValueRef rt_pow, rt_clamp, rt_sign, rt_gcd;
static LLVMValueRef rt_sum, rt_avg, rt_abs_val;
static LLVMValueRef rt_hex, rt_bin, rt_bool_fn, rt_number;
static LLVMValueRef rt_file_exists, rt_file_write, rt_file_read;
static LLVMValueRef rt_file_append, rt_file_delete;
static LLVMValueRef rt_time, rt_clock_ns, rt_sleep_fn, rt_time_format, rt_env, rt_system_fn;
static LLVMValueRef rt_json_parse, rt_json_stringify;
static LLVMValueRef rt_ask, rt_show_int, rt_show_str, rt_show_val, rt_show_raw, rt_show_raw_val, rt_show_err;
static LLVMValueRef rt_val_eq, rt_val_len;
static LLVMValueRef rt_show_float, rt_float_to_str, rt_fsqrt, rt_ffloor, rt_fceil;
static LLVMValueRef rt_fround, rt_fabs, rt_fpow, rt_int_to_float, rt_float_to_int, rt_str_to_float;
static LLVMValueRef rt_dict_new, rt_dict_len, rt_dict_set, rt_dict_get;
static LLVMValueRef rt_dict_has, rt_dict_remove, rt_dict_keys, rt_dict_values;
static LLVMValueRef rt_dict_merge, rt_dict_to_str;
static LLVMValueRef rt_min, rt_max, rt_sqrt, rt_random;
static LLVMValueRef rt_try_enter, rt_try_leave, rt_throw, rt_get_error;
static LLVMValueRef fn_setjmp;
static LLVMValueRef rt_str_startswith, rt_str_endswith, rt_str_split;
static LLVMValueRef rt_type, rt_args, rt_lines;
static LLVMValueRef rt_arr_clear, rt_arr_shuffle;
// Extended Math (trig, log, exp)
static LLVMValueRef rt_fsin, rt_fcos, rt_ftan, rt_fasin, rt_facos, rt_fatan, rt_fatan2;
static LLVMValueRef rt_flog, rt_flog2, rt_flog10, rt_fexp, rt_fmod_fn, rt_fmin_fn, rt_fmax_fn;
static LLVMValueRef rt_pi, rt_e_const, rt_fhypot, rt_degrees, rt_radians;
// Extended String
static LLVMValueRef rt_str_reverse, rt_str_lstrip, rt_str_rstrip, rt_str_center, rt_str_zfill;
static LLVMValueRef rt_str_is_digit, rt_str_is_alpha, rt_str_is_space, rt_str_title, rt_str_capitalize;
// Extended File/OS
static LLVMValueRef rt_file_size, rt_file_copy, rt_file_rename;
static LLVMValueRef rt_dir_create, rt_dir_exists, rt_dir_list;
static LLVMValueRef rt_cwd, rt_pid_fn, rt_platform, rt_exit_fn;
// Process
static LLVMValueRef rt_exec_cmd;
// Crypto
static LLVMValueRef rt_sha256, rt_md5, rt_base64_encode, rt_base64_decode, rt_hash_fn;
// Collections: Set
static LLVMValueRef rt_set_new, rt_set_add, rt_set_has, rt_set_remove_fn, rt_set_size;
static LLVMValueRef rt_set_to_arr, rt_set_union, rt_set_intersect, rt_set_diff;
// Network
static LLVMValueRef rt_http_get, rt_http_post, rt_url_encode, rt_url_decode;
// Threading
static LLVMValueRef rt_thread_run, rt_thread_wait;
static LLVMValueRef rt_mutex_new, rt_mutex_lock, rt_mutex_unlock, rt_mutex_free;
// Math constants & checks
static LLVMValueRef rt_inf, rt_nan_val, rt_is_nan, rt_is_inf;
// Map helpers
static LLVMValueRef rt_map_from_arrays;
// String extra
static LLVMValueRef rt_str_match, rt_str_slice_fn;
// Math extra
static LLVMValueRef rt_factorial, rt_fib, rt_is_prime, rt_lcm, rt_map_val;
// Array extra
static LLVMValueRef rt_arr_min, rt_arr_max, rt_arr_zip, rt_arr_flat;
static LLVMValueRef rt_arr_every, rt_arr_some, rt_arr_count_fn;
// Optional / Result
static LLVMValueRef rt_none, rt_is_none, rt_is_some;
static LLVMValueRef rt_ok, rt_err_result, rt_is_ok, rt_is_err_result;
static LLVMValueRef rt_unwrap, rt_unwrap_err;

// ---- Forward declarations ----
static void compile_statement(SevenModule *mod);
static LLVMValueRef compile_expr(SevenModule *mod);
static void compile_show(SevenModule *mod);
static void compile_assignment(SevenModule *mod);
static void compile_if(SevenModule *mod);
static void compile_while(SevenModule *mod);
static void compile_repeat(SevenModule *mod);
static void compile_func_def(SevenModule *mod);
static void compile_extern(SevenModule *mod);
static void compile_func_call(SevenModule *mod, const char *name);
static void compile_assert(SevenModule *mod);
static void compile_each(SevenModule *mod);
static void compile_push(SevenModule *mod);
static void compile_pop(SevenModule *mod);
static void compile_nat_add(SevenModule *mod);
static void compile_nat_pop(SevenModule *mod);
static void compile_nat_insert(SevenModule *mod);
static void compile_nat_remove(SevenModule *mod);
static void compile_write_file(SevenModule *mod);
static void compile_read_file(SevenModule *mod);
static void compile_delete_file(SevenModule *mod);
static void compile_append_file(SevenModule *mod);
static LLVMValueRef compile_builtin_call(SevenModule *mod, const char *name);
static LLVMValueRef compile_array_literal(SevenModule *mod);
static LLVMValueRef compile_dict_literal(SevenModule *mod);
static void compile_try_catch(SevenModule *mod);
static void compile_use(SevenModule *mod);
static void predeclare_functions(SevenModule *mod);
static void compile_class_def(SevenModule *mod);
static ClassInfo *find_class(SevenModule *mod, const char *name);
static MethodInfo *find_method(SevenModule *mod, ClassInfo *cls, const char *name);
static LLVMValueRef compile_new_object(SevenModule *mod, ClassInfo *cls);
static void compile_match(SevenModule *mod);
static void compile_struct_def(SevenModule *mod);
static void compile_enum_def(SevenModule *mod);
static StructInfo *find_struct(SevenModule *mod, const char *name);
static EnumInfo *find_enum(SevenModule *mod, const char *name);

static int has_user_func(SevenModule *mod, const char *name) {
    for (int i = 0; i < mod->func_count; i++)
        if (strcmp(mod->funcs[i].name, name) == 0) return 1;
    return 0;
}

static void skip_newlines(SevenModule *mod) {
    while (lexer_peek(mod->lex)->type == TOK_NEWLINE)
        lexer_next(mod->lex);
}

// ---- Variable management ----
static VarInfo *find_var(SevenModule *mod, const char *name) {
    // Search current function scope first (locals shadow globals)
    for (int i = mod->var_count - 1; i >= mod->scope_start; i--) {
        if (strcmp(mod->vars[i].name, name) == 0)
            return &mod->vars[i];
    }
    // Then fall back to module-level globals (accessible from any function)
    for (int i = mod->scope_start - 1; i >= 0; i--) {
        if (mod->vars[i].is_global && strcmp(mod->vars[i].name, name) == 0)
            return &mod->vars[i];
    }
    return NULL;
}

static VarInfo *create_var(SevenModule *mod, const char *name, int is_string) {
    VarInfo *existing = find_var(mod, name);
    if (existing) return existing;

    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    VarInfo *v = &mod->vars[mod->var_count++];
    v->name = strdup(name);
    v->is_string = is_string;
    v->is_global = 0;
    v->declared_type = SEVEN_TYPE_DYNAMIC;

    // Top-level variables become real LLVM globals so functions can read them.
    if (mod->scope_start == 0) {
        LLVMValueRef g = LLVMAddGlobal(mod->module, i64, name);
        LLVMSetInitializer(g, LLVMConstInt(i64, 0, 0));
        LLVMSetLinkage(g, LLVMInternalLinkage);
        v->alloca = g;
        v->is_global = 1;
        return v;
    }

    // Function-local: alloca in the function entry block
    LLVMBasicBlockRef entry = LLVMGetEntryBasicBlock(mod->current_func);
    LLVMValueRef first_inst = LLVMGetFirstInstruction(entry);

    LLVMBuilderRef tmp = LLVMCreateBuilderInContext(mod->ctx);
    if (first_inst)
        LLVMPositionBuilderBefore(tmp, first_inst);
    else
        LLVMPositionBuilderAtEnd(tmp, entry);

    v->alloca = LLVMBuildAlloca(tmp, i64, name);
    LLVMDisposeBuilder(tmp);

    // Initialize to 0
    LLVMBuildStore(mod->builder, LLVMConstInt(i64, 0, 0), v->alloca);

    return v;
}

#define MAX_ERRORS 20

static void report_error(SevenModule *mod, const char *fmt, ...) {
    mod->error_count++;
    mod->has_error = 1;
    Token *t = lexer_peek(mod->lex);
    fprintf(stderr, "%s:%d: error: ", mod->lex->filename ? mod->lex->filename : "<input>", t ? t->line : 0);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
}

static void skip_to_next_statement(SevenModule *mod) {
    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_EOF || t->type == TOK_NEWLINE) break;
        if (t->type == TOK_END) break;
        lexer_next(mod->lex);
    }
}

// ---- Helpers ----
static LLVMValueRef load_var(SevenModule *mod, VarInfo *v) {
    LLVMValueRef raw = LLVMBuildLoad2(mod->builder, LLVMInt64TypeInContext(mod->ctx), v->alloca, v->name);
    if (v->is_string == 5) // float: reinterpret the i64 bits as double
        return LLVMBuildBitCast(mod->builder, raw, LLVMDoubleTypeInContext(mod->ctx), "fbits");
    if (v->is_string >= 1)
        return LLVMBuildIntToPtr(mod->builder, raw, LLVMPointerTypeInContext(mod->ctx, 0), "ptr");
    return raw;
}

static LLVMValueRef val_to_ptr(SevenModule *mod, LLVMValueRef val) {
    if (LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMPointerTypeKind) return val;
    return LLVMBuildIntToPtr(mod->builder, val, LLVMPointerTypeInContext(mod->ctx, 0), "toptr");
}

static LLVMValueRef val_to_i64(SevenModule *mod, LLVMValueRef val) {
    LLVMTypeKind k = LLVMGetTypeKind(LLVMTypeOf(val));
    if (k == LLVMPointerTypeKind)
        return LLVMBuildPtrToInt(mod->builder, val, LLVMInt64TypeInContext(mod->ctx), "toi64");
    if (k == LLVMDoubleTypeKind) // preserve float bits so nothing is lost through i64 slots
        return LLVMBuildBitCast(mod->builder, val, LLVMInt64TypeInContext(mod->ctx), "f2bits");
    return val;
}

static int is_ptr_val(LLVMValueRef val) {
    return LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMPointerTypeKind;
}

static int is_float_val(LLVMValueRef val) {
    return LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMDoubleTypeKind;
}

// ---- Gradual typing helpers ----
static const char *seven_type_name(int t) {
    switch (t) {
        case 0: return "int";
        case 1: return "str";
        case 2: return "array";
        case 3: return "dict";
        case 4: return "object";
        case 5: return "float";
        default: return "dynamic";
    }
}

static int parse_type_annotation(SevenModule *mod) {
    Token *t = lexer_next(mod->lex);
    if (t->value) {
        const char *tv = t->value;
        int is_optional = 0;
        char base[64] = {0};
        size_t len = strlen(tv);
        if (len > 1 && tv[len-1] == '?') {
            is_optional = 1;
            strncpy(base, tv, len-1);
            base[len-1] = '\0';
            tv = base;
        }
        (void)is_optional;
        if (strcmp(tv, "int") == 0)   return 0;
        if (strcmp(tv, "str") == 0 || strcmp(tv, "string") == 0)   return 1;
        if (strcmp(tv, "float") == 0) return 5;
        if (strcmp(tv, "bool") == 0)  return 0;
        if (strcmp(tv, "array") == 0 || strcmp(tv, "list") == 0) return 2;
        if (strcmp(tv, "dict") == 0 || strcmp(tv, "map") == 0)  return 3;
        if (strcmp(tv, "object") == 0) return 4;
        for (int i = 0; i < mod->type_alias_count; i++) {
            if (strcmp(mod->type_aliases[i].name, tv) == 0)
                return mod->type_aliases[i].type_code;
        }
    }
    report_error(mod, "unknown type '%s' (expected int, str, float, bool, array, dict, object)",
            t->value ? t->value : token_type_name(t->type));
    return SEVEN_TYPE_DYNAMIC;
}

// Convert any numeric value to double (f64)
static LLVMValueRef val_to_double(SevenModule *mod, LLVMValueRef val) {
    LLVMTypeRef dt = LLVMDoubleTypeInContext(mod->ctx);
    if (is_float_val(val)) return val;
    if (is_ptr_val(val)) val = val_to_i64(mod, val);
    return LLVMBuildSIToFP(mod->builder, val, dt, "i2f");
}

// Convert a double back to i64 for storage (truncation toward zero)
static LLVMValueRef double_to_i64(SevenModule *mod, LLVMValueRef val) {
    if (!is_float_val(val)) return val_to_i64(mod, val);
    return LLVMBuildFPToSI(mod->builder, val, LLVMInt64TypeInContext(mod->ctx), "f2i");
}

// ---- External function declarations ----
void declare_externals(SevenModule *mod) {
    LLVMTypeRef i8ptr = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i32 = LLVMInt32TypeInContext(mod->ctx);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);

    // printf(const char *, ...) -> int
    LLVMTypeRef printf_args[] = { i8ptr };
    LLVMTypeRef printf_type = LLVMFunctionType(i32, printf_args, 1, 1); // variadic
    mod->fn_printf = LLVMAddFunction(mod->module, "printf", printf_type);

    // exit(int) -> void
    LLVMTypeRef exit_args[] = { i32 };
    LLVMTypeRef exit_type = LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), exit_args, 1, 0);
    mod->fn_exit = LLVMAddFunction(mod->module, "exit", exit_type);

    // Format strings
    mod->fmt_int_nl = LLVMBuildGlobalStringPtr(mod->builder, "%lld\n", "fmt_int_nl");
    mod->fmt_str_nl = LLVMBuildGlobalStringPtr(mod->builder, "%s\n", "fmt_str_nl");
    mod->fmt_int = LLVMBuildGlobalStringPtr(mod->builder, "%lld", "fmt_int");
    mod->fmt_str = LLVMBuildGlobalStringPtr(mod->builder, "%s", "fmt_str");
    mod->fmt_newline = LLVMBuildGlobalStringPtr(mod->builder, "\n", "fmt_nl");

    LLVMTypeRef v = LLVMVoidTypeInContext(mod->ctx);

    // Helper to declare a function
    #define FN(var, cname, ret, n, ...) { \
        LLVMTypeRef a[] = { __VA_ARGS__ }; \
        var = LLVMAddFunction(mod->module, cname, LLVMFunctionType(ret, a, n, 0)); \
    }
    #define FN0(var, cname, ret) \
        var = LLVMAddFunction(mod->module, cname, LLVMFunctionType(ret, NULL, 0, 0));

    // String
    FN(rt_str_concat, "seven_str_concat", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_str_len, "seven_str_len", i64, 1, i8ptr);
    FN(rt_str_equal, "seven_str_equal", i64, 2, i8ptr, i8ptr);
    FN(rt_str_upper, "seven_str_upper", i8ptr, 1, i8ptr);
    FN(rt_str_lower, "seven_str_lower", i8ptr, 1, i8ptr);
    FN(rt_str_trim, "seven_str_trim", i8ptr, 1, i8ptr);
    FN(rt_str_contains, "seven_str_contains", i64, 2, i8ptr, i8ptr);
    FN(rt_str_replace, "seven_str_replace", i8ptr, 3, i8ptr, i8ptr, i8ptr);
    FN(rt_str_substr, "seven_str_substr", i8ptr, 3, i8ptr, i64, i64);
    FN(rt_str_find, "seven_str_find", i64, 2, i8ptr, i8ptr);
    FN(rt_str_count, "seven_str_count", i64, 2, i8ptr, i8ptr);
    FN(rt_str_pad, "seven_str_pad", i8ptr, 3, i8ptr, i64, i8ptr);
    FN(rt_str_from_int, "seven_str_from_int", i8ptr, 1, i64);
    FN(rt_val_to_str, "seven_val_to_str", i8ptr, 1, i64);
    FN(rt_str_to_int, "seven_str_to_int", i64, 1, i8ptr);
    FN(rt_ord, "seven_ord", i64, 1, i8ptr);
    FN(rt_chr, "seven_chr", i8ptr, 1, i64);
    FN(rt_str_char_at, "seven_str_char_at", i8ptr, 2, i8ptr, i64);

    // Array
    FN0(rt_arr_new, "seven_arr_new", i8ptr);
    FN(rt_arr_len, "seven_arr_len", i64, 1, i8ptr);
    FN(rt_arr_push, "seven_arr_push", v, 2, i8ptr, i64);
    FN(rt_arr_pop, "seven_arr_pop", i64, 1, i8ptr);
    FN(rt_arr_get, "seven_arr_get", i64, 2, i8ptr, i64);
    FN(rt_arr_set, "seven_arr_set", v, 3, i8ptr, i64, i64);
    FN(rt_arr_sort, "seven_arr_sort", v, 1, i8ptr);
    FN(rt_arr_reverse, "seven_arr_reverse", v, 1, i8ptr);
    FN(rt_arr_join, "seven_arr_join", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_arr_range, "seven_arr_range", i8ptr, 3, i64, i64, i64);
    FN(rt_arr_find, "seven_arr_find", i64, 2, i8ptr, i64);
    FN(rt_arr_unique, "seven_arr_unique", i8ptr, 1, i8ptr);
    FN(rt_arr_fill, "seven_arr_fill", i8ptr, 2, i64, i64);
    FN(rt_arr_slice, "seven_arr_slice", i8ptr, 3, i8ptr, i64, i64);
    FN(rt_arr_concat, "seven_arr_concat", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_arr_insert, "seven_arr_insert", v, 3, i8ptr, i64, i64);
    FN(rt_arr_remove, "seven_arr_remove", v, 2, i8ptr, i64);
    FN(rt_arr_contains, "seven_arr_contains", i64, 2, i8ptr, i64);
    FN(rt_arr_step, "seven_arr_step", i8ptr, 2, i8ptr, i64);
    FN(rt_str_repeat, "seven_str_repeat", i8ptr, 2, i8ptr, i64);
    FN(rt_arr_remove_ret, "seven_arr_remove_ret", i64, 2, i8ptr, i64);
    FN(rt_arr_insert_ret, "seven_arr_insert_ret", i8ptr, 3, i8ptr, i64, i64);
    FN(rt_arr_clear, "seven_arr_clear", v, 1, i8ptr);
    FN(rt_arr_shuffle, "seven_arr_shuffle", v, 1, i8ptr);

    // Smart add (string concat or int add at runtime)
    LLVMAddFunction(mod->module, "seven_smart_add", LLVMFunctionType(i64, (LLVMTypeRef[]){i64, i64}, 2, 0));

    // Math
    FN(rt_pow, "seven_pow", i64, 2, i64, i64);
    FN(rt_clamp, "seven_clamp", i64, 3, i64, i64, i64);
    FN(rt_sign, "seven_sign", i64, 1, i64);
    FN(rt_gcd, "seven_gcd", i64, 2, i64, i64);
    FN(rt_sum, "seven_sum", i64, 1, i8ptr);
    FN(rt_avg, "seven_avg", i64, 1, i8ptr);
    FN(rt_abs_val, "seven_abs_val", i64, 1, i64);

    // Conversion
    FN(rt_hex, "seven_hex", i8ptr, 1, i64);
    FN(rt_bin, "seven_bin", i8ptr, 1, i64);
    FN(rt_bool_fn, "seven_bool", i64, 1, i64);
    FN(rt_number, "seven_number", i64, 1, i8ptr);

    // File I/O
    FN(rt_file_exists, "seven_file_exists", i64, 1, i8ptr);
    FN(rt_file_write, "seven_file_write", v, 2, i8ptr, i8ptr);
    FN(rt_file_read, "seven_file_read", i8ptr, 1, i8ptr);
    FN(rt_file_append, "seven_file_append", v, 2, i8ptr, i8ptr);
    FN(rt_file_delete, "seven_file_delete", v, 1, i8ptr);

    // OS
    FN0(rt_time, "seven_time", i64);
    FN0(rt_clock_ns, "seven_clock_ns", i64);
    FN(rt_sleep_fn, "seven_sleep", v, 1, i64);
    FN(rt_time_format, "seven_time_format", i8ptr, 2, i64, i8ptr);
    FN(rt_json_parse, "seven_json_parse", i64, 1, i8ptr);
    FN(rt_json_stringify, "seven_json_stringify", i8ptr, 1, i64);
    FN(rt_env, "seven_env", i8ptr, 1, i8ptr);
    FN(rt_system_fn, "seven_system", i64, 1, i8ptr);

    // I/O
    FN(rt_ask, "seven_ask", i8ptr, 1, i8ptr);
    FN(rt_show_int, "seven_show_int", v, 1, i64);
    FN(rt_show_str, "seven_show_str", v, 1, i8ptr);
    FN(rt_show_val, "seven_show_val", v, 1, i64);
    FN(rt_show_raw, "seven_show_raw", v, 1, i8ptr);
    FN(rt_show_raw_val, "seven_show_raw_val", v, 1, i64);
    FN(rt_show_err, "seven_show_err", v, 1, i8ptr);
    FN(rt_val_eq, "seven_val_eq", i64, 2, i64, i64);
    FN(rt_val_len, "seven_val_len", i64, 1, i64);

    // Float functions
    LLVMTypeRef f64 = LLVMDoubleTypeInContext(mod->ctx);
    FN(rt_show_float, "seven_show_float", v, 1, f64);
    FN(rt_float_to_str, "seven_float_to_str", i8ptr, 1, f64);
    FN(rt_fsqrt, "seven_fsqrt", f64, 1, f64);
    FN(rt_ffloor, "seven_ffloor", f64, 1, f64);
    FN(rt_fceil, "seven_fceil", f64, 1, f64);
    FN(rt_fround, "seven_fround", f64, 1, f64);
    FN(rt_fabs, "seven_fabs_val", f64, 1, f64);
    FN(rt_fpow, "seven_fpow", f64, 2, f64, f64);
    FN(rt_int_to_float, "seven_int_to_float", f64, 1, i64);
    FN(rt_float_to_int, "seven_float_to_int", i64, 1, f64);
    FN(rt_str_to_float, "seven_str_to_float", f64, 1, i8ptr);

    // Extended Math (trig, log, exp)
    FN(rt_fsin, "seven_fsin", f64, 1, f64);
    FN(rt_fcos, "seven_fcos", f64, 1, f64);
    FN(rt_ftan, "seven_ftan", f64, 1, f64);
    FN(rt_fasin, "seven_fasin", f64, 1, f64);
    FN(rt_facos, "seven_facos", f64, 1, f64);
    FN(rt_fatan, "seven_fatan", f64, 1, f64);
    FN(rt_fatan2, "seven_fatan2", f64, 2, f64, f64);
    FN(rt_flog, "seven_flog", f64, 1, f64);
    FN(rt_flog2, "seven_flog2", f64, 1, f64);
    FN(rt_flog10, "seven_flog10", f64, 1, f64);
    FN(rt_fexp, "seven_fexp", f64, 1, f64);
    FN(rt_fmod_fn, "seven_fmod", f64, 2, f64, f64);
    FN(rt_fmin_fn, "seven_fmin", f64, 2, f64, f64);
    FN(rt_fmax_fn, "seven_fmax", f64, 2, f64, f64);
    FN0(rt_pi, "seven_pi", f64);
    FN0(rt_e_const, "seven_e", f64);
    FN(rt_fhypot, "seven_fhypot", f64, 2, f64, f64);
    FN(rt_degrees, "seven_degrees", f64, 1, f64);
    FN(rt_radians, "seven_radians", f64, 1, f64);

    // Extended String
    FN(rt_str_reverse, "seven_str_reverse", i8ptr, 1, i8ptr);
    FN(rt_str_lstrip, "seven_str_lstrip", i8ptr, 1, i8ptr);
    FN(rt_str_rstrip, "seven_str_rstrip", i8ptr, 1, i8ptr);
    FN(rt_str_center, "seven_str_center", i8ptr, 3, i8ptr, i64, i8ptr);
    FN(rt_str_zfill, "seven_str_zfill", i8ptr, 2, i8ptr, i64);
    FN(rt_str_is_digit, "seven_str_is_digit", i64, 1, i8ptr);
    FN(rt_str_is_alpha, "seven_str_is_alpha", i64, 1, i8ptr);
    FN(rt_str_is_space, "seven_str_is_space", i64, 1, i8ptr);
    FN(rt_str_title, "seven_str_title", i8ptr, 1, i8ptr);
    FN(rt_str_capitalize, "seven_str_capitalize", i8ptr, 1, i8ptr);

    // Extended File/OS
    FN(rt_file_size, "seven_file_size", i64, 1, i8ptr);
    FN(rt_file_copy, "seven_file_copy", i64, 2, i8ptr, i8ptr);
    FN(rt_file_rename, "seven_file_rename", i64, 2, i8ptr, i8ptr);
    FN(rt_dir_create, "seven_dir_create", i64, 1, i8ptr);
    FN(rt_dir_exists, "seven_dir_exists", i64, 1, i8ptr);
    FN(rt_dir_list, "seven_dir_list", i8ptr, 1, i8ptr);
    FN0(rt_cwd, "seven_cwd", i8ptr);
    FN0(rt_pid_fn, "seven_pid", i64);
    FN0(rt_platform, "seven_platform", i8ptr);
    FN(rt_exit_fn, "seven_exit", v, 1, i64);

    // Process
    FN(rt_exec_cmd, "seven_exec_cmd", i8ptr, 1, i8ptr);

    // Crypto
    FN(rt_sha256, "seven_sha256", i8ptr, 1, i8ptr);
    FN(rt_md5, "seven_md5", i8ptr, 1, i8ptr);
    FN(rt_base64_encode, "seven_base64_encode", i8ptr, 1, i8ptr);
    FN(rt_base64_decode, "seven_base64_decode", i8ptr, 1, i8ptr);
    FN(rt_hash_fn, "seven_hash", i64, 1, i8ptr);

    // Collections: Set
    FN0(rt_set_new, "seven_set_new", i8ptr);
    FN(rt_set_add, "seven_set_add", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_set_has, "seven_set_has", i64, 2, i8ptr, i8ptr);
    FN(rt_set_remove_fn, "seven_set_remove", v, 2, i8ptr, i8ptr);
    FN(rt_set_size, "seven_set_size", i64, 1, i8ptr);
    FN(rt_set_to_arr, "seven_set_to_arr", i8ptr, 1, i8ptr);
    FN(rt_set_union, "seven_set_union", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_set_intersect, "seven_set_intersect", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_set_diff, "seven_set_diff", i8ptr, 2, i8ptr, i8ptr);

    // Network
    FN(rt_http_get, "seven_http_get", i8ptr, 1, i8ptr);
    FN(rt_http_post, "seven_http_post", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_url_encode, "seven_url_encode", i8ptr, 1, i8ptr);
    FN(rt_url_decode, "seven_url_decode", i8ptr, 1, i8ptr);

    // Threading
    FN(rt_thread_run, "seven_thread_run", i64, 2, i64, i64);
    FN(rt_thread_wait, "seven_thread_wait", i64, 1, i64);
    FN0(rt_mutex_new, "seven_mutex_new", i64);
    FN(rt_mutex_lock, "seven_mutex_lock", v, 1, i64);
    FN(rt_mutex_unlock, "seven_mutex_unlock", v, 1, i64);
    FN(rt_mutex_free, "seven_mutex_free", v, 1, i64);

    // Math constants & checks
    FN0(rt_inf, "seven_inf", f64);
    FN0(rt_nan_val, "seven_nan_val", f64);
    FN(rt_is_nan, "seven_is_nan", i64, 1, f64);
    FN(rt_is_inf, "seven_is_inf", i64, 1, f64);

    // Map helpers
    FN(rt_map_from_arrays, "seven_map_from_arrays", i8ptr, 2, i8ptr, i8ptr);

    // String extra
    FN(rt_str_match, "seven_str_match", i64, 2, i8ptr, i8ptr);
    FN(rt_str_slice_fn, "seven_str_slice", i8ptr, 3, i8ptr, i64, i64);

    // Math extra
    FN(rt_factorial, "seven_factorial", i64, 1, i64);
    FN(rt_fib, "seven_fib", i64, 1, i64);
    FN(rt_is_prime, "seven_is_prime", i64, 1, i64);
    FN(rt_lcm, "seven_lcm", i64, 2, i64, i64);
    FN(rt_map_val, "seven_map_val", i64, 5, i64, i64, i64, i64, i64);

    // Array extra
    FN(rt_arr_min, "seven_arr_min", i64, 1, i8ptr);
    FN(rt_arr_max, "seven_arr_max", i64, 1, i8ptr);
    FN(rt_arr_zip, "seven_arr_zip", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_arr_flat, "seven_arr_flat", i8ptr, 1, i8ptr);
    FN(rt_arr_every, "seven_arr_every", i64, 2, i8ptr, i64);
    FN(rt_arr_some, "seven_arr_some", i64, 2, i8ptr, i64);
    FN(rt_arr_count_fn, "seven_arr_count", i64, 2, i8ptr, i64);

    // Optional / Result
    FN0(rt_none, "seven_none", i64);
    FN(rt_is_none, "seven_is_none", i64, 1, i64);
    FN(rt_is_some, "seven_is_some", i64, 1, i64);
    FN(rt_ok, "seven_ok", i64, 1, i64);
    FN(rt_err_result, "seven_err_result", i64, 1, i64);
    FN(rt_is_ok, "seven_is_ok", i64, 1, i64);
    FN(rt_is_err_result, "seven_is_err_result", i64, 1, i64);
    FN(rt_unwrap, "seven_unwrap", i64, 1, i64);
    FN(rt_unwrap_err, "seven_unwrap_err", i64, 1, i64);

    // Dictionary
    FN0(rt_dict_new, "seven_dict_new", i8ptr);
    FN(rt_dict_len, "seven_dict_len", i64, 1, i8ptr);
    FN(rt_dict_set, "seven_dict_set", i8ptr, 3, i8ptr, i8ptr, i64);
    FN(rt_dict_get, "seven_dict_get", i64, 2, i8ptr, i8ptr);
    FN(rt_dict_has, "seven_dict_has", i64, 2, i8ptr, i8ptr);
    FN(rt_dict_remove, "seven_dict_remove", v, 2, i8ptr, i8ptr);
    FN(rt_dict_keys, "seven_dict_keys", i8ptr, 1, i8ptr);
    FN(rt_dict_values, "seven_dict_values", i8ptr, 1, i8ptr);
    FN(rt_dict_merge, "seven_dict_merge", i8ptr, 2, i8ptr, i8ptr);
    FN(rt_dict_to_str, "seven_dict_to_str", i8ptr, 1, i8ptr);

    // Try/Catch
    FN0(rt_try_enter, "seven_try_enter", i8ptr);
    FN0(rt_try_leave, "seven_try_leave", v);
    FN(rt_throw, "seven_throw", v, 1, i8ptr);
    FN0(rt_get_error, "seven_get_error", i8ptr);
    // setjmp takes jmp_buf* (ptr) and returns int
    FN(fn_setjmp, "_setjmp", i32, 2, i8ptr, i8ptr);

    // New math
    FN(rt_min, "seven_min", i64, 2, i64, i64);
    FN(rt_max, "seven_max", i64, 2, i64, i64);
    FN(rt_sqrt, "seven_sqrt", i64, 1, i64);
    FN(rt_random, "seven_random", i64, 2, i64, i64);

    // New string methods
    FN(rt_str_startswith, "seven_str_startswith", i64, 2, i8ptr, i8ptr);
    FN(rt_str_endswith, "seven_str_endswith", i64, 2, i8ptr, i8ptr);
    FN(rt_str_split, "seven_str_split", i8ptr, 2, i8ptr, i8ptr);

    // type, args, lines
    FN(rt_type, "seven_type", i8ptr, 2, i64, i32);
    FN0(rt_args, "seven_args", i8ptr);
    FN(rt_lines, "seven_lines", i8ptr, 1, i8ptr);

    #undef FN
    #undef FN0
}

// ---- Codegen init ----
void seven_codegen_init(SevenModule *mod, const char *name) {
    memset(mod, 0, sizeof(*mod));
    mod->ctx = LLVMContextCreate();
    mod->module = LLVMModuleCreateWithNameInContext(name, mod->ctx);
    mod->builder = LLVMCreateBuilderInContext(mod->ctx);
    mod->target_triple = NULL;
}

void seven_codegen_set_target(SevenModule *mod, const char *triple) {
    mod->target_triple = triple;
    LLVMSetTarget(mod->module, triple);
}

void seven_codegen_set_opt(SevenModule *mod, int level) {
    if (level < 0) level = 0;
    if (level > 3) level = 3;
    mod->opt_level = level;
}

// ---- Expression compiler ----
// Returns LLVMValueRef (i64 for numbers, i8* for strings)

static LLVMValueRef compile_primary(SevenModule *mod) {
    Token *t = lexer_peek(mod->lex);

    switch (t->type) {
        case TOK_INT: {
            lexer_next(mod->lex);
            long long val = atoll(t->value);
            mod->last_expr_type = 0;
            return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), val, 1);
        }

        case TOK_FLOAT: {
            lexer_next(mod->lex);
            double val = atof(t->value);
            mod->last_expr_type = 5;
            return LLVMConstReal(LLVMDoubleTypeInContext(mod->ctx), val);
        }

        case TOK_STRING: {
            lexer_next(mod->lex);
            const char *sv = t->value;
            // Check for interpolation: contains '{'
            if (strchr(sv, '{') != NULL) {
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef result = NULL;
                const char *p = sv;
                while (*p) {
                    if (*p == '{') {
                        // Extract variable name between { and }
                        const char *start = p + 1;
                        const char *end = strchr(start, '}');
                        if (!end) break;
                        char varname[256];
                        int vlen = (int)(end - start);
                        if (vlen >= 256) vlen = 255;
                        memcpy(varname, start, vlen);
                        varname[vlen] = '\0';
                        // Look up variable and convert to string if needed
                        VarInfo *vi = find_var(mod, varname);
                        LLVMValueRef val;
                        if (vi) {
                            val = load_var(mod, vi);
                            if (vi->is_string == 5) {
                                // Float → string
                                LLVMTypeRef f64 = LLVMDoubleTypeInContext(mod->ctx);
                                LLVMValueRef fv = LLVMBuildBitCast(mod->builder, val, f64, "f");
                                val = LLVMBuildCall2(mod->builder,
                                    LLVMFunctionType(pt, (LLVMTypeRef[]){f64}, 1, 0),
                                    rt_float_to_str, (LLVMValueRef[]){fv}, 1, "ftos");
                            } else if (vi->is_string == 0 && vi->declared_type == SEVEN_TYPE_DYNAMIC) {
                                // Dynamic type — use heuristic (may be string pointer)
                                val = LLVMBuildCall2(mod->builder,
                                    LLVMFunctionType(pt, (LLVMTypeRef[]){i64t}, 1, 0),
                                    rt_val_to_str, (LLVMValueRef[]){val}, 1, "vtos");
                            } else if (vi->is_string != 1 && vi->is_string != 2 && vi->is_string != 3) {
                                // Known int → string
                                val = LLVMBuildCall2(mod->builder,
                                    LLVMFunctionType(pt, (LLVMTypeRef[]){i64t}, 1, 0),
                                    rt_str_from_int, (LLVMValueRef[]){val}, 1, "itos");
                            }
                        } else {
                            val = LLVMBuildGlobalStringPtr(mod->builder, "", "empty");
                        }
                        if (result)
                            result = LLVMBuildCall2(mod->builder,
                                LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0),
                                rt_str_concat, (LLVMValueRef[]){result, val}, 2, "concat");
                        else
                            result = val;
                        p = end + 1;
                    } else {
                        // Collect literal segment until next '{' or end
                        const char *seg_start = p;
                        while (*p && *p != '{') p++;
                        char seg[4096];
                        int slen = (int)(p - seg_start);
                        if (slen >= 4096) slen = 4095;
                        memcpy(seg, seg_start, slen);
                        seg[slen] = '\0';
                        LLVMValueRef sval = LLVMBuildGlobalStringPtr(mod->builder, seg, "seg");
                        if (result)
                            result = LLVMBuildCall2(mod->builder,
                                LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0),
                                rt_str_concat, (LLVMValueRef[]){result, sval}, 2, "concat");
                        else
                            result = sval;
                    }
                }
                LLVMValueRef sptr = result ? result : LLVMBuildGlobalStringPtr(mod->builder, "", "empty");
                mod->last_expr_type = 1;
                // Handle string literal method call: "...".method(args)
                if (lexer_peek(mod->lex)->type == TOK_DOT) {
                    lexer_next(mod->lex); // skip .
                    Token *mt = lexer_next(mod->lex);
                    const char *mname = mt->value;
                    lexer_expect(mod->lex, TOK_LPAREN);
                    LLVMTypeRef pt2 = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i642 = LLVMInt64TypeInContext(mod->ctx);
                    if (strcmp(mname, "repeat") == 0) {
                        LLVMValueRef a1 = compile_expr(mod);
                        lexer_expect(mod->lex, TOK_RPAREN);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2, i642}, 2, 0), rt_str_repeat, (LLVMValueRef[]){sptr, val_to_i64(mod, a1)}, 2, "rep");
                    }
                    if (strcmp(mname, "upper") == 0) {
                        lexer_expect(mod->lex, TOK_RPAREN);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_upper, (LLVMValueRef[]){sptr}, 1, "up");
                    }
                    if (strcmp(mname, "lower") == 0) {
                        lexer_expect(mod->lex, TOK_RPAREN);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_lower, (LLVMValueRef[]){sptr}, 1, "lo");
                    }
                    if (strcmp(mname, "trim") == 0) {
                        lexer_expect(mod->lex, TOK_RPAREN);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_trim, (LLVMValueRef[]){sptr}, 1, "tr");
                    }
                    if (strcmp(mname, "len") == 0) {
                        lexer_expect(mod->lex, TOK_RPAREN);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i642, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_len, (LLVMValueRef[]){sptr}, 1, "ln");
                    }
                    fprintf(stderr, "error: unknown string method '%s'\n", mname);
                }
                return sptr;
            }
            LLVMValueRef sptr = LLVMBuildGlobalStringPtr(mod->builder, sv, "str");
            mod->last_expr_type = 1;
            // Same string-literal method dispatch for plain strings
            if (lexer_peek(mod->lex)->type == TOK_DOT) {
                lexer_next(mod->lex);
                Token *mt = lexer_next(mod->lex);
                const char *mname = mt->value;
                lexer_expect(mod->lex, TOK_LPAREN);
                LLVMTypeRef pt2 = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i642 = LLVMInt64TypeInContext(mod->ctx);
                if (strcmp(mname, "repeat") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2, i642}, 2, 0), rt_str_repeat, (LLVMValueRef[]){sptr, val_to_i64(mod, a1)}, 2, "rep");
                }
                if (strcmp(mname, "upper") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_upper, (LLVMValueRef[]){sptr}, 1, "up");
                }
                if (strcmp(mname, "lower") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_lower, (LLVMValueRef[]){sptr}, 1, "lo");
                }
                if (strcmp(mname, "trim") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt2, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_trim, (LLVMValueRef[]){sptr}, 1, "tr");
                }
                if (strcmp(mname, "len") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(i642, (LLVMTypeRef[]){pt2}, 1, 0), rt_str_len, (LLVMValueRef[]){sptr}, 1, "ln");
                }
                fprintf(stderr, "error: unknown string method '%s'\n", mname);
            }
            return sptr;
        }

        case TOK_TRUE: {
            lexer_next(mod->lex);
            mod->last_expr_type = 0;
            return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 1, 0);
        }

        case TOK_FALSE: {
            lexer_next(mod->lex);
            mod->last_expr_type = 0;
            return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
        }

        case TOK_NONE: {
            lexer_next(mod->lex);
            mod->last_expr_type = 0;
            return LLVMBuildCall2(mod->builder,
                LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), NULL, 0, 0),
                rt_none, NULL, 0, "none_val");
        }

        case TOK_ABSOLUTE: {
            lexer_next(mod->lex); // skip 'absolute'
            lexer_expect(mod->lex, TOK_OF);
            LLVMValueRef val = compile_primary(mod);
            LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
            return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){i64t}, 1, 0), rt_abs_val, (LLVMValueRef[]){val_to_i64(mod, val)}, 1, "absv");
        }

        case TOK_SMALLER: {
            lexer_next(mod->lex); // skip 'smaller'
            lexer_expect(mod->lex, TOK_OF);
            LLVMValueRef a = compile_expr(mod);
            lexer_expect(mod->lex, TOK_COMMA);
            LLVMValueRef b = compile_expr(mod);
            LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
            return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){i64t, i64t}, 2, 0), rt_min, (LLVMValueRef[]){val_to_i64(mod, a), val_to_i64(mod, b)}, 2, "minv");
        }

        case TOK_BIGGER: {
            lexer_next(mod->lex); // skip 'bigger'
            lexer_expect(mod->lex, TOK_OF);
            LLVMValueRef a = compile_expr(mod);
            lexer_expect(mod->lex, TOK_COMMA);
            LLVMValueRef b = compile_expr(mod);
            LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
            return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){i64t, i64t}, 2, 0), rt_max, (LLVMValueRef[]){val_to_i64(mod, a), val_to_i64(mod, b)}, 2, "maxv");
        }

        case TOK_LENGTH: {
            lexer_next(mod->lex);
            if (lexer_peek(mod->lex)->type == TOK_OF) {
                lexer_next(mod->lex);
                LLVMValueRef val = compile_primary(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef vp = is_ptr_val(val) ? val : val_to_ptr(mod, val);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){pt}, 1, 0), rt_str_len, (LLVMValueRef[]){vp}, 1, "lenof");
            }
            VarInfo *vl = find_var(mod, t->value);
            if (vl) return load_var(mod, vl);
            report_error(mod, "undefined variable '%s'", t->value);
            return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
        }

        case TOK_COUNT: {
            lexer_next(mod->lex);
            if (lexer_peek(mod->lex)->type == TOK_OF) {
                lexer_next(mod->lex);
                LLVMValueRef val = compile_primary(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef vp = is_ptr_val(val) ? val : val_to_ptr(mod, val);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_len, (LLVMValueRef[]){vp}, 1, "cntof");
            }
            // count(...) as builtin function call, or variable
            goto kw_as_ident;
        }

        case TOK_KEYS: {
            lexer_next(mod->lex);
            if (lexer_peek(mod->lex)->type == TOK_OF) {
                lexer_next(mod->lex);
                LLVMValueRef val = compile_primary(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef vp = is_ptr_val(val) ? val : val_to_ptr(mod, val);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_dict_keys, (LLVMValueRef[]){vp}, 1, "keysof");
            }
            goto kw_as_ident;
        }

        case TOK_VALUES: {
            lexer_next(mod->lex);
            if (lexer_peek(mod->lex)->type == TOK_OF) {
                lexer_next(mod->lex);
                LLVMValueRef val = compile_primary(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef vp = is_ptr_val(val) ? val : val_to_ptr(mod, val);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_dict_values, (LLVMValueRef[]){vp}, 1, "valsof");
            }
            goto kw_as_ident;
        }

        case TOK_CONVERT: {
            lexer_next(mod->lex); // skip 'convert'
            LLVMValueRef val = compile_expr(mod);
            lexer_expect(mod->lex, TOK_TO);
            Token *target = lexer_next(mod->lex);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
            if (target->type == TOK_NUMBER_KW) {
                LLVMValueRef vp = is_ptr_val(val) ? val : val_to_ptr(mod, val);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){pt}, 1, 0), rt_number, (LLVMValueRef[]){vp}, 1, "tonum");
            } else {
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){i64t}, 1, 0), rt_str_from_int, (LLVMValueRef[]){val_to_i64(mod, val)}, 1, "totxt");
            }
        }

        // #62: random between 1 and 10
        case TOK_RANDOM: {
            lexer_next(mod->lex); // skip 'random'
            if (lexer_peek(mod->lex)->type == TOK_BETWEEN) {
                lexer_next(mod->lex);
                LLVMValueRef a = compile_primary(mod);
                lexer_expect(mod->lex, TOK_AND);
                LLVMValueRef b = compile_primary(mod);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){i64t, i64t}, 2, 0), rt_random, (LLVMValueRef[]){val_to_i64(mod, a), val_to_i64(mod, b)}, 2, "rnd");
            }
            // random(a,b) call falls through to IDENT
            goto kw_as_ident;
        }

        // #67: type of x
        case TOK_TYPE_KW: {
            lexer_next(mod->lex); // skip 'type'
            if (lexer_peek(mod->lex)->type == TOK_OF) {
                lexer_next(mod->lex);
                // Determine kind from token type / var info
                Token *peek = lexer_peek(mod->lex);
                int kind = 0;
                if (peek->type == TOK_STRING) kind = 1;
                else if (peek->type == TOK_LBRACKET) kind = 2;
                else if (peek->type == TOK_LBRACE) kind = 3;
                else if (peek->type == TOK_IDENT) {
                    VarInfo *vv = find_var(mod, peek->value);
                    if (vv) kind = vv->is_string;
                }
                LLVMValueRef val = compile_primary(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef kind_val = LLVMConstInt(LLVMInt32TypeInContext(mod->ctx), kind, 0);
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){i64t, LLVMInt32TypeInContext(mod->ctx)}, 2, 0), rt_type, (LLVMValueRef[]){val_to_i64(mod, val), kind_val}, 2, "typeof");
            }
            goto kw_as_ident;
        }

        // #58: file "path" exists  (expression form)
        case TOK_FILE: {
            // Peek ahead: file STRING exists
            int p = mod->lex->pos;
            if (p + 2 < mod->lex->count &&
                mod->lex->tokens[p+1].type == TOK_STRING &&
                mod->lex->tokens[p+2].type == TOK_EXISTS) {
                lexer_next(mod->lex); // skip 'file'
                Token *path = lexer_next(mod->lex);
                lexer_next(mod->lex); // skip 'exists'
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef pstr = LLVMBuildGlobalStringPtr(mod->builder, path->value, "fpath");
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64t, (LLVMTypeRef[]){pt}, 1, 0), rt_file_exists, (LLVMValueRef[]){pstr}, 1, "fexists");
            }
            goto kw_as_ident;
        }

        case TOK_ADD:
        case TOK_FROM:
        case TOK_AT:
        case TOK_TIMES:
        case TOK_RESULT:
        case TOK_PUSH:
        case TOK_POP:
        case TOK_SAY:
        case TOK_WARN:
        case TOK_SAVE:
        case TOK_INCREASE:
        case TOK_DECREASE:
        case TOK_MULTIPLY:
        case TOK_DIVIDE:
        case TOK_BY:
        case TOK_SWAP:
        case TOK_CHECK:
        case TOK_OTHERWISE:
        case TOK_UNLESS:
        case TOK_KEEP:
        case TOK_GOING:
        case TOK_FOR:
        case TOK_BREAKOUT:
        case TOK_SKIP:
        case TOK_CLEAR:
        case TOK_SHUFFLE:
        case TOK_PUT:
        case TOK_INTO:
        case TOK_GET:
        case TOK_FIRST:
        case TOK_LAST:
        case TOK_OF:
        case TOK_UPPERCASE:
        case TOK_LOWERCASE:
        case TOK_STARTS:
        case TOK_ENDS:
        case TOK_WITH:
        case TOK_DEFINE:
        case TOK_GIVE:
        case TOK_BACK:
        case TOK_CALL:
        case TOK_THROW:
        case TOK_BETWEEN:
        case TOK_REMAINDER:
        case TOK_TEXT:
        case TOK_LOAD:
        case TOK_SECRET:
        case TOK_REPLACE_KW:
        case TOK_SPLIT_KW:
        case TOK_CONTAINS_KW:
        case TOK_HAS:
        case TOK_SORT_KW:
        case TOK_REVERSE_KW:
        case TOK_NUMBER_KW:
        case TOK_DUPLICATES:
        case TOK_TRIM_KW:
        case TOK_EXISTS:
        case TOK_IDENT: {
            lexer_next(mod->lex);
            kw_as_ident: ; // goto target — keyword tokens (COUNT/KEYS/VALUES/etc.) already called lexer_next
            const char *name = t->value;
            // Check for function call: ident(
            if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
                // Check for struct constructor: StructName(args)
                StructInfo *si = find_struct(mod, name);
                if (si) {
                    mod->last_expr_type = 3; // struct returns dict
                }
                // Check for class constructor: ClassName(args)
                ClassInfo *cls = find_class(mod, name);
                if (cls) return compile_new_object(mod, cls);

                // User-defined functions take precedence over builtins
                if (!has_user_func(mod, name)) {
                    LLVMValueRef bv = compile_builtin_call(mod, name);
                    if (bv) return bv;
                }

                // User-defined function
                compile_func_call(mod, name);
                LLVMBasicBlockRef bb = LLVMGetInsertBlock(mod->builder);
                LLVMValueRef last = LLVMGetLastInstruction(bb);
                // Track return type from FuncInfo
                for (int fi = 0; fi < mod->func_count; fi++) {
                    if (strcmp(mod->funcs[fi].name, name) == 0) {
                        if (mod->funcs[fi].return_type != SEVEN_TYPE_DYNAMIC)
                            mod->last_expr_type = mod->funcs[fi].return_type;
                        break;
                    }
                }
                return last;
            }

            // Check for dot access: ident.method(args) or ident.field
            if (lexer_peek(mod->lex)->type == TOK_DOT) {
                VarInfo *v = find_var(mod, name);
                if (!v) {
                    report_error(mod, "undefined variable '%s'", name);
                    return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
                }
                LLVMValueRef obj = val_to_ptr(mod, load_var(mod, v));
                lexer_next(mod->lex); // skip .
                Token *method = lexer_next(mod->lex);
                const char *mname = method->value;

                // Property access (no parens) → dict get
                if (lexer_peek(mod->lex)->type != TOK_LPAREN) {
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, mname, "prop_key");
                    return LLVMBuildCall2(mod->builder,
                        LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0),
                        rt_dict_get, (LLVMValueRef[]){obj, key}, 2, "prop_val");
                }
                lexer_next(mod->lex); // skip (

                // For objects (is_string==4), try class methods first
                if (v->is_string == 4) {
                    ClassInfo *cls = NULL;
                    for (int ci = 0; ci < mod->class_count; ci++) {
                        MethodInfo *mi = find_method(mod, &mod->classes[ci], mname);
                        if (mi) { cls = &mod->classes[ci]; break; }
                    }
                    if (cls) {
                        MethodInfo *mi = find_method(mod, cls, mname);
                        if (mi) {
                            LLVMTypeRef pt2 = LLVMPointerTypeInContext(mod->ctx, 0);
                            LLVMTypeRef i642 = LLVMInt64TypeInContext(mod->ctx);
                            LLVMValueRef call_args[33];
                            call_args[0] = obj;
                            int call_argc = 1;
                            if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
                                call_args[call_argc++] = compile_expr(mod);
                                while (lexer_match(mod->lex, TOK_COMMA))
                                    call_args[call_argc++] = compile_expr(mod);
                            }
                            lexer_expect(mod->lex, TOK_RPAREN);
                            LLVMTypeRef ptypes[33];
                            ptypes[0] = pt2;
                            for (int pi = 1; pi < call_argc; pi++) ptypes[pi] = i642;
                            return LLVMBuildCall2(mod->builder,
                                LLVMFunctionType(i642, ptypes, call_argc, 0),
                                mi->func, call_args, call_argc, "mcall");
                        }
                    }
                }

                // String methods
                if (strcmp(mname, "len") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    if (v->is_string == 2) {
                        LLVMValueRef args[] = { obj };
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){LLVMPointerTypeInContext(mod->ctx,0)}, 1, 0), rt_arr_len, args, 1, "len");
                    } else {
                        LLVMValueRef args[] = { obj };
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){LLVMPointerTypeInContext(mod->ctx,0)}, 1, 0), rt_str_len, args, 1, "len");
                    }
                } else if (strcmp(mname, "upper") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMValueRef args[] = { obj };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMPointerTypeInContext(mod->ctx,0), (LLVMTypeRef[]){LLVMPointerTypeInContext(mod->ctx,0)}, 1, 0), rt_str_upper, args, 1, "upper");
                } else if (strcmp(mname, "lower") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMValueRef args[] = { obj };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMPointerTypeInContext(mod->ctx,0), (LLVMTypeRef[]){LLVMPointerTypeInContext(mod->ctx,0)}, 1, 0), rt_str_lower, args, 1, "lower");
                } else if (strcmp(mname, "trim") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMValueRef args[] = { obj };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMPointerTypeInContext(mod->ctx,0), (LLVMTypeRef[]){LLVMPointerTypeInContext(mod->ctx,0)}, 1, 0), rt_str_trim, args, 1, "trim");
                } else if (strcmp(mname, "contains") == 0) {
                    LLVMValueRef arg = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, arg };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_contains, args, 2, "contains");
                } else if (strcmp(mname, "replace") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_COMMA);
                    LLVMValueRef a2 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1, a2 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, pt}, 3, 0), rt_str_replace, args, 3, "replace");
                } else if (strcmp(mname, "find") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    if (v->is_string == 1) {
                        LLVMValueRef args[] = { obj, a1 };
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_find, args, 2, "find");
                    } else {
                        LLVMValueRef args[] = { obj, val_to_i64(mod, a1) };
                        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_find, args, 2, "find");
                    }
                } else if (strcmp(mname, "push") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1) };
                    LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_push, args, 2, "push");
                    LLVMValueRef as_i64 = LLVMBuildPtrToInt(mod->builder, result, i64, "ptoi");
                    LLVMBuildStore(mod->builder, as_i64, v->alloca);
                    return result;
                } else if (strcmp(mname, "pop") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_pop, args, 1, "pop");
                } else if (strcmp(mname, "sort") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj };
                    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_sort, args, 1, "");
                    return obj;
                } else if (strcmp(mname, "reverse") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj };
                    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_reverse, args, 1, "");
                    return obj;
                } else if (strcmp(mname, "join") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_arr_join, args, 2, "join");
                } else if (strcmp(mname, "unique") == 0) {
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_unique, args, 1, "unique");
                } else if (strcmp(mname, "slice") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_COMMA);
                    LLVMValueRef a2 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1), val_to_i64(mod, a2) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64, i64}, 3, 0), rt_arr_slice, args, 3, "slice");
                } else if (strcmp(mname, "get") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_get, args, 2, "get");
                } else if (strcmp(mname, "set") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_COMMA);
                    LLVMValueRef a2 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1), val_to_i64(mod, a2) };
                    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64, i64}, 3, 0), rt_arr_set, args, 3, "");
                    return obj;
                } else if (strcmp(mname, "substr") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_COMMA);
                    LLVMValueRef a2 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1), val_to_i64(mod, a2) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64, i64}, 3, 0), rt_str_substr, args, 3, "substr");
                } else if (strcmp(mname, "count") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_count, args, 2, "count");
                } else if (strcmp(mname, "char_at") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_str_char_at, args, 2, "char_at");
                } else if (strcmp(mname, "startswith") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_startswith, args, 2, "sw");
                } else if (strcmp(mname, "endswith") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_endswith, args, 2, "ew");
                } else if (strcmp(mname, "split") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_split, args, 2, "split");
                } else if (strcmp(mname, "equals") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_equal, args, 2, "eq");
                } else if (strcmp(mname, "index") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMValueRef args[] = { obj, a1 };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_find, args, 2, "idx");
                } else if (strcmp(mname, "repeat") == 0) {
                    LLVMValueRef a1 = compile_expr(mod);
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                    LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
                    LLVMValueRef args[] = { obj, val_to_i64(mod, a1) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64t}, 2, 0), rt_str_repeat, args, 2, "rep");
                } else {
                    // Try class method dispatch: obj.method(args)
                    if (v->is_string == 4 || v->is_string == 3) {
                        // Look up class from variable type
                        ClassInfo *cls = NULL;
                        for (int ci = 0; ci < mod->class_count; ci++) {
                            // Try all classes — at runtime __class__ field determines
                            MethodInfo *mi = find_method(mod, &mod->classes[ci], mname);
                            if (mi) { cls = &mod->classes[ci]; break; }
                        }
                        if (cls) {
                            MethodInfo *mi = find_method(mod, cls, mname);
                            if (mi) {
                                LLVMTypeRef pt2 = LLVMPointerTypeInContext(mod->ctx, 0);
                                LLVMTypeRef i642 = LLVMInt64TypeInContext(mod->ctx);
                                LLVMValueRef call_args[33];
                                call_args[0] = obj; // this
                                int call_argc = 1;
                                if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
                                    call_args[call_argc++] = compile_expr(mod);
                                    while (lexer_match(mod->lex, TOK_COMMA))
                                        call_args[call_argc++] = compile_expr(mod);
                                }
                                lexer_expect(mod->lex, TOK_RPAREN);
                                LLVMTypeRef ptypes[33];
                                ptypes[0] = pt2;
                                for (int pi = 1; pi < call_argc; pi++) ptypes[pi] = i642;
                                return LLVMBuildCall2(mod->builder,
                                    LLVMFunctionType(i642, ptypes, call_argc, 0),
                                    mi->func, call_args, call_argc, "mcall");
                            }
                        }
                    }
                    fprintf(stderr, "error: unknown method '%s'\n", mname);
                    return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
                }
            }

            // Check for array/dict subscript: ident[expr]
            if (lexer_peek(mod->lex)->type == TOK_LBRACKET) {
                VarInfo *v = find_var(mod, name);
                if (!v) {
                    report_error(mod, "undefined variable '%s'", name);
                    return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
                }
                LLVMValueRef obj = load_var(mod, v);
                lexer_next(mod->lex); // skip [
                LLVMValueRef idx = compile_expr(mod);
                lexer_expect(mod->lex, TOK_RBRACKET);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
                LLVMValueRef obj_ptr = val_to_ptr(mod, obj);
                if (v->is_string == 3) {
                    LLVMValueRef key = is_ptr_val(idx) ? idx : val_to_ptr(mod, idx);
                    LLVMValueRef args[] = { obj_ptr, key };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_dict_get, args, 2, "dget");
                }
                if (v->is_string == 1) {
                    LLVMValueRef args[] = { obj_ptr, val_to_i64(mod, idx) };
                    return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_str_char_at, args, 2, "charat");
                }
                LLVMValueRef args[] = { obj_ptr, val_to_i64(mod, idx) };
                return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_get, args, 2, "aget");
            }

            VarInfo *v = find_var(mod, name);
            if (!v) {
                report_error(mod, "undefined variable '%s'", name);
                return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
            }
            mod->last_expr_type = v->is_string;
            return load_var(mod, v);
        }

        case TOK_LPAREN: {
            lexer_next(mod->lex); // skip (
            LLVMValueRef val = compile_expr(mod);
            lexer_expect(mod->lex, TOK_RPAREN);
            return val;
        }

        case TOK_LBRACKET:
            mod->last_expr_type = 2;
            return compile_array_literal(mod);

        case TOK_LBRACE:
            mod->last_expr_type = 3;
            return compile_dict_literal(mod);

        case TOK_ASK: {
            lexer_next(mod->lex);
            lexer_expect(mod->lex, TOK_LPAREN);
            LLVMValueRef prompt = compile_expr(mod);
            lexer_expect(mod->lex, TOK_RPAREN);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef args[] = { prompt };
            return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_ask, args, 1, "ask");
        }

        case TOK_NEW: {
            lexer_next(mod->lex); // skip 'new'
            Token *cls_tok = lexer_next(mod->lex);
            ClassInfo *cls = find_class(mod, cls_tok->value);
            if (!cls) {
                fprintf(stderr, "error: unknown class '%s'\n", cls_tok->value);
                return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
            }
            return compile_new_object(mod, cls);
        }

        case TOK_NOT: {
            lexer_next(mod->lex);
            LLVMValueRef val = compile_primary(mod);
            LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntEQ, val, zero, "not");
            return LLVMBuildZExt(mod->builder, cmp, LLVMInt64TypeInContext(mod->ctx), "not_ext");
        }

        case TOK_BNOT: {
            lexer_next(mod->lex);
            LLVMValueRef val = compile_primary(mod);
            return LLVMBuildNot(mod->builder, val, "bnot");
        }

        case TOK_MINUS: {
            lexer_next(mod->lex);
            LLVMValueRef val = compile_primary(mod);
            if (is_float_val(val))
                return LLVMBuildFNeg(mod->builder, val, "fneg");
            return LLVMBuildNeg(mod->builder, val, "neg");
        }

        default:
            fprintf(stderr, "%s:%d: error: unexpected token %s\n",
                    mod->lex->filename, t->line, token_type_name(t->type));
            lexer_next(mod->lex);
            return LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
    }
}

static LLVMValueRef compile_multiplicative(SevenModule *mod) {
    LLVMValueRef left = compile_primary(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_STAR) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_primary(mod);
            if (is_float_val(left) || is_float_val(right)) {
                left = LLVMBuildFMul(mod->builder, val_to_double(mod, left), val_to_double(mod, right), "fmul");
            } else {
                left = LLVMBuildMul(mod->builder, left, right, "mul");
            }
        } else if (t->type == TOK_SLASH) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_primary(mod);
            if (is_float_val(left) || is_float_val(right)) {
                left = LLVMBuildFDiv(mod->builder, val_to_double(mod, left), val_to_double(mod, right), "fdiv");
            } else {
                left = LLVMBuildSDiv(mod->builder, left, right, "div");
            }
        } else if (t->type == TOK_PERCENT || t->type == TOK_REMAINDER) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_primary(mod);
            if (is_float_val(left) || is_float_val(right)) {
                left = LLVMBuildFRem(mod->builder, val_to_double(mod, left), val_to_double(mod, right), "frem");
            } else {
                left = LLVMBuildSRem(mod->builder, left, right, "mod");
            }
        } else {
            break;
        }
    }
    return left;
}

static LLVMValueRef compile_additive(SevenModule *mod) {
    LLVMValueRef left = compile_multiplicative(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_PLUS) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_multiplicative(mod);
            if (is_ptr_val(left) || is_ptr_val(right)) {
                // String concatenation
                LLVMValueRef l = is_ptr_val(left) ? left : LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMPointerTypeInContext(mod->ctx,0), (LLVMTypeRef[]){LLVMInt64TypeInContext(mod->ctx)}, 1, 0),
                    rt_str_from_int, (LLVMValueRef[]){left}, 1, "itoa");
                LLVMValueRef r = is_ptr_val(right) ? right : LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMPointerTypeInContext(mod->ctx,0), (LLVMTypeRef[]){LLVMInt64TypeInContext(mod->ctx)}, 1, 0),
                    rt_str_from_int, (LLVMValueRef[]){right}, 1, "itoa");
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                left = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0),
                    rt_str_concat, (LLVMValueRef[]){l, r}, 2, "concat");
            } else if (is_float_val(left) || is_float_val(right)) {
                left = LLVMBuildFAdd(mod->builder, val_to_double(mod, left), val_to_double(mod, right), "fadd");
            } else {
                left = LLVMBuildAdd(mod->builder, left, right, "add");
            }
        } else if (t->type == TOK_MINUS) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_multiplicative(mod);
            if (is_float_val(left) || is_float_val(right)) {
                left = LLVMBuildFSub(mod->builder, val_to_double(mod, left), val_to_double(mod, right), "fsub");
            } else {
                left = LLVMBuildSub(mod->builder, left, right, "sub");
            }
        } else {
            break;
        }
    }
    return left;
}

static LLVMValueRef compile_bitwise(SevenModule *mod) {
    LLVMValueRef left = compile_additive(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_BAND) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_additive(mod);
            left = LLVMBuildAnd(mod->builder, left, right, "band");
        } else if (t->type == TOK_BOR || t->type == TOK_PIPE) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_additive(mod);
            left = LLVMBuildOr(mod->builder, left, right, "bor");
        } else if (t->type == TOK_BXOR) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_additive(mod);
            left = LLVMBuildXor(mod->builder, left, right, "bxor");
        } else if (t->type == TOK_SHL) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_additive(mod);
            left = LLVMBuildShl(mod->builder, left, right, "shl");
        } else if (t->type == TOK_SHR) {
            lexer_next(mod->lex);
            LLVMValueRef right = compile_additive(mod);
            left = LLVMBuildAShr(mod->builder, left, right, "shr");
        } else {
            break;
        }
    }
    return left;
}

static LLVMValueRef compile_comparison(SevenModule *mod) {
    LLVMValueRef left = compile_bitwise(mod);

    Token *t = lexer_peek(mod->lex);
    LLVMIntPredicate pred;
    int is_cmp = 1;

    switch (t->type) {
        case TOK_IS:      pred = LLVMIntEQ; break;
        case TOK_EQUALS:  pred = LLVMIntEQ; break;
        case TOK_EQ:      pred = LLVMIntEQ; break;
        case TOK_ISNT:    pred = LLVMIntNE; break;
        case TOK_NEQ:     pred = LLVMIntNE; break;
        case TOK_ABOVE:   pred = LLVMIntSGT; break;
        case TOK_GT:      pred = LLVMIntSGT; break;
        case TOK_BELOW:   pred = LLVMIntSLT; break;
        case TOK_LT:      pred = LLVMIntSLT; break;
        case TOK_ATLEAST: pred = LLVMIntSGE; break;
        case TOK_GTE:     pred = LLVMIntSGE; break;
        case TOK_ATMOST:  pred = LLVMIntSLE; break;
        case TOK_LTE:     pred = LLVMIntSLE; break;
        default: is_cmp = 0; break;
    }

    if (is_cmp) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_bitwise(mod);
        if ((pred == LLVMIntEQ || pred == LLVMIntNE) && (is_ptr_val(left) || is_ptr_val(right))) {
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef l = is_ptr_val(left) ? left : LLVMBuildIntToPtr(mod->builder, left, pt, "toptr");
            LLVMValueRef r = is_ptr_val(right) ? right : LLVMBuildIntToPtr(mod->builder, right, pt, "toptr");
            LLVMValueRef args[] = { l, r };
            LLVMValueRef eq = LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMInt64TypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_equal, args, 2, "streq");
            if (pred == LLVMIntNE) {
                LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
                LLVMValueRef c = LLVMBuildICmp(mod->builder, LLVMIntEQ, eq, zero, "neq");
                return LLVMBuildZExt(mod->builder, c, LLVMInt64TypeInContext(mod->ctx), "neq_ext");
            }
            return eq;
        }
        // Float comparison if either side is a float
        if (is_float_val(left) || is_float_val(right)) {
            LLVMRealPredicate fpred;
            switch (pred) {
                case LLVMIntEQ:  fpred = LLVMRealOEQ; break;
                case LLVMIntNE:  fpred = LLVMRealONE; break;
                case LLVMIntSGT: fpred = LLVMRealOGT; break;
                case LLVMIntSLT: fpred = LLVMRealOLT; break;
                case LLVMIntSGE: fpred = LLVMRealOGE; break;
                case LLVMIntSLE: fpred = LLVMRealOLE; break;
                default:         fpred = LLVMRealOEQ; break;
            }
            LLVMValueRef fcmp = LLVMBuildFCmp(mod->builder, fpred, val_to_double(mod, left), val_to_double(mod, right), "fcmp");
            return LLVMBuildZExt(mod->builder, fcmp, LLVMInt64TypeInContext(mod->ctx), "fcmp_ext");
        }
        // For EQ/NEQ on i64 values, use runtime heuristic (may be string pointers)
        if (pred == LLVMIntEQ || pred == LLVMIntNE) {
            LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
            LLVMValueRef eq = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(i64t, (LLVMTypeRef[]){i64t, i64t}, 2, 0),
                rt_val_eq, (LLVMValueRef[]){left, right}, 2, "valeq");
            if (pred == LLVMIntNE) {
                LLVMValueRef zero = LLVMConstInt(i64t, 0, 0);
                LLVMValueRef c = LLVMBuildICmp(mod->builder, LLVMIntEQ, eq, zero, "neq");
                return LLVMBuildZExt(mod->builder, c, i64t, "neq_ext");
            }
            return eq;
        }
        LLVMValueRef cmp = LLVMBuildICmp(mod->builder, pred, left, right, "cmp");
        return LLVMBuildZExt(mod->builder, cmp, LLVMInt64TypeInContext(mod->ctx), "cmp_ext");
    }

    // "val in array" — membership test
    if (t->type == TOK_IN) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_bitwise(mod);
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef arr = is_ptr_val(right) ? right : val_to_ptr(mod, right);
        LLVMValueRef val = val_to_i64(mod, left);
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0),
            rt_arr_contains, (LLVMValueRef[]){arr, val}, 2, "in_arr");
    }

    // Natural infix: "s contains sub", "d has key", "s starts with p", "s ends with p"
    if (t->type == TOK_CONTAINS_KW) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_bitwise(mod);
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef l = is_ptr_val(left) ? left : val_to_ptr(mod, left);
        LLVMValueRef r = is_ptr_val(right) ? right : val_to_ptr(mod, right);
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_contains, (LLVMValueRef[]){l, r}, 2, "nat_contains");
    }
    if (t->type == TOK_HAS) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_bitwise(mod);
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef l = is_ptr_val(left) ? left : val_to_ptr(mod, left);
        LLVMValueRef r = is_ptr_val(right) ? right : val_to_ptr(mod, right);
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_dict_has, (LLVMValueRef[]){l, r}, 2, "nat_has");
    }
    if (t->type == TOK_STARTS) {
        lexer_next(mod->lex);
        lexer_expect(mod->lex, TOK_WITH);
        LLVMValueRef right = compile_bitwise(mod);
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef l = is_ptr_val(left) ? left : val_to_ptr(mod, left);
        LLVMValueRef r = is_ptr_val(right) ? right : val_to_ptr(mod, right);
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_startswith, (LLVMValueRef[]){l, r}, 2, "nat_sw");
    }
    if (t->type == TOK_ENDS) {
        lexer_next(mod->lex);
        lexer_expect(mod->lex, TOK_WITH);
        LLVMValueRef right = compile_bitwise(mod);
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef l = is_ptr_val(left) ? left : val_to_ptr(mod, left);
        LLVMValueRef r = is_ptr_val(right) ? right : val_to_ptr(mod, right);
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_endswith, (LLVMValueRef[]){l, r}, 2, "nat_ew");
    }
    return left;
}

// 'not' binds looser than comparison but tighter than and/or:
//   not city is "Mumbai"  ==  not (city is "Mumbai")
static LLVMValueRef compile_not(SevenModule *mod) {
    if (lexer_peek(mod->lex)->type == TOK_NOT) {
        lexer_next(mod->lex); // skip 'not'
        LLVMValueRef val = compile_comparison(mod);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        // Coerce operand to a boolean: pointers → non-null test, else != 0
        LLVMValueRef truth;
        if (is_ptr_val(val)) {
            truth = LLVMBuildIsNotNull(mod->builder, val, "ptr_truthy");
        } else if (is_float_val(val)) {
            truth = LLVMBuildFCmp(mod->builder, LLVMRealONE, val,
                LLVMConstReal(LLVMDoubleTypeInContext(mod->ctx), 0.0), "f_truthy");
        } else {
            truth = LLVMBuildICmp(mod->builder, LLVMIntNE, val, LLVMConstInt(i64, 0, 0), "truthy");
        }
        LLVMValueRef notted = LLVMBuildNot(mod->builder, truth, "lnot");
        return LLVMBuildZExt(mod->builder, notted, i64, "lnot_ext");
    }
    return compile_comparison(mod);
}

static LLVMValueRef compile_logical_and(SevenModule *mod) {
    LLVMValueRef left = compile_not(mod);

    while (lexer_peek(mod->lex)->type == TOK_AND) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_not(mod);
        LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
        LLVMValueRef l = LLVMBuildICmp(mod->builder, LLVMIntNE, left, zero, "l_bool");
        LLVMValueRef r = LLVMBuildICmp(mod->builder, LLVMIntNE, right, zero, "r_bool");
        LLVMValueRef res = LLVMBuildAnd(mod->builder, l, r, "and");
        left = LLVMBuildZExt(mod->builder, res, LLVMInt64TypeInContext(mod->ctx), "and_ext");
    }
    return left;
}

static LLVMValueRef compile_expr(SevenModule *mod) {
    LLVMValueRef left = compile_logical_and(mod);

    while (lexer_peek(mod->lex)->type == TOK_OR) {
        lexer_next(mod->lex);
        LLVMValueRef right = compile_logical_and(mod);
        LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
        LLVMValueRef l = LLVMBuildICmp(mod->builder, LLVMIntNE, left, zero, "l_bool");
        LLVMValueRef r = LLVMBuildICmp(mod->builder, LLVMIntNE, right, zero, "r_bool");
        LLVMValueRef res = LLVMBuildOr(mod->builder, l, r, "or");
        left = LLVMBuildZExt(mod->builder, res, LLVMInt64TypeInContext(mod->ctx), "or_ext");
    }
    return left;
}

// ---- Statement compilers ----

static void compile_show(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'show'

    LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef f64 = LLVMDoubleTypeInContext(mod->ctx);

    int item = 0;
    while (1) {
        // Comma-separated items print with a space between them (no trailing newline
        // until the last item, which uses the newline-terminated printer).
        if (item > 0) {
            LLVMValueRef sp = LLVMBuildGlobalStringPtr(mod->builder, " ", "sp");
            LLVMBuildCall2(mod->builder,
                LLVMFunctionType(vt, (LLVMTypeRef[]){pt}, 1, 0),
                rt_show_raw, (LLVMValueRef[]){sp}, 1, "");
        }

        LLVMValueRef val = compile_expr(mod);
        int more = (lexer_peek(mod->lex)->type == TOK_COMMA);

        // Pick printer by type; use raw (no newline) when more items follow
        if (is_float_val(val)) {
            LLVMValueRef s = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, (LLVMTypeRef[]){f64}, 1, 0), rt_float_to_str, (LLVMValueRef[]){val}, 1, "fs");
            LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt}, 1, 0),
                more ? rt_show_raw : rt_show_str, (LLVMValueRef[]){s}, 1, "");
        } else if (LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMPointerTypeKind) {
            LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt}, 1, 0),
                more ? rt_show_raw : rt_show_str, (LLVMValueRef[]){val}, 1, "");
        } else {
            LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){i64}, 1, 0),
                more ? rt_show_raw_val : rt_show_val, (LLVMValueRef[]){val}, 1, "");
        }

        if (!more) break;
        lexer_next(mod->lex); // skip comma
        item++;
    }
}

static void compile_assignment(SevenModule *mod) {
    Token *name_tok = lexer_next(mod->lex); // identifier
    const char *name = name_tok->value;

    Token *op = lexer_peek(mod->lex);

    // Gradual typing: x: int = 42 or set x: str to "hello"
    int declared_type = SEVEN_TYPE_DYNAMIC;
    if (op->type == TOK_COLON) {
        lexer_next(mod->lex); // skip ':'
        declared_type = parse_type_annotation(mod);
        op = lexer_peek(mod->lex); // re-peek for = or to
    }

    // Natural mode: insert X at I in arr
    if (strcmp(name, "insert") == 0 && op->type != TOK_LPAREN) {
        compile_nat_insert(mod);
        return;
    }
    // Natural mode: remove I from arr
    if (strcmp(name, "remove") == 0 && op->type != TOK_LPAREN) {
        compile_nat_remove(mod);
        return;
    }

    if (op->type == TOK_LPAREN) {
        // name(...) — function call as statement.
        // User-defined functions take precedence over builtins.
        if (has_user_func(mod, name)) {
            compile_func_call(mod, name);
            return;
        }
        LLVMValueRef result = compile_builtin_call(mod, name);
        if (!result) {
            compile_func_call(mod, name);
        }
        return;
    }

    if (op->type == TOK_DOT) {
        lexer_next(mod->lex); // skip .
        Token *field_tok = lexer_next(mod->lex);
        const char *fname = field_tok->value;

        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            // name.method(args) — method call as statement
            lexer_next(mod->lex); // skip (
            VarInfo *v = find_var(mod, name);
            if (!v) { report_error(mod, "undefined '%s'", name); return; }
            LLVMValueRef obj = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            ClassInfo *cls = NULL;
            for (int ci = 0; ci < mod->class_count; ci++) {
                MethodInfo *mi = find_method(mod, &mod->classes[ci], fname);
                if (mi) { cls = &mod->classes[ci]; break; }
            }
            if (cls) {
                MethodInfo *mi = find_method(mod, cls, fname);
                if (mi) {
                    LLVMValueRef call_args[33];
                    call_args[0] = obj;
                    int call_argc = 1;
                    if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
                        call_args[call_argc++] = compile_expr(mod);
                        while (lexer_match(mod->lex, TOK_COMMA))
                            call_args[call_argc++] = compile_expr(mod);
                    }
                    lexer_expect(mod->lex, TOK_RPAREN);
                    LLVMTypeRef ptypes[33];
                    ptypes[0] = pt;
                    for (int pi = 1; pi < call_argc; pi++) ptypes[pi] = i64;
                    LLVMBuildCall2(mod->builder,
                        LLVMFunctionType(i64, ptypes, call_argc, 0),
                        mi->func, call_args, call_argc, "mcall");
                    return;
                }
            }
            fprintf(stderr, "error: unknown method '%s'\n", fname);
            return;
        }

        // name.field = val — property assignment
        lexer_expect(mod->lex, TOK_ASSIGN);
        LLVMValueRef val = compile_expr(mod);

        VarInfo *v = find_var(mod, name);
        if (!v) { report_error(mod, "undefined '%s'", name); return; }
        LLVMValueRef obj = val_to_ptr(mod, load_var(mod, v));
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
        LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, fname, "pkey");
        LLVMValueRef new_dict = LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
            rt_dict_set, (LLVMValueRef[]){obj, key, val_to_i64(mod, val)}, 3, "dset");
        LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, new_dict, i64, "d2i"), v->alloca);
        return;
    }

    if (op->type == TOK_LBRACKET) {
        // name[key] = val — indexed assignment for array or dict
        lexer_next(mod->lex); // skip [
        LLVMValueRef idx = compile_expr(mod);
        lexer_expect(mod->lex, TOK_RBRACKET);
        lexer_expect(mod->lex, TOK_ASSIGN);
        LLVMValueRef val = compile_expr(mod);

        VarInfo *v = find_var(mod, name);
        if (!v) {
            report_error(mod, "undefined variable '%s'", name);
            return;
        }
        LLVMValueRef obj = val_to_ptr(mod, load_var(mod, v));
        LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
        LLVMTypeRef i64t = LLVMInt64TypeInContext(mod->ctx);
        LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);

        if (v->is_string == 3) {
            LLVMValueRef key = is_ptr_val(idx) ? idx : val_to_ptr(mod, idx);
            LLVMValueRef args[] = { obj, key, val_to_i64(mod, val) };
            LLVMValueRef nd = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64t}, 3, 0), rt_dict_set, args, 3, "dset");
            LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, nd, i64t, "d2i"), v->alloca);
        } else {
            LLVMValueRef args[] = { obj, val_to_i64(mod, idx), val_to_i64(mod, val) };
            LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, i64t, i64t}, 3, 0), rt_arr_set, args, 3, "");
        }
        return;
    }

    if (op->type == TOK_ASSIGN || op->type == TOK_TO) {
        // x = expr  OR  set x to expr
        lexer_next(mod->lex); // skip = or to

        // Detect array literal for type tracking
        int rhs_is_array = (lexer_peek(mod->lex)->type == TOK_LBRACKET);
        int rhs_is_dict = (lexer_peek(mod->lex)->type == TOK_LBRACE);
        // Detect array/dict-returning builtins and class constructors
        int rhs_is_obj = 0;
        if (lexer_peek(mod->lex)->type == TOK_NEW) rhs_is_obj = 1;
        {
            int tt = lexer_peek(mod->lex)->type;
            // Keyword tokens that are array-returning builtins
            if (tt == TOK_SORT_KW || tt == TOK_REVERSE_KW || tt == TOK_KEYS ||
                tt == TOK_VALUES || tt == TOK_SPLIT_KW)
                rhs_is_array = 1;
        }
        if (lexer_peek(mod->lex)->type == TOK_IDENT ||
            lexer_peek(mod->lex)->type == TOK_SORT_KW ||
            lexer_peek(mod->lex)->type == TOK_REVERSE_KW ||
            lexer_peek(mod->lex)->type == TOK_KEYS ||
            lexer_peek(mod->lex)->type == TOK_VALUES ||
            lexer_peek(mod->lex)->type == TOK_SPLIT_KW) {
            const char *fn = lexer_peek(mod->lex)->value;
            if (strcmp(fn, "range") == 0 || strcmp(fn, "fill") == 0 ||
                strcmp(fn, "unique") == 0 || strcmp(fn, "sort") == 0 ||
                strcmp(fn, "keys") == 0 || strcmp(fn, "values") == 0 ||
                strcmp(fn, "concat") == 0 || strcmp(fn, "slice") == 0 ||
                strcmp(fn, "step") == 0 || strcmp(fn, "reverse") == 0 ||
                strcmp(fn, "split") == 0 || strcmp(fn, "lines") == 0 ||
                strcmp(fn, "args") == 0 || strcmp(fn, "insert") == 0 ||
                strcmp(fn, "push") == 0)
                rhs_is_array = 1;
            if (strcmp(fn, "merge") == 0 || strcmp(fn, "map_new") == 0 ||
                strcmp(fn, "map_set") == 0 || strcmp(fn, "map_remove") == 0)
                rhs_is_dict = 1;
            if (strcmp(fn, "map_keys") == 0)
                rhs_is_array = 1;
            if (find_class(mod, fn)) rhs_is_obj = 1;
        }

        LLVMValueRef val = compile_expr(mod);

        int is_ptr = (LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMPointerTypeKind);
        int is_flt = is_float_val(val);
        // Also check last_expr_type for function-returned objects/arrays/dicts
        if (!rhs_is_obj && mod->last_expr_type == 4) rhs_is_obj = 1;
        if (!rhs_is_array && mod->last_expr_type == 2) rhs_is_array = 1;
        if (!rhs_is_dict && mod->last_expr_type == 3) rhs_is_dict = 1;
        int vtype;
        if (is_flt) {
            vtype = 5;
        } else if (is_ptr) {
            vtype = rhs_is_obj ? 4 : (rhs_is_dict ? 3 : (rhs_is_array ? 2 : 1));
        } else if (rhs_is_obj || mod->last_expr_type == 4) {
            vtype = 4; // object from function return (i64-wrapped pointer)
        } else {
            vtype = 0;
        }
        VarInfo *v = create_var(mod, name, vtype);

        // Gradual typing: set declared_type on first annotation
        if (declared_type != SEVEN_TYPE_DYNAMIC)
            v->declared_type = declared_type;

        // Gradual typing: check type constraint on assignment
        if (v->declared_type != SEVEN_TYPE_DYNAMIC && v->declared_type != vtype) {
            fprintf(stderr, "%s:%d: type error: variable '%s' declared as %s, got %s\n",
                    mod->lex->filename, name_tok->line, name,
                    seven_type_name(v->declared_type), seven_type_name(vtype));
            mod->has_error = 1;
        }

        if (is_flt) {
            // Store float bits reinterpreted as i64 in the i64 alloca
            LLVMValueRef bits = LLVMBuildBitCast(mod->builder, val,
                LLVMInt64TypeInContext(mod->ctx), "f2bits");
            LLVMBuildStore(mod->builder, bits, v->alloca);
            v->is_string = 5;
        } else if (is_ptr) {
            LLVMValueRef cast = LLVMBuildPtrToInt(mod->builder, val,
                LLVMInt64TypeInContext(mod->ctx), "ptr2int");
            LLVMBuildStore(mod->builder, cast, v->alloca);
            v->is_string = vtype;
        } else {
            LLVMBuildStore(mod->builder, val, v->alloca);
            v->is_string = vtype;
        }
    }
}

static void compile_if(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'if'

    LLVMValueRef cond = val_to_i64(mod, compile_expr(mod));
    LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
    LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond, zero, "if_cond");

    LLVMBasicBlockRef then_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "then");
    LLVMBasicBlockRef else_bb = LLVMCreateBasicBlockInContext(mod->ctx, "else");
    LLVMBasicBlockRef merge_bb = LLVMCreateBasicBlockInContext(mod->ctx, "endif");

    LLVMBuildCondBr(mod->builder, cmp, then_bb, else_bb);

    // Then block
    LLVMPositionBuilderAtEnd(mod->builder, then_bb);
    skip_newlines(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_END || t->type == TOK_ELSE || t->type == TOK_ELIF || t->type == TOK_OTHERWISE || t->type == TOK_EOF)
            break;
        // "or if" = elif
        if (t->type == TOK_OR && mod->lex->pos + 1 < mod->lex->count &&
            mod->lex->tokens[mod->lex->pos + 1].type == TOK_IF)
            break;
        compile_statement(mod);
        skip_newlines(mod);
    }

    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, merge_bb);

    Token *t = lexer_peek(mod->lex);

    // "or if" → treat as elif
    if (t->type == TOK_OR && mod->lex->pos + 1 < mod->lex->count &&
        mod->lex->tokens[mod->lex->pos + 1].type == TOK_IF) {
        lexer_next(mod->lex); // skip 'or'
        t = lexer_peek(mod->lex); // now pointing at 'if'
    }
    // "otherwise if" → treat as elif
    if (t->type == TOK_OTHERWISE && mod->lex->pos + 1 < mod->lex->count &&
        mod->lex->tokens[mod->lex->pos + 1].type == TOK_IF) {
        lexer_next(mod->lex); // skip 'otherwise'
        t = lexer_peek(mod->lex); // now pointing at 'if'
    }

    if (t->type == TOK_ELIF || t->type == TOK_IF) {
        LLVMAppendExistingBasicBlock(mod->current_func, else_bb);
        LLVMPositionBuilderAtEnd(mod->builder, else_bb);
        compile_if(mod); // recursive — elif is just nested if
        if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
            LLVMBuildBr(mod->builder, merge_bb);
    } else if (t->type == TOK_ELSE || t->type == TOK_OTHERWISE) {
        lexer_next(mod->lex); // skip 'else'/'otherwise'
        skip_newlines(mod);

        LLVMAppendExistingBasicBlock(mod->current_func, else_bb);
        LLVMPositionBuilderAtEnd(mod->builder, else_bb);

        while (1) {
            Token *t2 = lexer_peek(mod->lex);
            if (t2->type == TOK_END || t2->type == TOK_EOF) break;
            compile_statement(mod);
            skip_newlines(mod);
        }

        if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
            LLVMBuildBr(mod->builder, merge_bb);

        lexer_expect(mod->lex, TOK_END); // skip 'end'
    } else {
        // No else — empty else block
        LLVMAppendExistingBasicBlock(mod->current_func, else_bb);
        LLVMPositionBuilderAtEnd(mod->builder, else_bb);
        LLVMBuildBr(mod->builder, merge_bb);

        lexer_expect(mod->lex, TOK_END);
    }

    LLVMAppendExistingBasicBlock(mod->current_func, merge_bb);
    LLVMPositionBuilderAtEnd(mod->builder, merge_bb);
}

static void compile_while(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'while'

    LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "while_cond");
    LLVMBasicBlockRef body_bb = LLVMCreateBasicBlockInContext(mod->ctx, "while_body");
    LLVMBasicBlockRef exit_bb = LLVMCreateBasicBlockInContext(mod->ctx, "while_exit");

    // Push loop stack for break/continue
    if (mod->loop_depth < 64) {
        mod->loop_break[mod->loop_depth] = exit_bb;
        mod->loop_cont[mod->loop_depth] = cond_bb;
        mod->loop_depth++;
    }

    LLVMBuildBr(mod->builder, cond_bb);
    LLVMPositionBuilderAtEnd(mod->builder, cond_bb);

    LLVMValueRef cond = val_to_i64(mod, compile_expr(mod));
    LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
    LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond, zero, "while_test");

    LLVMBuildCondBr(mod->builder, cmp, body_bb, exit_bb);

    // Body
    LLVMAppendExistingBasicBlock(mod->current_func, body_bb);
    LLVMPositionBuilderAtEnd(mod->builder, body_bb);
    skip_newlines(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_DONE || t->type == TOK_END || t->type == TOK_EOF) break;
        compile_statement(mod);
        skip_newlines(mod);
    }

    if (lexer_peek(mod->lex)->type == TOK_DONE || lexer_peek(mod->lex)->type == TOK_END)
        lexer_next(mod->lex);

    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, cond_bb);

    mod->loop_depth--;

    LLVMAppendExistingBasicBlock(mod->current_func, exit_bb);
    LLVMPositionBuilderAtEnd(mod->builder, exit_bb);
}

static void compile_repeat(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'repeat'

    LLVMValueRef count = compile_expr(mod);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);

    // Check for 'times' keyword
    if (lexer_peek(mod->lex)->type == TOK_TIMES)
        lexer_next(mod->lex); // skip 'times'

    // Check for 'as i' — loop variable
    VarInfo *loop_var = NULL;
    if (lexer_peek(mod->lex)->type == TOK_AS) {
        lexer_next(mod->lex); // skip 'as'
        Token *vt = lexer_expect(mod->lex, TOK_IDENT);
        loop_var = create_var(mod, vt->value, 0);
    }

    // Create counter
    LLVMValueRef counter = LLVMBuildAlloca(mod->builder, i64, "rep_i");
    LLVMBuildStore(mod->builder, LLVMConstInt(i64, 0, 0), counter);

    LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "rep_cond");
    LLVMBasicBlockRef body_bb = LLVMCreateBasicBlockInContext(mod->ctx, "rep_body");
    LLVMBasicBlockRef step_bb = LLVMCreateBasicBlockInContext(mod->ctx, "rep_step");
    LLVMBasicBlockRef exit_bb = LLVMCreateBasicBlockInContext(mod->ctx, "rep_exit");

    if (mod->loop_depth < 64) {
        mod->loop_break[mod->loop_depth] = exit_bb;
        mod->loop_cont[mod->loop_depth] = step_bb;
        mod->loop_depth++;
    }

    LLVMBuildBr(mod->builder, cond_bb);
    LLVMPositionBuilderAtEnd(mod->builder, cond_bb);

    LLVMValueRef i = LLVMBuildLoad2(mod->builder, i64, counter, "i");
    LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, i, count, "rep_test");
    LLVMBuildCondBr(mod->builder, cmp, body_bb, exit_bb);

    LLVMAppendExistingBasicBlock(mod->current_func, body_bb);
    LLVMPositionBuilderAtEnd(mod->builder, body_bb);

    if (loop_var) {
        LLVMValueRef cur_i = LLVMBuildLoad2(mod->builder, i64, counter, "cur_i");
        LLVMBuildStore(mod->builder, cur_i, loop_var->alloca);
    }

    skip_newlines(mod);

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_END || t->type == TOK_DONE || t->type == TOK_EOF) break;
        compile_statement(mod);
        skip_newlines(mod);
    }

    Token *end_tok = lexer_peek(mod->lex);
    if (end_tok->type == TOK_END || end_tok->type == TOK_DONE)
        lexer_next(mod->lex);

    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, step_bb);

    LLVMAppendExistingBasicBlock(mod->current_func, step_bb);
    LLVMPositionBuilderAtEnd(mod->builder, step_bb);
    LLVMValueRef cur = LLVMBuildLoad2(mod->builder, i64, counter, "cur");
    LLVMValueRef next = LLVMBuildAdd(mod->builder, cur, LLVMConstInt(i64, 1, 0), "inc");
    LLVMBuildStore(mod->builder, next, counter);
    LLVMBuildBr(mod->builder, cond_bb);

    mod->loop_depth--;

    LLVMAppendExistingBasicBlock(mod->current_func, exit_bb);
    LLVMPositionBuilderAtEnd(mod->builder, exit_bb);
}

// Map a SEVEN type-name token to an FFI type kind.
//   0=int(i64) 1=float(f64) 2=str/ptr(i8*) 3=void 4=cint(i32) 5=cfloat(f32)
static int ffi_type_kind(const char *tn) {
    if (!tn) return 0;
    if (strcmp(tn, "int") == 0) return 0;
    if (strcmp(tn, "float") == 0) return 1;
    if (strcmp(tn, "str") == 0 || strcmp(tn, "string") == 0 || strcmp(tn, "ptr") == 0) return 2;
    if (strcmp(tn, "void") == 0) return 3;
    if (strcmp(tn, "cint") == 0) return 4;
    if (strcmp(tn, "cfloat") == 0) return 5;
    return 0; // default to int
}

static LLVMTypeRef ffi_kind_to_type(SevenModule *mod, int kind) {
    switch (kind) {
        case 1: return LLVMDoubleTypeInContext(mod->ctx);
        case 2: return LLVMPointerTypeInContext(mod->ctx, 0);
        case 3: return LLVMVoidTypeInContext(mod->ctx);
        case 4: return LLVMInt32TypeInContext(mod->ctx);
        case 5: return LLVMFloatTypeInContext(mod->ctx);
        default: return LLVMInt64TypeInContext(mod->ctx);
    }
}

// extern <name>(type, type, ...) <rettype>
// e.g.  extern cos(float) float
//       extern strlen(str) int
static void compile_extern(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'extern'

    // Optional ABI string like "c" — accept and ignore
    if (lexer_peek(mod->lex)->type == TOK_STRING) lexer_next(mod->lex);

    Token *name_tok = lexer_next(mod->lex);
    if (!name_tok->value) { fprintf(stderr, "error: extern needs a name\n"); return; }
    const char *name = name_tok->value;

    lexer_expect(mod->lex, TOK_LPAREN);

    int param_kinds[16];
    int param_count = 0;
    if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
        Token *tt = lexer_next(mod->lex);
        param_kinds[param_count++] = ffi_type_kind(tt->value);
        while (lexer_match(mod->lex, TOK_COMMA)) {
            tt = lexer_next(mod->lex);
            if (param_count < 16) param_kinds[param_count++] = ffi_type_kind(tt->value);
        }
    }
    lexer_expect(mod->lex, TOK_RPAREN);

    // Optional return type (default int). Stops at newline/EOF.
    int ret_kind = 0;
    Token *rt = lexer_peek(mod->lex);
    if (rt->type != TOK_NEWLINE && rt->type != TOK_EOF) {
        lexer_next(mod->lex);
        ret_kind = ffi_type_kind(rt->value);
    }

    // Build the LLVM function type and declare it
    LLVMTypeRef ptypes[16];
    for (int i = 0; i < param_count; i++) ptypes[i] = ffi_kind_to_type(mod, param_kinds[i]);
    LLVMTypeRef fn_type = LLVMFunctionType(ffi_kind_to_type(mod, ret_kind), ptypes, param_count, 0);
    LLVMValueRef func = LLVMAddFunction(mod->module, name, fn_type);

    FuncInfo *fi = &mod->funcs[mod->func_count++];
    fi->name = strdup(name);
    fi->func = func;
    fi->param_count = param_count;
    fi->default_start = -1;
    fi->is_extern = 1;
    fi->ret_kind = ret_kind;
    for (int i = 0; i < param_count; i++) fi->param_kinds[i] = param_kinds[i];
}

static void compile_func_def(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'func'

    // Accept keywords as function names (e.g. func add(...))
    Token *name_tok = lexer_next(mod->lex);
    if (!name_tok->value) {
        fprintf(stderr, "error: expected function name\n"); return;
    }
    const char *name = name_tok->value;

    // Accept ( params ) or 'with' params for natural mode
    int nat_params = 0;
    if (lexer_peek(mod->lex)->type == TOK_WITH) {
        lexer_next(mod->lex); // skip 'with'
        nat_params = 1;
    } else {
        lexer_expect(mod->lex, TOK_LPAREN);
    }

    // Collect parameter names (keywords allowed as param names too)
    char *params[32];
    int param_count = 0;
    int is_variadic = 0;
    int default_start = -1;
    char *default_strs[16] = {0};
    long default_ints[16] = {0};
    int default_is_str[16] = {0};
    int param_declared_types[32];
    for (int i = 0; i < 32; i++) param_declared_types[i] = SEVEN_TYPE_DYNAMIC;

    SevenTokenType end_paren = nat_params ? TOK_NEWLINE : TOK_RPAREN;
    if ((nat_params && lexer_peek(mod->lex)->type != TOK_NEWLINE && lexer_peek(mod->lex)->type != TOK_EOF) ||
        (!nat_params && lexer_peek(mod->lex)->type != TOK_RPAREN)) {
        // Check for 'many' keyword
        if (lexer_peek(mod->lex)->type == TOK_MANY) {
            lexer_next(mod->lex); // skip 'many'
            is_variadic = 1;
        }
        // Skip ownership annotations (borrow/move) on parameters
        if (lexer_peek(mod->lex)->type == TOK_BORROW || lexer_peek(mod->lex)->type == TOK_MOVE)
            lexer_next(mod->lex);
        Token *p = lexer_next(mod->lex);
        params[param_count] = strdup(p->value);
        // Gradual typing: param: type
        if (lexer_peek(mod->lex)->type == TOK_COLON) {
            lexer_next(mod->lex); // skip ':'
            param_declared_types[param_count] = parse_type_annotation(mod);
        }
        // Check for default value: param = value
        if (lexer_peek(mod->lex)->type == TOK_ASSIGN) {
            lexer_next(mod->lex); // skip =
            Token *dv = lexer_next(mod->lex);
            if (default_start < 0) default_start = param_count;
            int d_idx = param_count - (default_start < 0 ? 0 : default_start);
            if (d_idx < 16) {
                if (dv->type == TOK_STRING) {
                    default_is_str[d_idx] = 1;
                    default_strs[d_idx] = strdup(dv->value ? dv->value : "");
                } else {
                    default_is_str[d_idx] = 0;
                    default_ints[d_idx] = dv->value ? atol(dv->value) : 0;
                }
            }
        }
        param_count++;
        while (lexer_match(mod->lex, TOK_COMMA)) {
            if (lexer_peek(mod->lex)->type == TOK_MANY) {
                lexer_next(mod->lex);
                is_variadic = 1;
            }
            if (lexer_peek(mod->lex)->type == TOK_BORROW || lexer_peek(mod->lex)->type == TOK_MOVE)
                lexer_next(mod->lex);
            p = lexer_next(mod->lex);
            params[param_count] = strdup(p->value);
            // Gradual typing: param: type
            if (lexer_peek(mod->lex)->type == TOK_COLON) {
                lexer_next(mod->lex);
                param_declared_types[param_count] = parse_type_annotation(mod);
            }
            if (lexer_peek(mod->lex)->type == TOK_ASSIGN) {
                lexer_next(mod->lex);
                Token *dv = lexer_next(mod->lex);
                if (default_start < 0) default_start = param_count;
                int d_idx = param_count - default_start;
                if (d_idx < 16) {
                    if (dv->type == TOK_STRING) {
                        default_is_str[d_idx] = 1;
                        default_strs[d_idx] = strdup(dv->value ? dv->value : "");
                    } else {
                        default_is_str[d_idx] = 0;
                        default_ints[d_idx] = dv->value ? atol(dv->value) : 0;
                    }
                }
            }
            param_count++;
        }
    }
    if (!nat_params) lexer_expect(mod->lex, TOK_RPAREN);

    // Gradual typing: -> return_type
    int return_declared_type = SEVEN_TYPE_DYNAMIC;
    if (lexer_peek(mod->lex)->type == TOK_ARROW) {
        lexer_next(mod->lex); // skip '->'
        return_declared_type = parse_type_annotation(mod);
    }

    // Create function type
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    int llvm_param_count;
    LLVMTypeRef param_types[32];
    if (is_variadic) {
        // Variadic: takes a single array (ptr)
        llvm_param_count = 1;
        param_types[0] = pt;
    } else {
        llvm_param_count = param_count;
        for (int i = 0; i < param_count; i++) param_types[i] = i64;
    }
    LLVMTypeRef fn_type = LLVMFunctionType(i64, param_types, llvm_param_count, 0);

    // Reuse a pre-declared function (from the forward-reference pass) if present,
    // otherwise declare it now.
    FuncInfo *fi = NULL;
    for (int f = 0; f < mod->func_count; f++) {
        if (!mod->funcs[f].is_extern && strcmp(mod->funcs[f].name, name) == 0) {
            fi = &mod->funcs[f];
            break;
        }
    }
    LLVMValueRef func;
    if (fi) {
        func = fi->func; // reuse pre-declared LLVM function
    } else {
        func = LLVMAddFunction(mod->module, name, fn_type);
        fi = &mod->funcs[mod->func_count++];
        fi->name = strdup(name);
        fi->func = func;
    }
    fi->param_count = is_variadic ? -1 : param_count; // -1 = variadic
    fi->default_start = default_start;
    fi->is_extern = 0;
    for (int di = 0; di < 16; di++) {
        fi->default_strs[di] = default_strs[di];
        fi->default_ints[di] = default_ints[di];
        fi->default_is_str[di] = default_is_str[di];
        fi->param_types[di] = (di < param_count) ? param_declared_types[di] : SEVEN_TYPE_DYNAMIC;
    }
    fi->return_type = return_declared_type;

    // Save current state
    LLVMValueRef prev_func = mod->current_func;
    int prev_var_count = mod->var_count;
    int prev_scope_start = mod->scope_start;

    mod->current_func = func;
    mod->scope_start = mod->var_count; // new function scope starts here

    // Create entry block
    LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(mod->ctx, func, "entry");
    LLVMPositionBuilderAtEnd(mod->builder, entry);

    // Create allocas for parameters
    if (is_variadic) {
        // Single param is the array
        VarInfo *v = create_var(mod, params[0], 2); // 2 = array
        LLVMBuildStore(mod->builder, LLVMGetParam(func, 0), v->alloca);
        free(params[0]);
    } else {
        for (int i = 0; i < param_count; i++) {
            int initial_type = (param_declared_types[i] != SEVEN_TYPE_DYNAMIC)
                ? param_declared_types[i] : 0;
            VarInfo *v = create_var(mod, params[i], initial_type);
            v->declared_type = param_declared_types[i];
            LLVMBuildStore(mod->builder, LLVMGetParam(func, i), v->alloca);
            free(params[i]);
        }
    }

    // Create 'result' variable
    create_var(mod, "result", 0);

    // Compile body
    skip_newlines(mod);
    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_END || t->type == TOK_EOF) break;
        compile_statement(mod);
        skip_newlines(mod);
    }
    lexer_expect(mod->lex, TOK_END);

    // Return 'result' variable
    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder))) {
        VarInfo *rv = find_var(mod, "result");
        LLVMValueRef ret_val;
        if (rv)
            ret_val = LLVMBuildLoad2(mod->builder, i64, rv->alloca, "retval");
        else
            ret_val = LLVMConstInt(i64, 0, 0);
        LLVMBuildRet(mod->builder, ret_val);
    }

    // Restore state
    mod->current_func = prev_func;
    mod->var_count = prev_var_count;
    mod->scope_start = prev_scope_start;

    // Position builder back in main
    LLVMBasicBlockRef main_bb = LLVMGetLastBasicBlock(prev_func);
    LLVMPositionBuilderAtEnd(mod->builder, main_bb);
}

static void compile_func_call(SevenModule *mod, const char *name) {
    lexer_next(mod->lex); // skip (

    LLVMValueRef args[32];
    int arg_types[32];
    int arg_count = 0;

    if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
        args[arg_count] = compile_expr(mod);
        arg_types[arg_count] = mod->last_expr_type;
        arg_count++;
        while (lexer_match(mod->lex, TOK_COMMA)) {
            args[arg_count] = compile_expr(mod);
            arg_types[arg_count] = mod->last_expr_type;
            arg_count++;
        }
    }
    lexer_expect(mod->lex, TOK_RPAREN);

    // Find function
    FuncInfo *fi = NULL;
    for (int i = 0; i < mod->func_count; i++) {
        if (strcmp(mod->funcs[i].name, name) == 0) {
            fi = &mod->funcs[i];
            break;
        }
    }

    if (!fi) {
        report_error(mod, "undefined function '%s'", name);
        return;
    }

    // Argument count checking — skip variadic and extern functions
    if (fi->param_count >= 0 && !fi->is_extern) {
        int min_args = fi->default_start >= 0 ? fi->default_start : fi->param_count;
        if (arg_count < min_args) {
            report_error(mod, "'%s' expects %s%d argument(s), got %d",
                name, fi->default_start >= 0 ? "at least " : "", min_args, arg_count);
        } else if (arg_count > fi->param_count) {
            report_error(mod, "'%s' expects %s%d argument(s), got %d",
                name, fi->default_start >= 0 ? "at most " : "", fi->param_count, arg_count);
        }
    }

    // Call-site argument type checking (Phase 2) — skip extern/FFI functions
    if (fi->param_count > 0 && !fi->is_extern) {
        int n = arg_count < fi->param_count ? arg_count : fi->param_count;
        for (int i = 0; i < n; i++) {
            if (fi->param_types[i] != SEVEN_TYPE_DYNAMIC &&
                arg_types[i] != SEVEN_TYPE_DYNAMIC &&
                fi->param_types[i] != arg_types[i]) {
                fprintf(stderr, "%s: type error: argument %d of '%s' expects %s, got %s\n",
                        mod->lex->filename, i + 1, name,
                        seven_type_name(fi->param_types[i]),
                        seven_type_name(arg_types[i]));
                mod->has_error = 1;
            }
        }
    }

    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    if (fi->is_extern) {
        // C FFI: coerce each arg to the declared param kind
        LLVMTypeRef ptypes[16];
        LLVMValueRef cargs[16];
        int n = arg_count < fi->param_count ? arg_count : fi->param_count;
        for (int i = 0; i < n; i++) {
            int kind = fi->param_kinds[i];
            ptypes[i] = ffi_kind_to_type(mod, kind);
            switch (kind) {
                case 1: cargs[i] = val_to_double(mod, args[i]); break;              // f64
                case 2: cargs[i] = is_ptr_val(args[i]) ? args[i] : val_to_ptr(mod, args[i]); break; // ptr
                case 4: cargs[i] = LLVMBuildTrunc(mod->builder, val_to_i64(mod, args[i]), LLVMInt32TypeInContext(mod->ctx), "toi32"); break;
                case 5: cargs[i] = LLVMBuildFPTrunc(mod->builder, val_to_double(mod, args[i]), LLVMFloatTypeInContext(mod->ctx), "tof32"); break;
                default: cargs[i] = val_to_i64(mod, args[i]); break;                // i64
            }
        }
        LLVMTypeRef ret_type = ffi_kind_to_type(mod, fi->ret_kind);
        LLVMTypeRef fn_type = LLVMFunctionType(ret_type, ptypes, n, 0);
        const char *cn = (fi->ret_kind == 3) ? "" : "extcall"; // void calls take no name
        LLVMValueRef r = LLVMBuildCall2(mod->builder, fn_type, fi->func, cargs, n, cn);
        // Widen small C types back to SEVEN's canonical types
        if (fi->ret_kind == 4) // i32 -> i64
            (void)LLVMBuildSExt(mod->builder, r, i64, "i32toi64");
        else if (fi->ret_kind == 5) // f32 -> f64
            (void)LLVMBuildFPExt(mod->builder, r, LLVMDoubleTypeInContext(mod->ctx), "f32tof64");
        return;
    }

    if (fi->param_count == -1) {
        // Variadic: pack args into array
        LLVMValueRef arr = LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, NULL, 0, 0), rt_arr_new, NULL, 0, "vargs");
        for (int i = 0; i < arg_count; i++) {
            LLVMValueRef v = val_to_i64(mod, args[i]);
            LLVMBuildCall2(mod->builder,
                LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64}, 2, 0),
                rt_arr_push, (LLVMValueRef[]){arr, v}, 2, "");
        }
        LLVMTypeRef fn_type = LLVMFunctionType(i64, (LLVMTypeRef[]){pt}, 1, 0);
        LLVMBuildCall2(mod->builder, fn_type, fi->func, (LLVMValueRef[]){arr}, 1, "call");
    } else {
        LLVMTypeRef param_types[32];
        for (int i = 0; i < fi->param_count; i++) param_types[i] = i64;
        LLVMTypeRef fn_type = LLVMFunctionType(i64, param_types, fi->param_count, 0);

        // Convert pointer args to i64 (user funcs use i64 for everything)
        for (int i = 0; i < arg_count; i++)
            args[i] = val_to_i64(mod, args[i]);

        // Apply default values for missing args
        if (fi->default_start >= 0 && arg_count < fi->param_count) {
            for (int i = arg_count; i < fi->param_count; i++) {
                int d_idx = i - fi->default_start;
                if (d_idx < 0 || d_idx >= 16) {
                    args[i] = LLVMConstInt(i64, 0, 0);
                    continue;
                }
                if (fi->default_is_str[d_idx]) {
                    LLVMValueRef sp = LLVMBuildGlobalStringPtr(mod->builder,
                        fi->default_strs[d_idx] ? fi->default_strs[d_idx] : "", "defstr");
                    args[i] = LLVMBuildPtrToInt(mod->builder, sp, i64, "def_i64");
                } else {
                    args[i] = LLVMConstInt(i64, fi->default_ints[d_idx], 1);
                }
            }
            arg_count = fi->param_count;
        }

        LLVMBuildCall2(mod->builder, fn_type, fi->func, args, arg_count, "call");
    }
}

static void compile_assert(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'assert'

    // Support both: assert(cond, msg) and assert cond
    int paren_form = 0;
    if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
        // Could be assert(cond) or assert(cond, msg) or assert (expr) == ...
        // Peek ahead: consume ( and compile expr, then check for comma
        paren_form = 1;
        lexer_next(mod->lex); // skip (
    }

    LLVMValueRef cond = compile_expr(mod);

    LLVMValueRef msg = NULL;
    if (paren_form && lexer_peek(mod->lex)->type == TOK_COMMA) {
        lexer_next(mod->lex); // skip ,
        msg = compile_expr(mod);
        lexer_expect(mod->lex, TOK_RPAREN);
    } else if (paren_form) {
        lexer_expect(mod->lex, TOK_RPAREN);
    }

    cond = val_to_i64(mod, cond);
    LLVMValueRef zero = LLVMConstInt(LLVMInt64TypeInContext(mod->ctx), 0, 0);
    LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond, zero, "assert_test");

    LLVMBasicBlockRef fail_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "assert_fail");
    LLVMBasicBlockRef ok_bb = LLVMCreateBasicBlockInContext(mod->ctx, "assert_ok");

    LLVMBuildCondBr(mod->builder, cmp, ok_bb, fail_bb);

    // Fail: print message and exit(1)
    LLVMPositionBuilderAtEnd(mod->builder, fail_bb);
    if (msg) {
        LLVMValueRef fail_fmt = LLVMBuildGlobalStringPtr(mod->builder, "Assertion failed: %s\n", "assert_fmt");
        LLVMValueRef args[] = { fail_fmt, msg };
        LLVMBuildCall2(mod->builder,
            LLVMFunctionType(LLVMInt32TypeInContext(mod->ctx),
                (LLVMTypeRef[]){ LLVMPointerTypeInContext(mod->ctx, 0) }, 1, 1),
            mod->fn_printf, args, 2, "");
    } else {
        LLVMValueRef fail_msg = LLVMBuildGlobalStringPtr(mod->builder, "Assertion failed\n", "assert_msg");
        LLVMValueRef args[] = { mod->fmt_str, fail_msg };
        LLVMBuildCall2(mod->builder,
            LLVMFunctionType(LLVMInt32TypeInContext(mod->ctx),
                (LLVMTypeRef[]){ LLVMPointerTypeInContext(mod->ctx, 0) }, 1, 1),
            mod->fn_printf, args, 2, "");
    }
    LLVMBuildCall2(mod->builder,
        LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx),
            (LLVMTypeRef[]){ LLVMInt32TypeInContext(mod->ctx) }, 1, 0),
        mod->fn_exit, (LLVMValueRef[]){ LLVMConstInt(LLVMInt32TypeInContext(mod->ctx), 1, 0) }, 1, "");
    LLVMBuildUnreachable(mod->builder);

    // OK: continue
    LLVMAppendExistingBasicBlock(mod->current_func, ok_bb);
    LLVMPositionBuilderAtEnd(mod->builder, ok_bb);
}

// ---- Builtin function call ----
static LLVMValueRef compile_builtin_call(SevenModule *mod, const char *name) {
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);

    // Helper: parse (arg) or (arg, arg, ...)
    #define PARSE_ARGS_START lexer_next(mod->lex) // skip (
    #define PARSE_ARG compile_expr(mod)
    #define PARSE_COMMA lexer_expect(mod->lex, TOK_COMMA)
    #define PARSE_ARGS_END lexer_expect(mod->lex, TOK_RPAREN)
    // Coerce a value to a string/heap pointer (handles i64 params holding a string)
    #define STR(x) (is_ptr_val(x) ? (x) : val_to_ptr(mod, (x)))
    #define CALL1(fn, rt, a1t, a1) LLVMBuildCall2(mod->builder, LLVMFunctionType(rt, (LLVMTypeRef[]){a1t}, 1, 0), fn, (LLVMValueRef[]){a1}, 1, "b")
    #define CALL2(fn, rt, a1t, a2t, a1, a2) LLVMBuildCall2(mod->builder, LLVMFunctionType(rt, (LLVMTypeRef[]){a1t, a2t}, 2, 0), fn, (LLVMValueRef[]){a1, a2}, 2, "b")
    #define CALL3(fn, rt, a1t, a2t, a3t, a1, a2, a3) LLVMBuildCall2(mod->builder, LLVMFunctionType(rt, (LLVMTypeRef[]){a1t, a2t, a3t}, 3, 0), fn, (LLVMValueRef[]){a1, a2, a3}, 3, "b")

    // --- String functions ---
    if (strcmp(name, "len") == 0) {
        PARSE_ARGS_START;
        Token *peek = lexer_peek(mod->lex);
        int arg_is_array = 0;
        int arg_is_dict = 0;
        int arg_is_dynamic = 0;
        if (peek->type == TOK_IDENT) {
            VarInfo *vv = find_var(mod, peek->value);
            if (vv && vv->is_string == 2) arg_is_array = 1;
            else if (vv && vv->is_string == 3) arg_is_dict = 1;
            else if (vv && vv->is_string == 0 && vv->declared_type == SEVEN_TYPE_DYNAMIC) arg_is_dynamic = 1;
        } else if (peek->type == TOK_LBRACKET) {
            arg_is_array = 1;
        } else if (peek->type == TOK_LBRACE) {
            arg_is_dict = 1;
        }
        LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (arg_is_dict)
            return CALL1(rt_dict_len, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
        if (arg_is_array)
            return CALL1(rt_arr_len, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
        if (arg_is_dynamic)
            return CALL1(rt_val_len, i64, i64, is_ptr_val(a) ? val_to_i64(mod, a) : a);
        return CALL1(rt_str_len, i64, pt, STR(a));
    }
    if (strcmp(name, "upper") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_upper, pt, pt, STR(a));
    }
    if (strcmp(name, "lower") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_lower, pt, pt, STR(a));
    }
    if (strcmp(name, "trim") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_trim, pt, pt, STR(a));
    }
    if (strcmp(name, "contains") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_contains, i64, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "replace") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_str_replace, pt, pt, pt, pt, STR(a), STR(b), STR(c));
    }
    if (strcmp(name, "substr") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_str_substr, pt, pt, i64, i64, STR(a), val_to_i64(mod, b), val_to_i64(mod, c));
    }
    if (strcmp(name, "str_find") == 0 || strcmp(name, "find") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        if (is_ptr_val(b))
            return CALL2(rt_str_find, i64, pt, pt, STR(a), b);
        return CALL2(rt_arr_find, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "count") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_count, i64, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "pad") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_str_pad, pt, pt, i64, pt, STR(a), val_to_i64(mod, b), STR(c));
    }
    if (strcmp(name, "ord") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_ord, i64, pt, STR(a));
    }
    if (strcmp(name, "chr") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_chr, pt, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "char_at") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_char_at, pt, pt, i64, STR(a), val_to_i64(mod, b));
    }
    if (strcmp(name, "str") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a)) return CALL1(rt_float_to_str, pt, LLVMDoubleTypeInContext(mod->ctx), a);
        if (is_ptr_val(a)) return a; // already a string
        return CALL1(rt_str_from_int, pt, i64, a);
    }
    if (strcmp(name, "int") == 0 || strcmp(name, "number") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a)) return CALL1(rt_float_to_int, i64, LLVMDoubleTypeInContext(mod->ctx), a);
        if (is_ptr_val(a)) return CALL1(rt_number, i64, pt, a);
        return a;
    }

    LLVMTypeRef f64 = LLVMDoubleTypeInContext(mod->ctx);

    // --- Float functions ---
    if (strcmp(name, "float") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a)) return a;
        if (is_ptr_val(a)) return CALL1(rt_str_to_float, f64, pt, a);
        return CALL1(rt_int_to_float, f64, i64, a);
    }
    if (strcmp(name, "floor") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef r = CALL1(rt_ffloor, f64, f64, val_to_double(mod, a));
        return CALL1(rt_float_to_int, i64, f64, r); // floor returns int
    }
    if (strcmp(name, "ceil") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef r = CALL1(rt_fceil, f64, f64, val_to_double(mod, a));
        return CALL1(rt_float_to_int, i64, f64, r);
    }
    if (strcmp(name, "round") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef r = CALL1(rt_fround, f64, f64, val_to_double(mod, a));
        return CALL1(rt_float_to_int, i64, f64, r);
    }

    // --- Math functions ---
    if (strcmp(name, "pow") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a) || is_float_val(b))
            return CALL2(rt_fpow, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
        return CALL2(rt_pow, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "abs") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a)) return CALL1(rt_fabs, f64, f64, a);
        return CALL1(rt_abs_val, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "clamp") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_clamp, i64, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b), val_to_i64(mod, c));
    }
    if (strcmp(name, "sign") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_sign, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "gcd") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_gcd, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "sum") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_sum, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "avg") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_avg, i64, pt, val_to_ptr(mod, a));
    }

    // --- Conversion ---
    if (strcmp(name, "hex") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_hex, pt, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "bin") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_bin, pt, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "bool") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_bool_fn, i64, i64, val_to_i64(mod, a));
    }

    // --- Missing math ---
    if (strcmp(name, "min") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_min, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "max") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_max, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "sqrt") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        if (is_float_val(a)) return CALL1(rt_fsqrt, LLVMDoubleTypeInContext(mod->ctx), LLVMDoubleTypeInContext(mod->ctx), a);
        return CALL1(rt_sqrt, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "fsqrt") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_fsqrt, LLVMDoubleTypeInContext(mod->ctx), LLVMDoubleTypeInContext(mod->ctx), val_to_double(mod, a));
    }
    if (strcmp(name, "random") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_random, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }

    // --- Missing string functions ---
    if (strcmp(name, "startswith") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_startswith, i64, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "endswith") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_endswith, i64, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "split") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_split, pt, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "equals") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_equal, i64, pt, pt, STR(a), STR(b));
    }

    // --- type() ---
    if (strcmp(name, "type") == 0) {
        PARSE_ARGS_START;
        Token *peek = lexer_peek(mod->lex);
        int kind = 0; // default: integer
        if (peek->type == TOK_STRING) kind = 1;
        else if (peek->type == TOK_LBRACKET) kind = 2;
        else if (peek->type == TOK_LBRACE) kind = 3;
        else if (peek->type == TOK_IDENT) {
            VarInfo *vv = find_var(mod, peek->value);
            if (vv) kind = vv->is_string;
        }
        LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef kind_val = LLVMConstInt(LLVMInt32TypeInContext(mod->ctx), kind, 0);
        return LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, (LLVMTypeRef[]){i64, LLVMInt32TypeInContext(mod->ctx)}, 2, 0),
            rt_type, (LLVMValueRef[]){val_to_i64(mod, a), kind_val}, 2, "type");
    }

    // --- args() ---
    if (strcmp(name, "args") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_args, NULL, 0, "args");
    }

    // --- lines() ---
    if (strcmp(name, "lines") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_lines, pt, pt, a);
    }

    // --- File I/O as functions ---
    if (strcmp(name, "exists") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_file_exists, i64, pt, a);
    }

    // --- Array concat ---
    if (strcmp(name, "concat") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_concat, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }

    // --- Array in-place / returning ops ---
    if (strcmp(name, "sort") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef ap = val_to_ptr(mod, a);
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_sort, (LLVMValueRef[]){ap}, 1, "");
        return ap;
    }
    if (strcmp(name, "reverse") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef ap = val_to_ptr(mod, a);
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_reverse, (LLVMValueRef[]){ap}, 1, "");
        return ap;
    }
    if (strcmp(name, "unique") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_arr_unique, pt, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "slice") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_arr_slice, pt, pt, i64, i64, val_to_ptr(mod, a), val_to_i64(mod, b), val_to_i64(mod, c));
    }
    if (strcmp(name, "step") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_step, pt, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "push") == 0) {
        PARSE_ARGS_START;
        Token *arr_tok = lexer_peek(mod->lex);
        VarInfo *arr_var = (arr_tok->type == TOK_IDENT) ? find_var(mod, arr_tok->value) : NULL;
        LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef ap = val_to_ptr(mod, a);
        LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, i64}, 2, 0),
            rt_arr_push, (LLVMValueRef[]){ap, val_to_i64(mod, b)}, 2, "push");
        if (arr_var) {
            LLVMValueRef as_i64 = LLVMBuildPtrToInt(mod->builder, result, i64, "ptoi");
            LLVMBuildStore(mod->builder, as_i64, arr_var->alloca);
        }
        return result;
    }
    if (strcmp(name, "pop") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_arr_pop, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "insert") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        return CALL3(rt_arr_insert_ret, pt, pt, i64, i64, val_to_ptr(mod, a), val_to_i64(mod, b), val_to_i64(mod, c));
    }
    if (strcmp(name, "remove") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_remove_ret, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "index") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        if (is_ptr_val(b)) return CALL2(rt_str_find, i64, pt, pt, a, b);
        return CALL2(rt_arr_find, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "repeat") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_repeat, pt, pt, i64, a, val_to_i64(mod, b));
    }

    // --- Array creation ---
    if (strcmp(name, "range") == 0) {
        PARSE_ARGS_START;
        LLVMValueRef a = PARSE_ARG;
        LLVMValueRef start, end, stepv;
        if (lexer_match(mod->lex, TOK_COMMA)) {
            // range(start, end[, step])
            start = a;
            end = PARSE_ARG;
            if (lexer_match(mod->lex, TOK_COMMA)) stepv = PARSE_ARG;
            else stepv = LLVMConstInt(i64, 1, 0);
        } else {
            // range(n) → 0..n
            start = LLVMConstInt(i64, 0, 0);
            end = a;
            stepv = LLVMConstInt(i64, 1, 0);
        }
        PARSE_ARGS_END;
        return CALL3(rt_arr_range, pt, i64, i64, i64, val_to_i64(mod, start), val_to_i64(mod, end), val_to_i64(mod, stepv));
    }
    if (strcmp(name, "fill") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_fill, pt, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "join") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_join, pt, pt, pt, val_to_ptr(mod, a), b);
    }

    // --- File I/O as functions ---
    if (strcmp(name, "file_exists") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_file_exists, i64, pt, a);
    }
    if (strcmp(name, "file_read") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_file_read, pt, pt, a);
    }

    // --- OS ---
    if (strcmp(name, "time") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, NULL, 0, 0), rt_time, NULL, 0, "time");
    }
    if (strcmp(name, "clock") == 0 || strcmp(name, "clock_ns") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, NULL, 0, 0), rt_clock_ns, NULL, 0, "clock");
    }
    if (strcmp(name, "json_parse") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_json_parse, i64, pt, STR(a));
    }
    if (strcmp(name, "json_stringify") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_json_stringify, pt, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "time_format") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_time_format, pt, i64, pt, val_to_i64(mod, a), STR(b));
    }
    if (strcmp(name, "env") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_env, pt, pt, a);
    }
    if (strcmp(name, "system") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_system_fn, i64, pt, a);
    }
    if (strcmp(name, "sleep") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){i64}, 1, 0), rt_sleep_fn, (LLVMValueRef[]){val_to_i64(mod, a)}, 1, "");
        return LLVMConstInt(i64, 0, 0);
    }
    if (strcmp(name, "ask") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_ask, pt, pt, a);
    }
    // map_* dict API (used by the self-hosted compiler modules)
    if (strcmp(name, "map_new") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_dict_new, NULL, 0, "map");
    }
    if (strcmp(name, "map_set") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_COMMA; LLVMValueRef k = PARSE_ARG; PARSE_COMMA; LLVMValueRef val = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef mp = is_ptr_val(m) ? m : val_to_ptr(mod, m);
        LLVMValueRef kp = is_ptr_val(k) ? k : val_to_ptr(mod, k);
        LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
            rt_dict_set, (LLVMValueRef[]){mp, kp, val_to_i64(mod, val)}, 3, "mset");
        return result;
    }
    if (strcmp(name, "map_get") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_COMMA; LLVMValueRef k = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef mp = is_ptr_val(m) ? m : val_to_ptr(mod, m);
        LLVMValueRef kp = is_ptr_val(k) ? k : val_to_ptr(mod, k);
        return CALL2(rt_dict_get, i64, pt, pt, mp, kp);
    }
    if (strcmp(name, "map_has") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_COMMA; LLVMValueRef k = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef mp = is_ptr_val(m) ? m : val_to_ptr(mod, m);
        LLVMValueRef kp = is_ptr_val(k) ? k : val_to_ptr(mod, k);
        return CALL2(rt_dict_has, i64, pt, pt, mp, kp);
    }
    if (strcmp(name, "map_len") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dict_len, i64, pt, is_ptr_val(m) ? m : val_to_ptr(mod, m));
    }
    if (strcmp(name, "map_keys") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dict_keys, pt, pt, is_ptr_val(m) ? m : val_to_ptr(mod, m));
    }
    if (strcmp(name, "map_remove") == 0) {
        PARSE_ARGS_START; LLVMValueRef m = PARSE_ARG; PARSE_COMMA; LLVMValueRef k = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef mp = is_ptr_val(m) ? m : val_to_ptr(mod, m);
        LLVMValueRef kp = is_ptr_val(k) ? k : val_to_ptr(mod, k);
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_dict_remove, (LLVMValueRef[]){mp, kp}, 2, "");
        return mp;
    }

    // Dictionary functions
    if (strcmp(name, "keys") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dict_keys, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "values") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dict_values, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "has") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_dict_has, i64, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a), is_ptr_val(b) ? b : val_to_ptr(mod, b));
    }
    if (strcmp(name, "remove_key") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        LLVMValueRef ap = is_ptr_val(a) ? a : val_to_ptr(mod, a);
        LLVMValueRef bp = is_ptr_val(b) ? b : val_to_ptr(mod, b);
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_dict_remove, (LLVMValueRef[]){ap, bp}, 2, "");
        return ap;
    }
    if (strcmp(name, "merge") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_dict_merge, pt, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a), is_ptr_val(b) ? b : val_to_ptr(mod, b));
    }

    // --- Extended Math (trig, log, exp) ---
    if (strcmp(name, "sin") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_fsin, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "cos") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_fcos, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "tan") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_ftan, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "asin") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_fasin, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "acos") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_facos, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "atan") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_fatan, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "atan2") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL2(rt_fatan2, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
    }
    if (strcmp(name, "log") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_flog, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "log2") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_flog2, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "log10") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_flog10, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "exp") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_fexp, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "fmod") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL2(rt_fmod_fn, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
    }
    if (strcmp(name, "fmin") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL2(rt_fmin_fn, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
    }
    if (strcmp(name, "fmax") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL2(rt_fmax_fn, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
    }
    if (strcmp(name, "pi") == 0) {
        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            PARSE_ARGS_START; PARSE_ARGS_END;
        }
        mod->last_expr_type = 5;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(f64, NULL, 0, 0), rt_pi, NULL, 0, "pi");
    }
    if (strcmp(name, "euler") == 0) {
        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            PARSE_ARGS_START; PARSE_ARGS_END;
        }
        mod->last_expr_type = 5;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(f64, NULL, 0, 0), rt_e_const, NULL, 0, "euler");
    }
    if (strcmp(name, "hypot") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL2(rt_fhypot, f64, f64, f64, val_to_double(mod, a), val_to_double(mod, b));
    }
    if (strcmp(name, "degrees") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_degrees, f64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "radians") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return CALL1(rt_radians, f64, f64, val_to_double(mod, a));
    }

    // --- Extended String ---
    if (strcmp(name, "str_reverse") == 0 || strcmp(name, "reverse_str") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_str_reverse, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "lstrip") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_str_lstrip, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "rstrip") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_str_rstrip, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "center") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL3(rt_str_center, pt, pt, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a), val_to_i64(mod, b), is_ptr_val(c) ? c : val_to_ptr(mod, c));
    }
    if (strcmp(name, "zfill") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL2(rt_str_zfill, pt, pt, i64, is_ptr_val(a) ? a : val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "is_digit") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_is_digit, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "is_alpha") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_is_alpha, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "is_space") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_str_is_space, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "title") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_str_title, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "capitalize") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_str_capitalize, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }

    // --- Extended File/OS ---
    if (strcmp(name, "file_size") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_file_size, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "file_copy") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_file_copy, i64, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a), is_ptr_val(b) ? b : val_to_ptr(mod, b));
    }
    if (strcmp(name, "file_rename") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_file_rename, i64, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a), is_ptr_val(b) ? b : val_to_ptr(mod, b));
    }
    if (strcmp(name, "dir_create") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dir_create, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "dir_exists") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_dir_exists, i64, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "dir_list") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 2;
        return CALL1(rt_dir_list, pt, pt, is_ptr_val(a) ? a : val_to_ptr(mod, a));
    }
    if (strcmp(name, "cwd") == 0) {
        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            PARSE_ARGS_START; PARSE_ARGS_END;
        }
        mod->last_expr_type = 1;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_cwd, NULL, 0, "cwd");
    }
    if (strcmp(name, "pid") == 0) {
        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            PARSE_ARGS_START; PARSE_ARGS_END;
        }
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, NULL, 0, 0), rt_pid_fn, NULL, 0, "pid");
    }
    if (strcmp(name, "platform") == 0) {
        if (lexer_peek(mod->lex)->type == TOK_LPAREN) {
            PARSE_ARGS_START; PARSE_ARGS_END;
        }
        mod->last_expr_type = 1;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_platform, NULL, 0, "platform");
    }
    if (strcmp(name, "exit") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){i64}, 1, 0), rt_exit_fn, (LLVMValueRef[]){val_to_i64(mod, a)}, 1, "");
        return LLVMConstInt(i64, 0, 0);
    }

    // --- Process ---
    if (strcmp(name, "exec_cmd") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_exec_cmd, pt, pt, STR(a));
    }

    // --- Crypto ---
    if (strcmp(name, "sha256") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_sha256, pt, pt, STR(a));
    }
    if (strcmp(name, "md5") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_md5, pt, pt, STR(a));
    }
    if (strcmp(name, "base64_encode") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_base64_encode, pt, pt, STR(a));
    }
    if (strcmp(name, "base64_decode") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_base64_decode, pt, pt, STR(a));
    }
    if (strcmp(name, "hash") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_hash_fn, i64, pt, STR(a));
    }

    // --- Collections: Set ---
    if (strcmp(name, "set_new") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_set_new, NULL, 0, "set");
    }
    if (strcmp(name, "set_add") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL2(rt_set_add, pt, pt, pt, val_to_ptr(mod, a), STR(b));
    }
    if (strcmp(name, "set_has") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_set_has, i64, pt, pt, val_to_ptr(mod, a), STR(b));
    }
    if (strcmp(name, "set_remove") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_set_remove_fn, (LLVMValueRef[]){val_to_ptr(mod, a), STR(b)}, 2, "");
        return LLVMConstInt(i64, 0, 0);
    }
    if (strcmp(name, "set_size") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_set_size, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "set_to_arr") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 2;
        return CALL1(rt_set_to_arr, pt, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "set_union") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL2(rt_set_union, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }
    if (strcmp(name, "set_intersect") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL2(rt_set_intersect, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }
    if (strcmp(name, "set_diff") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL2(rt_set_diff, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }

    // --- Network ---
    if (strcmp(name, "http_get") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_http_get, pt, pt, STR(a));
    }
    if (strcmp(name, "http_post") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL2(rt_http_post, pt, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "url_encode") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_url_encode, pt, pt, STR(a));
    }
    if (strcmp(name, "url_decode") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL1(rt_url_decode, pt, pt, STR(a));
    }

    // --- Threading ---
    if (strcmp(name, "mutex_new") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, NULL, 0, 0), rt_mutex_new, NULL, 0, "mtx");
    }
    if (strcmp(name, "mutex_lock") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){i64}, 1, 0), rt_mutex_lock, (LLVMValueRef[]){val_to_i64(mod, a)}, 1, "");
        return LLVMConstInt(i64, 0, 0);
    }
    if (strcmp(name, "mutex_unlock") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){i64}, 1, 0), rt_mutex_unlock, (LLVMValueRef[]){val_to_i64(mod, a)}, 1, "");
        return LLVMConstInt(i64, 0, 0);
    }
    if (strcmp(name, "mutex_free") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){i64}, 1, 0), rt_mutex_free, (LLVMValueRef[]){val_to_i64(mod, a)}, 1, "");
        return LLVMConstInt(i64, 0, 0);
    }

    // --- Math constants & checks ---
    if (strcmp(name, "inf") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(f64, NULL, 0, 0), rt_inf, NULL, 0, "inf");
    }
    if (strcmp(name, "nan") == 0) {
        PARSE_ARGS_START; PARSE_ARGS_END;
        mod->last_expr_type = 5;
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(f64, NULL, 0, 0), rt_nan_val, NULL, 0, "nan");
    }
    if (strcmp(name, "is_nan") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_nan, i64, f64, val_to_double(mod, a));
    }
    if (strcmp(name, "is_inf") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_inf, i64, f64, val_to_double(mod, a));
    }

    // --- Map helpers ---
    if (strcmp(name, "map_from") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL2(rt_map_from_arrays, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }

    // --- String extra ---
    if (strcmp(name, "str_match") == 0 || strcmp(name, "matches") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_str_match, i64, pt, pt, STR(a), STR(b));
    }
    if (strcmp(name, "str_slice") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_COMMA; LLVMValueRef c = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 1;
        return CALL3(rt_str_slice_fn, pt, pt, i64, i64, STR(a), val_to_i64(mod, b), val_to_i64(mod, c));
    }

    // --- Math extra ---
    if (strcmp(name, "factorial") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_factorial, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "fib") == 0 || strcmp(name, "fibonacci") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_fib, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "is_prime") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_prime, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "lcm") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_lcm, i64, i64, i64, val_to_i64(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "map_val") == 0) {
        PARSE_ARGS_START;
        LLVMValueRef a = PARSE_ARG; PARSE_COMMA;
        LLVMValueRef b = PARSE_ARG; PARSE_COMMA;
        LLVMValueRef c = PARSE_ARG; PARSE_COMMA;
        LLVMValueRef d = PARSE_ARG; PARSE_COMMA;
        LLVMValueRef e = PARSE_ARG;
        PARSE_ARGS_END;
        LLVMTypeRef args5[] = {i64, i64, i64, i64, i64};
        LLVMValueRef vals5[] = {val_to_i64(mod,a), val_to_i64(mod,b), val_to_i64(mod,c), val_to_i64(mod,d), val_to_i64(mod,e)};
        return LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, args5, 5, 0), rt_map_val, vals5, 5, "mv");
    }

    // --- Array extra ---
    if (strcmp(name, "arr_min") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_arr_min, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "arr_max") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_arr_max, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "zip") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 2;
        return CALL2(rt_arr_zip, pt, pt, pt, val_to_ptr(mod, a), val_to_ptr(mod, b));
    }
    if (strcmp(name, "flat") == 0 || strcmp(name, "flatten") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 2;
        return CALL1(rt_arr_flat, pt, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "every") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_every, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "some") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_some, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }
    if (strcmp(name, "arr_count") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_COMMA; LLVMValueRef b = PARSE_ARG; PARSE_ARGS_END;
        return CALL2(rt_arr_count_fn, i64, pt, i64, val_to_ptr(mod, a), val_to_i64(mod, b));
    }

    // Optional types
    if (strcmp(name, "is_none") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_none, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "is_some") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_some, i64, i64, val_to_i64(mod, a));
    }

    // Result type
    if (strcmp(name, "ok") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL1(rt_ok, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "err_result") == 0 || strcmp(name, "err_val") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        mod->last_expr_type = 3;
        return CALL1(rt_err_result, i64, pt, val_to_ptr(mod, a));
    }
    if (strcmp(name, "is_ok") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_ok, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "is_err") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_is_err_result, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "unwrap") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_unwrap, i64, i64, val_to_i64(mod, a));
    }
    if (strcmp(name, "unwrap_err") == 0) {
        PARSE_ARGS_START; LLVMValueRef a = PARSE_ARG; PARSE_ARGS_END;
        return CALL1(rt_unwrap_err, i64, i64, val_to_i64(mod, a));
    }

    #undef PARSE_ARGS_START
    #undef PARSE_ARG
    #undef PARSE_COMMA
    #undef PARSE_ARGS_END
    #undef STR
    #undef CALL1
    #undef CALL2
    #undef CALL3

    return NULL; // not a builtin
}

// ---- Array literal ----
static LLVMValueRef compile_array_literal(SevenModule *mod) {
    lexer_next(mod->lex); // skip [
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);

    LLVMValueRef arr = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_arr_new, NULL, 0, "arr");

    if (lexer_peek(mod->lex)->type != TOK_RBRACKET) {
        LLVMValueRef elem = compile_expr(mod);
        LLVMValueRef args[] = { arr, val_to_i64(mod, elem) };
        LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_push, args, 2, "");

        while (lexer_match(mod->lex, TOK_COMMA)) {
            elem = compile_expr(mod);
            LLVMValueRef args2[] = { arr, val_to_i64(mod, elem) };
            LLVMBuildCall2(mod->builder, LLVMFunctionType(vt, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_push, args2, 2, "");
        }
    }
    lexer_expect(mod->lex, TOK_RBRACKET);
    return arr;
}

static LLVMValueRef compile_dict_literal(SevenModule *mod) {
    lexer_next(mod->lex); // skip {
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);

    LLVMValueRef dict = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, NULL, 0, 0), rt_dict_new, NULL, 0, "dict");

    if (lexer_peek(mod->lex)->type != TOK_RBRACE) {
        // key : value
        LLVMValueRef key = compile_expr(mod);
        lexer_expect(mod->lex, TOK_COLON);
        LLVMValueRef val = compile_expr(mod);
        LLVMValueRef kp = is_ptr_val(key) ? key : val_to_ptr(mod, key);
        LLVMValueRef args[] = { dict, kp, val_to_i64(mod, val) };
        dict = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0), rt_dict_set, args, 3, "dset");

        while (lexer_match(mod->lex, TOK_COMMA)) {
            key = compile_expr(mod);
            lexer_expect(mod->lex, TOK_COLON);
            val = compile_expr(mod);
            kp = is_ptr_val(key) ? key : val_to_ptr(mod, key);
            LLVMValueRef args2[] = { dict, kp, val_to_i64(mod, val) };
            dict = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0), rt_dict_set, args2, 3, "dset");
        }
    }
    lexer_expect(mod->lex, TOK_RBRACE);
    return dict;
}

// ---- Each/as loop ----
static void compile_each(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'each'
    LLVMValueRef collection = compile_expr(mod);
    lexer_expect(mod->lex, TOK_AS);
    Token *var_tok = lexer_expect(mod->lex, TOK_IDENT);
    const char *var_name = var_tok->value;

    // Dual-variable form: each arr as i, v (index + value)
    const char *val_name = NULL;
    if (lexer_peek(mod->lex)->type == TOK_COMMA) {
        lexer_next(mod->lex); // skip ','
        Token *val_tok = lexer_expect(mod->lex, TOK_IDENT);
        val_name = val_tok->value;
    }

    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    LLVMValueRef arr_ptr = is_ptr_val(collection) ? collection : val_to_ptr(mod, collection);
    LLVMValueRef arr_len = LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_len, (LLVMValueRef[]){arr_ptr}, 1, "alen");

    LLVMValueRef idx = LLVMBuildAlloca(mod->builder, i64, "each_i");
    LLVMBuildStore(mod->builder, LLVMConstInt(i64, 0, 0), idx);

    VarInfo *idx_var = NULL;
    VarInfo *elem_var;
    if (val_name) {
        idx_var = create_var(mod, var_name, 0);
        elem_var = create_var(mod, val_name, 0);
    } else {
        elem_var = create_var(mod, var_name, 0);
    }

    LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "each_cond");
    LLVMBasicBlockRef body_bb = LLVMCreateBasicBlockInContext(mod->ctx, "each_body");
    LLVMBasicBlockRef step_bb = LLVMCreateBasicBlockInContext(mod->ctx, "each_step");
    LLVMBasicBlockRef exit_bb = LLVMCreateBasicBlockInContext(mod->ctx, "each_exit");

    if (mod->loop_depth < 64) {
        mod->loop_break[mod->loop_depth] = exit_bb;
        mod->loop_cont[mod->loop_depth] = step_bb;
        mod->loop_depth++;
    }

    LLVMBuildBr(mod->builder, cond_bb);
    LLVMPositionBuilderAtEnd(mod->builder, cond_bb);

    LLVMValueRef cur_idx = LLVMBuildLoad2(mod->builder, i64, idx, "i");
    LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, cur_idx, arr_len, "each_test");
    LLVMBuildCondBr(mod->builder, cmp, body_bb, exit_bb);

    LLVMAppendExistingBasicBlock(mod->current_func, body_bb);
    LLVMPositionBuilderAtEnd(mod->builder, body_bb);

    LLVMValueRef cur_i = LLVMBuildLoad2(mod->builder, i64, idx, "ci");
    if (idx_var) LLVMBuildStore(mod->builder, cur_i, idx_var->alloca);
    LLVMValueRef elem = LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0), rt_arr_get, (LLVMValueRef[]){arr_ptr, cur_i}, 2, "elem");
    LLVMBuildStore(mod->builder, elem, elem_var->alloca);

    skip_newlines(mod);
    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_DONE || t->type == TOK_END || t->type == TOK_EOF) break;
        compile_statement(mod);
        skip_newlines(mod);
    }
    if (lexer_peek(mod->lex)->type == TOK_DONE || lexer_peek(mod->lex)->type == TOK_END)
        lexer_next(mod->lex);

    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, step_bb);

    LLVMAppendExistingBasicBlock(mod->current_func, step_bb);
    LLVMPositionBuilderAtEnd(mod->builder, step_bb);
    LLVMValueRef next_i = LLVMBuildLoad2(mod->builder, i64, idx, "ni");
    LLVMValueRef inc = LLVMBuildAdd(mod->builder, next_i, LLVMConstInt(i64, 1, 0), "inc");
    LLVMBuildStore(mod->builder, inc, idx);
    LLVMBuildBr(mod->builder, cond_bb);

    mod->loop_depth--;

    LLVMAppendExistingBasicBlock(mod->current_func, exit_bb);
    LLVMPositionBuilderAtEnd(mod->builder, exit_bb);
}

// ---- Push statement: push arr, value ----
static void compile_push(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'push'
    Token *arr_tok = lexer_expect(mod->lex, TOK_IDENT);
    VarInfo *v = find_var(mod, arr_tok->value);
    if (!v) { report_error(mod, "undefined '%s'", arr_tok->value); return; }
    LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
    lexer_expect(mod->lex, TOK_COMMA);
    LLVMValueRef val = compile_expr(mod);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64}, 2, 0),
        rt_arr_push, (LLVMValueRef[]){arr, val_to_i64(mod, val)}, 2, "");
}

// ---- Pop statement: pop arr ----
static void compile_pop(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'pop'
    if (lexer_peek(mod->lex)->type == TOK_FROM)
        lexer_next(mod->lex); // skip 'from' in natural mode
    Token *arr_tok = lexer_expect(mod->lex, TOK_IDENT);
    VarInfo *v = find_var(mod, arr_tok->value);
    if (!v) { report_error(mod, "undefined '%s'", arr_tok->value); return; }
    LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(i64, (LLVMTypeRef[]){pt}, 1, 0), rt_arr_pop, (LLVMValueRef[]){arr}, 1, "pop");
}

// ---- Natural mode commands ----
// add X to arr
static void compile_nat_add(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'add'
    LLVMValueRef val = compile_expr(mod);
    lexer_expect(mod->lex, TOK_TO);
    Token *arr_tok = lexer_expect(mod->lex, TOK_IDENT);
    VarInfo *v = find_var(mod, arr_tok->value);
    if (!v) { report_error(mod, "undefined '%s'", arr_tok->value); return; }
    LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64}, 2, 0),
        rt_arr_push, (LLVMValueRef[]){arr, val_to_i64(mod, val)}, 2, "");
}

// pop from arr — handled in compile_pop with TOK_FROM check

// insert X at I in arr
static void compile_nat_insert(SevenModule *mod) {
    LLVMValueRef val = compile_expr(mod);
    lexer_expect(mod->lex, TOK_AT);
    LLVMValueRef idx = compile_additive(mod);
    lexer_expect(mod->lex, TOK_IN);
    Token *arr_tok = lexer_expect(mod->lex, TOK_IDENT);
    VarInfo *v = find_var(mod, arr_tok->value);
    if (!v) { report_error(mod, "undefined '%s'", arr_tok->value); return; }
    LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64, i64}, 3, 0),
        rt_arr_insert, (LLVMValueRef[]){arr, val_to_i64(mod, idx), val_to_i64(mod, val)}, 3, "");
}

// remove I from arr  OR  remove "key" from dict
static void compile_nat_remove(SevenModule *mod) {
    LLVMValueRef idx = compile_expr(mod);
    lexer_expect(mod->lex, TOK_FROM);
    Token *arr_tok = lexer_expect(mod->lex, TOK_IDENT);
    VarInfo *v = find_var(mod, arr_tok->value);
    if (!v) { report_error(mod, "undefined '%s'", arr_tok->value); return; }
    LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);

    if (v->is_string == 3) {
        // Dict: remove key → rt_dict_remove(dict, key_str)
        LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0),
            rt_dict_remove, (LLVMValueRef[]){arr, idx}, 2, "");
    } else {
        // Array: remove index → rt_arr_remove(arr, idx)
        LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, i64}, 2, 0),
            rt_arr_remove, (LLVMValueRef[]){arr, val_to_i64(mod, idx)}, 2, "");
    }
}

// ---- File I/O statements ----
static void compile_write_file(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'write'
    int has_paren = (lexer_peek(mod->lex)->type == TOK_LPAREN);
    if (has_paren) lexer_next(mod->lex);
    LLVMValueRef path = compile_expr(mod);
    lexer_expect(mod->lex, TOK_COMMA);
    LLVMValueRef data = compile_expr(mod);
    if (has_paren && lexer_peek(mod->lex)->type == TOK_RPAREN) lexer_next(mod->lex);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0),
        rt_file_write, (LLVMValueRef[]){path, data}, 2, "");
}

static void compile_read_file(SevenModule *mod) {
    // 'read' is handled as expression via file_read() builtin
    // As statement: read "path" — just discard result
    lexer_next(mod->lex);
    LLVMValueRef path = compile_expr(mod);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_file_read, (LLVMValueRef[]){path}, 1, "rd");
}

static void compile_delete_file(SevenModule *mod) {
    lexer_next(mod->lex);
    int has_paren = (lexer_peek(mod->lex)->type == TOK_LPAREN);
    if (has_paren) lexer_next(mod->lex);
    LLVMValueRef path = compile_expr(mod);
    if (has_paren && lexer_peek(mod->lex)->type == TOK_RPAREN) lexer_next(mod->lex);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0),
        rt_file_delete, (LLVMValueRef[]){path}, 1, "");
}

static void compile_append_file(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'append'
    int has_paren = (lexer_peek(mod->lex)->type == TOK_LPAREN);
    if (has_paren) lexer_next(mod->lex);
    LLVMValueRef path = compile_expr(mod);
    lexer_expect(mod->lex, TOK_COMMA);
    LLVMValueRef data = compile_expr(mod);
    if (has_paren && lexer_peek(mod->lex)->type == TOK_RPAREN) lexer_next(mod->lex);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0),
        rt_file_append, (LLVMValueRef[]){path, data}, 2, "");
}

// ---- OOP ----
static ClassInfo *find_class(SevenModule *mod, const char *name) {
    for (int i = 0; i < mod->class_count; i++)
        if (strcmp(mod->classes[i].name, name) == 0)
            return &mod->classes[i];
    return NULL;
}

static MethodInfo *find_method(SevenModule *mod, ClassInfo *cls, const char *name) {
    for (int i = 0; i < cls->method_count; i++)
        if (strcmp(cls->methods[i].name, name) == 0)
            return &cls->methods[i];
    if (cls->parent) {
        ClassInfo *parent = find_class(mod, cls->parent);
        if (parent) return find_method(mod, parent, name);
    }
    return NULL;
}

static void compile_use(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'use'
    Token *path_tok = lexer_expect(mod->lex, TOK_STRING);
    if (!path_tok || !path_tok->value) return;

    // Check for duplicate imports
    static char *imported[64];
    static int import_count = 0;
    for (int i = 0; i < import_count; i++)
        if (strcmp(imported[i], path_tok->value) == 0) return;
    if (import_count < 64)
        imported[import_count++] = strdup(path_tok->value);

    // Resolve path: try relative to current file, then CWD
    char fullpath[1024];
    const char *base = mod->lex->filename;
    const char *sep = strrchr(base, '/');
    const char *sep2 = strrchr(base, '\\');
    if (sep2 && (!sep || sep2 > sep)) sep = sep2;

    FILE *f = NULL;
    if (sep) {
        int dirlen = (int)(sep - base + 1);
        snprintf(fullpath, sizeof(fullpath), "%.*s%s", dirlen, base, path_tok->value);
        f = fopen(fullpath, "r");
    }
    if (!f) {
        snprintf(fullpath, sizeof(fullpath), "%s", path_tok->value);
        f = fopen(fullpath, "r");
    }
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path_tok->value);
        return;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *src = malloc(len + 1);
    fread(src, 1, len, f);
    src[len] = '\0';
    fclose(f);

    // Save current lexer state
    Lexer *old_lex = mod->lex;

    // Tokenize and compile the imported file
    Lexer imp_lex;
    lexer_init(&imp_lex, src, fullpath);
    lexer_tokenize(&imp_lex);
    mod->lex = &imp_lex;

    // Pre-declare functions in imported file (enables forward references)
    predeclare_functions(mod);

    skip_newlines(mod);
    while (lexer_peek(mod->lex)->type != TOK_EOF && mod->error_count < MAX_ERRORS) {
        mod->has_error = 0;
        compile_statement(mod);
        if (mod->has_error) skip_to_next_statement(mod);
        skip_newlines(mod);
    }

    // Restore lexer
    mod->lex = old_lex;
    lexer_free(&imp_lex);
    free(src);
}

static void compile_try_catch(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'try'
    skip_newlines(mod);

    LLVMTypeRef i32t = LLVMInt32TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    // Call seven_try_enter() to get jmp_buf pointer
    LLVMValueRef jbuf = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(pt, NULL, 0, 0), rt_try_enter, NULL, 0, "jbuf");

    // Call _setjmp(jbuf, NULL) — MSVC x64 requires 2 args
    LLVMValueRef null_ptr = LLVMConstNull(pt);
    LLVMValueRef sjret = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(i32t, (LLVMTypeRef[]){pt, pt}, 2, 0),
        fn_setjmp, (LLVMValueRef[]){jbuf, null_ptr}, 2, "sjret");

    LLVMValueRef zero = LLVMConstInt(i32t, 0, 0);
    LLVMValueRef is_try = LLVMBuildICmp(mod->builder, LLVMIntEQ, sjret, zero, "is_try");

    LLVMBasicBlockRef try_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "try_body");
    LLVMBasicBlockRef catch_bb = LLVMCreateBasicBlockInContext(mod->ctx, "catch_body");
    LLVMBasicBlockRef end_bb = LLVMCreateBasicBlockInContext(mod->ctx, "try_end");

    LLVMBuildCondBr(mod->builder, is_try, try_bb, catch_bb);

    // Try body
    LLVMPositionBuilderAtEnd(mod->builder, try_bb);
    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_CATCH || t->type == TOK_END || t->type == TOK_EOF) break;
        compile_statement(mod);
        skip_newlines(mod);
    }
    // Leave try scope
    LLVMBuildCall2(mod->builder,
        LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), NULL, 0, 0),
        rt_try_leave, NULL, 0, "");
    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, end_bb);

    // Catch body
    LLVMAppendExistingBasicBlock(mod->current_func, catch_bb);
    LLVMPositionBuilderAtEnd(mod->builder, catch_bb);

    if (lexer_peek(mod->lex)->type == TOK_CATCH) {
        lexer_next(mod->lex); // skip 'catch'
        skip_newlines(mod);

        // If catch has a variable name for the error, store it
        if (lexer_peek(mod->lex)->type == TOK_IDENT &&
            mod->lex->pos + 1 < mod->lex->count &&
            mod->lex->tokens[mod->lex->pos + 1].type == TOK_NEWLINE) {
            // catch e — bind error message to variable
            Token *evar = lexer_next(mod->lex);
            LLVMValueRef err_msg = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, NULL, 0, 0), rt_get_error, NULL, 0, "errmsg");
            VarInfo *v = find_var(mod, evar->value);
            if (!v) {
                v = &mod->vars[mod->var_count++];
                v->name = strdup(evar->value);
                v->alloca = LLVMBuildAlloca(mod->builder, LLVMInt64TypeInContext(mod->ctx), evar->value);
                v->is_string = 1;
            }
            LLVMValueRef as_i64 = LLVMBuildPtrToInt(mod->builder, err_msg,
                LLVMInt64TypeInContext(mod->ctx), "err_i64");
            LLVMBuildStore(mod->builder, as_i64, v->alloca);
            skip_newlines(mod);
        }

        while (1) {
            Token *t = lexer_peek(mod->lex);
            if (t->type == TOK_END || t->type == TOK_DONE || t->type == TOK_EOF) break;
            compile_statement(mod);
            skip_newlines(mod);
        }
    }
    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildBr(mod->builder, end_bb);

    // Skip 'end' or 'done'
    Token *et = lexer_peek(mod->lex);
    if (et->type == TOK_END || et->type == TOK_DONE) lexer_next(mod->lex);

    LLVMAppendExistingBasicBlock(mod->current_func, end_bb);
    LLVMPositionBuilderAtEnd(mod->builder, end_bb);
}

static void compile_class_def(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'class'
    Token *name_tok = lexer_next(mod->lex);
    const char *class_name = name_tok->value;

    ClassInfo *ci = &mod->classes[mod->class_count++];
    ci->name = strdup(class_name);
    ci->parent = NULL;
    ci->field_count = 0;
    ci->method_count = 0;

    // Check for 'from Parent'
    if (lexer_peek(mod->lex)->type == TOK_FROM) {
        lexer_next(mod->lex);
        Token *parent_tok = lexer_next(mod->lex);
        ci->parent = strdup(parent_tok->value);

        // Copy parent fields
        ClassInfo *parent = find_class(mod, ci->parent);
        if (parent) {
            for (int i = 0; i < parent->field_count; i++) {
                ci->fields[ci->field_count] = parent->fields[i];
                ci->fields[ci->field_count].name = strdup(parent->fields[i].name);
                ci->fields[ci->field_count].default_val = parent->fields[i].default_val ? strdup(parent->fields[i].default_val) : NULL;
                ci->field_count++;
            }
        }
    }

    skip_newlines(mod);

    // Save compiler state
    LLVMValueRef prev_func = mod->current_func;
    int prev_var_count = mod->var_count;

    while (1) {
        Token *t = lexer_peek(mod->lex);
        if (t->type == TOK_END || t->type == TOK_EOF) break;

        if (t->type == TOK_FUNC) {
            // Compile method as ClassName__methodName(this, args...)
            lexer_next(mod->lex); // skip 'func'
            Token *mname_tok = lexer_next(mod->lex);
            const char *mname = mname_tok->value;

            lexer_expect(mod->lex, TOK_LPAREN);
            char *params[32];
            int param_count = 0;
            if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
                params[param_count++] = strdup(lexer_next(mod->lex)->value);
                while (lexer_match(mod->lex, TOK_COMMA))
                    params[param_count++] = strdup(lexer_next(mod->lex)->value);
            }
            lexer_expect(mod->lex, TOK_RPAREN);

            // Build mangled name: ClassName__method
            char fname[512];
            snprintf(fname, sizeof(fname), "%s__%s", class_name, mname);

            // Create function: first param is 'this' (ptr), rest are i64
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMTypeRef ptypes[33];
            ptypes[0] = pt; // this
            for (int i = 0; i < param_count; i++) ptypes[i + 1] = i64;
            LLVMTypeRef fn_type = LLVMFunctionType(i64, ptypes, param_count + 1, 0);
            LLVMValueRef func = LLVMAddFunction(mod->module, fname, fn_type);

            // Store method info
            MethodInfo *mi = &ci->methods[ci->method_count++];
            mi->name = strdup(mname);
            mi->func = func;
            mi->param_count = param_count;

            // Also register as a FuncInfo for general lookup
            FuncInfo *fi = &mod->funcs[mod->func_count++];
            fi->name = strdup(fname);
            fi->func = func;
            fi->param_count = param_count + 1;
            fi->default_start = -1;

            // Compile body
            mod->current_func = func;
            int prev_scope_start = mod->scope_start;
            mod->scope_start = mod->var_count;
            LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(mod->ctx, func, "entry");
            LLVMPositionBuilderAtEnd(mod->builder, entry);

            // 'this' param → variable with is_string=4 (object)
            VarInfo *this_var = create_var(mod, "this", 4);
            LLVMValueRef this_ptr = LLVMGetParam(func, 0);
            LLVMValueRef this_as_i64 = LLVMBuildPtrToInt(mod->builder, this_ptr, i64, "this_i64");
            LLVMBuildStore(mod->builder, this_as_i64, this_var->alloca);
            this_var->is_string = 4;

            // Other params
            for (int i = 0; i < param_count; i++) {
                VarInfo *v = create_var(mod, params[i], 0);
                LLVMBuildStore(mod->builder, LLVMGetParam(func, i + 1), v->alloca);
                free(params[i]);
            }

            // Result variable
            create_var(mod, "result", 0);

            skip_newlines(mod);
            while (1) {
                Token *bt = lexer_peek(mod->lex);
                if (bt->type == TOK_END || bt->type == TOK_EOF) break;
                compile_statement(mod);
                skip_newlines(mod);
            }
            lexer_expect(mod->lex, TOK_END);

            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder))) {
                VarInfo *rv = find_var(mod, "result");
                LLVMValueRef ret_val = rv ?
                    LLVMBuildLoad2(mod->builder, i64, rv->alloca, "retval") :
                    LLVMConstInt(i64, 0, 0);
                LLVMBuildRet(mod->builder, ret_val);
            }

            // Restore state
            mod->var_count = prev_var_count;
            mod->current_func = prev_func;
            mod->scope_start = prev_scope_start;

        } else if (t->type == TOK_SET) {
            // Field declaration: set name to value
            lexer_next(mod->lex); // skip 'set'
            Token *fname_tok = lexer_next(mod->lex);
            lexer_expect(mod->lex, TOK_TO);
            Token *val_tok = lexer_next(mod->lex);

            // Check if field already exists (inherited), update it
            int found = 0;
            for (int i = 0; i < ci->field_count; i++) {
                if (strcmp(ci->fields[i].name, fname_tok->value) == 0) {
                    free(ci->fields[i].default_val);
                    ci->fields[i].default_val = val_tok->value ? strdup(val_tok->value) : NULL;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                FieldInfo *fi = &ci->fields[ci->field_count++];
                fi->name = strdup(fname_tok->value);
                fi->default_val = val_tok->value ? strdup(val_tok->value) : NULL;
            }
        } else {
            lexer_next(mod->lex); // skip unknown
        }
        skip_newlines(mod);
    }
    lexer_expect(mod->lex, TOK_END);

    // Restore builder to main
    LLVMPositionBuilderAtEnd(mod->builder, LLVMGetLastBasicBlock(prev_func));
}

static LLVMValueRef compile_new_object(SevenModule *mod, ClassInfo *cls) {
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef vt = LLVMVoidTypeInContext(mod->ctx);

    // Create new dict for object
    LLVMValueRef obj = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(pt, NULL, 0, 0),
        rt_dict_new, NULL, 0, "obj");

    // Set __class__ field
    LLVMValueRef class_key = LLVMBuildGlobalStringPtr(mod->builder, "__class__", "cls_key");
    LLVMValueRef class_val_str = LLVMBuildGlobalStringPtr(mod->builder, cls->name, "cls_name");
    LLVMValueRef class_val = LLVMBuildPtrToInt(mod->builder, class_val_str, i64, "cls_i64");
    obj = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
        rt_dict_set, (LLVMValueRef[]){obj, class_key, class_val}, 3, "dset");

    // Set default fields
    for (int i = 0; i < cls->field_count; i++) {
        LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, cls->fields[i].name, "fkey");
        LLVMValueRef val;
        if (cls->fields[i].default_val) {
            if (cls->fields[i].default_val[0] == '"') {
                // String default — strip quotes
                char buf[256];
                strncpy(buf, cls->fields[i].default_val + 1, sizeof(buf) - 1);
                buf[sizeof(buf) - 1] = '\0';
                char *endq = strrchr(buf, '"');
                if (endq) *endq = '\0';
                LLVMValueRef s = LLVMBuildGlobalStringPtr(mod->builder, buf, "fval_s");
                val = LLVMBuildPtrToInt(mod->builder, s, i64, "fval_i64");
            } else {
                long long iv = atoll(cls->fields[i].default_val);
                val = LLVMConstInt(i64, iv, 1);
            }
        } else {
            val = LLVMConstInt(i64, 0, 0);
        }
        obj = LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
            rt_dict_set, (LLVMValueRef[]){obj, key, val}, 3, "dset");
    }

    // Parse constructor args
    lexer_expect(mod->lex, TOK_LPAREN);
    LLVMValueRef args[33];
    args[0] = obj; // this
    int argc = 1;
    if (lexer_peek(mod->lex)->type != TOK_RPAREN) {
        args[argc++] = val_to_i64(mod, compile_expr(mod));
        while (lexer_match(mod->lex, TOK_COMMA))
            args[argc++] = val_to_i64(mod, compile_expr(mod));
    }
    lexer_expect(mod->lex, TOK_RPAREN);

    // Call init if exists
    MethodInfo *init = find_method(mod, cls, "init");
    if (init) {
        LLVMTypeRef ptypes[33];
        ptypes[0] = pt;
        for (int i = 1; i < argc; i++) ptypes[i] = i64;
        LLVMBuildCall2(mod->builder,
            LLVMFunctionType(i64, ptypes, argc, 0),
            init->func, args, argc, "init_ret");
    }

    mod->last_expr_type = 4; // object type
    return obj;
}

// ---- Phase 3: Struct/Enum helpers ----

static StructInfo *find_struct(SevenModule *mod, const char *name) {
    for (int i = 0; i < mod->struct_count; i++)
        if (strcmp(mod->structs[i].name, name) == 0) return &mod->structs[i];
    return NULL;
}

static EnumInfo *find_enum(SevenModule *mod, const char *name) {
    for (int i = 0; i < mod->enum_count; i++)
        if (strcmp(mod->enums[i].name, name) == 0) return &mod->enums[i];
    return NULL;
}

// ---- Phase 3: match/case ----
static void compile_match(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'match'
    LLVMValueRef match_val = compile_expr(mod);
    int match_type = mod->last_expr_type;
    skip_newlines(mod);

    LLVMBasicBlockRef entry_bb = LLVMGetInsertBlock(mod->builder);
    LLVMValueRef parent = LLVMGetBasicBlockParent(entry_bb);
    LLVMBasicBlockRef end_bb = LLVMAppendBasicBlockInContext(mod->ctx, parent, "match_end");
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    // current_test starts as entry; each case creates a next_test block
    LLVMBasicBlockRef current_test = LLVMAppendBasicBlockInContext(mod->ctx, parent, "case_test");
    LLVMBuildBr(mod->builder, current_test);

    while (lexer_peek(mod->lex)->type == TOK_CASE) {
        lexer_next(mod->lex); // skip 'case'

        LLVMPositionBuilderAtEnd(mod->builder, current_test);
        LLVMValueRef case_val = compile_expr(mod);
        int case_type = mod->last_expr_type;
        skip_newlines(mod);

        LLVMBasicBlockRef body_bb = LLVMAppendBasicBlockInContext(mod->ctx, parent, "case_body");
        LLVMBasicBlockRef next_test = LLVMAppendBasicBlockInContext(mod->ctx, parent, "case_next");

        LLVMValueRef cmp;
        if (match_type == 1 || case_type == 1) {
            LLVMValueRef a = val_to_ptr(mod, match_val);
            LLVMValueRef b = val_to_ptr(mod, case_val);
            cmp = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0),
                rt_str_equal, (LLVMValueRef[]){a, b}, 2, "streq");
            cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cmp,
                LLVMConstInt(i64, 0, 0), "match_cmp");
        } else if (match_type == 5) {
            cmp = LLVMBuildFCmp(mod->builder, LLVMRealOEQ,
                val_to_double(mod, match_val), val_to_double(mod, case_val), "match_fcmp");
        } else {
            cmp = LLVMBuildICmp(mod->builder, LLVMIntEQ,
                val_to_i64(mod, match_val), val_to_i64(mod, case_val), "match_cmp");
        }
        LLVMBuildCondBr(mod->builder, cmp, body_bb, next_test);

        // Compile body
        LLVMPositionBuilderAtEnd(mod->builder, body_bb);
        while (lexer_peek(mod->lex)->type != TOK_CASE &&
               lexer_peek(mod->lex)->type != TOK_ELSE &&
               lexer_peek(mod->lex)->type != TOK_END &&
               lexer_peek(mod->lex)->type != TOK_EOF) {
            compile_statement(mod);
            skip_newlines(mod);
        }
        if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
            LLVMBuildBr(mod->builder, end_bb);

        current_test = next_test;
    }

    // else or fallthrough to end
    LLVMPositionBuilderAtEnd(mod->builder, current_test);
    if (lexer_peek(mod->lex)->type == TOK_ELSE) {
        lexer_next(mod->lex); // skip 'else'
        skip_newlines(mod);
        while (lexer_peek(mod->lex)->type != TOK_END &&
               lexer_peek(mod->lex)->type != TOK_EOF) {
            compile_statement(mod);
            skip_newlines(mod);
        }
        if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
            LLVMBuildBr(mod->builder, end_bb);
    } else {
        LLVMBuildBr(mod->builder, end_bb);
    }

    lexer_expect(mod->lex, TOK_END);
    LLVMPositionBuilderAtEnd(mod->builder, end_bb);
}

// ---- Phase 3: struct ----
static void compile_struct_def(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'struct'
    Token *name_tok = lexer_next(mod->lex);
    const char *name = name_tok->value;
    skip_newlines(mod);

    StructInfo *si = &mod->structs[mod->struct_count++];
    si->name = strdup(name);
    si->field_count = 0;

    // Parse fields: field_name: type
    while (lexer_peek(mod->lex)->type != TOK_END &&
           lexer_peek(mod->lex)->type != TOK_EOF) {
        Token *field = lexer_next(mod->lex);
        si->field_names[si->field_count] = strdup(field->value);
        si->field_types[si->field_count] = SEVEN_TYPE_DYNAMIC;
        if (lexer_peek(mod->lex)->type == TOK_COLON) {
            lexer_next(mod->lex); // skip ':'
            si->field_types[si->field_count] = parse_type_annotation(mod);
        }
        si->field_count++;
        skip_newlines(mod);
    }
    lexer_expect(mod->lex, TOK_END);

    // Generate constructor function: StructName(field1, field2, ...) → dict
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
    LLVMTypeRef params[MAX_FIELDS];
    for (int i = 0; i < si->field_count; i++) params[i] = i64;
    LLVMTypeRef fn_type = LLVMFunctionType(i64, params, si->field_count, 0);
    LLVMValueRef ctor = LLVMAddFunction(mod->module, name, fn_type);
    LLVMBasicBlockRef bb = LLVMAppendBasicBlockInContext(mod->ctx, ctor, "entry");

    LLVMValueRef prev_func = mod->current_func;
    LLVMBasicBlockRef prev_bb = LLVMGetInsertBlock(mod->builder);
    LLVMPositionBuilderAtEnd(mod->builder, bb);

    // Create dict
    LLVMValueRef dict = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(pt, NULL, 0, 0), rt_dict_new, NULL, 0, "dict");

    // Set each field
    for (int i = 0; i < si->field_count; i++) {
        LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, si->field_names[i], "fkey");
        LLVMValueRef val = LLVMGetParam(ctor, i);
        dict = LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
            rt_dict_set, (LLVMValueRef[]){dict, key, val}, 3, "dict");
    }

    // Return dict as i64
    LLVMValueRef ret = LLVMBuildPtrToInt(mod->builder, dict, i64, "ret");
    LLVMBuildRet(mod->builder, ret);

    // Restore builder
    LLVMPositionBuilderAtEnd(mod->builder, prev_bb);
    mod->current_func = prev_func;

    // Register as function
    FuncInfo *fi = &mod->funcs[mod->func_count++];
    fi->name = strdup(name);
    fi->func = ctor;
    fi->param_count = si->field_count;
    fi->default_start = -1;
    fi->is_extern = 0;
    fi->ret_kind = 0;
    fi->return_type = 3; // returns dict (object)
    for (int i = 0; i < si->field_count; i++) {
        fi->param_types[i] = si->field_types[i];
        fi->param_kinds[i] = 0;
        fi->default_is_str[i] = 0;
        fi->default_strs[i] = NULL;
        fi->default_ints[i] = 0;
    }
}

// ---- Phase 3: enum ----
static void compile_enum_def(SevenModule *mod) {
    lexer_next(mod->lex); // skip 'enum'
    Token *name_tok = lexer_next(mod->lex);
    const char *name = name_tok->value;
    skip_newlines(mod);

    EnumInfo *ei = &mod->enums[mod->enum_count++];
    ei->name = strdup(name);
    ei->variant_count = 0;

    // Parse variants
    while (lexer_peek(mod->lex)->type != TOK_END &&
           lexer_peek(mod->lex)->type != TOK_EOF) {
        Token *variant = lexer_next(mod->lex);
        ei->variants[ei->variant_count++] = strdup(variant->value);
        skip_newlines(mod);
    }
    lexer_expect(mod->lex, TOK_END);

    // Create a global dict variable for the enum
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    LLVMValueRef dict = LLVMBuildCall2(mod->builder,
        LLVMFunctionType(pt, NULL, 0, 0), rt_dict_new, NULL, 0, "enum_dict");

    for (int i = 0; i < ei->variant_count; i++) {
        LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, ei->variants[i], "ekey");
        LLVMValueRef val = LLVMConstInt(i64, i, 0);
        dict = LLVMBuildCall2(mod->builder,
            LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
            rt_dict_set, (LLVMValueRef[]){dict, key, val}, 3, "enum_dict");
    }

    // Store as a variable
    LLVMValueRef dict_i64 = LLVMBuildPtrToInt(mod->builder, dict, i64, "enum_i64");
    VarInfo *v = create_var(mod, name, 3); // is_string=3 (dict)
    LLVMBuildStore(mod->builder, dict_i64, v->alloca);
}

// ---- Debug trace helper ----
static void emit_debug_trace(SevenModule *mod, const char *stmt_name) {
    if (!mod->debug_mode) return;
    char buf[512];
    const char *fn = mod->lex->filename ? mod->lex->filename : "<stdin>";
    int line = mod->lex->tokens[mod->lex->pos].line;
    snprintf(buf, sizeof(buf), "[DEBUG] %s:%d %s\n", fn, line, stmt_name);
    LLVMValueRef fmt = LLVMBuildGlobalStringPtr(mod->builder, buf, "dbg_fmt");
    if (mod->fn_printf) {
        LLVMTypeRef i8ptr = LLVMPointerType(LLVMInt8TypeInContext(mod->ctx), 0);
        LLVMTypeRef pt = LLVMFunctionType(LLVMInt32TypeInContext(mod->ctx), &i8ptr, 1, 1);
        LLVMBuildCall2(mod->builder, pt, mod->fn_printf, &fmt, 1, "");
    }
}

// ---- Main statement dispatcher ----
static void compile_statement(SevenModule *mod) {
    skip_newlines(mod);
    Token *t = lexer_peek(mod->lex);

    if (mod->debug_mode) {
        const char *names[] = {"show","if","while","repeat","each","func","extern",
                               "class","match","struct","enum","assert","try","error",
                               "set","return","warn","break","skip","use",NULL};
        int types[] = {TOK_SHOW,TOK_IF,TOK_WHILE,TOK_REPEAT,TOK_EACH,TOK_FUNC,TOK_EXTERN,
                       TOK_CLASS,TOK_MATCH,TOK_STRUCT,TOK_ENUM,TOK_ASSERT,TOK_TRY,TOK_ERRORSTMT,
                       TOK_SET,TOK_RETURN,TOK_WARN,TOK_BREAKOUT,TOK_SKIP,TOK_USE};
        for (int i = 0; names[i]; i++) {
            if (t->type == types[i]) { emit_debug_trace(mod, names[i]); break; }
        }
    }

    switch (t->type) {
        case TOK_SHOW:    compile_show(mod); break;
        case TOK_IF:      compile_if(mod); break;
        case TOK_WHILE:   compile_while(mod); break;
        case TOK_REPEAT:  compile_repeat(mod); break;
        case TOK_EACH:    compile_each(mod); break;
        case TOK_FUNC:    compile_func_def(mod); break;
        case TOK_EXTERN:  compile_extern(mod); break;
        case TOK_CLASS:   compile_class_def(mod); break;
        case TOK_MATCH:   compile_match(mod); break;
        case TOK_STRUCT:  compile_struct_def(mod); break;
        case TOK_ENUM:    compile_enum_def(mod); break;
        case TOK_ASSERT:  compile_assert(mod); break;
        case TOK_TRY:     compile_try_catch(mod); break;
        case TOK_ERRORSTMT: {
            lexer_next(mod->lex); // skip 'error'
            LLVMValueRef msg = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef msg_ptr = is_ptr_val(msg) ? msg : val_to_ptr(mod, msg);
            LLVMBuildCall2(mod->builder,
                LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0),
                rt_throw, (LLVMValueRef[]){msg_ptr}, 1, "");
            break;
        }
        case TOK_USE:     compile_use(mod); break;
        case TOK_READ:    compile_read_file(mod); break;
        case TOK_PUSH:
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN) {
                compile_assignment(mod);
            } else {
                compile_push(mod);
            }
            break;
        case TOK_POP:
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN) {
                compile_assignment(mod);
            } else {
                compile_pop(mod);
            }
            break;
        case TOK_WRITE:   compile_write_file(mod); break;
        case TOK_APPEND:
            compile_append_file(mod);
            break;
        case TOK_MODE: {
            lexer_next(mod->lex); // skip 'mode'
            Token *mt = lexer_next(mod->lex);
            if (mt->type == TOK_NATURAL) mod->mode = 1;
            else mod->mode = 0;
            break;
        }
        case TOK_OWN:     lexer_next(mod->lex); compile_assignment(mod); break;
        case TOK_SET:     lexer_next(mod->lex); compile_assignment(mod); break;
        case TOK_RETURN: {
            lexer_next(mod->lex);
            LLVMValueRef val = compile_expr(mod);
            // Infer return type=4 (object) when returning a class instance
            if (mod->last_expr_type == 4) {
                for (int fi = 0; fi < mod->func_count; fi++) {
                    if (mod->funcs[fi].func == mod->current_func &&
                        mod->funcs[fi].return_type == SEVEN_TYPE_DYNAMIC) {
                        mod->funcs[fi].return_type = 4;
                        break;
                    }
                }
            }
            LLVMBuildRet(mod->builder, val_to_i64(mod, val));
            break;
        }

        // #1,2: say → alias for show
        case TOK_SAY:     compile_show(mod); break;

        // #4: warn → show to stderr
        case TOK_WARN: {
            lexer_next(mod->lex);
            LLVMValueRef msg = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef msg_ptr = is_ptr_val(msg) ? msg : val_to_ptr(mod, msg);
            LLVMBuildCall2(mod->builder,
                LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0),
                rt_show_err, (LLVMValueRef[]){msg_ptr}, 1, "");
            break;
        }

        // #66: throw → alias for error
        case TOK_THROW: {
            lexer_next(mod->lex);
            LLVMValueRef msg = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef msg_ptr = is_ptr_val(msg) ? msg : val_to_ptr(mod, msg);
            LLVMBuildCall2(mod->builder,
                LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0),
                rt_throw, (LLVMValueRef[]){msg_ptr}, 1, "");
            break;
        }

        // #7: increase x by N
        case TOK_INCREASE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            lexer_expect(mod->lex, TOK_BY);
            LLVMValueRef amt = compile_expr(mod);
            LLVMValueRef cur = load_var(mod, v);
            LLVMValueRef res = LLVMBuildAdd(mod->builder, cur, val_to_i64(mod, amt), "inc");
            LLVMBuildStore(mod->builder, res, v->alloca);
            break;
        }

        // #8: decrease x by N
        case TOK_DECREASE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            lexer_expect(mod->lex, TOK_BY);
            LLVMValueRef amt = compile_expr(mod);
            LLVMValueRef cur = load_var(mod, v);
            LLVMValueRef res = LLVMBuildSub(mod->builder, cur, val_to_i64(mod, amt), "dec");
            LLVMBuildStore(mod->builder, res, v->alloca);
            break;
        }

        // #9: multiply x by N
        case TOK_MULTIPLY: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            lexer_expect(mod->lex, TOK_BY);
            LLVMValueRef amt = compile_expr(mod);
            LLVMValueRef cur = load_var(mod, v);
            LLVMValueRef res = LLVMBuildMul(mod->builder, cur, val_to_i64(mod, amt), "mpy");
            LLVMBuildStore(mod->builder, res, v->alloca);
            break;
        }

        // #10: divide x by N
        case TOK_DIVIDE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            lexer_expect(mod->lex, TOK_BY);
            LLVMValueRef amt = compile_expr(mod);
            LLVMValueRef cur = load_var(mod, v);
            LLVMValueRef res = LLVMBuildSDiv(mod->builder, cur, val_to_i64(mod, amt), "divv");
            LLVMBuildStore(mod->builder, res, v->alloca);
            break;
        }

        // #11: swap x and y
        case TOK_SWAP: {
            lexer_next(mod->lex);
            Token *a_tok = lexer_next(mod->lex);
            VarInfo *va = find_var(mod, a_tok->value);
            if (!va) { fprintf(stderr, "error: undefined '%s'\n", a_tok->value); break; }
            lexer_expect(mod->lex, TOK_AND);
            Token *b_tok = lexer_next(mod->lex);
            VarInfo *vb = find_var(mod, b_tok->value);
            if (!vb) { fprintf(stderr, "error: undefined '%s'\n", b_tok->value); break; }
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMValueRef tmp_a = LLVMBuildLoad2(mod->builder, i64, va->alloca, "swa");
            LLVMValueRef tmp_b = LLVMBuildLoad2(mod->builder, i64, vb->alloca, "swb");
            LLVMBuildStore(mod->builder, tmp_b, va->alloca);
            LLVMBuildStore(mod->builder, tmp_a, vb->alloca);
            break;
        }

        // #12: check if → alias for if
        case TOK_CHECK: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_IF) {
                lexer_next(mod->lex); // skip 'check'
                compile_if(mod);
            } else {
                compile_assignment(mod);
            }
            break;
        }

        // #15: otherwise → alias for else/elif (handled in compile_if)
        // #14: otherwise if → handled as elif in compile_if

        // #16: unless x is 0 → if not (x is 0)
        case TOK_UNLESS: {
            lexer_next(mod->lex);
            LLVMValueRef cond = compile_expr(mod);
            cond = val_to_i64(mod, cond);
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMValueRef zero = LLVMConstInt(i64, 0, 0);
            LLVMValueRef test = LLVMBuildICmp(mod->builder, LLVMIntEQ, cond, zero, "unless");
            LLVMValueRef cond_ext = LLVMBuildZExt(mod->builder, test, i64, "unless_ext");
            LLVMBasicBlockRef then_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "unless_then");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "unless_end");
            LLVMValueRef icmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond_ext, zero, "unless_cmp");
            LLVMBuildCondBr(mod->builder, icmp, then_bb, end_bb);
            LLVMPositionBuilderAtEnd(mod->builder, then_bb);
            skip_newlines(mod);
            while (lexer_peek(mod->lex)->type != TOK_END && lexer_peek(mod->lex)->type != TOK_EOF) {
                compile_statement(mod);
                skip_newlines(mod);
            }
            if (lexer_peek(mod->lex)->type == TOK_END) lexer_next(mod->lex);
            LLVMBuildBr(mod->builder, end_bb);
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        // #19: keep going while → alias for while
        case TOK_KEEP: {
            lexer_next(mod->lex); // skip 'keep'
            lexer_expect(mod->lex, TOK_GOING);
            // next should be 'while'
            compile_while(mod);
            break;
        }

        // #20: for each → alias for each
        case TOK_FOR: {
            lexer_next(mod->lex); // skip 'for'
            compile_each(mod);
            break;
        }

        // #21: count from A to B as i ... done
        case TOK_COUNT: {
            // Only natural if followed by 'from'; otherwise treat as ident
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type != TOK_FROM) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex); // skip 'count'
            lexer_expect(mod->lex, TOK_FROM);
            LLVMValueRef start_val = compile_expr(mod);
            lexer_expect(mod->lex, TOK_TO);
            LLVMValueRef end_val = compile_expr(mod);
            lexer_expect(mod->lex, TOK_AS);
            Token *ivar = lexer_next(mod->lex);
            VarInfo *vi = create_var(mod, ivar->value, 0);
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMBuildStore(mod->builder, val_to_i64(mod, start_val), vi->alloca);
            LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "cnt_cond");
            LLVMBasicBlockRef body_bb = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "cnt_body");
            LLVMBasicBlockRef step_bb = LLVMCreateBasicBlockInContext(mod->ctx, "cnt_step");
            LLVMBasicBlockRef end_bb = LLVMCreateBasicBlockInContext(mod->ctx, "cnt_end");
            if (mod->loop_depth < 64) {
                mod->loop_break[mod->loop_depth] = end_bb;
                mod->loop_cont[mod->loop_depth] = step_bb;
                mod->loop_depth++;
            }
            LLVMBuildBr(mod->builder, cond_bb);
            LLVMPositionBuilderAtEnd(mod->builder, cond_bb);
            LLVMValueRef cur = LLVMBuildLoad2(mod->builder, i64, vi->alloca, "ci");
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, cur, val_to_i64(mod, end_val), "ccmp");
            LLVMBuildCondBr(mod->builder, cmp, body_bb, end_bb);
            LLVMPositionBuilderAtEnd(mod->builder, body_bb);
            skip_newlines(mod);
            while (lexer_peek(mod->lex)->type != TOK_DONE && lexer_peek(mod->lex)->type != TOK_EOF) {
                compile_statement(mod);
                skip_newlines(mod);
            }
            if (lexer_peek(mod->lex)->type == TOK_DONE) lexer_next(mod->lex);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, step_bb);
            LLVMAppendExistingBasicBlock(mod->current_func, step_bb);
            LLVMPositionBuilderAtEnd(mod->builder, step_bb);
            LLVMValueRef inc = LLVMBuildAdd(mod->builder, LLVMBuildLoad2(mod->builder, i64, vi->alloca, "ci2"), LLVMConstInt(i64, 1, 0), "cinc");
            LLVMBuildStore(mod->builder, inc, vi->alloca);
            LLVMBuildBr(mod->builder, cond_bb);
            mod->loop_depth--;
            LLVMAppendExistingBasicBlock(mod->current_func, end_bb);
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        // #28: sort list (without parens)
        case TOK_SORT_KW:
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
            } else {
                lexer_next(mod->lex);
                Token *vt = lexer_next(mod->lex);
                VarInfo *v = find_var(mod, vt->value);
                if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
                LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_sort, (LLVMValueRef[]){arr}, 1, "");
            }
            break;

        // #29: reverse list (without parens)
        case TOK_REVERSE_KW:
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
            } else {
                lexer_next(mod->lex);
                Token *vt = lexer_next(mod->lex);
                VarInfo *v = find_var(mod, vt->value);
                if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
                LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_reverse, (LLVMValueRef[]){arr}, 1, "");
            }
            break;

        // #34: clear list
        case TOK_CLEAR: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_clear, (LLVMValueRef[]){arr}, 1, "");
            break;
        }

        // #35: shuffle list
        case TOK_SHUFFLE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            LLVMValueRef arr = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0), rt_arr_shuffle, (LLVMValueRef[]){arr}, 1, "");
            break;
        }

        // #36: put val into d at "key"
        case TOK_PUT: {
            lexer_next(mod->lex);
            LLVMValueRef val = compile_expr(mod);
            lexer_expect(mod->lex, TOK_INTO);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            lexer_expect(mod->lex, TOK_AT);
            LLVMValueRef key = compile_expr(mod);
            LLVMValueRef dict = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMValueRef key_ptr = is_ptr_val(key) ? key : val_to_ptr(mod, key);
            LLVMValueRef result = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, i64}, 3, 0),
                rt_dict_set, (LLVMValueRef[]){dict, key_ptr, val_to_i64(mod, val)}, 3, "dput");
            LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, result, i64, "dpi"), v->alloca);
            break;
        }

        // #42: uppercase s → s = s.upper()
        case TOK_UPPERCASE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            LLVMValueRef s = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_str_upper, (LLVMValueRef[]){s}, 1, "upr");
            LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, result, LLVMInt64TypeInContext(mod->ctx), "ui"), v->alloca);
            break;
        }

        // #43: lowercase s → s = s.lower()
        case TOK_LOWERCASE: {
            lexer_next(mod->lex);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            LLVMValueRef s = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_str_lower, (LLVMValueRef[]){s}, 1, "lwr");
            LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, result, LLVMInt64TypeInContext(mod->ctx), "li"), v->alloca);
            break;
        }

        // #46: replace "old" with "new" in s
        case TOK_REPLACE_KW:
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
            } else {
                lexer_next(mod->lex);
                LLVMValueRef old_s = compile_expr(mod);
                lexer_expect(mod->lex, TOK_WITH);
                LLVMValueRef new_s = compile_expr(mod);
                lexer_expect(mod->lex, TOK_IN);
                Token *vt = lexer_next(mod->lex);
                VarInfo *v = find_var(mod, vt->value);
                if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
                LLVMValueRef s = val_to_ptr(mod, load_var(mod, v));
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef old_p = is_ptr_val(old_s) ? old_s : val_to_ptr(mod, old_s);
                LLVMValueRef new_p = is_ptr_val(new_s) ? new_s : val_to_ptr(mod, new_s);
                LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt, pt}, 3, 0), rt_str_replace, (LLVMValueRef[]){s, old_p, new_p}, 3, "repl");
                LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, result, LLVMInt64TypeInContext(mod->ctx), "ri"), v->alloca);
            }
            break;

        // #47: split s by ","
        case TOK_SPLIT_KW:
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
            } else {
                lexer_next(mod->lex);
                Token *vt = lexer_next(mod->lex);
                VarInfo *v = find_var(mod, vt->value);
                if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
                lexer_expect(mod->lex, TOK_BY);
                LLVMValueRef delim = compile_expr(mod);
                LLVMValueRef s = val_to_ptr(mod, load_var(mod, v));
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef dp = is_ptr_val(delim) ? delim : val_to_ptr(mod, delim);
                LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt, pt}, 2, 0), rt_str_split, (LLVMValueRef[]){s, dp}, 2, "splt");
            }
            break;

        // #51: define funcname with a, b ... end → same as func
        case TOK_DEFINE:
            compile_func_def(mod);
            break;

        // #52: give back x → alias for return
        case TOK_GIVE: {
            lexer_next(mod->lex); // skip 'give'
            lexer_expect(mod->lex, TOK_BACK);
            LLVMValueRef val = compile_expr(mod);
            // Return type checking (Phase 2)
            FuncInfo *ret_fi = NULL;
            for (int ri = 0; ri < mod->func_count; ri++) {
                if (mod->funcs[ri].func == mod->current_func) {
                    ret_fi = &mod->funcs[ri]; break;
                }
            }
            if (ret_fi && ret_fi->return_type != SEVEN_TYPE_DYNAMIC &&
                mod->last_expr_type != SEVEN_TYPE_DYNAMIC &&
                ret_fi->return_type != mod->last_expr_type) {
                fprintf(stderr, "%s: type error: function '%s' should return %s, got %s\n",
                        mod->lex->filename, ret_fi->name,
                        seven_type_name(ret_fi->return_type),
                        seven_type_name(mod->last_expr_type));
                mod->has_error = 1;
            }
            // Infer return type=4 (object) when returning a class instance
            if (ret_fi && ret_fi->return_type == SEVEN_TYPE_DYNAMIC &&
                mod->last_expr_type == 4) {
                ret_fi->return_type = 4;
            }
            LLVMBuildRet(mod->builder, val_to_i64(mod, val));
            break;
        }

        // #53: call funcname with args → function call
        case TOK_CALL: {
            lexer_next(mod->lex); // skip 'call'
            Token *fn_tok = lexer_next(mod->lex);
            const char *fn_name = fn_tok->value;
            if (lexer_peek(mod->lex)->type == TOK_WITH) {
                lexer_next(mod->lex); // skip 'with'
            }
            if (has_user_func(mod, fn_name)) {
                compile_func_call(mod, fn_name);
            } else {
                compile_builtin_call(mod, fn_name);
            }
            break;
        }

        // #54: save data to file "path" — only if next is an expr followed by 'to'
        // If used as variable name, falls to ident handler
        case TOK_SAVE: {
            // Check if 'save' is being used as a variable (save = ...)
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_LBRACKET)) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex);
            LLVMValueRef data = compile_expr(mod);
            lexer_expect(mod->lex, TOK_TO);
            lexer_expect(mod->lex, TOK_FILE);
            LLVMValueRef path = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef pp = is_ptr_val(path) ? path : val_to_ptr(mod, path);
            LLVMValueRef dp = is_ptr_val(data) ? data : val_to_ptr(mod, data);
            LLVMBuildCall2(mod->builder, LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0), rt_file_write, (LLVMValueRef[]){pp, dp}, 2, "");
            break;
        }

        // #55: load "path" save to x
        case TOK_LOAD: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_LBRACKET)) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex);
            LLVMValueRef path = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef pp = is_ptr_val(path) ? path : val_to_ptr(mod, path);
            LLVMValueRef result = LLVMBuildCall2(mod->builder, LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0), rt_file_read, (LLVMValueRef[]){pp}, 1, "loadf");
            lexer_expect(mod->lex, TOK_SAVE);
            lexer_expect(mod->lex, TOK_TO);
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = create_var(mod, vt->value, 1);
            LLVMBuildStore(mod->builder, LLVMBuildPtrToInt(mod->builder, result, LLVMInt64TypeInContext(mod->ctx), "li"), v->alloca);
            break;
        }

        // #3: ask "prompt?" save to x
        case TOK_ASK: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex); // skip 'ask'
            int is_secret = 0;
            if (lexer_peek(mod->lex)->type == TOK_SECRET) {
                lexer_next(mod->lex); // skip 'secret'
                is_secret = 1;
            }
            LLVMValueRef prompt = compile_expr(mod);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef pp = is_ptr_val(prompt) ? prompt : val_to_ptr(mod, prompt);
            LLVMValueRef result = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0),
                rt_ask, (LLVMValueRef[]){pp}, 1, "askr");
            (void)is_secret;
            if (lexer_peek(mod->lex)->type == TOK_SAVE) {
                lexer_next(mod->lex); // skip 'save'
                lexer_expect(mod->lex, TOK_TO);
                Token *vt = lexer_next(mod->lex);
                VarInfo *v = create_var(mod, vt->value, 1);
                LLVMBuildStore(mod->builder,
                    LLVMBuildPtrToInt(mod->builder, result, LLVMInt64TypeInContext(mod->ctx), "p2i"),
                    v->alloca);
            }
            break;
        }

        // #22: break out
        case TOK_BREAKOUT: {
            lexer_next(mod->lex); // skip 'break'
            // optionally skip 'out' if present (but no token for 'out' — it'll be an ident)
            if (lexer_peek(mod->lex)->type == TOK_IDENT && strcmp(lexer_peek(mod->lex)->value, "out") == 0)
                lexer_next(mod->lex);
            if (mod->loop_depth > 0) {
                LLVMBuildBr(mod->builder, mod->loop_break[mod->loop_depth - 1]);
                LLVMBasicBlockRef dead = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "after_break");
                LLVMPositionBuilderAtEnd(mod->builder, dead);
            }
            break;
        }

        // #23: skip this
        case TOK_SKIP: {
            lexer_next(mod->lex); // skip 'skip'
            if (lexer_peek(mod->lex)->type == TOK_IDENT && strcmp(lexer_peek(mod->lex)->value, "this") == 0)
                lexer_next(mod->lex);
            if (mod->loop_depth > 0) {
                LLVMBuildBr(mod->builder, mod->loop_cont[mod->loop_depth - 1]);
                LLVMBasicBlockRef dead = LLVMAppendBasicBlockInContext(mod->ctx, mod->current_func, "after_skip");
                LLVMPositionBuilderAtEnd(mod->builder, dead);
            }
            break;
        }

        // #30: remove duplicates from list
        case TOK_DUPLICATES:
            compile_assignment(mod);
            break;

        // #31/#32: get first/last from list save to x  &  #37: get "key" from d save to x
        case TOK_GET: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex); // skip 'get'
            LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            if (lexer_peek(mod->lex)->type == TOK_FIRST) {
                // get first from list save to x
                lexer_next(mod->lex); // skip 'first'
                lexer_expect(mod->lex, TOK_FROM);
                Token *at = lexer_next(mod->lex);
                VarInfo *av = find_var(mod, at->value);
                if (!av) { report_error(mod, "undefined '%s'", at->value); break; }
                LLVMValueRef arr = val_to_ptr(mod, load_var(mod, av));
                LLVMValueRef elem = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0),
                    rt_arr_get, (LLVMValueRef[]){arr, LLVMConstInt(i64, 0, 0)}, 2, "first");
                if (lexer_peek(mod->lex)->type == TOK_SAVE) {
                    lexer_next(mod->lex); lexer_expect(mod->lex, TOK_TO);
                    Token *vt = lexer_next(mod->lex);
                    VarInfo *v = create_var(mod, vt->value, 0);
                    LLVMBuildStore(mod->builder, elem, v->alloca);
                }
            } else if (lexer_peek(mod->lex)->type == TOK_LAST) {
                // get last from list save to x
                lexer_next(mod->lex); // skip 'last'
                lexer_expect(mod->lex, TOK_FROM);
                Token *at = lexer_next(mod->lex);
                VarInfo *av = find_var(mod, at->value);
                if (!av) { report_error(mod, "undefined '%s'", at->value); break; }
                LLVMValueRef arr = val_to_ptr(mod, load_var(mod, av));
                LLVMValueRef alen = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(i64, (LLVMTypeRef[]){pt}, 1, 0),
                    rt_arr_len, (LLVMValueRef[]){arr}, 1, "alen");
                LLVMValueRef last_idx = LLVMBuildSub(mod->builder, alen, LLVMConstInt(i64, 1, 0), "li");
                LLVMValueRef elem = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(i64, (LLVMTypeRef[]){pt, i64}, 2, 0),
                    rt_arr_get, (LLVMValueRef[]){arr, last_idx}, 2, "last");
                if (lexer_peek(mod->lex)->type == TOK_SAVE) {
                    lexer_next(mod->lex); lexer_expect(mod->lex, TOK_TO);
                    Token *vt = lexer_next(mod->lex);
                    VarInfo *v = create_var(mod, vt->value, 0);
                    LLVMBuildStore(mod->builder, elem, v->alloca);
                }
            } else {
                // get "key" from d save to x
                LLVMValueRef key = compile_expr(mod);
                lexer_expect(mod->lex, TOK_FROM);
                Token *dt = lexer_next(mod->lex);
                VarInfo *dv = find_var(mod, dt->value);
                if (!dv) { report_error(mod, "undefined '%s'", dt->value); break; }
                LLVMValueRef dict = val_to_ptr(mod, load_var(mod, dv));
                LLVMValueRef kp = is_ptr_val(key) ? key : val_to_ptr(mod, key);
                LLVMValueRef val = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(i64, (LLVMTypeRef[]){pt, pt}, 2, 0),
                    rt_dict_get, (LLVMValueRef[]){dict, kp}, 2, "dget");
                if (lexer_peek(mod->lex)->type == TOK_SAVE) {
                    lexer_next(mod->lex); lexer_expect(mod->lex, TOK_TO);
                    Token *vt = lexer_next(mod->lex);
                    VarInfo *v = create_var(mod, vt->value, 0);
                    LLVMBuildStore(mod->builder, val, v->alloca);
                }
            }
            break;
        }

        // #44: trim s
        case TOK_TRIM_KW: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                (mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_ASSIGN ||
                 mod->lex->tokens[mod->lex->pos + 1].type == TOK_DOT)) {
                compile_assignment(mod);
                break;
            }
            lexer_next(mod->lex); // skip 'trim'
            Token *vt = lexer_next(mod->lex);
            VarInfo *v = find_var(mod, vt->value);
            if (!v) { report_error(mod, "undefined '%s'", vt->value); break; }
            LLVMValueRef s = val_to_ptr(mod, load_var(mod, v));
            LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
            LLVMValueRef trimmed = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, (LLVMTypeRef[]){pt}, 1, 0),
                rt_str_trim, (LLVMValueRef[]){s}, 1, "trimmed");
            LLVMBuildStore(mod->builder,
                LLVMBuildPtrToInt(mod->builder, trimmed, LLVMInt64TypeInContext(mod->ctx), "p2i"),
                v->alloca);
            break;
        }

        // #56: add data to file "path"
        case TOK_ADD: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_LPAREN) {
                compile_assignment(mod);
                break;
            }
            // Check for natural "add X to file Y" vs "add X to list"
            // Scan ahead for 'to' then 'file' pattern
            int is_file_add = 0;
            for (int sc = mod->lex->pos + 1; sc < mod->lex->count; sc++) {
                if (mod->lex->tokens[sc].type == TOK_TO &&
                    sc + 1 < mod->lex->count && mod->lex->tokens[sc+1].type == TOK_FILE) {
                    is_file_add = 1;
                    break;
                }
                if (mod->lex->tokens[sc].type == TOK_NEWLINE || mod->lex->tokens[sc].type == TOK_EOF)
                    break;
            }
            if (is_file_add) {
                lexer_next(mod->lex); // skip 'add'
                LLVMValueRef data = compile_expr(mod);
                lexer_expect(mod->lex, TOK_TO);
                lexer_expect(mod->lex, TOK_FILE);
                LLVMValueRef path = compile_expr(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef pp = is_ptr_val(path) ? path : val_to_ptr(mod, path);
                LLVMValueRef dp = is_ptr_val(data) ? data : val_to_ptr(mod, data);
                LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt, pt}, 2, 0),
                    rt_file_append, (LLVMValueRef[]){pp, dp}, 2, "");
            } else {
                compile_nat_add(mod);
            }
            break;
        }

        // #57: delete file "path"
        case TOK_DELETE: {
            if (mod->lex->pos + 1 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_FILE) {
                lexer_next(mod->lex); // skip 'delete'
                lexer_next(mod->lex); // skip 'file'
                LLVMValueRef path = compile_expr(mod);
                LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);
                LLVMValueRef pp = is_ptr_val(path) ? path : val_to_ptr(mod, path);
                LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMVoidTypeInContext(mod->ctx), (LLVMTypeRef[]){pt}, 1, 0),
                    rt_file_delete, (LLVMValueRef[]){pp}, 1, "");
            } else {
                compile_delete_file(mod);
            }
            break;
        }

        // #63: x remainder 2 (handled as infix in compile_comparison)
        // already added via compile_comparison

        // Type alias: type Name = BaseType
        case TOK_TYPE_KW: {
            if (mod->lex->pos + 2 < mod->lex->count &&
                mod->lex->tokens[mod->lex->pos + 1].type == TOK_IDENT &&
                mod->lex->tokens[mod->lex->pos + 2].type == TOK_ASSIGN) {
                lexer_next(mod->lex); // skip 'type'
                Token *name_tok = lexer_next(mod->lex); // get alias name
                lexer_next(mod->lex); // skip '='
                Token *base_tok = lexer_next(mod->lex); // get base type
                int code = -1;
                if (strcmp(base_tok->value, "int") == 0 || strcmp(base_tok->value, "integer") == 0) code = 0;
                else if (strcmp(base_tok->value, "str") == 0 || strcmp(base_tok->value, "string") == 0) code = 1;
                else if (strcmp(base_tok->value, "array") == 0 || strcmp(base_tok->value, "list") == 0) code = 2;
                else if (strcmp(base_tok->value, "dict") == 0 || strcmp(base_tok->value, "map") == 0) code = 3;
                else if (strcmp(base_tok->value, "object") == 0) code = 4;
                else if (strcmp(base_tok->value, "float") == 0 || strcmp(base_tok->value, "number") == 0) code = 5;
                else {
                    for (int i = 0; i < mod->type_alias_count; i++) {
                        if (strcmp(mod->type_aliases[i].name, base_tok->value) == 0) {
                            code = mod->type_aliases[i].type_code;
                            break;
                        }
                    }
                }
                if (code >= 0 && mod->type_alias_count < MAX_TYPE_ALIASES) {
                    mod->type_aliases[mod->type_alias_count].name = strdup(name_tok->value);
                    mod->type_aliases[mod->type_alias_count].type_code = code;
                    mod->type_alias_count++;
                }
                break;
            }
            compile_assignment(mod);
            break;
        }

        // Keyword tokens that can be builtin function calls or used as variable names
        case TOK_RANDOM:
        case TOK_EXISTS:
        case TOK_CONTAINS_KW:
        case TOK_HAS:
        case TOK_NUMBER_KW:
        case TOK_TEXT:
        case TOK_SECRET:
        case TOK_AT:
        case TOK_FROM:
        case TOK_TIMES:
        case TOK_FIRST:
        case TOK_LAST:
        case TOK_OF:
        case TOK_BY:
        case TOK_WITH:
        case TOK_INTO:
        case TOK_BETWEEN:
        case TOK_REMAINDER:
        case TOK_BACK:
        case TOK_GOING:
        case TOK_STARTS:
        case TOK_ENDS:
        case TOK_KEYS:
        case TOK_VALUES:
        case TOK_LENGTH:
        case TOK_RESULT:
        case TOK_NONE:
        case TOK_IDENT:   compile_assignment(mod); break;

        case TOK_INTERFACE: {
            lexer_next(mod->lex); // skip 'interface'
            Token *name_tok = lexer_next(mod->lex);
            if (mod->interface_count < MAX_INTERFACES) {
                InterfaceInfo *ii = &mod->interfaces[mod->interface_count];
                ii->name = strdup(name_tok->value);
                ii->method_count = 0;
                while (lexer_peek(mod->lex)->type != TOK_END &&
                       lexer_peek(mod->lex)->type != TOK_EOF) {
                    if (lexer_peek(mod->lex)->type == TOK_NEWLINE) {
                        lexer_next(mod->lex);
                        continue;
                    }
                    if (lexer_peek(mod->lex)->type == TOK_FUNC) {
                        lexer_next(mod->lex); // skip 'func'
                        Token *mt = lexer_next(mod->lex);
                        if (ii->method_count < MAX_IFACE_METHODS) {
                            ii->methods[ii->method_count++] = strdup(mt->value);
                        }
                        // skip to end of line
                        while (lexer_peek(mod->lex)->type != TOK_NEWLINE &&
                               lexer_peek(mod->lex)->type != TOK_EOF)
                            lexer_next(mod->lex);
                    } else {
                        lexer_next(mod->lex);
                    }
                }
                if (lexer_peek(mod->lex)->type == TOK_END) lexer_next(mod->lex);
                mod->interface_count++;
            }
            break;
        }
        case TOK_EOF:     break;
        default:
            fprintf(stderr, "%s:%d: warning: skipping token %s\n",
                    mod->lex->filename, t->line, token_type_name(t->type));
            lexer_next(mod->lex);
            break;
    }
}

// ---- Top-level compile ----
// Pre-declare all top-level functions so they can be called before their
// definition (enables mutually-recursive functions, e.g. recursive-descent
// parsers). Class-body methods are skipped (registered separately as
// ClassName__method during class compilation).
static void predeclare_functions(SevenModule *mod) {
    Lexer *lex = mod->lex;
    LLVMTypeRef i64 = LLVMInt64TypeInContext(mod->ctx);
    LLVMTypeRef pt = LLVMPointerTypeInContext(mod->ctx, 0);

    int depth = 0;
    int class_start_depth = -1; // -1 = not inside a class body

    for (int i = 0; i < lex->count; i++) {
        SevenTokenType tt = lex->tokens[i].type;

        if (tt == TOK_CLASS || tt == TOK_FUNC || tt == TOK_DEFINE || tt == TOK_IF ||
            tt == TOK_WHILE || tt == TOK_EACH || tt == TOK_REPEAT || tt == TOK_TRY ||
            tt == TOK_UNLESS || tt == TOK_CHECK || tt == TOK_MATCH || tt == TOK_STRUCT ||
            tt == TOK_ENUM) {

            if ((tt == TOK_FUNC || tt == TOK_DEFINE) && class_start_depth < 0) {
                // Top-level function — pre-declare it
                if (i + 1 < lex->count && lex->tokens[i + 1].value) {
                    const char *name = lex->tokens[i + 1].value;
                    int already = 0;
                    for (int f = 0; f < mod->func_count; f++)
                        if (strcmp(mod->funcs[f].name, name) == 0) { already = 1; break; }
                    if (!already && i + 2 < lex->count &&
                        (lex->tokens[i + 2].type == TOK_LPAREN || lex->tokens[i + 2].type == TOK_WITH)) {
                        int nat_p = (lex->tokens[i + 2].type == TOK_WITH);
                        int j = i + 3;
                        int param_count = 0, is_variadic = 0;
                        SevenTokenType end_tok = nat_p ? TOK_NEWLINE : TOK_RPAREN;
                        while (j < lex->count && lex->tokens[j].type != end_tok && lex->tokens[j].type != TOK_EOF) {
                            SevenTokenType pt2 = lex->tokens[j].type;
                            if (pt2 == TOK_MANY) { is_variadic = 1; j++; }
                            else if (pt2 == TOK_COMMA) { j++; }
                            else if (pt2 == TOK_COLON) { j += 2; } // skip : type
                            else if (pt2 == TOK_ASSIGN) {
                                j++;
                                while (j < lex->count && lex->tokens[j].type != TOK_COMMA &&
                                       lex->tokens[j].type != TOK_RPAREN) j++;
                            } else { param_count++; j++; }
                        }
                        int llvm_pc; LLVMTypeRef ptypes[32];
                        if (is_variadic) { llvm_pc = 1; ptypes[0] = pt; }
                        else { llvm_pc = param_count; for (int p = 0; p < param_count; p++) ptypes[p] = i64; }
                        LLVMValueRef func = LLVMAddFunction(mod->module, name,
                            LLVMFunctionType(i64, ptypes, llvm_pc, 0));
                        FuncInfo *fi = &mod->funcs[mod->func_count++];
                        fi->name = strdup(name);
                        fi->func = func;
                        fi->param_count = is_variadic ? -1 : param_count;
                        fi->default_start = -1;
                        fi->is_extern = 0;
                        fi->return_type = SEVEN_TYPE_DYNAMIC;
                        for (int pi = 0; pi < 16; pi++) fi->param_types[pi] = SEVEN_TYPE_DYNAMIC;
                    }
                }
            }

            if (tt == TOK_CLASS && class_start_depth < 0) class_start_depth = depth;
            depth++;
        } else if (tt == TOK_END || tt == TOK_DONE) {
            depth--;
            if (class_start_depth >= 0 && depth == class_start_depth) class_start_depth = -1;
        }
    }
}

int seven_codegen_compile(SevenModule *mod, Lexer *lex) {
    mod->lex = lex;

    // Create main function
    LLVMTypeRef main_type = LLVMFunctionType(
        LLVMInt32TypeInContext(mod->ctx), NULL, 0, 0);
    mod->current_func = LLVMAddFunction(mod->module, "main", main_type);

    LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(
        mod->ctx, mod->current_func, "entry");
    LLVMPositionBuilderAtEnd(mod->builder, entry);

    // Declare external functions (printf, exit, etc.)
    declare_externals(mod);

    // Pass 1: pre-declare top-level functions (enables forward references)
    predeclare_functions(mod);

    // Compile all statements
    skip_newlines(mod);
    while (lexer_peek(mod->lex)->type != TOK_EOF && mod->error_count < MAX_ERRORS) {
        mod->has_error = 0;
        compile_statement(mod);
        if (mod->has_error) skip_to_next_statement(mod);
        skip_newlines(mod);
    }

    if (mod->error_count > 0) {
        if (mod->error_count >= MAX_ERRORS)
            fprintf(stderr, "Too many errors, stopping.\n");
        fprintf(stderr, "%d error(s) found.\n", mod->error_count);
        return 0;
    }

    // Return 0 from main
    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder))) {
        LLVMBuildRet(mod->builder, LLVMConstInt(LLVMInt32TypeInContext(mod->ctx), 0, 0));
    }

    // Verify module
    char *error = NULL;
    if (LLVMVerifyModule(mod->module, LLVMReturnStatusAction, &error)) {
        fprintf(stderr, "LLVM verify error: %s\n", error);
        LLVMDisposeMessage(error);
        return 0;
    }
    LLVMDisposeMessage(error);

    return 1;
}

void seven_codegen_dump_ir(SevenModule *mod) {
    char *ir = LLVMPrintModuleToString(mod->module);
    printf("%s", ir);
    LLVMDisposeMessage(ir);
}

int seven_codegen_emit(SevenModule *mod, const char *output, int run_after) {
    // Initialize targets
    LLVMInitializeAllTargetInfos();
    LLVMInitializeAllTargets();
    LLVMInitializeAllTargetMCs();
    LLVMInitializeAllAsmParsers();
    LLVMInitializeAllAsmPrinters();

    const char *triple = mod->target_triple;
    if (!triple) triple = LLVMGetDefaultTargetTriple();

    LLVMSetTarget(mod->module, triple);

    char *error = NULL;
    LLVMTargetRef target;
    if (LLVMGetTargetFromTriple(triple, &target, &error)) {
        fprintf(stderr, "error: %s\n", error);
        LLVMDisposeMessage(error);
        return 0;
    }

    LLVMCodeGenOptLevel cg_level;
    switch (mod->opt_level) {
        case 0:  cg_level = LLVMCodeGenLevelNone; break;
        case 1:  cg_level = LLVMCodeGenLevelLess; break;
        case 2:  cg_level = LLVMCodeGenLevelDefault; break;
        default: cg_level = LLVMCodeGenLevelAggressive; break;
    }

    LLVMTargetMachineRef machine = LLVMCreateTargetMachine(
        target, triple, "generic", "",
        cg_level,
        LLVMRelocPIC,
        LLVMCodeModelDefault);

    // Run optimization passes
    if (mod->opt_level > 0) {
        char passes[32];
        snprintf(passes, sizeof(passes), "default<O%d>", mod->opt_level);
        LLVMPassBuilderOptionsRef opts = LLVMCreatePassBuilderOptions();
        LLVMErrorRef err = LLVMRunPasses(mod->module, passes, machine, opts);
        if (err) {
            char *msg = LLVMGetErrorMessage(err);
            fprintf(stderr, "warning: optimization failed: %s\n", msg);
            LLVMDisposeErrorMessage(msg);
        }
        LLVMDisposePassBuilderOptions(opts);
    }

    // Emit object file
    char obj_path[512];
    snprintf(obj_path, sizeof(obj_path), "%s.o", output);

    if (LLVMTargetMachineEmitToFile(machine, mod->module, (char *)obj_path,
                                     LLVMObjectFile, &error)) {
        fprintf(stderr, "error: %s\n", error);
        LLVMDisposeMessage(error);
        LLVMDisposeTargetMachine(machine);
        return 0;
    }

    int is_wasm = (strstr(triple, "wasm") != NULL);

    // WebAssembly target: different linking pipeline
    if (is_wasm) {
        // Compile wasm runtime
        char rt_src[512], rt_wasm_obj[512];
        char exe_dir_w[512] = "";
#ifdef _WIN32
        {
            char exe_path[512];
            DWORD elen = GetModuleFileNameA(NULL, exe_path, sizeof(exe_path));
            if (elen > 0) {
                strncpy(exe_dir_w, exe_path, sizeof(exe_dir_w) - 1);
                char *sep = strrchr(exe_dir_w, '\\');
                if (!sep) sep = strrchr(exe_dir_w, '/');
                if (sep) *(sep + 1) = '\0';
            }
        }
#else
        {
            ssize_t elen = readlink("/proc/self/exe", exe_dir_w, sizeof(exe_dir_w) - 1);
            if (elen > 0) {
                exe_dir_w[elen] = '\0';
                char *slash = strrchr(exe_dir_w, '/');
                if (slash) *(slash + 1) = '\0';
            }
        }
#endif
        // Find clang for wasm compilation
        const char *clang_w = NULL;
#ifdef _WIN32
        if (system("clang --version >NUL 2>&1") == 0) clang_w = "clang";
#else
        if (system("clang-21 --version >/dev/null 2>&1") == 0) clang_w = "clang-21";
        else if (system("clang --version >/dev/null 2>&1") == 0) clang_w = "clang";
#endif
        if (!clang_w) {
            fprintf(stderr, "error: clang not found\n");
            remove(obj_path);
            LLVMDisposeTargetMachine(machine);
            return 0;
        }

        // Find wasm runtime source next to our binary's source
        // Look for llvm_runtime_wasm.c relative to exe dir, then in src/
        snprintf(rt_src, sizeof(rt_src), "%s../src/llvm_runtime_wasm.c", exe_dir_w);
        FILE *tf = fopen(rt_src, "r");
        if (!tf) {
            snprintf(rt_src, sizeof(rt_src), "%sllvm_runtime_wasm.c", exe_dir_w);
            tf = fopen(rt_src, "r");
        }
        if (!tf) {
            snprintf(rt_src, sizeof(rt_src), "src/llvm_runtime_wasm.c");
            tf = fopen(rt_src, "r");
        }
        if (tf) fclose(tf);
        else {
            fprintf(stderr, "error: wasm runtime not found (llvm_runtime_wasm.c)\n");
            remove(obj_path);
            LLVMDisposeTargetMachine(machine);
            return 0;
        }

        snprintf(rt_wasm_obj, sizeof(rt_wasm_obj), "%s_rt.o", output);

        // Compile wasm runtime to .o
        char cmd_w[2048];
        snprintf(cmd_w, sizeof(cmd_w),
            "%s --target=wasm32-unknown-unknown -O2 -c \"%s\" -o \"%s\" -nostdlib -ffreestanding 2>&1",
            clang_w, rt_src, rt_wasm_obj);
        if (system(cmd_w) != 0) {
            fprintf(stderr, "error: wasm runtime compilation failed\n");
            remove(obj_path);
            LLVMDisposeTargetMachine(machine);
            return 0;
        }

        // Ensure output ends with .wasm
        char wasm_out[512];
        strncpy(wasm_out, output, sizeof(wasm_out) - 6);
        char *ext = strrchr(wasm_out, '.');
        if (!ext || strcmp(ext, ".wasm") != 0) {
            if (ext) *ext = '\0';
            strcat(wasm_out, ".wasm");
        }

        // Find wasm-ld
        const char *wasm_ld = NULL;
#ifdef _WIN32
        if (system("wasm-ld --version >NUL 2>&1") == 0) wasm_ld = "wasm-ld";
#else
        if (system("wasm-ld-21 --version >/dev/null 2>&1") == 0) wasm_ld = "wasm-ld-21";
        else if (system("wasm-ld --version >/dev/null 2>&1") == 0) wasm_ld = "wasm-ld";
#endif
        if (!wasm_ld) {
            fprintf(stderr, "error: wasm-ld not found. Install lld.\n");
            remove(obj_path);
            remove(rt_wasm_obj);
            LLVMDisposeTargetMachine(machine);
            return 0;
        }

        // Link with wasm-ld
        snprintf(cmd_w, sizeof(cmd_w),
            "%s --no-entry --export=main --export=__heap_base --export=__data_end "
            "--allow-undefined \"%s\" \"%s\" -o \"%s\" 2>&1",
            wasm_ld, obj_path, rt_wasm_obj, wasm_out);
        int wret = system(cmd_w);
        remove(obj_path);
        remove(rt_wasm_obj);

        if (wret != 0) {
            fprintf(stderr, "error: wasm linking failed\n");
            LLVMDisposeTargetMachine(machine);
            return 0;
        }

        // Generate HTML wrapper
        char html_out[512];
        strncpy(html_out, wasm_out, sizeof(html_out) - 1);
        ext = strrchr(html_out, '.');
        if (ext) *ext = '\0';
        strcat(html_out, ".html");

        // Get just the wasm filename for the HTML
        const char *wasm_name = strrchr(wasm_out, '/');
#ifdef _WIN32
        const char *wasm_name2 = strrchr(wasm_out, '\\');
        if (wasm_name2 && (!wasm_name || wasm_name2 > wasm_name)) wasm_name = wasm_name2;
#endif
        if (wasm_name) wasm_name++; else wasm_name = wasm_out;

        FILE *hf = fopen(html_out, "w");
        if (hf) {
            fprintf(hf,
                "<!DOCTYPE html>\n"
                "<html><head><meta charset=\"utf-8\"><title>SEVEN — %s</title>\n"
                "<style>\n"
                "body{background:#0d1117;color:#c9d1d9;font-family:'JetBrains Mono',monospace;padding:2rem}\n"
                "#output{white-space:pre-wrap;font-size:14px;line-height:1.6}\n"
                "h3{color:#58a6ff;margin-bottom:1rem}\n"
                "</style></head><body>\n"
                "<h3>SEVEN Program Output</h3>\n"
                "<div id=\"output\"></div>\n"
                "<script>\n"
                "const out = document.getElementById('output');\n"
                "const decoder = new TextDecoder();\n"
                "let memory;\n"
                "const importObject = { env: {\n"
                "  js_print_int(val) { out.textContent += val + '\\n'; },\n"
                "  js_print_str(ptr, len) {\n"
                "    const bytes = new Uint8Array(memory.buffer, ptr, len);\n"
                "    out.textContent += decoder.decode(bytes);\n"
                "  },\n"
                "  js_print_nl() { out.textContent += '\\n'; }\n"
                "}};\n"
                "fetch('%s').then(r => r.arrayBuffer()).then(bytes =>\n"
                "  WebAssembly.instantiate(bytes, importObject)\n"
                ").then(({instance}) => {\n"
                "  memory = instance.exports.memory;\n"
                "  instance.exports.main();\n"
                "}).catch(e => { out.textContent = 'Error: ' + e; });\n"
                "</script></body></html>\n",
                wasm_name, wasm_name);
            fclose(hf);
        }

        fprintf(stderr, "Compiled: %s\n", wasm_out);
        if (hf) fprintf(stderr, "  HTML:   %s\n", html_out);

        if (run_after) {
            fprintf(stderr, "  Open %s in a browser to run.\n", html_out);
            // Could auto-open browser here, but keep it simple
        }

        LLVMDisposeTargetMachine(machine);
        return 1;
    }

    // Find runtime object next to our executable
    char exe_dir[512] = "";
#ifdef _WIN32
    {
        char exe_path[512];
        DWORD elen = GetModuleFileNameA(NULL, exe_path, sizeof(exe_path));
        if (elen > 0) {
            strncpy(exe_dir, exe_path, sizeof(exe_dir) - 1);
            char *sep = strrchr(exe_dir, '\\');
            if (!sep) sep = strrchr(exe_dir, '/');
            if (sep) *(sep + 1) = '\0';
        }
    }
#else
    {
        ssize_t elen = readlink("/proc/self/exe", exe_dir, sizeof(exe_dir) - 1);
        if (elen > 0) {
            exe_dir[elen] = '\0';
            char *slash = strrchr(exe_dir, '/');
            if (slash) *(slash + 1) = '\0';
        }
    }
#endif

    char rt_obj[512];
#ifdef _WIN32
    snprintf(rt_obj, sizeof(rt_obj), "%sseven_runtime_win.o", exe_dir);
#else
    snprintf(rt_obj, sizeof(rt_obj), "%sseven_runtime.o", exe_dir);
#endif

    // Detect clang binary
    const char *clang_bin = NULL;
#ifdef _WIN32
    if (system("clang --version >NUL 2>&1") == 0)
        clang_bin = "clang";
#else
    if (system("clang-21 --version >/dev/null 2>&1") == 0)
        clang_bin = "clang-21";
    else if (system("clang --version >/dev/null 2>&1") == 0)
        clang_bin = "clang";
#endif

    if (!clang_bin) {
        fprintf(stderr, "error: clang not found. Install LLVM/Clang.\n");
        remove(obj_path);
        LLVMDisposeTargetMachine(machine);
        return 0;
    }

    // Link: clang user.o runtime.o -o output -lm
    char cmd[4096];
#ifdef _WIN32
    {
        // Find MSVC and Windows SDK lib paths for the linker
        char msvc_lib[512] = "";
        char ucrt_lib[512] = "";
        char um_lib[512] = "";

        // Try to find VS install via vswhere
        FILE *vsp = _popen("\"C:\\Program Files (x86)\\Microsoft Visual Studio\\Installer\\vswhere.exe\" -latest -property installationPath 2>NUL", "r");
        char vs_path[512] = "";
        if (vsp) {
            if (fgets(vs_path, sizeof(vs_path), vsp)) {
                // Strip newline
                char *nl = strchr(vs_path, '\r');
                if (nl) *nl = '\0';
                nl = strchr(vs_path, '\n');
                if (nl) *nl = '\0';
            }
            _pclose(vsp);
        }

        // Find MSVC tools version
        if (vs_path[0]) {
            char search_path[512];
            snprintf(search_path, sizeof(search_path), "dir /b \"%s\\VC\\Tools\\MSVC\" 2>NUL", vs_path);
            FILE *dp = _popen(search_path, "r");
            char msvc_ver[64] = "";
            if (dp) {
                char line[64];
                while (fgets(line, sizeof(line), dp)) {
                    char *nl2 = strchr(line, '\r');
                    if (nl2) *nl2 = '\0';
                    nl2 = strchr(line, '\n');
                    if (nl2) *nl2 = '\0';
                    if (line[0]) strncpy(msvc_ver, line, sizeof(msvc_ver) - 1);
                }
                _pclose(dp);
            }
            if (msvc_ver[0])
                snprintf(msvc_lib, sizeof(msvc_lib), "%s\\VC\\Tools\\MSVC\\%s\\lib\\x64", vs_path, msvc_ver);
        }

        // Find Windows SDK version
        FILE *sdkp = _popen("dir /b \"C:\\Program Files (x86)\\Windows Kits\\10\\Lib\" 2>NUL", "r");
        char sdk_ver[64] = "";
        if (sdkp) {
            char line[64];
            while (fgets(line, sizeof(line), sdkp)) {
                char *nl3 = strchr(line, '\r');
                if (nl3) *nl3 = '\0';
                nl3 = strchr(line, '\n');
                if (nl3) *nl3 = '\0';
                if (line[0] == '1' && line[1] == '0')
                    strncpy(sdk_ver, line, sizeof(sdk_ver) - 1);
            }
            _pclose(sdkp);
        }
        if (sdk_ver[0]) {
            snprintf(ucrt_lib, sizeof(ucrt_lib), "C:\\Program Files (x86)\\Windows Kits\\10\\Lib\\%s\\ucrt\\x64", sdk_ver);
            snprintf(um_lib, sizeof(um_lib), "C:\\Program Files (x86)\\Windows Kits\\10\\Lib\\%s\\um\\x64", sdk_ver);
        }

        // Build link command with library paths
        int off = snprintf(cmd, sizeof(cmd), "%s \"%s\" \"%s\" -o \"%s\"",
                           clang_bin, obj_path, rt_obj, output);
        if (msvc_lib[0])
            off += snprintf(cmd + off, sizeof(cmd) - off, " -L\"%s\"", msvc_lib);
        if (ucrt_lib[0])
            off += snprintf(cmd + off, sizeof(cmd) - off, " -L\"%s\"", ucrt_lib);
        if (um_lib[0])
            off += snprintf(cmd + off, sizeof(cmd) - off, " -L\"%s\"", um_lib);
        off += snprintf(cmd + off, sizeof(cmd) - off, " -lwininet");
        snprintf(cmd + off, sizeof(cmd) - off, " 2>&1");
    }
#else
    snprintf(cmd, sizeof(cmd), "%s \"%s\" \"%s\" -o \"%s\" -lm 2>&1",
             clang_bin, obj_path, rt_obj, output);
#endif
    int ret = system(cmd);

    remove(obj_path);

    if (ret != 0) {
        fprintf(stderr, "error: linking failed\n");
        LLVMDisposeTargetMachine(machine);
        return 0;
    }

    if (!strstr(output, "seven_repl"))
        fprintf(stderr, "Compiled: %s\n", output);

    // Run if requested
    if (run_after) {
        char run_cmd[1024];
#ifdef _WIN32
        {
            char abs_path[512];
            if (GetFullPathNameA(output, sizeof(abs_path), abs_path, NULL) > 0) {
                for (char *p = abs_path; *p; p++) if (*p == '/') *p = '\\';
                snprintf(run_cmd, sizeof(run_cmd), "\"%s\"", abs_path);
            } else {
                snprintf(run_cmd, sizeof(run_cmd), "\"%s\"", output);
            }
        }
#else
        snprintf(run_cmd, sizeof(run_cmd), "\"./%s\"", output);
#endif
        ret = system(run_cmd);
        remove(output);
#ifdef _WIN32
        // Also clean up .pdb on Windows
        char pdb_path[512];
        snprintf(pdb_path, sizeof(pdb_path), "%s", output);
        char *dot = strrchr(pdb_path, '.');
        if (dot) strcpy(dot, ".pdb");
        else strcat(pdb_path, ".pdb");
        remove(pdb_path);
#endif
        LLVMDisposeTargetMachine(machine);
        return (ret == 0);
    }

    LLVMDisposeTargetMachine(machine);
    return 1;
}

void seven_codegen_free(SevenModule *mod) {
    LLVMDisposeBuilder(mod->builder);
    LLVMDisposeModule(mod->module);
    LLVMContextDispose(mod->ctx);

    for (int i = 0; i < mod->var_count; i++)
        free(mod->vars[i].name);
    for (int i = 0; i < mod->func_count; i++)
        free(mod->funcs[i].name);
    for (int i = 0; i < mod->type_alias_count; i++)
        free(mod->type_aliases[i].name);
    for (int i = 0; i < mod->interface_count; i++) {
        free(mod->interfaces[i].name);
        for (int j = 0; j < mod->interfaces[i].method_count; j++)
            free(mod->interfaces[i].methods[j]);
    }
}
