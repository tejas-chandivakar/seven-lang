// ============================================================
// SEVEN Language — AST Code Generator
// Walks the AST and emits LLVM IR
// Phase 19: Multi-pass compilation pipeline
// ============================================================

#include "llvm_ast.h"
#include "llvm_codegen.h"
#include <llvm-c/Core.h>
#include <llvm-c/Analysis.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- Forward declarations ----
static LLVMValueRef ast_compile_expr(SevenModule *mod, ASTNode *node);
static void ast_compile_stmt(SevenModule *mod, ASTNode *node);
static void ast_compile_block(SevenModule *mod, ASTNode *node);
static int lambda_counter = 0;

static LLVMValueRef val_to_ptr(SevenModule *mod, LLVMValueRef v) {
    return LLVMBuildIntToPtr(mod->builder, v, LLVMPointerType(LLVMInt8Type(), 0), "vp");
}
static LLVMValueRef ptr_to_val(SevenModule *mod, LLVMValueRef p) {
    return LLVMBuildPtrToInt(mod->builder, p, LLVMInt64Type(), "pv");
}

static LLVMValueRef call_rt1(SevenModule *mod, const char *name, LLVMValueRef a, LLVMTypeRef at, LLVMTypeRef rt, const char *label) {
    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, name);
    if (!fn) return LLVMConstInt(LLVMInt64Type(), 0, 0);
    LLVMTypeRef ft = LLVMFunctionType(rt, &at, 1, 0);
    return LLVMBuildCall2(mod->builder, ft, fn, &a, 1, label);
}
static LLVMValueRef call_rt2(SevenModule *mod, const char *name, LLVMValueRef a, LLVMValueRef b,
                             LLVMTypeRef at, LLVMTypeRef bt, LLVMTypeRef rt, const char *label) {
    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, name);
    if (!fn) return LLVMConstInt(LLVMInt64Type(), 0, 0);
    LLVMTypeRef pts[] = {at, bt};
    LLVMValueRef args[] = {a, b};
    LLVMTypeRef ft = LLVMFunctionType(rt, pts, 2, 0);
    return LLVMBuildCall2(mod->builder, ft, fn, args, 2, label);
}

// ---- Expression compilation ----

static LLVMValueRef ast_compile_expr(SevenModule *mod, ASTNode *node) {
    if (!node) return LLVMConstInt(LLVMInt64Type(), 0, 0);

    switch (node->type) {
        case NODE_INT_LIT:
            return LLVMConstInt(LLVMInt64Type(), (uint64_t)node->int_val, 1);

        case NODE_FLOAT_LIT: {
            union { double d; int64_t i; } u;
            u.d = node->float_val;
            return LLVMConstInt(LLVMInt64Type(), (uint64_t)u.i, 0);
        }

        case NODE_STRING_LIT: {
            const char *sv = node->str_val;
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
            LLVMTypeRef i64 = LLVMInt64Type();

            // String interpolation: "hello {name} world"
            if (strchr(sv, '{') != NULL) {
                LLVMValueRef concat_fn = LLVMGetNamedFunction(mod->module, "seven_str_concat");
                LLVMValueRef val_to_str = LLVMGetNamedFunction(mod->module, "seven_val_to_str");
                LLVMValueRef result = NULL;
                const char *p = sv;
                while (*p) {
                    if (*p == '{') {
                        const char *start = p + 1;
                        const char *end = strchr(start, '}');
                        if (!end) break;
                        char varname[256];
                        int vlen = (int)(end - start);
                        if (vlen >= 255) vlen = 255;
                        memcpy(varname, start, vlen);
                        varname[vlen] = '\0';
                        // Look up variable
                        LLVMValueRef val = NULL;
                        for (int vi = mod->var_count - 1; vi >= 0; vi--) {
                            if (strcmp(mod->vars[vi].name, varname) == 0) {
                                val = LLVMBuildLoad2(mod->builder, i64, mod->vars[vi].alloca, varname);
                                break;
                            }
                        }
                        if (!val) val = LLVMConstInt(i64, 0, 0);
                        // Convert to string pointer
                        LLVMValueRef str_ptr;
                        if (val_to_str) {
                            LLVMTypeRef ft = LLVMFunctionType(pt, &i64, 1, 0);
                            str_ptr = LLVMBuildCall2(mod->builder, ft, val_to_str, &val, 1, "vts");
                        } else {
                            str_ptr = val_to_ptr(mod, val);
                        }
                        if (result && concat_fn) {
                            LLVMTypeRef pts[] = {pt, pt};
                            LLVMValueRef as[] = {result, str_ptr};
                            LLVMTypeRef ft = LLVMFunctionType(pt, pts, 2, 0);
                            result = LLVMBuildCall2(mod->builder, ft, concat_fn, as, 2, "cat");
                        } else {
                            result = str_ptr;
                        }
                        p = end + 1;
                    } else {
                        const char *seg_start = p;
                        while (*p && *p != '{') p++;
                        char seg[4096];
                        int slen = (int)(p - seg_start);
                        if (slen >= 4095) slen = 4095;
                        memcpy(seg, seg_start, slen);
                        seg[slen] = '\0';
                        LLVMValueRef seg_ptr = LLVMBuildGlobalStringPtr(mod->builder, seg, "seg");
                        LLVMValueRef arena_fn = LLVMGetNamedFunction(mod->module, "seven_arena_strdup");
                        if (arena_fn) {
                            LLVMTypeRef ft = LLVMFunctionType(pt, &pt, 1, 0);
                            seg_ptr = LLVMBuildCall2(mod->builder, ft, arena_fn, &seg_ptr, 1, "aseg");
                        }
                        if (result && concat_fn) {
                            LLVMTypeRef pts[] = {pt, pt};
                            LLVMValueRef as[] = {result, seg_ptr};
                            LLVMTypeRef ft = LLVMFunctionType(pt, pts, 2, 0);
                            result = LLVMBuildCall2(mod->builder, ft, concat_fn, as, 2, "cat");
                        } else {
                            result = seg_ptr;
                        }
                    }
                }
                if (!result) result = LLVMBuildGlobalStringPtr(mod->builder, "", "empty");
                return LLVMBuildPtrToInt(mod->builder, result, i64, "interp_i");
            }

            // Regular string (no interpolation)
            LLVMValueRef str = LLVMBuildGlobalStringPtr(mod->builder, sv, "str");
            LLVMValueRef arena_fn = LLVMGetNamedFunction(mod->module, "seven_arena_strdup");
            if (arena_fn) {
                LLVMValueRef args[] = { str };
                LLVMValueRef dup = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(pt, &pt, 1, 0),
                    arena_fn, args, 1, "arena_str");
                return LLVMBuildPtrToInt(mod->builder, dup, i64, "str_i");
            }
            return LLVMBuildPtrToInt(mod->builder, str, i64, "str_i");
        }

        case NODE_BOOL_LIT:
            return LLVMConstInt(LLVMInt64Type(), node->bool_val ? 1 : 0, 0);

        case NODE_NONE_LIT: {
            LLVMValueRef none_fn = LLVMGetNamedFunction(mod->module, "seven_none");
            if (none_fn) {
                return LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMInt64Type(), NULL, 0, 0),
                    none_fn, NULL, 0, "none_val");
            }
            return LLVMConstInt(LLVMInt64Type(), 0x7DEADBEEFCAFE00LL, 0);
        }

        case NODE_IDENT: {
            for (int i = mod->var_count - 1; i >= 0; i--) {
                if (strcmp(mod->vars[i].name, node->str_val) == 0) {
                    return LLVMBuildLoad2(mod->builder, LLVMInt64Type(),
                        mod->vars[i].alloca, node->str_val);
                }
            }
            fprintf(stderr, "ast_codegen: undefined variable '%s' at line %d\n",
                node->str_val, node->line);
            return LLVMConstInt(LLVMInt64Type(), 0, 0);
        }

        case NODE_BINARY: {
            LLVMValueRef left = ast_compile_expr(mod, node->binary.left);
            LLVMValueRef right = ast_compile_expr(mod, node->binary.right);
            switch (node->binary.op) {
                case OP_ADD: return call_rt2(mod, "seven_smart_add", left, right,
                    LLVMInt64Type(), LLVMInt64Type(), LLVMInt64Type(), "add");
                case OP_SUB: return LLVMBuildSub(mod->builder, left, right, "sub");
                case OP_MUL: return LLVMBuildMul(mod->builder, left, right, "mul");
                case OP_DIV: return LLVMBuildSDiv(mod->builder, left, right, "div");
                case OP_MOD: return LLVMBuildSRem(mod->builder, left, right, "mod");
                case OP_EQ:  return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntEQ, left, right, "eq"),
                    LLVMInt64Type(), "eq_ext");
                case OP_NEQ: return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntNE, left, right, "neq"),
                    LLVMInt64Type(), "neq_ext");
                case OP_LT:  return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntSLT, left, right, "lt"),
                    LLVMInt64Type(), "lt_ext");
                case OP_GT:  return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntSGT, left, right, "gt"),
                    LLVMInt64Type(), "gt_ext");
                case OP_LTE: return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntSLE, left, right, "lte"),
                    LLVMInt64Type(), "lte_ext");
                case OP_GTE: return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntSGE, left, right, "gte"),
                    LLVMInt64Type(), "gte_ext");
                case OP_AND: return LLVMBuildAnd(mod->builder, left, right, "and");
                case OP_OR:  return LLVMBuildOr(mod->builder, left, right, "or");
                case OP_IS:  return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntEQ, left, right, "is"),
                    LLVMInt64Type(), "is_ext");
                case OP_ISNT: return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntNE, left, right, "isnt"),
                    LLVMInt64Type(), "isnt_ext");
                case OP_BAND: return LLVMBuildAnd(mod->builder, left, right, "band");
                case OP_BOR:  return LLVMBuildOr(mod->builder, left, right, "bor");
                case OP_BXOR: return LLVMBuildXor(mod->builder, left, right, "bxor");
                case OP_SHL:  return LLVMBuildShl(mod->builder, left, right, "shl");
                case OP_SHR:  return LLVMBuildAShr(mod->builder, left, right, "shr");
                case OP_POWER: return call_rt2(mod, "seven_pow", left, right,
                    LLVMInt64Type(), LLVMInt64Type(), LLVMInt64Type(), "pow");
                case OP_CONCAT: {
                    LLVMValueRef lp = val_to_ptr(mod, left);
                    LLVMValueRef rp = val_to_ptr(mod, right);
                    LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                    LLVMValueRef res = call_rt2(mod, "seven_str_concat", lp, rp, pt, pt, pt, "cat");
                    return ptr_to_val(mod, res);
                }
                case OP_IN: {
                    LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                    LLVMValueRef rp = val_to_ptr(mod, right);
                    return call_rt2(mod, "seven_arr_contains", rp, left, pt, LLVMInt64Type(), LLVMInt64Type(), "in_r");
                }
                default: return left;
            }
        }

        case NODE_UNARY: {
            LLVMValueRef operand = ast_compile_expr(mod, node->unary.operand);
            switch (node->unary.op) {
                case UNOP_NEG: return LLVMBuildNeg(mod->builder, operand, "neg");
                case UNOP_NOT: return LLVMBuildZExt(mod->builder,
                    LLVMBuildICmp(mod->builder, LLVMIntEQ, operand,
                        LLVMConstInt(LLVMInt64Type(), 0, 0), "not_cmp"),
                    LLVMInt64Type(), "not_ext");
                case UNOP_BNOT: return LLVMBuildNot(mod->builder, operand, "bnot");
            }
            return operand;
        }

        case NODE_CALL: {
            // Method call with receiver: obj.method(args)
            if (node->call.receiver) {
                LLVMValueRef recv = ast_compile_expr(mod, node->call.receiver);
                LLVMValueRef recv_ptr = val_to_ptr(mod, recv);
                LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                LLVMTypeRef i64 = LLVMInt64Type();
                const char *mname = node->call.func_name;

                // Dispatch common methods to runtime
                if (strcmp(mname, "len") == 0) {
                    return call_rt1(mod, "seven_val_len", recv, i64, i64, "len");
                } else if (strcmp(mname, "push") == 0 && node->call.arg_count >= 1) {
                    LLVMValueRef val = ast_compile_expr(mod, node->call.args[0]);
                    LLVMTypeRef pts[] = {pt, i64};
                    LLVMValueRef as[] = {recv_ptr, val};
                    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, "seven_arr_push");
                    if (fn) {
                        LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pts, 2, 0);
                        LLVMBuildCall2(mod->builder, ft, fn, as, 2, "");
                    }
                    return recv;
                } else if (strcmp(mname, "pop") == 0) {
                    return call_rt1(mod, "seven_arr_pop", recv_ptr, pt, i64, "pop");
                } else if (strcmp(mname, "sort") == 0) {
                    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, "seven_arr_sort");
                    if (fn) {
                        LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), &pt, 1, 0);
                        LLVMBuildCall2(mod->builder, ft, fn, &recv_ptr, 1, "");
                    }
                    return recv;
                } else if (strcmp(mname, "reverse") == 0) {
                    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, "seven_arr_reverse");
                    if (fn) {
                        LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), &pt, 1, 0);
                        LLVMBuildCall2(mod->builder, ft, fn, &recv_ptr, 1, "");
                    }
                    return recv;
                } else if (strcmp(mname, "join") == 0) {
                    LLVMValueRef sep = node->call.arg_count >= 1 ?
                        ast_compile_expr(mod, node->call.args[0]) :
                        ptr_to_val(mod, LLVMBuildGlobalStringPtr(mod->builder, ",", "sep"));
                    LLVMValueRef sep_ptr = val_to_ptr(mod, sep);
                    LLVMValueRef res = call_rt2(mod, "seven_arr_join", recv_ptr, sep_ptr, pt, pt, pt, "join");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "upper") == 0) {
                    LLVMValueRef res = call_rt1(mod, "seven_str_upper", recv_ptr, pt, pt, "upper");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "lower") == 0) {
                    LLVMValueRef res = call_rt1(mod, "seven_str_lower", recv_ptr, pt, pt, "lower");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "trim") == 0) {
                    LLVMValueRef res = call_rt1(mod, "seven_str_trim", recv_ptr, pt, pt, "trim");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "contains") == 0 && node->call.arg_count >= 1) {
                    LLVMValueRef arg = ast_compile_expr(mod, node->call.args[0]);
                    LLVMValueRef ap = val_to_ptr(mod, arg);
                    return call_rt2(mod, "seven_str_contains", recv_ptr, ap, pt, pt, i64, "contains");
                } else if (strcmp(mname, "replace") == 0 && node->call.arg_count >= 2) {
                    LLVMValueRef a1 = val_to_ptr(mod, ast_compile_expr(mod, node->call.args[0]));
                    LLVMValueRef a2 = val_to_ptr(mod, ast_compile_expr(mod, node->call.args[1]));
                    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, "seven_str_replace");
                    if (fn) {
                        LLVMTypeRef pts3[] = {pt, pt, pt};
                        LLVMValueRef as3[] = {recv_ptr, a1, a2};
                        LLVMTypeRef ft = LLVMFunctionType(pt, pts3, 3, 0);
                        return ptr_to_val(mod, LLVMBuildCall2(mod->builder, ft, fn, as3, 3, "repl"));
                    }
                    return recv;
                } else if (strcmp(mname, "split") == 0 && node->call.arg_count >= 1) {
                    LLVMValueRef delim = val_to_ptr(mod, ast_compile_expr(mod, node->call.args[0]));
                    LLVMValueRef res = call_rt2(mod, "seven_str_split", recv_ptr, delim, pt, pt, pt, "split");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "keys") == 0) {
                    LLVMValueRef res = call_rt1(mod, "seven_dict_keys", recv_ptr, pt, pt, "keys");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "values") == 0) {
                    LLVMValueRef res = call_rt1(mod, "seven_dict_values", recv_ptr, pt, pt, "values");
                    return ptr_to_val(mod, res);
                } else if (strcmp(mname, "has") == 0 && node->call.arg_count >= 1) {
                    LLVMValueRef key = val_to_ptr(mod, ast_compile_expr(mod, node->call.args[0]));
                    return call_rt2(mod, "seven_dict_has", recv_ptr, key, pt, pt, i64, "has");
                } else if (strcmp(mname, "get") == 0 && node->call.arg_count >= 1) {
                    LLVMValueRef key = val_to_ptr(mod, ast_compile_expr(mod, node->call.args[0]));
                    return call_rt2(mod, "seven_dict_get", recv_ptr, key, pt, pt, i64, "dget");
                } else {
                    // Generic: try seven_<type>_<method> with receiver as first arg
                    char buf[256];
                    snprintf(buf, sizeof(buf), "seven_str_%s", mname);
                    LLVMValueRef fn = LLVMGetNamedFunction(mod->module, buf);
                    if (!fn) { snprintf(buf, sizeof(buf), "seven_arr_%s", mname); fn = LLVMGetNamedFunction(mod->module, buf); }
                    if (!fn) { snprintf(buf, sizeof(buf), "seven_dict_%s", mname); fn = LLVMGetNamedFunction(mod->module, buf); }
                    if (fn) {
                        int argc = node->call.arg_count + 1;
                        LLVMValueRef args[AST_MAX_CHILDREN];
                        LLVMTypeRef ptypes[AST_MAX_CHILDREN];
                        args[0] = recv_ptr; ptypes[0] = pt;
                        for (int i = 0; i < node->call.arg_count; i++) {
                            args[i+1] = ast_compile_expr(mod, node->call.args[i]);
                            ptypes[i+1] = LLVMInt64Type();
                        }
                        LLVMTypeRef ft = LLVMFunctionType(i64, ptypes, argc, 0);
                        return LLVMBuildCall2(mod->builder, ft, fn, args, argc, "mcall");
                    }
                    fprintf(stderr, "ast_codegen: unknown method '%s' at line %d\n",
                        mname, node->line);
                    return LLVMConstInt(LLVMInt64Type(), 0, 0);
                }
            }

            // Regular function call
            LLVMValueRef fn = LLVMGetNamedFunction(mod->module, node->call.func_name);
            if (!fn) {
                char buf[256];
                snprintf(buf, sizeof(buf), "seven_%s", node->call.func_name);
                fn = LLVMGetNamedFunction(mod->module, buf);
            }
            if (!fn) {
                for (int i = 0; i < mod->func_count; i++) {
                    if (strcmp(mod->funcs[i].name, node->call.func_name) == 0) {
                        fn = mod->funcs[i].func;
                        break;
                    }
                }
            }
            if (!fn) {
                // Try as variable holding a function pointer (lambda)
                for (int i = mod->var_count - 1; i >= 0; i--) {
                    if (strcmp(mod->vars[i].name, node->call.func_name) == 0) {
                        LLVMValueRef fptr_int = LLVMBuildLoad2(mod->builder, LLVMInt64Type(),
                            mod->vars[i].alloca, "fptr_i");
                        int argc = node->call.arg_count;
                        LLVMValueRef args[AST_MAX_CHILDREN];
                        LLVMTypeRef param_types[AST_MAX_CHILDREN];
                        for (int j = 0; j < argc; j++) {
                            args[j] = ast_compile_expr(mod, node->call.args[j]);
                            param_types[j] = LLVMInt64Type();
                        }
                        LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), param_types, argc, 0);
                        LLVMTypeRef fpt = LLVMPointerType(ft, 0);
                        LLVMValueRef fptr = LLVMBuildIntToPtr(mod->builder, fptr_int, fpt, "fptr");
                        return LLVMBuildCall2(mod->builder, ft, fptr, args, argc, "lcall");
                    }
                }
                fprintf(stderr, "ast_codegen: undefined function '%s' at line %d\n",
                    node->call.func_name, node->line);
                return LLVMConstInt(LLVMInt64Type(), 0, 0);
            }

            int argc = node->call.arg_count;
            LLVMValueRef args[AST_MAX_CHILDREN];
            LLVMTypeRef param_types[AST_MAX_CHILDREN];
            for (int i = 0; i < argc; i++) {
                args[i] = ast_compile_expr(mod, node->call.args[i]);
                param_types[i] = LLVMInt64Type();
            }

            LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), param_types, argc, 0);
            LLVMValueRef result = LLVMBuildCall2(mod->builder, ft, fn, args, argc, "call");
            return result;
        }

        case NODE_INDEX: {
            LLVMValueRef obj = ast_compile_expr(mod, node->index.object);
            LLVMValueRef idx = ast_compile_expr(mod, node->index.index);
            // Dispatch: array → seven_arr_get, dict → seven_dict_get, string → seven_str_char_at
            LLVMValueRef arr_get = LLVMGetNamedFunction(mod->module, "seven_arr_get");
            if (arr_get) {
                LLVMValueRef args[] = { obj, idx };
                LLVMTypeRef pt[] = { LLVMInt64Type(), LLVMInt64Type() };
                LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), pt, 2, 0);
                return LLVMBuildCall2(mod->builder, ft, arr_get, args, 2, "idx");
            }
            return LLVMConstInt(LLVMInt64Type(), 0, 0);
        }

        case NODE_ARRAY_LIT: {
            LLVMValueRef new_arr = LLVMGetNamedFunction(mod->module, "seven_arr_new");
            LLVMValueRef push_fn = LLVMGetNamedFunction(mod->module, "seven_arr_push");
            if (!new_arr || !push_fn)
                return LLVMConstInt(LLVMInt64Type(), 0, 0);

            LLVMTypeRef ft_new = LLVMFunctionType(LLVMInt64Type(), NULL, 0, 0);
            LLVMValueRef arr = LLVMBuildCall2(mod->builder, ft_new, new_arr, NULL, 0, "arr");

            LLVMTypeRef pt[] = { LLVMInt64Type(), LLVMInt64Type() };
            LLVMTypeRef ft_push = LLVMFunctionType(LLVMVoidType(), pt, 2, 0);
            for (int i = 0; i < node->array_lit.elem_count; i++) {
                LLVMValueRef elem = ast_compile_expr(mod, node->array_lit.elements[i]);
                LLVMValueRef args[] = { arr, elem };
                LLVMBuildCall2(mod->builder, ft_push, push_fn, args, 2, "");
            }
            return arr;
        }

        case NODE_DICT_LIT: {
            LLVMValueRef new_dict = LLVMGetNamedFunction(mod->module, "seven_dict_new");
            LLVMValueRef set_fn = LLVMGetNamedFunction(mod->module, "seven_dict_set");
            if (!new_dict || !set_fn)
                return LLVMConstInt(LLVMInt64Type(), 0, 0);

            LLVMTypeRef ft_new = LLVMFunctionType(LLVMInt64Type(), NULL, 0, 0);
            LLVMValueRef dict = LLVMBuildCall2(mod->builder, ft_new, new_dict, NULL, 0, "dict");

            LLVMTypeRef pt[] = { LLVMInt64Type(), LLVMInt64Type(), LLVMInt64Type() };
            LLVMTypeRef ft_set = LLVMFunctionType(LLVMVoidType(), pt, 3, 0);
            for (int i = 0; i < node->dict_lit.pair_count; i++) {
                LLVMValueRef key = ast_compile_expr(mod, node->dict_lit.keys[i]);
                LLVMValueRef val = ast_compile_expr(mod, node->dict_lit.values[i]);
                LLVMValueRef args[] = { dict, key, val };
                LLVMBuildCall2(mod->builder, ft_set, set_fn, args, 3, "");
            }
            return dict;
        }

        case NODE_ASK: {
            LLVMValueRef prompt = ast_compile_expr(mod, node->ask.prompt);
            LLVMValueRef ask_fn = LLVMGetNamedFunction(mod->module, "seven_ask");
            if (ask_fn) {
                LLVMValueRef args[] = { prompt };
                LLVMTypeRef pt[] = { LLVMInt64Type() };
                LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), pt, 1, 0);
                return LLVMBuildCall2(mod->builder, ft, ask_fn, args, 1, "ask");
            }
            return LLVMConstInt(LLVMInt64Type(), 0, 0);
        }

        case NODE_DOT: {
            LLVMValueRef obj = ast_compile_expr(mod, node->dot.object);
            LLVMValueRef obj_ptr = val_to_ptr(mod, obj);
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
            LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder, node->dot.field, "dkey");
            return call_rt2(mod, "seven_dict_get", obj_ptr, key, pt, pt, LLVMInt64Type(), "dget");
        }

        case NODE_AWAIT_EXPR: {
            // await is a no-op in current runtime — evaluates the expression
            return ast_compile_expr(mod, node->await_expr.expr);
        }

        case NODE_PIPE_EXPR: {
            // x |> f compiles to f(x)
            LLVMValueRef input = ast_compile_expr(mod, node->pipe_expr.input);
            ASTNode *fn_node = node->pipe_expr.func;
            if (fn_node->type == NODE_IDENT) {
                LLVMValueRef fn = LLVMGetNamedFunction(mod->module, fn_node->str_val);
                if (!fn) {
                    char buf[256];
                    snprintf(buf, sizeof(buf), "seven_%s", fn_node->str_val);
                    fn = LLVMGetNamedFunction(mod->module, buf);
                }
                if (fn) {
                    LLVMTypeRef pt = LLVMInt64Type();
                    LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), &pt, 1, 0);
                    return LLVMBuildCall2(mod->builder, ft, fn, &input, 1, "pipe");
                }
                // Try as lambda variable
                for (int i = mod->var_count - 1; i >= 0; i--) {
                    if (strcmp(mod->vars[i].name, fn_node->str_val) == 0) {
                        LLVMValueRef fptr_int = LLVMBuildLoad2(mod->builder, LLVMInt64Type(),
                            mod->vars[i].alloca, "pf_i");
                        LLVMTypeRef pt2 = LLVMInt64Type();
                        LLVMTypeRef ft2 = LLVMFunctionType(LLVMInt64Type(), &pt2, 1, 0);
                        LLVMTypeRef fpt = LLVMPointerType(ft2, 0);
                        LLVMValueRef fptr = LLVMBuildIntToPtr(mod->builder, fptr_int, fpt, "pf");
                        return LLVMBuildCall2(mod->builder, ft2, fptr, &input, 1, "pcall");
                    }
                }
            }
            return input;
        }

        case NODE_LAMBDA: {
            char name[64];
            snprintf(name, sizeof(name), "__lambda_%d", lambda_counter++);
            int pc = node->lambda.param_count;
            LLVMTypeRef param_types[AST_MAX_PARAMS];
            for (int i = 0; i < pc; i++) param_types[i] = LLVMInt64Type();
            LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), param_types, pc, 0);
            LLVMValueRef fn = LLVMAddFunction(mod->module, name, ft);

            LLVMBasicBlockRef prev_bb = LLVMGetInsertBlock(mod->builder);
            int prev_var_count = mod->var_count;

            LLVMBasicBlockRef entry = LLVMAppendBasicBlock(fn, "entry");
            LLVMPositionBuilderAtEnd(mod->builder, entry);

            for (int i = 0; i < pc; i++) {
                LLVMValueRef a = LLVMBuildAlloca(mod->builder, LLVMInt64Type(),
                    node->lambda.params[i].name);
                LLVMBuildStore(mod->builder, LLVMGetParam(fn, i), a);
                if (mod->var_count < MAX_VARS) {
                    mod->vars[mod->var_count].name = strdup(node->lambda.params[i].name);
                    mod->vars[mod->var_count].alloca = a;
                    mod->vars[mod->var_count].is_string = -1;
                    mod->var_count++;
                }
            }

            ast_compile_block(mod, node->lambda.body);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildRet(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0));

            mod->var_count = prev_var_count;
            LLVMPositionBuilderAtEnd(mod->builder, prev_bb);
            return LLVMBuildPtrToInt(mod->builder, fn, LLVMInt64Type(), "lambda");
        }

        default:
            fprintf(stderr, "ast_codegen: unhandled expression type %d at line %d\n",
                node->type, node->line);
            return LLVMConstInt(LLVMInt64Type(), 0, 0);
    }
}

// ---- Statement compilation ----

static void ast_compile_stmt(SevenModule *mod, ASTNode *node) {
    if (!node) return;

    switch (node->type) {
        case NODE_SHOW: {
            LLVMValueRef val = ast_compile_expr(mod, node->single.value);
            LLVMValueRef show_fn = LLVMGetNamedFunction(mod->module, "seven_show_val");
            if (show_fn) {
                LLVMValueRef args[] = { val };
                LLVMTypeRef pt[] = { LLVMInt64Type() };
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pt, 1, 0);
                LLVMBuildCall2(mod->builder, ft, show_fn, args, 1, "");
            }
            break;
        }

        case NODE_WARN: {
            LLVMValueRef val = ast_compile_expr(mod, node->single.value);
            LLVMValueRef warn_fn = LLVMGetNamedFunction(mod->module, "seven_show_err_val");
            if (!warn_fn) warn_fn = LLVMGetNamedFunction(mod->module, "seven_show_val");
            if (warn_fn) {
                LLVMValueRef args[] = { val };
                LLVMTypeRef pt[] = { LLVMInt64Type() };
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pt, 1, 0);
                LLVMBuildCall2(mod->builder, ft, warn_fn, args, 1, "");
            }
            break;
        }

        case NODE_LET: {
            // Check if variable already exists (reassignment, e.g. set i = i + 1)
            int found = -1;
            for (int i = mod->var_count - 1; i >= 0; i--) {
                if (strcmp(mod->vars[i].name, node->let.name) == 0) {
                    found = i;
                    break;
                }
            }
            if (found >= 0) {
                // Update existing variable
                if (node->let.init) {
                    LLVMValueRef val = ast_compile_expr(mod, node->let.init);
                    LLVMBuildStore(mod->builder, val, mod->vars[found].alloca);
                }
            } else {
                // Create new variable
                LLVMValueRef a = LLVMBuildAlloca(mod->builder, LLVMInt64Type(), node->let.name);
                if (node->let.init) {
                    LLVMValueRef val = ast_compile_expr(mod, node->let.init);
                    LLVMBuildStore(mod->builder, val, a);
                } else {
                    LLVMBuildStore(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0), a);
                }
                if (mod->var_count < MAX_VARS) {
                    mod->vars[mod->var_count].name = strdup(node->let.name);
                    mod->vars[mod->var_count].alloca = a;
                    mod->vars[mod->var_count].is_string = node->let.type_code;
                    mod->var_count++;
                }
            }
            break;
        }

        case NODE_ASSIGN: {
            LLVMValueRef val = ast_compile_expr(mod, node->assign.value);
            if (node->assign.target->type == NODE_IDENT) {
                for (int i = mod->var_count - 1; i >= 0; i--) {
                    if (strcmp(mod->vars[i].name, node->assign.target->str_val) == 0) {
                        LLVMBuildStore(mod->builder, val, mod->vars[i].alloca);
                        break;
                    }
                }
            } else if (node->assign.target->type == NODE_INDEX) {
                LLVMValueRef obj = ast_compile_expr(mod, node->assign.target->index.object);
                LLVMValueRef idx = ast_compile_expr(mod, node->assign.target->index.index);
                LLVMValueRef obj_ptr = val_to_ptr(mod, obj);
                LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                LLVMTypeRef i64 = LLVMInt64Type();
                LLVMValueRef set_fn = LLVMGetNamedFunction(mod->module, "seven_arr_set");
                if (set_fn) {
                    LLVMTypeRef pts[] = {pt, i64, i64};
                    LLVMValueRef as[] = {obj_ptr, idx, val};
                    LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pts, 3, 0);
                    LLVMBuildCall2(mod->builder, ft, set_fn, as, 3, "");
                }
            } else if (node->assign.target->type == NODE_DOT) {
                LLVMValueRef obj = ast_compile_expr(mod, node->assign.target->dot.object);
                LLVMValueRef obj_ptr = val_to_ptr(mod, obj);
                LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                LLVMTypeRef i64 = LLVMInt64Type();
                LLVMValueRef key = LLVMBuildGlobalStringPtr(mod->builder,
                    node->assign.target->dot.field, "dkey");
                LLVMValueRef set_fn = LLVMGetNamedFunction(mod->module, "seven_dict_set");
                if (set_fn) {
                    LLVMTypeRef pts[] = {pt, pt, i64};
                    LLVMValueRef as[] = {obj_ptr, key, val};
                    LLVMTypeRef ft = LLVMFunctionType(pt, pts, 3, 0);
                    LLVMBuildCall2(mod->builder, ft, set_fn, as, 3, "");
                }
            }
            break;
        }

        case NODE_IF: {
            LLVMValueRef cond = ast_compile_expr(mod, node->if_stmt.condition);
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond,
                LLVMConstInt(LLVMInt64Type(), 0, 0), "if_cond");

            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef then_bb = LLVMAppendBasicBlock(func, "then");
            LLVMBasicBlockRef else_bb = LLVMAppendBasicBlock(func, "else");
            LLVMBasicBlockRef merge_bb = LLVMAppendBasicBlock(func, "merge");

            LLVMBuildCondBr(mod->builder, cmp, then_bb, else_bb);

            LLVMPositionBuilderAtEnd(mod->builder, then_bb);
            ast_compile_block(mod, node->if_stmt.then_body);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, merge_bb);

            LLVMPositionBuilderAtEnd(mod->builder, else_bb);
            if (node->if_stmt.else_body) {
                if (node->if_stmt.else_body->type == NODE_IF) {
                    ast_compile_stmt(mod, node->if_stmt.else_body);
                } else {
                    ast_compile_block(mod, node->if_stmt.else_body);
                }
            }
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, merge_bb);

            LLVMPositionBuilderAtEnd(mod->builder, merge_bb);
            break;
        }

        case NODE_WHILE: {
            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlock(func, "while_cond");
            LLVMBasicBlockRef body_bb = LLVMAppendBasicBlock(func, "while_body");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "while_end");

            mod->loop_break[mod->loop_depth] = end_bb;
            mod->loop_cont[mod->loop_depth] = cond_bb;
            mod->loop_depth++;

            LLVMBuildBr(mod->builder, cond_bb);
            LLVMPositionBuilderAtEnd(mod->builder, cond_bb);

            LLVMValueRef cond = ast_compile_expr(mod, node->while_stmt.condition);
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntNE, cond,
                LLVMConstInt(LLVMInt64Type(), 0, 0), "while_cmp");
            LLVMBuildCondBr(mod->builder, cmp, body_bb, end_bb);

            LLVMPositionBuilderAtEnd(mod->builder, body_bb);
            ast_compile_block(mod, node->while_stmt.body);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, cond_bb);

            mod->loop_depth--;
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_REPEAT: {
            LLVMValueRef count = ast_compile_expr(mod, node->repeat_stmt.count);
            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));

            LLVMValueRef counter = LLVMBuildAlloca(mod->builder, LLVMInt64Type(), "rep_i");
            LLVMBuildStore(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0), counter);

            LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlock(func, "rep_cond");
            LLVMBasicBlockRef body_bb = LLVMAppendBasicBlock(func, "rep_body");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "rep_end");

            mod->loop_break[mod->loop_depth] = end_bb;
            mod->loop_cont[mod->loop_depth] = cond_bb;
            mod->loop_depth++;

            LLVMBuildBr(mod->builder, cond_bb);
            LLVMPositionBuilderAtEnd(mod->builder, cond_bb);

            LLVMValueRef i = LLVMBuildLoad2(mod->builder, LLVMInt64Type(), counter, "i");
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, i, count, "rep_cmp");
            LLVMBuildCondBr(mod->builder, cmp, body_bb, end_bb);

            LLVMPositionBuilderAtEnd(mod->builder, body_bb);
            ast_compile_block(mod, node->repeat_stmt.body);
            LLVMValueRef i2 = LLVMBuildLoad2(mod->builder, LLVMInt64Type(), counter, "i2");
            LLVMValueRef next = LLVMBuildAdd(mod->builder, i2,
                LLVMConstInt(LLVMInt64Type(), 1, 0), "next");
            LLVMBuildStore(mod->builder, next, counter);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, cond_bb);

            mod->loop_depth--;
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_RETURN: {
            if (node->single.value) {
                LLVMValueRef val = ast_compile_expr(mod, node->single.value);
                LLVMBuildRet(mod->builder, val);
            } else {
                LLVMBuildRet(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0));
            }
            break;
        }

        case NODE_BREAK: {
            if (mod->loop_depth > 0)
                LLVMBuildBr(mod->builder, mod->loop_break[mod->loop_depth - 1]);
            break;
        }

        case NODE_CONTINUE: {
            if (mod->loop_depth > 0)
                LLVMBuildBr(mod->builder, mod->loop_cont[mod->loop_depth - 1]);
            break;
        }

        case NODE_FUNC_DEF: {
            int pc = node->func_def.param_count;
            LLVMTypeRef param_types[AST_MAX_PARAMS];
            for (int i = 0; i < pc; i++) param_types[i] = LLVMInt64Type();
            LLVMTypeRef ft = LLVMFunctionType(LLVMInt64Type(), param_types, pc, 0);
            LLVMValueRef fn = LLVMAddFunction(mod->module, node->func_def.name, ft);

            // Save previous state
            LLVMBasicBlockRef prev_bb = LLVMGetInsertBlock(mod->builder);
            int prev_var_count = mod->var_count;

            LLVMBasicBlockRef entry = LLVMAppendBasicBlock(fn, "entry");
            LLVMPositionBuilderAtEnd(mod->builder, entry);

            // Create param allocas
            for (int i = 0; i < pc; i++) {
                LLVMValueRef alloca = LLVMBuildAlloca(mod->builder, LLVMInt64Type(),
                    node->func_def.params[i].name);
                LLVMBuildStore(mod->builder, LLVMGetParam(fn, i), alloca);
                if (mod->var_count < MAX_VARS) {
                    mod->vars[mod->var_count].name = strdup(node->func_def.params[i].name);
                    mod->vars[mod->var_count].alloca = alloca;
                    mod->vars[mod->var_count].is_string = node->func_def.params[i].type_code;
                    mod->var_count++;
                }
            }

            ast_compile_block(mod, node->func_def.body);

            // Add implicit return if missing
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildRet(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0));

            // Register function
            if (mod->func_count < MAX_FUNCS) {
                mod->funcs[mod->func_count].name = strdup(node->func_def.name);
                mod->funcs[mod->func_count].func = fn;
                mod->funcs[mod->func_count].param_count = pc;
                mod->func_count++;
            }

            // Restore state
            mod->var_count = prev_var_count;
            LLVMPositionBuilderAtEnd(mod->builder, prev_bb);
            break;
        }

        case NODE_ASSERT: {
            LLVMValueRef cond = ast_compile_expr(mod, node->assert_stmt.condition);
            LLVMValueRef assert_fn = LLVMGetNamedFunction(mod->module, "seven_assert");
            if (assert_fn) {
                LLVMValueRef msg = node->assert_stmt.message ?
                    ast_compile_expr(mod, node->assert_stmt.message) :
                    LLVMConstInt(LLVMInt64Type(), 0, 0);
                LLVMValueRef line = LLVMConstInt(LLVMInt64Type(), node->line, 0);
                LLVMValueRef args[] = { cond, msg, line };
                LLVMTypeRef pt[] = { LLVMInt64Type(), LLVMInt64Type(), LLVMInt64Type() };
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pt, 3, 0);
                LLVMBuildCall2(mod->builder, ft, assert_fn, args, 3, "");
            }
            break;
        }

        case NODE_TYPE_ALIAS: {
            if (mod->type_alias_count < MAX_TYPE_ALIASES) {
                mod->type_aliases[mod->type_alias_count].name =
                    strdup(node->type_alias.alias_name);
                mod->type_aliases[mod->type_alias_count].type_code =
                    node->type_alias.base_type;
                mod->type_alias_count++;
            }
            break;
        }

        case NODE_EACH: {
            LLVMTypeRef i64 = LLVMInt64Type();
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
            LLVMValueRef collection = ast_compile_expr(mod, node->each_stmt.iterable);
            LLVMValueRef arr_ptr = val_to_ptr(mod, collection);

            LLVMValueRef len_fn = LLVMGetNamedFunction(mod->module, "seven_arr_len");
            LLVMValueRef get_fn = LLVMGetNamedFunction(mod->module, "seven_arr_get");
            if (!len_fn || !get_fn) break;

            LLVMTypeRef len_ft = LLVMFunctionType(i64, &pt, 1, 0);
            LLVMValueRef arr_len = LLVMBuildCall2(mod->builder, len_ft, len_fn, &arr_ptr, 1, "alen");

            LLVMValueRef idx = LLVMBuildAlloca(mod->builder, i64, "each_i");
            LLVMBuildStore(mod->builder, LLVMConstInt(i64, 0, 0), idx);

            // Create element variable
            LLVMValueRef elem_alloca = LLVMBuildAlloca(mod->builder, i64, node->each_stmt.var_name);
            if (mod->var_count < MAX_VARS) {
                mod->vars[mod->var_count].name = strdup(node->each_stmt.var_name);
                mod->vars[mod->var_count].alloca = elem_alloca;
                mod->vars[mod->var_count].is_string = -1;
                mod->var_count++;
            }
            // Optional index variable
            LLVMValueRef idx_alloca = NULL;
            if (node->each_stmt.index_name) {
                idx_alloca = LLVMBuildAlloca(mod->builder, i64, node->each_stmt.index_name);
                if (mod->var_count < MAX_VARS) {
                    mod->vars[mod->var_count].name = strdup(node->each_stmt.index_name);
                    mod->vars[mod->var_count].alloca = idx_alloca;
                    mod->vars[mod->var_count].is_string = 0;
                    mod->var_count++;
                }
            }

            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlock(func, "each_cond");
            LLVMBasicBlockRef body_bb = LLVMAppendBasicBlock(func, "each_body");
            LLVMBasicBlockRef step_bb = LLVMAppendBasicBlock(func, "each_step");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "each_end");

            mod->loop_break[mod->loop_depth] = end_bb;
            mod->loop_cont[mod->loop_depth] = step_bb;
            mod->loop_depth++;

            LLVMBuildBr(mod->builder, cond_bb);
            LLVMPositionBuilderAtEnd(mod->builder, cond_bb);
            LLVMValueRef cur_i = LLVMBuildLoad2(mod->builder, i64, idx, "ci");
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, cur_i, arr_len, "each_cmp");
            LLVMBuildCondBr(mod->builder, cmp, body_bb, end_bb);

            LLVMPositionBuilderAtEnd(mod->builder, body_bb);
            LLVMValueRef ci2 = LLVMBuildLoad2(mod->builder, i64, idx, "ci2");
            LLVMTypeRef get_pts[] = {pt, i64};
            LLVMValueRef get_as[] = {arr_ptr, ci2};
            LLVMTypeRef get_ft = LLVMFunctionType(i64, get_pts, 2, 0);
            LLVMValueRef elem = LLVMBuildCall2(mod->builder, get_ft, get_fn, get_as, 2, "elem");
            LLVMBuildStore(mod->builder, elem, elem_alloca);
            if (idx_alloca) LLVMBuildStore(mod->builder, ci2, idx_alloca);

            ast_compile_block(mod, node->each_stmt.body);

            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, step_bb);

            LLVMPositionBuilderAtEnd(mod->builder, step_bb);
            LLVMValueRef ni = LLVMBuildLoad2(mod->builder, i64, idx, "ni");
            LLVMValueRef inc = LLVMBuildAdd(mod->builder, ni, LLVMConstInt(i64, 1, 0), "inc");
            LLVMBuildStore(mod->builder, inc, idx);
            LLVMBuildBr(mod->builder, cond_bb);

            mod->loop_depth--;
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_FOR: {
            LLVMTypeRef i64 = LLVMInt64Type();
            LLVMValueRef start_val = ast_compile_expr(mod, node->for_stmt.start);
            LLVMValueRef end_val = ast_compile_expr(mod, node->for_stmt.end);
            LLVMValueRef step_val = node->for_stmt.step ?
                ast_compile_expr(mod, node->for_stmt.step) :
                LLVMConstInt(i64, 1, 0);

            LLVMValueRef counter = LLVMBuildAlloca(mod->builder, i64, node->for_stmt.var_name);
            LLVMBuildStore(mod->builder, start_val, counter);
            if (mod->var_count < MAX_VARS) {
                mod->vars[mod->var_count].name = strdup(node->for_stmt.var_name);
                mod->vars[mod->var_count].alloca = counter;
                mod->vars[mod->var_count].is_string = 0;
                mod->var_count++;
            }

            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef cond_bb = LLVMAppendBasicBlock(func, "for_cond");
            LLVMBasicBlockRef body_bb = LLVMAppendBasicBlock(func, "for_body");
            LLVMBasicBlockRef step_bb = LLVMAppendBasicBlock(func, "for_step");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "for_end");

            mod->loop_break[mod->loop_depth] = end_bb;
            mod->loop_cont[mod->loop_depth] = step_bb;
            mod->loop_depth++;

            LLVMBuildBr(mod->builder, cond_bb);
            LLVMPositionBuilderAtEnd(mod->builder, cond_bb);
            LLVMValueRef cur = LLVMBuildLoad2(mod->builder, i64, counter, "cur");
            LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntSLT, cur, end_val, "for_cmp");
            LLVMBuildCondBr(mod->builder, cmp, body_bb, end_bb);

            LLVMPositionBuilderAtEnd(mod->builder, body_bb);
            ast_compile_block(mod, node->for_stmt.body);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, step_bb);

            LLVMPositionBuilderAtEnd(mod->builder, step_bb);
            LLVMValueRef ci = LLVMBuildLoad2(mod->builder, i64, counter, "ci");
            LLVMValueRef next = LLVMBuildAdd(mod->builder, ci, step_val, "next");
            LLVMBuildStore(mod->builder, next, counter);
            LLVMBuildBr(mod->builder, cond_bb);

            mod->loop_depth--;
            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_MATCH: {
            LLVMValueRef match_val = ast_compile_expr(mod, node->match_stmt.expr);
            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "match_end");

            LLVMBasicBlockRef current_test = LLVMAppendBasicBlock(func, "case_test");
            LLVMBuildBr(mod->builder, current_test);

            for (int c = 0; c < node->match_stmt.case_count; c++) {
                LLVMPositionBuilderAtEnd(mod->builder, current_test);
                LLVMValueRef case_val = ast_compile_expr(mod, node->match_stmt.cases[c]);

                LLVMBasicBlockRef body_bb = LLVMAppendBasicBlock(func, "case_body");
                LLVMBasicBlockRef next_test = LLVMAppendBasicBlock(func, "case_next");

                LLVMValueRef cmp = LLVMBuildICmp(mod->builder, LLVMIntEQ,
                    match_val, case_val, "mcmp");
                // Guard clause: case value when condition
                if (node->match_stmt.case_guards[c]) {
                    LLVMBasicBlockRef guard_bb = LLVMAppendBasicBlock(func, "guard");
                    LLVMBuildCondBr(mod->builder, cmp, guard_bb, next_test);
                    LLVMPositionBuilderAtEnd(mod->builder, guard_bb);
                    LLVMValueRef guard = ast_compile_expr(mod, node->match_stmt.case_guards[c]);
                    LLVMValueRef gcmp = LLVMBuildICmp(mod->builder, LLVMIntNE,
                        guard, LLVMConstInt(LLVMInt64Type(), 0, 0), "gcmp");
                    LLVMBuildCondBr(mod->builder, gcmp, body_bb, next_test);
                } else {
                    LLVMBuildCondBr(mod->builder, cmp, body_bb, next_test);
                }

                LLVMPositionBuilderAtEnd(mod->builder, body_bb);
                ast_compile_block(mod, node->match_stmt.case_bodies[c]);
                if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                    LLVMBuildBr(mod->builder, end_bb);

                current_test = next_test;
            }

            LLVMPositionBuilderAtEnd(mod->builder, current_test);
            if (node->match_stmt.else_body) {
                ast_compile_block(mod, node->match_stmt.else_body);
                if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                    LLVMBuildBr(mod->builder, end_bb);
            } else {
                LLVMBuildBr(mod->builder, end_bb);
            }

            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_TRY_CATCH: {
            LLVMTypeRef i32t = LLVMInt32Type();
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);

            LLVMValueRef try_enter = LLVMGetNamedFunction(mod->module, "seven_try_enter");
            LLVMValueRef try_leave = LLVMGetNamedFunction(mod->module, "seven_try_leave");
            LLVMValueRef setjmp_fn = LLVMGetNamedFunction(mod->module, "_setjmp");
            LLVMValueRef get_err = LLVMGetNamedFunction(mod->module, "seven_get_error");
            if (!try_enter || !setjmp_fn) break;

            LLVMValueRef jbuf = LLVMBuildCall2(mod->builder,
                LLVMFunctionType(pt, NULL, 0, 0), try_enter, NULL, 0, "jbuf");
            LLVMValueRef null_ptr = LLVMConstNull(pt);
            LLVMTypeRef sj_pts[] = {pt, pt};
            LLVMValueRef sj_as[] = {jbuf, null_ptr};
            LLVMTypeRef sj_ft = LLVMFunctionType(i32t, sj_pts, 2, 0);
            LLVMValueRef sjret = LLVMBuildCall2(mod->builder, sj_ft, setjmp_fn, sj_as, 2, "sjret");

            LLVMValueRef is_try = LLVMBuildICmp(mod->builder, LLVMIntEQ, sjret,
                LLVMConstInt(i32t, 0, 0), "is_try");

            LLVMValueRef func = LLVMGetBasicBlockParent(LLVMGetInsertBlock(mod->builder));
            LLVMBasicBlockRef try_bb = LLVMAppendBasicBlock(func, "try_body");
            LLVMBasicBlockRef catch_bb = LLVMAppendBasicBlock(func, "catch_body");
            LLVMBasicBlockRef end_bb = LLVMAppendBasicBlock(func, "try_end");

            LLVMBuildCondBr(mod->builder, is_try, try_bb, catch_bb);

            // Try body
            LLVMPositionBuilderAtEnd(mod->builder, try_bb);
            ast_compile_block(mod, node->try_catch.try_body);
            if (try_leave) {
                LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(LLVMVoidType(), NULL, 0, 0), try_leave, NULL, 0, "");
            }
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, end_bb);

            // Catch body
            LLVMPositionBuilderAtEnd(mod->builder, catch_bb);
            if (node->try_catch.catch_var && get_err) {
                LLVMValueRef err_msg = LLVMBuildCall2(mod->builder,
                    LLVMFunctionType(pt, NULL, 0, 0), get_err, NULL, 0, "errmsg");
                LLVMValueRef as_i64 = LLVMBuildPtrToInt(mod->builder, err_msg,
                    LLVMInt64Type(), "err_i64");
                LLVMValueRef a = LLVMBuildAlloca(mod->builder, LLVMInt64Type(),
                    node->try_catch.catch_var);
                LLVMBuildStore(mod->builder, as_i64, a);
                if (mod->var_count < MAX_VARS) {
                    mod->vars[mod->var_count].name = strdup(node->try_catch.catch_var);
                    mod->vars[mod->var_count].alloca = a;
                    mod->vars[mod->var_count].is_string = 1;
                    mod->var_count++;
                }
            }
            if (node->try_catch.catch_body)
                ast_compile_block(mod, node->try_catch.catch_body);
            if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
                LLVMBuildBr(mod->builder, end_bb);

            LLVMPositionBuilderAtEnd(mod->builder, end_bb);
            break;
        }

        case NODE_THROW: {
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
            LLVMValueRef throw_fn = LLVMGetNamedFunction(mod->module, "seven_throw");
            if (throw_fn && node->single.value) {
                LLVMValueRef msg = ast_compile_expr(mod, node->single.value);
                LLVMValueRef msg_ptr = val_to_ptr(mod, msg);
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), &pt, 1, 0);
                LLVMBuildCall2(mod->builder, ft, throw_fn, &msg_ptr, 1, "");
            }
            break;
        }

        case NODE_ERROR_STMT: {
            LLVMValueRef val = ast_compile_expr(mod, node->single.value);
            LLVMValueRef err_fn = LLVMGetNamedFunction(mod->module, "seven_show_err");
            if (err_fn) {
                LLVMValueRef msg_ptr = val_to_ptr(mod, val);
                LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), &pt, 1, 0);
                LLVMBuildCall2(mod->builder, ft, err_fn, &msg_ptr, 1, "");
            }
            break;
        }

        case NODE_PUSH: {
            if (!node->push.array || !node->push.value) break;
            LLVMValueRef val = ast_compile_expr(mod, node->push.value);
            LLVMValueRef arr = ast_compile_expr(mod, node->push.array);
            LLVMValueRef arr_ptr = val_to_ptr(mod, arr);
            LLVMTypeRef pt = LLVMPointerType(LLVMInt8Type(), 0);
            LLVMTypeRef i64 = LLVMInt64Type();
            LLVMValueRef push_fn = LLVMGetNamedFunction(mod->module, "seven_arr_push");
            if (push_fn) {
                LLVMTypeRef pts[] = {pt, i64};
                LLVMValueRef as[] = {arr_ptr, val};
                LLVMTypeRef ft = LLVMFunctionType(LLVMVoidType(), pts, 2, 0);
                LLVMBuildCall2(mod->builder, ft, push_fn, as, 2, "");
            }
            break;
        }

        case NODE_EXTERN: {
            LLVMTypeRef i64 = LLVMInt64Type();
            int pc = node->extern_decl.param_count;
            LLVMTypeRef param_types[AST_MAX_PARAMS];
            for (int i = 0; i < pc; i++) param_types[i] = i64;
            LLVMTypeRef rt = (node->extern_decl.return_type == -1) ? i64 : i64;
            LLVMTypeRef ft = LLVMFunctionType(rt, param_types, pc, 0);
            LLVMAddFunction(mod->module, node->extern_decl.name, ft);
            break;
        }

        case NODE_CLASS_DEF: {
            // Compile methods as regular functions prefixed with ClassName_
            for (int i = 0; i < node->class_def.method_count; i++) {
                ASTNode *method = node->class_def.methods[i];
                if (method && method->type == NODE_FUNC_DEF) {
                    char prefixed[256];
                    snprintf(prefixed, sizeof(prefixed), "%s_%s",
                        node->class_def.name, method->func_def.name);
                    char *orig = method->func_def.name;
                    method->func_def.name = strdup(prefixed);
                    ast_compile_stmt(mod, method);
                    free(method->func_def.name);
                    method->func_def.name = orig;
                }
            }
            break;
        }

        case NODE_STRUCT_DEF:
        case NODE_ENUM_DEF:
        case NODE_INTERFACE_DEF:
        case NODE_MODE:
            break;

        case NODE_USE: {
            if (!node->use.module_name) break;
            // Deduplicate imports
            static char *imported[64];
            static int import_count = 0;
            for (int i = 0; i < import_count; i++)
                if (strcmp(imported[i], node->use.module_name) == 0) goto use_done;
            if (import_count < 64) imported[import_count++] = strdup(node->use.module_name);

            // Resolve path relative to current file or CWD
            char fullpath[1024];
            const char *base = mod->lex ? mod->lex->filename : "";
            const char *sep = strrchr(base, '/');
            const char *sep2 = strrchr(base, '\\');
            if (sep2 && (!sep || sep2 > sep)) sep = sep2;

            FILE *uf = NULL;
            if (sep) {
                int dirlen = (int)(sep - base + 1);
                snprintf(fullpath, sizeof(fullpath), "%.*s%s", dirlen, base, node->use.module_name);
                uf = fopen(fullpath, "r");
            }
            if (!uf) {
                snprintf(fullpath, sizeof(fullpath), "%s", node->use.module_name);
                uf = fopen(fullpath, "r");
            }
            if (!uf) {
                fprintf(stderr, "%s:%d: error: cannot open module '%s'\n",
                    base, node->line, node->use.module_name);
                break;
            }
            fseek(uf, 0, SEEK_END);
            long ulen = ftell(uf);
            fseek(uf, 0, SEEK_SET);
            char *usrc = malloc(ulen + 1);
            fread(usrc, 1, ulen, uf);
            usrc[ulen] = '\0';
            fclose(uf);

            // Lex → Parse → compile into same module
            Lexer ulex;
            lexer_init(&ulex, usrc, fullpath);
            lexer_tokenize(&ulex);

            Lexer *old_lex = mod->lex;
            mod->lex = &ulex;

            ASTNode *uast = seven_parse(&ulex);
            if (uast && uast->type == NODE_PROGRAM) {
                // Functions first
                for (int i = 0; i < uast->block.stmt_count; i++) {
                    NodeType t = uast->block.stmts[i]->type;
                    if (t == NODE_FUNC_DEF || t == NODE_GENERIC_FUNC || t == NODE_ASYNC_FUNC)
                        ast_compile_stmt(mod, uast->block.stmts[i]);
                }
                // Then statements
                for (int i = 0; i < uast->block.stmt_count; i++) {
                    NodeType t = uast->block.stmts[i]->type;
                    if (t != NODE_FUNC_DEF && t != NODE_GENERIC_FUNC && t != NODE_ASYNC_FUNC)
                        ast_compile_stmt(mod, uast->block.stmts[i]);
                }
                ast_free(uast);
            }

            mod->lex = old_lex;
            lexer_free(&ulex);
            free(usrc);
        use_done:
            break;
        }

        case NODE_GENERIC_FUNC: {
            // Generics: compile the inner func_def (types are erased at runtime)
            if (node->generic_func.func_node)
                ast_compile_stmt(mod, node->generic_func.func_node);
            break;
        }

        case NODE_ASYNC_FUNC: {
            // Async: compile the inner func normally (async is annotation-level for now)
            if (node->async_func.func_node)
                ast_compile_stmt(mod, node->async_func.func_node);
            break;
        }

        case NODE_OWNERSHIP_DECL: {
            // own/borrow: compile as regular variable (ownership is annotation-level)
            LLVMValueRef a = LLVMBuildAlloca(mod->builder, LLVMInt64Type(),
                node->ownership.name);
            if (node->ownership.init) {
                LLVMValueRef val = ast_compile_expr(mod, node->ownership.init);
                LLVMBuildStore(mod->builder, val, a);
            } else {
                LLVMBuildStore(mod->builder, LLVMConstInt(LLVMInt64Type(), 0, 0), a);
            }
            if (mod->var_count < MAX_VARS) {
                mod->vars[mod->var_count].name = strdup(node->ownership.name);
                mod->vars[mod->var_count].alloca = a;
                mod->vars[mod->var_count].is_string = -1;
                mod->var_count++;
            }
            break;
        }

        default: {
            // Expression statement (e.g. function call)
            LLVMValueRef val = ast_compile_expr(mod, node);
            (void)val;
            break;
        }
    }
}

static void ast_compile_block(SevenModule *mod, ASTNode *node) {
    if (!node) return;
    if (node->type == NODE_BLOCK || node->type == NODE_PROGRAM) {
        for (int i = 0; i < node->block.stmt_count; i++)
            ast_compile_stmt(mod, node->block.stmts[i]);
    } else {
        ast_compile_stmt(mod, node);
    }
}

// ---- Public entry point ----

int seven_ast_codegen(SevenModule *mod, ASTNode *program) {
    if (!program || program->type != NODE_PROGRAM) return 1;

    // Create main function first (declare_externals needs a valid builder position)
    LLVMTypeRef main_type = LLVMFunctionType(LLVMInt32Type(), NULL, 0, 0);
    LLVMValueRef main_fn = LLVMAddFunction(mod->module, "main", main_type);
    mod->current_func = main_fn;
    LLVMBasicBlockRef entry = LLVMAppendBasicBlock(main_fn, "entry");
    LLVMPositionBuilderAtEnd(mod->builder, entry);

    declare_externals(mod);

    // First pass: compile all function definitions (they save/restore builder position)
    for (int i = 0; i < program->block.stmt_count; i++) {
        NodeType t = program->block.stmts[i]->type;
        if (t == NODE_FUNC_DEF || t == NODE_GENERIC_FUNC || t == NODE_ASYNC_FUNC)
            ast_compile_stmt(mod, program->block.stmts[i]);
    }

    // Re-position into main's entry for the second pass
    LLVMPositionBuilderAtEnd(mod->builder, entry);

    // Second pass: compile non-function statements in main's entry block
    for (int i = 0; i < program->block.stmt_count; i++) {
        NodeType t = program->block.stmts[i]->type;
        if (t != NODE_FUNC_DEF && t != NODE_GENERIC_FUNC && t != NODE_ASYNC_FUNC)
            ast_compile_stmt(mod, program->block.stmts[i]);
    }

    // Return 0
    if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(mod->builder)))
        LLVMBuildRet(mod->builder, LLVMConstInt(LLVMInt32Type(), 0, 0));

    return 0;
}
