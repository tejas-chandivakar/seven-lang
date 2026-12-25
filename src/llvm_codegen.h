// ============================================================
// SEVEN Language — LLVM Code Generator
// Translates token stream → LLVM IR → native binary
// ============================================================
#ifndef SEVEN_CODEGEN_H
#define SEVEN_CODEGEN_H

#include <llvm-c/Core.h>
#include <llvm-c/Analysis.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>
#include <llvm-c/BitWriter.h>
#include <llvm-c/Transforms/PassBuilder.h>
#include "llvm_lexer.h"

#define MAX_VARS 1024
#define MAX_FUNCS 256
#define MAX_STRINGS 4096
#define MAX_CLASSES 64
#define MAX_METHODS 32
#define MAX_FIELDS 32

// Gradual typing: declared_type values (-1 = dynamic/untyped, 0-5 match is_string)
#define SEVEN_TYPE_DYNAMIC -1

typedef struct {
    char *name;
    LLVMValueRef alloca;   // stack slot (alloca) or LLVM global variable
    int is_string;         // 0=int, 1=string, 2=array, 3=dict, 4=object, 5=float
    int is_global;         // 1 = module-level global (readable from any function)
    int declared_type;     // gradual typing: -1=dynamic, 0=int, 1=str, 2=array, 3=dict, 5=float
} VarInfo;

typedef struct {
    char *name;
    LLVMValueRef func;
    int param_count;
    int default_start;        // index of first param with a default (-1 = none)
    char *default_strs[16];   // string literal defaults (NULL if int)
    long default_ints[16];    // integer literal defaults
    int default_is_str[16];   // 1 if string, 0 if int
    int is_extern;            // 1 = C FFI extern function
    int ret_kind;             // type kind of return (0=int,1=float,2=str/ptr,3=void,4=cint,5=cfloat)
    int param_kinds[16];      // type kinds of params (for externs)
    int param_types[16];      // gradual typing: declared types per param (-1=dynamic)
    int return_type;          // gradual typing: declared return type (-1=dynamic)
} FuncInfo;

typedef struct {
    char *name;
    char *default_val;
} FieldInfo;

typedef struct {
    char *name;
    LLVMValueRef func;
    int param_count;
} MethodInfo;

typedef struct {
    char *name;
    char *parent;
    FieldInfo fields[MAX_FIELDS];
    int field_count;
    MethodInfo methods[MAX_METHODS];
    int method_count;
} ClassInfo;

typedef struct {
    char *name;
    char *field_names[MAX_FIELDS];
    int field_types[MAX_FIELDS];   // declared type per field (-1=dynamic)
    int field_count;
} StructInfo;

typedef struct {
    char *name;
    char *variants[64];
    int variant_count;
} EnumInfo;

#define MAX_STRUCTS 64
#define MAX_ENUMS 64
#define MAX_TYPE_ALIASES 64
#define MAX_INTERFACES 32
#define MAX_IFACE_METHODS 16

typedef struct {
    char *name;
    int type_code;  // 0=int, 1=str, 2=array, 3=dict, 5=float
} TypeAlias;

typedef struct {
    char *name;
    char *methods[MAX_IFACE_METHODS];
    int method_count;
} InterfaceInfo;

typedef struct {
    // LLVM core
    LLVMContextRef ctx;
    LLVMModuleRef module;
    LLVMBuilderRef builder;

    // Current function being compiled
    LLVMValueRef current_func;

    // Variables
    VarInfo vars[MAX_VARS];
    int var_count;
    int scope_start;  // lower bound of current function scope (0 = global)

    // Functions
    FuncInfo funcs[MAX_FUNCS];
    int func_count;

    // String constants
    LLVMValueRef strings[MAX_STRINGS];
    int string_count;

    // printf function ref
    LLVMValueRef fn_printf;
    LLVMValueRef fn_puts;
    LLVMValueRef fn_scanf;
    LLVMValueRef fn_sprintf;
    LLVMValueRef fn_strcmp;
    LLVMValueRef fn_strlen;
    LLVMValueRef fn_malloc;
    LLVMValueRef fn_free;
    LLVMValueRef fn_exit;
    LLVMValueRef fn_snprintf;

    // Format strings
    LLVMValueRef fmt_int;      // "%lld"
    LLVMValueRef fmt_str;      // "%s"
    LLVMValueRef fmt_newline;  // "\n"
    LLVMValueRef fmt_int_nl;   // "%lld\n"
    LLVMValueRef fmt_str_nl;   // "%s\n"

    // Target
    const char *target_triple;

    // Optimization level (0-3)
    int opt_level;

    // Mode: 0=hybrid (default), 1=natural
    int mode;
    int debug_mode;

    // Classes
    ClassInfo classes[MAX_CLASSES];
    int class_count;

    // Structs (Phase 3)
    StructInfo structs[MAX_STRUCTS];
    int struct_count;

    // Enums (Phase 3)
    EnumInfo enums[MAX_ENUMS];
    int enum_count;

    // Type aliases
    TypeAlias type_aliases[MAX_TYPE_ALIASES];
    int type_alias_count;

    // Interfaces
    InterfaceInfo interfaces[MAX_INTERFACES];
    int interface_count;

    // Loop stack for break/continue
    LLVMBasicBlockRef loop_break[64];
    LLVMBasicBlockRef loop_cont[64];
    int loop_depth;

    // Lexer ref
    Lexer *lex;

    // Expression type tracking (Phase 2)
    int last_expr_type;  // type of last compiled expression

    // Error tracking
    int has_error;
    int error_count;
} SevenModule;

// Initialize the codegen module
void seven_codegen_init(SevenModule *mod, const char *name);

// Set target triple for cross-compilation
void seven_codegen_set_target(SevenModule *mod, const char *triple);

// Set optimization level (0-3)
void seven_codegen_set_opt(SevenModule *mod, int level);

// Compile token stream to LLVM IR
int seven_codegen_compile(SevenModule *mod, Lexer *lex);

// Dump LLVM IR to stdout
void seven_codegen_dump_ir(SevenModule *mod);

// Emit object file and link to executable
int seven_codegen_emit(SevenModule *mod, const char *output, int run_after);

// Declare runtime extern functions in the LLVM module
void declare_externals(SevenModule *mod);

// Free resources
void seven_codegen_free(SevenModule *mod);

// AST pipeline (Phase 19)
#include "llvm_ast.h"
int seven_ast_codegen(SevenModule *mod, ASTNode *program);

#endif
