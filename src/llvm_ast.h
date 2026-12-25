// ============================================================
// SEVEN Language — Abstract Syntax Tree (AST) Definitions
// Phase 19: Multi-pass compilation pipeline
// ============================================================
#ifndef SEVEN_AST_H
#define SEVEN_AST_H

#include <stdint.h>

typedef enum {
    // Program
    NODE_PROGRAM,
    NODE_BLOCK,

    // Literals
    NODE_INT_LIT,
    NODE_FLOAT_LIT,
    NODE_STRING_LIT,
    NODE_BOOL_LIT,
    NODE_NONE_LIT,
    NODE_ARRAY_LIT,
    NODE_DICT_LIT,

    // Expressions
    NODE_IDENT,
    NODE_BINARY,
    NODE_UNARY,
    NODE_CALL,
    NODE_INDEX,
    NODE_DOT,
    NODE_ASSIGN_EXPR,

    // Statements
    NODE_SHOW,
    NODE_WARN,
    NODE_LET,
    NODE_ASSIGN,
    NODE_IF,
    NODE_WHILE,
    NODE_REPEAT,
    NODE_EACH,
    NODE_FOR,
    NODE_MATCH,
    NODE_TRY_CATCH,
    NODE_RETURN,
    NODE_BREAK,
    NODE_CONTINUE,
    NODE_ASSERT,
    NODE_ERROR_STMT,
    NODE_THROW,

    // Definitions
    NODE_FUNC_DEF,
    NODE_CLASS_DEF,
    NODE_STRUCT_DEF,
    NODE_ENUM_DEF,
    NODE_INTERFACE_DEF,
    NODE_TYPE_ALIAS,
    NODE_EXTERN,

    // I/O
    NODE_ASK,
    NODE_READ_FILE,
    NODE_WRITE_FILE,
    NODE_APPEND_FILE,
    NODE_DELETE_FILE,

    // Module
    NODE_USE,

    // Natural mode
    NODE_MODE,
    NODE_PUSH,
    NODE_POP,

    // Lambda / Closure
    NODE_LAMBDA,

    // Method call (receiver.method(args))
    NODE_METHOD_CALL,

    // Phase 20: Generics, Ownership, Async
    NODE_GENERIC_FUNC,     // func map<T>(arr, fn)
    NODE_ASYNC_FUNC,       // async func name(...)
    NODE_AWAIT_EXPR,       // await expr
    NODE_PIPE_EXPR,        // expr |> func
    NODE_OWNERSHIP_DECL,   // own x = ..., borrow x = ...

    NODE_COUNT
} NodeType;

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_EQ, OP_NEQ, OP_LT, OP_GT, OP_LTE, OP_GTE,
    OP_AND, OP_OR,
    OP_IS, OP_ISNT,
    OP_BAND, OP_BOR, OP_BXOR, OP_SHL, OP_SHR,
    OP_IN,
    OP_CONCAT,
    OP_POWER,
} BinOp;

typedef enum {
    UNOP_NEG, UNOP_NOT, UNOP_BNOT,
} UnaryOp;

#define AST_MAX_CHILDREN 256
#define AST_MAX_PARAMS   32

typedef struct ASTNode ASTNode;

typedef struct {
    char *name;
    int type_code;       // declared type (-1 = dynamic)
    ASTNode *default_val;
} ParamInfo;

struct ASTNode {
    NodeType type;
    int line;
    int col;

    union {
        // NODE_INT_LIT
        int64_t int_val;

        // NODE_FLOAT_LIT
        double float_val;

        // NODE_STRING_LIT, NODE_IDENT
        char *str_val;

        // NODE_BOOL_LIT
        int bool_val;

        // NODE_BINARY
        struct { BinOp op; ASTNode *left; ASTNode *right; } binary;

        // NODE_UNARY
        struct { UnaryOp op; ASTNode *operand; } unary;

        // NODE_CALL
        struct {
            char *func_name;
            ASTNode *args[AST_MAX_CHILDREN];
            int arg_count;
            ASTNode *receiver; // for method calls: obj.method()
        } call;

        // NODE_INDEX
        struct { ASTNode *object; ASTNode *index; } index;

        // NODE_DOT
        struct { ASTNode *object; char *field; } dot;

        // NODE_SHOW, NODE_WARN, NODE_ERROR_STMT, NODE_THROW, NODE_RETURN
        struct { ASTNode *value; } single;

        // NODE_LET
        struct {
            char *name;
            int type_code;
            ASTNode *init;
        } let;

        // NODE_ASSIGN
        struct {
            ASTNode *target;
            ASTNode *value;
        } assign;

        // NODE_IF
        struct {
            ASTNode *condition;
            ASTNode *then_body;  // NODE_BLOCK
            ASTNode *else_body;  // NODE_BLOCK or NODE_IF (elif chain) or NULL
        } if_stmt;

        // NODE_WHILE
        struct {
            ASTNode *condition;
            ASTNode *body;
        } while_stmt;

        // NODE_REPEAT
        struct {
            ASTNode *count;
            ASTNode *body;
        } repeat_stmt;

        // NODE_EACH
        struct {
            ASTNode *iterable;
            char *var_name;
            char *index_name; // optional "as item, i"
            ASTNode *body;
        } each_stmt;

        // NODE_FOR
        struct {
            char *var_name;
            ASTNode *start;
            ASTNode *end;
            ASTNode *step; // optional
            ASTNode *body;
        } for_stmt;

        // NODE_MATCH
        struct {
            ASTNode *expr;
            ASTNode *cases[AST_MAX_CHILDREN]; // patterns
            ASTNode *case_bodies[AST_MAX_CHILDREN];
            ASTNode *case_guards[AST_MAX_CHILDREN]; // optional guard: "when condition"
            int case_count;
            ASTNode *else_body; // default case
        } match_stmt;

        // NODE_TRY_CATCH
        struct {
            ASTNode *try_body;
            char *catch_var;
            ASTNode *catch_body;
        } try_catch;

        // NODE_FUNC_DEF
        struct {
            char *name;
            ParamInfo params[AST_MAX_PARAMS];
            int param_count;
            int return_type;
            ASTNode *body;
            int is_variadic;
        } func_def;

        // NODE_CLASS_DEF
        struct {
            char *name;
            char *parent; // inheritance
            ASTNode *methods[AST_MAX_CHILDREN];
            int method_count;
            ASTNode *constructor; // init method
        } class_def;

        // NODE_STRUCT_DEF
        struct {
            char *name;
            char *fields[AST_MAX_PARAMS];
            int field_types[AST_MAX_PARAMS];
            int field_count;
        } struct_def;

        // NODE_ENUM_DEF
        struct {
            char *name;
            char *variants[AST_MAX_CHILDREN];
            int variant_count;
        } enum_def;

        // NODE_INTERFACE_DEF
        struct {
            char *name;
            char *methods[AST_MAX_PARAMS];
            int method_count;
        } iface_def;

        // NODE_TYPE_ALIAS
        struct {
            char *alias_name;
            int base_type;
        } type_alias;

        // NODE_EXTERN
        struct {
            char *name;
            int param_count;
            int return_type;
        } extern_decl;

        // NODE_ASK
        struct {
            ASTNode *prompt;
        } ask;

        // NODE_PROGRAM, NODE_BLOCK
        struct {
            ASTNode *stmts[AST_MAX_CHILDREN];
            int stmt_count;
        } block;

        // NODE_ARRAY_LIT
        struct {
            ASTNode *elements[AST_MAX_CHILDREN];
            int elem_count;
        } array_lit;

        // NODE_DICT_LIT
        struct {
            ASTNode *keys[AST_MAX_CHILDREN];
            ASTNode *values[AST_MAX_CHILDREN];
            int pair_count;
        } dict_lit;

        // NODE_USE
        struct { char *module_name; } use;

        // NODE_MODE
        struct { int is_natural; } mode;

        // NODE_ASSERT
        struct { ASTNode *condition; ASTNode *message; } assert_stmt;

        // NODE_READ_FILE, NODE_WRITE_FILE, NODE_APPEND_FILE, NODE_DELETE_FILE
        struct { ASTNode *path; ASTNode *content; } file_op;

        // NODE_PUSH
        struct { ASTNode *array; ASTNode *value; } push;

        // NODE_POP
        struct { ASTNode *array; } pop;

        // NODE_LAMBDA
        struct {
            ParamInfo params[AST_MAX_PARAMS];
            int param_count;
            ASTNode *body; // single expression or block
        } lambda;

        // NODE_METHOD_CALL
        struct {
            ASTNode *receiver;
            char *method_name;
            ASTNode *args[AST_MAX_CHILDREN];
            int arg_count;
        } method_call;

        // NODE_GENERIC_FUNC (wraps a func_def with type params)
        struct {
            char *type_params[AST_MAX_PARAMS];
            int type_param_count;
            ASTNode *func_node; // the actual NODE_FUNC_DEF
        } generic_func;

        // NODE_ASYNC_FUNC
        struct {
            ASTNode *func_node; // NODE_FUNC_DEF inside
        } async_func;

        // NODE_AWAIT_EXPR
        struct {
            ASTNode *expr;
        } await_expr;

        // NODE_PIPE_EXPR: left |> right
        struct {
            ASTNode *input;
            ASTNode *func;
        } pipe_expr;

        // NODE_OWNERSHIP_DECL
        struct {
            char *name;
            int is_borrow;  // 0=own, 1=borrow
            ASTNode *init;
        } ownership;
    };
};

// ---- AST construction helpers ----
ASTNode *ast_new(NodeType type, int line);
void ast_free(ASTNode *node);

// ---- Parser ----
#include "llvm_lexer.h"
ASTNode *seven_parse(Lexer *lex);

// ---- AST optimization ----
void ast_optimize(ASTNode *node);

// ---- Borrow checker (use-after-move detection) ----
int ast_check_ownership(ASTNode *node);

// ---- AST pretty printer (debug) ----
void ast_print(ASTNode *node, int indent);

#endif
