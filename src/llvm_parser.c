// ============================================================
// SEVEN Language — Recursive Descent Parser
// Tokens → AST (Abstract Syntax Tree)
// ============================================================

#include "llvm_ast.h"
#include "llvm_lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- AST allocation ----

ASTNode *ast_new(NodeType type, int line) {
    ASTNode *n = calloc(1, sizeof(ASTNode));
    n->type = type;
    n->line = line;
    return n;
}

void ast_free(ASTNode *node) {
    if (!node) return;
    switch (node->type) {
        case NODE_STRING_LIT: free(node->str_val); break;
        case NODE_IDENT: free(node->str_val); break;
        case NODE_BINARY:
            ast_free(node->binary.left);
            ast_free(node->binary.right);
            break;
        case NODE_UNARY:
            ast_free(node->unary.operand);
            break;
        case NODE_CALL:
            free(node->call.func_name);
            for (int i = 0; i < node->call.arg_count; i++)
                ast_free(node->call.args[i]);
            ast_free(node->call.receiver);
            break;
        case NODE_PROGRAM:
        case NODE_BLOCK:
            for (int i = 0; i < node->block.stmt_count; i++)
                ast_free(node->block.stmts[i]);
            break;
        case NODE_FUNC_DEF:
            free(node->func_def.name);
            for (int i = 0; i < node->func_def.param_count; i++) {
                free(node->func_def.params[i].name);
                ast_free(node->func_def.params[i].default_val);
            }
            ast_free(node->func_def.body);
            break;
        case NODE_IF:
            ast_free(node->if_stmt.condition);
            ast_free(node->if_stmt.then_body);
            ast_free(node->if_stmt.else_body);
            break;
        case NODE_WHILE:
            ast_free(node->while_stmt.condition);
            ast_free(node->while_stmt.body);
            break;
        case NODE_LET:
            free(node->let.name);
            ast_free(node->let.init);
            break;
        case NODE_ASSIGN:
            ast_free(node->assign.target);
            ast_free(node->assign.value);
            break;
        default: break;
    }
    free(node);
}

// ---- Parser state ----

typedef struct {
    Lexer *lex;
    int had_error;
} Parser;

static Token *peek(Parser *p) { return lexer_peek(p->lex); }
static Token *advance(Parser *p) { return lexer_next(p->lex); }

static int check(Parser *p, SevenTokenType t) {
    return peek(p)->type == t;
}

static int match(Parser *p, SevenTokenType t) {
    if (check(p, t)) { advance(p); return 1; }
    return 0;
}

static Token *expect(Parser *p, SevenTokenType t) {
    if (check(p, t)) return advance(p);
    Token *bad = peek(p);
    fprintf(stderr, "%s:%d:%d: error: expected %s, got %s",
        p->lex->filename, bad->line, bad->col,
        token_type_name(t), token_type_name(bad->type));
    if (bad->value && bad->value[0])
        fprintf(stderr, " '%s'", bad->value);
    fprintf(stderr, "\n");
    p->had_error = 1;
    return peek(p);
}

static void skip_newlines(Parser *p) {
    while (check(p, TOK_NEWLINE)) advance(p);
}

// ---- Forward declarations ----
static ASTNode *parse_expr(Parser *p);
static ASTNode *parse_statement(Parser *p);
static ASTNode *parse_block(Parser *p, SevenTokenType end1, SevenTokenType end2);
static int parse_type(Parser *p);

// ---- Expression parsing (Pratt-style precedence climbing) ----

static ASTNode *parse_primary(Parser *p) {
    Token *t = peek(p);

    switch (t->type) {
        case TOK_INT: {
            advance(p);
            ASTNode *n = ast_new(NODE_INT_LIT, t->line);
            n->int_val = atoll(t->value);
            return n;
        }
        case TOK_FLOAT: {
            advance(p);
            ASTNode *n = ast_new(NODE_FLOAT_LIT, t->line);
            n->float_val = atof(t->value);
            return n;
        }
        case TOK_STRING: {
            advance(p);
            ASTNode *n = ast_new(NODE_STRING_LIT, t->line);
            n->str_val = strdup(t->value);
            return n;
        }
        case TOK_TRUE: {
            advance(p);
            ASTNode *n = ast_new(NODE_BOOL_LIT, t->line);
            n->bool_val = 1;
            return n;
        }
        case TOK_FALSE: {
            advance(p);
            ASTNode *n = ast_new(NODE_BOOL_LIT, t->line);
            n->bool_val = 0;
            return n;
        }
        case TOK_NONE: {
            advance(p);
            return ast_new(NODE_NONE_LIT, t->line);
        }
        case TOK_LPAREN: {
            advance(p);
            ASTNode *expr = parse_expr(p);
            expect(p, TOK_RPAREN);
            return expr;
        }
        case TOK_LBRACKET: {
            advance(p);
            ASTNode *n = ast_new(NODE_ARRAY_LIT, t->line);
            n->array_lit.elem_count = 0;
            if (!check(p, TOK_RBRACKET)) {
                n->array_lit.elements[n->array_lit.elem_count++] = parse_expr(p);
                while (match(p, TOK_COMMA)) {
                    skip_newlines(p);
                    if (check(p, TOK_RBRACKET)) break;
                    if (n->array_lit.elem_count < AST_MAX_CHILDREN)
                        n->array_lit.elements[n->array_lit.elem_count++] = parse_expr(p);
                }
            }
            expect(p, TOK_RBRACKET);
            return n;
        }
        case TOK_LBRACE: {
            advance(p);
            ASTNode *n = ast_new(NODE_DICT_LIT, t->line);
            n->dict_lit.pair_count = 0;
            skip_newlines(p);
            if (!check(p, TOK_RBRACE)) {
                ASTNode *key = parse_expr(p);
                expect(p, TOK_COLON);
                ASTNode *val = parse_expr(p);
                n->dict_lit.keys[0] = key;
                n->dict_lit.values[0] = val;
                n->dict_lit.pair_count = 1;
                while (match(p, TOK_COMMA)) {
                    skip_newlines(p);
                    if (check(p, TOK_RBRACE)) break;
                    int i = n->dict_lit.pair_count;
                    if (i < AST_MAX_CHILDREN) {
                        n->dict_lit.keys[i] = parse_expr(p);
                        expect(p, TOK_COLON);
                        n->dict_lit.values[i] = parse_expr(p);
                        n->dict_lit.pair_count++;
                    }
                }
            }
            skip_newlines(p);
            expect(p, TOK_RBRACE);
            return n;
        }
        case TOK_MINUS: {
            advance(p);
            ASTNode *n = ast_new(NODE_UNARY, t->line);
            n->unary.op = UNOP_NEG;
            n->unary.operand = parse_primary(p);
            return n;
        }
        case TOK_NOT: {
            advance(p);
            ASTNode *n = ast_new(NODE_UNARY, t->line);
            n->unary.op = UNOP_NOT;
            n->unary.operand = parse_primary(p);
            return n;
        }
        case TOK_BNOT: {
            advance(p);
            ASTNode *n = ast_new(NODE_UNARY, t->line);
            n->unary.op = UNOP_BNOT;
            n->unary.operand = parse_primary(p);
            return n;
        }
        case TOK_ASK: {
            advance(p);
            ASTNode *n = ast_new(NODE_ASK, t->line);
            n->ask.prompt = parse_expr(p);
            return n;
        }
        case TOK_AWAIT: {
            advance(p);
            ASTNode *n = ast_new(NODE_AWAIT_EXPR, t->line);
            n->await_expr.expr = parse_expr(p);
            return n;
        }
        case TOK_FUNC: {
            // Lambda: func(x, y) => expr  or  func(x, y) ... end
            if (p->lex->pos + 1 < p->lex->count &&
                p->lex->tokens[p->lex->pos + 1].type == TOK_LPAREN) {
                int save_pos = p->lex->pos;
                advance(p); // skip 'func'
                // Check if there's no name before '(' — anonymous function
                if (check(p, TOK_LPAREN)) {
                    ASTNode *n = ast_new(NODE_LAMBDA, t->line);
                    n->lambda.param_count = 0;
                    advance(p); // skip '('
                    if (!check(p, TOK_RPAREN)) {
                        for (;;) {
                            Token *pn = advance(p);
                            int pi = n->lambda.param_count;
                            n->lambda.params[pi].name = strdup(pn->value);
                            n->lambda.params[pi].type_code = -1;
                            n->lambda.params[pi].default_val = NULL;
                            if (match(p, TOK_COLON))
                                n->lambda.params[pi].type_code = parse_type(p);
                            n->lambda.param_count++;
                            if (!match(p, TOK_COMMA)) break;
                        }
                    }
                    expect(p, TOK_RPAREN);
                    if (match(p, TOK_FAT_ARROW)) {
                        // Single-expression lambda: func(x) => x * 2
                        ASTNode *body = ast_new(NODE_RETURN, t->line);
                        body->single.value = parse_expr(p);
                        ASTNode *block = ast_new(NODE_BLOCK, t->line);
                        block->block.stmts[0] = body;
                        block->block.stmt_count = 1;
                        n->lambda.body = block;
                    } else {
                        // Block lambda: func(x) ... end
                        skip_newlines(p);
                        n->lambda.body = parse_block(p, TOK_END, TOK_DONE);
                        if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
                    }
                    return n;
                }
                // Not a lambda — restore and fall through to default
                p->lex->pos = save_pos;
            }
            goto parse_as_expr_primary;
        }
        case TOK_NEW: {
            advance(p);
            ASTNode *n = ast_new(NODE_CALL, t->line);
            Token *name = advance(p);
            n->call.func_name = strdup(name->value);
            n->call.arg_count = 0;
            if (match(p, TOK_LPAREN)) {
                if (!check(p, TOK_RPAREN)) {
                    n->call.args[n->call.arg_count++] = parse_expr(p);
                    while (match(p, TOK_COMMA)) {
                        if (n->call.arg_count < AST_MAX_CHILDREN)
                            n->call.args[n->call.arg_count++] = parse_expr(p);
                    }
                }
                expect(p, TOK_RPAREN);
            }
            return n;
        }
        default:
        parse_as_expr_primary: {
            // Identifier or keyword-as-identifier
            if (t->type == TOK_IDENT || t->value) {
                advance(p);
                // Function call: name(args)
                if (check(p, TOK_LPAREN)) {
                    advance(p);
                    ASTNode *n = ast_new(NODE_CALL, t->line);
                    n->call.func_name = strdup(t->value);
                    n->call.arg_count = 0;
                    if (!check(p, TOK_RPAREN)) {
                        n->call.args[n->call.arg_count++] = parse_expr(p);
                        while (match(p, TOK_COMMA)) {
                            if (n->call.arg_count < AST_MAX_CHILDREN)
                                n->call.args[n->call.arg_count++] = parse_expr(p);
                        }
                    }
                    expect(p, TOK_RPAREN);
                    return n;
                }
                ASTNode *n = ast_new(NODE_IDENT, t->line);
                n->str_val = strdup(t->value);
                return n;
            }
            fprintf(stderr, "%s:%d:%d: error: unexpected token %s",
                p->lex->filename, t->line, t->col, token_type_name(t->type));
            if (t->value && t->value[0]) fprintf(stderr, " '%s'", t->value);
            fprintf(stderr, "\n");
            p->had_error = 1;
            advance(p);
            return ast_new(NODE_NONE_LIT, t->line);
        }
    }
}

// Postfix: indexing [], dot access, method calls
static ASTNode *parse_postfix(Parser *p) {
    ASTNode *expr = parse_primary(p);
    for (;;) {
        if (check(p, TOK_LBRACKET)) {
            advance(p);
            ASTNode *idx = parse_expr(p);
            expect(p, TOK_RBRACKET);
            ASTNode *n = ast_new(NODE_INDEX, expr->line);
            n->index.object = expr;
            n->index.index = idx;
            expr = n;
        } else if (check(p, TOK_DOT)) {
            advance(p);
            Token *field = advance(p);
            if (check(p, TOK_LPAREN)) {
                // Method call: obj.method(args)
                advance(p);
                ASTNode *n = ast_new(NODE_CALL, field->line);
                n->call.func_name = strdup(field->value);
                n->call.receiver = expr;
                n->call.arg_count = 0;
                if (!check(p, TOK_RPAREN)) {
                    n->call.args[n->call.arg_count++] = parse_expr(p);
                    while (match(p, TOK_COMMA)) {
                        if (n->call.arg_count < AST_MAX_CHILDREN)
                            n->call.args[n->call.arg_count++] = parse_expr(p);
                    }
                }
                expect(p, TOK_RPAREN);
                expr = n;
            } else {
                ASTNode *n = ast_new(NODE_DOT, field->line);
                n->dot.object = expr;
                n->dot.field = strdup(field->value);
                expr = n;
            }
        } else {
            break;
        }
    }
    return expr;
}

// Binary operators with precedence climbing
static int get_precedence(Parser *p) {
    switch (peek(p)->type) {
        case TOK_OR:                return 1;
        case TOK_AND:               return 2;
        case TOK_BOR:               return 3;
        case TOK_BXOR:              return 4;
        case TOK_BAND:              return 5;
        case TOK_EQ: case TOK_NEQ:
        case TOK_IS: case TOK_ISNT:
        case TOK_EQUALS:            return 6;
        case TOK_LT: case TOK_GT:
        case TOK_LTE: case TOK_GTE:
        case TOK_ABOVE: case TOK_BELOW:
        case TOK_ATLEAST: case TOK_ATMOST:
        case TOK_IN:                return 7;
        case TOK_SHL: case TOK_SHR: return 8;
        case TOK_PLUS: case TOK_MINUS: return 9;
        case TOK_STAR: case TOK_SLASH:
        case TOK_PERCENT:           return 10;
        case TOK_STARSTAR:          return 11;
        default:                    return -1;
    }
}

static BinOp token_to_binop(SevenTokenType t) {
    switch (t) {
        case TOK_PLUS:    return OP_ADD;
        case TOK_MINUS:   return OP_SUB;
        case TOK_STAR:    return OP_MUL;
        case TOK_SLASH:   return OP_DIV;
        case TOK_PERCENT: return OP_MOD;
        case TOK_EQ: case TOK_EQUALS: return OP_EQ;
        case TOK_NEQ:     return OP_NEQ;
        case TOK_LT: case TOK_BELOW: return OP_LT;
        case TOK_GT: case TOK_ABOVE: return OP_GT;
        case TOK_LTE: case TOK_ATLEAST: return OP_LTE;
        case TOK_GTE: case TOK_ATMOST: return OP_GTE;
        case TOK_AND:     return OP_AND;
        case TOK_OR:      return OP_OR;
        case TOK_IS:      return OP_IS;
        case TOK_ISNT:    return OP_ISNT;
        case TOK_BAND:    return OP_BAND;
        case TOK_BOR:     return OP_BOR;
        case TOK_BXOR:    return OP_BXOR;
        case TOK_SHL:     return OP_SHL;
        case TOK_SHR:     return OP_SHR;
        case TOK_IN:      return OP_IN;
        case TOK_STARSTAR: return OP_POWER;
        default:          return OP_ADD;
    }
}

static ASTNode *parse_expr_prec(Parser *p, int min_prec) {
    ASTNode *left = parse_postfix(p);
    for (;;) {
        int prec = get_precedence(p);
        if (prec < min_prec) break;
        Token *op_tok = advance(p);
        BinOp op = token_to_binop(op_tok->type);
        ASTNode *right = parse_expr_prec(p, prec + 1);
        ASTNode *n = ast_new(NODE_BINARY, op_tok->line);
        n->binary.op = op;
        n->binary.left = left;
        n->binary.right = right;
        left = n;
    }
    return left;
}

static ASTNode *parse_expr(Parser *p) {
    ASTNode *left = parse_expr_prec(p, 1);
    // Pipe operator: expr |> func (syntactic sugar for func(expr))
    while (check(p, TOK_PIPE) &&
           p->lex->pos + 1 < p->lex->count &&
           p->lex->tokens[p->lex->pos + 1].type == TOK_GT) {
        advance(p); // skip |
        advance(p); // skip >
        ASTNode *fn = parse_postfix(p);
        ASTNode *pipe = ast_new(NODE_PIPE_EXPR, left->line);
        pipe->pipe_expr.input = left;
        pipe->pipe_expr.func = fn;
        left = pipe;
    }
    return left;
}

// ---- Parse type annotation ----
static int parse_type(Parser *p) {
    Token *t = advance(p);
    if (!t->value) return -1;
    const char *v = t->value;
    if (strcmp(v, "int") == 0 || strcmp(v, "int?") == 0) return 0;
    if (strcmp(v, "str") == 0 || strcmp(v, "string") == 0 ||
        strcmp(v, "str?") == 0 || strcmp(v, "string?") == 0) return 1;
    if (strcmp(v, "float") == 0 || strcmp(v, "float?") == 0) return 5;
    if (strcmp(v, "bool") == 0 || strcmp(v, "bool?") == 0) return 0;
    if (strcmp(v, "array") == 0 || strcmp(v, "array?") == 0) return 2;
    if (strcmp(v, "dict") == 0 || strcmp(v, "dict?") == 0) return 3;
    if (strcmp(v, "object") == 0 || strcmp(v, "object?") == 0) return 4;
    return -1; // dynamic
}

// ---- Statement parsing ----

static ASTNode *parse_block(Parser *p, SevenTokenType end1, SevenTokenType end2) {
    ASTNode *block = ast_new(NODE_BLOCK, peek(p)->line);
    block->block.stmt_count = 0;
    skip_newlines(p);
    while (!check(p, end1) && !check(p, end2) &&
           !check(p, TOK_EOF) && !check(p, TOK_ELSE) && !check(p, TOK_ELIF) &&
           !check(p, TOK_CATCH)) {
        ASTNode *stmt = parse_statement(p);
        if (stmt && block->block.stmt_count < AST_MAX_CHILDREN)
            block->block.stmts[block->block.stmt_count++] = stmt;
        skip_newlines(p);
    }
    return block;
}

static ASTNode *parse_if(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'if' or 'elif'
    ASTNode *n = ast_new(NODE_IF, line);
    n->if_stmt.condition = parse_expr(p);
    skip_newlines(p);
    n->if_stmt.then_body = parse_block(p, TOK_END, TOK_DONE);
    if (check(p, TOK_ELIF)) {
        n->if_stmt.else_body = parse_if(p); // recursive elif chain
    } else if (match(p, TOK_ELSE)) {
        skip_newlines(p);
        n->if_stmt.else_body = parse_block(p, TOK_END, TOK_DONE);
        if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    } else {
        n->if_stmt.else_body = NULL;
        if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    }
    return n;
}

static ASTNode *parse_while(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'while'
    ASTNode *n = ast_new(NODE_WHILE, line);
    n->while_stmt.condition = parse_expr(p);
    skip_newlines(p);
    n->while_stmt.body = parse_block(p, TOK_END, TOK_DONE);
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    return n;
}

static ASTNode *parse_repeat(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'repeat'
    ASTNode *n = ast_new(NODE_REPEAT, line);
    n->repeat_stmt.count = parse_expr(p);
    match(p, TOK_TIMES); // optional 'times'
    skip_newlines(p);
    n->repeat_stmt.body = parse_block(p, TOK_END, TOK_DONE);
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    return n;
}

static ASTNode *parse_each(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'each'
    ASTNode *n = ast_new(NODE_EACH, line);
    n->each_stmt.iterable = parse_expr(p);
    expect(p, TOK_AS);
    Token *var = advance(p);
    n->each_stmt.var_name = strdup(var->value);
    n->each_stmt.index_name = NULL;
    if (match(p, TOK_COMMA)) {
        // each arr as idx, val — first is index, second is value
        n->each_stmt.index_name = n->each_stmt.var_name;
        Token *val_tok = advance(p);
        n->each_stmt.var_name = strdup(val_tok->value);
    }
    skip_newlines(p);
    n->each_stmt.body = parse_block(p, TOK_END, TOK_DONE);
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    return n;
}

static ASTNode *parse_func_def(Parser *p) {
    int line = peek(p)->line;
    int is_async = check(p, TOK_ASYNC);
    if (is_async) advance(p); // skip 'async'
    advance(p); // skip 'func'
    Token *name = advance(p);
    ASTNode *n = ast_new(NODE_FUNC_DEF, line);
    n->func_def.name = strdup(name->value);
    n->func_def.param_count = 0;
    n->func_def.return_type = -1;
    n->func_def.is_variadic = 0;

    // Generics: func name<T, U>(...)
    char *type_params[AST_MAX_PARAMS];
    int type_param_count = 0;
    if (check(p, TOK_LT)) {
        advance(p);
        while (!check(p, TOK_GT) && !check(p, TOK_EOF)) {
            Token *tp = advance(p);
            if (type_param_count < AST_MAX_PARAMS)
                type_params[type_param_count++] = strdup(tp->value);
            if (!match(p, TOK_COMMA)) break;
        }
        expect(p, TOK_GT);
    }

    if (match(p, TOK_LPAREN)) {
        if (!check(p, TOK_RPAREN)) {
            for (;;) {
                if (check(p, TOK_MANY)) {
                    advance(p);
                    n->func_def.is_variadic = 1;
                }
                if (check(p, TOK_BORROW) || check(p, TOK_MOVE))
                    advance(p);
                Token *pname = advance(p);
                int pi = n->func_def.param_count;
                n->func_def.params[pi].name = strdup(pname->value);
                n->func_def.params[pi].type_code = -1;
                n->func_def.params[pi].default_val = NULL;
                if (match(p, TOK_COLON))
                    n->func_def.params[pi].type_code = parse_type(p);
                if (match(p, TOK_ASSIGN))
                    n->func_def.params[pi].default_val = parse_expr(p);
                n->func_def.param_count++;
                if (!match(p, TOK_COMMA)) break;
            }
        }
        expect(p, TOK_RPAREN);
    }

    if (match(p, TOK_ARROW))
        n->func_def.return_type = parse_type(p);

    skip_newlines(p);
    n->func_def.body = parse_block(p, TOK_END, TOK_DONE);
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);

    // Wrap in generic_func node if type params exist
    if (type_param_count > 0) {
        ASTNode *gn = ast_new(NODE_GENERIC_FUNC, line);
        gn->generic_func.func_node = n;
        gn->generic_func.type_param_count = type_param_count;
        for (int i = 0; i < type_param_count; i++)
            gn->generic_func.type_params[i] = type_params[i];
        n = gn;
    }
    // Wrap in async node if async
    if (is_async) {
        ASTNode *an = ast_new(NODE_ASYNC_FUNC, line);
        an->async_func.func_node = n;
        n = an;
    }
    return n;
}

static ASTNode *parse_match(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'match'
    ASTNode *n = ast_new(NODE_MATCH, line);
    n->match_stmt.expr = parse_expr(p);
    n->match_stmt.case_count = 0;
    n->match_stmt.else_body = NULL;
    skip_newlines(p);

    while (check(p, TOK_CASE)) {
        advance(p); // skip 'case'
        int ci = n->match_stmt.case_count;
        n->match_stmt.cases[ci] = parse_expr(p);
        n->match_stmt.case_guards[ci] = NULL;
        // Guard clause: case value when condition
        if (check(p, TOK_WHEN)) {
            advance(p);
            n->match_stmt.case_guards[ci] = parse_expr(p);
        }
        skip_newlines(p);
        n->match_stmt.case_bodies[ci] = parse_block(p, TOK_END, TOK_CASE);
        // Consume 'end' if present (case body terminator)
        if (check(p, TOK_END)) advance(p);
        n->match_stmt.case_count++;
        skip_newlines(p);
    }

    if (match(p, TOK_ELSE)) {
        skip_newlines(p);
        n->match_stmt.else_body = parse_block(p, TOK_END, TOK_DONE);
    }
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    return n;
}

static ASTNode *parse_try_catch(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'try'
    ASTNode *n = ast_new(NODE_TRY_CATCH, line);
    skip_newlines(p);
    n->try_catch.try_body = parse_block(p, TOK_CATCH, TOK_EOF);
    n->try_catch.catch_var = NULL;
    if (match(p, TOK_CATCH)) {
        if (check(p, TOK_IDENT)) {
            Token *cv = advance(p);
            n->try_catch.catch_var = strdup(cv->value);
        }
        skip_newlines(p);
        n->try_catch.catch_body = parse_block(p, TOK_END, TOK_DONE);
    }
    if (check(p, TOK_END) || check(p, TOK_DONE)) advance(p);
    return n;
}

static ASTNode *parse_class_def(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'class'
    Token *name = advance(p);
    ASTNode *n = ast_new(NODE_CLASS_DEF, line);
    n->class_def.name = strdup(name->value);
    n->class_def.parent = NULL;
    n->class_def.method_count = 0;
    n->class_def.constructor = NULL;

    if (match(p, TOK_LT)) {
        Token *parent = advance(p);
        n->class_def.parent = strdup(parent->value);
    }
    skip_newlines(p);

    while (!check(p, TOK_END) && !check(p, TOK_EOF)) {
        if (check(p, TOK_FUNC)) {
            ASTNode *method = parse_func_def(p);
            if (n->class_def.method_count < AST_MAX_CHILDREN)
                n->class_def.methods[n->class_def.method_count++] = method;
        } else if (check(p, TOK_NEWLINE)) {
            advance(p);
        } else {
            advance(p);
        }
        skip_newlines(p);
    }
    if (check(p, TOK_END)) advance(p);
    return n;
}

static ASTNode *parse_struct_def(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'struct'
    Token *name = advance(p);
    ASTNode *n = ast_new(NODE_STRUCT_DEF, line);
    n->struct_def.name = strdup(name->value);
    n->struct_def.field_count = 0;
    skip_newlines(p);

    while (!check(p, TOK_END) && !check(p, TOK_EOF)) {
        if (check(p, TOK_NEWLINE)) { advance(p); continue; }
        Token *fname = advance(p);
        int fi = n->struct_def.field_count;
        n->struct_def.fields[fi] = strdup(fname->value);
        n->struct_def.field_types[fi] = -1;
        if (match(p, TOK_COLON))
            n->struct_def.field_types[fi] = parse_type(p);
        n->struct_def.field_count++;
        skip_newlines(p);
    }
    if (check(p, TOK_END)) advance(p);
    return n;
}

static ASTNode *parse_enum_def(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'enum'
    Token *name = advance(p);
    ASTNode *n = ast_new(NODE_ENUM_DEF, line);
    n->enum_def.name = strdup(name->value);
    n->enum_def.variant_count = 0;
    skip_newlines(p);

    while (!check(p, TOK_END) && !check(p, TOK_EOF)) {
        if (check(p, TOK_NEWLINE)) { advance(p); continue; }
        Token *vname = advance(p);
        if (n->enum_def.variant_count < AST_MAX_CHILDREN)
            n->enum_def.variants[n->enum_def.variant_count++] = strdup(vname->value);
        match(p, TOK_COMMA);
        skip_newlines(p);
    }
    if (check(p, TOK_END)) advance(p);
    return n;
}

static ASTNode *parse_interface_def(Parser *p) {
    int line = peek(p)->line;
    advance(p); // skip 'interface'
    Token *name = advance(p);
    ASTNode *n = ast_new(NODE_INTERFACE_DEF, line);
    n->iface_def.name = strdup(name->value);
    n->iface_def.method_count = 0;
    skip_newlines(p);

    while (!check(p, TOK_END) && !check(p, TOK_EOF)) {
        if (check(p, TOK_NEWLINE)) { advance(p); continue; }
        if (match(p, TOK_FUNC)) {
            Token *mname = advance(p);
            if (n->iface_def.method_count < AST_MAX_PARAMS)
                n->iface_def.methods[n->iface_def.method_count++] = strdup(mname->value);
            // skip to end of line (params etc)
            while (!check(p, TOK_NEWLINE) && !check(p, TOK_EOF)) advance(p);
        } else {
            advance(p);
        }
        skip_newlines(p);
    }
    if (check(p, TOK_END)) advance(p);
    return n;
}

static ASTNode *parse_statement(Parser *p) {
    skip_newlines(p);
    Token *t = peek(p);

    switch (t->type) {
        case TOK_SHOW:
        case TOK_SAY: {
            advance(p);
            ASTNode *n = ast_new(NODE_SHOW, t->line);
            n->single.value = parse_expr(p);
            return n;
        }
        case TOK_WARN: {
            advance(p);
            ASTNode *n = ast_new(NODE_WARN, t->line);
            n->single.value = parse_expr(p);
            return n;
        }
        case TOK_ERRORSTMT: {
            advance(p);
            ASTNode *n = ast_new(NODE_ERROR_STMT, t->line);
            n->single.value = parse_expr(p);
            return n;
        }
        case TOK_THROW: {
            advance(p);
            ASTNode *n = ast_new(NODE_THROW, t->line);
            n->single.value = parse_expr(p);
            return n;
        }
        case TOK_RETURN: {
            advance(p);
            ASTNode *n = ast_new(NODE_RETURN, t->line);
            if (!check(p, TOK_NEWLINE) && !check(p, TOK_EOF) && !check(p, TOK_END))
                n->single.value = parse_expr(p);
            else
                n->single.value = NULL;
            return n;
        }
        case TOK_BREAKOUT: {
            advance(p);
            return ast_new(NODE_BREAK, t->line);
        }
        case TOK_SKIP: {
            advance(p);
            return ast_new(NODE_CONTINUE, t->line);
        }
        case TOK_IF:
        case TOK_CHECK:
            return parse_if(p);
        case TOK_WHILE:
        case TOK_KEEP:
            return parse_while(p);
        case TOK_REPEAT:
            return parse_repeat(p);
        case TOK_EACH:
            return parse_each(p);
        case TOK_ASYNC:
        case TOK_FUNC:
        case TOK_DEFINE:
            return parse_func_def(p);
        case TOK_MATCH:
            return parse_match(p);
        case TOK_TRY:
            return parse_try_catch(p);
        case TOK_CLASS:
            return parse_class_def(p);
        case TOK_STRUCT:
            return parse_struct_def(p);
        case TOK_ENUM:
            return parse_enum_def(p);
        case TOK_INTERFACE:
            return parse_interface_def(p);
        case TOK_ASSERT: {
            advance(p);
            ASTNode *n = ast_new(NODE_ASSERT, t->line);
            if (match(p, TOK_LPAREN)) {
                n->assert_stmt.condition = parse_expr(p);
                n->assert_stmt.message = NULL;
                if (match(p, TOK_COMMA))
                    n->assert_stmt.message = parse_expr(p);
                expect(p, TOK_RPAREN);
            } else {
                n->assert_stmt.condition = parse_expr(p);
                n->assert_stmt.message = NULL;
            }
            return n;
        }
        case TOK_USE: {
            advance(p);
            Token *mod = advance(p);
            ASTNode *n = ast_new(NODE_USE, t->line);
            n->use.module_name = strdup(mod->value);
            return n;
        }
        case TOK_EXTERN: {
            advance(p);
            Token *nm = advance(p);
            ASTNode *n = ast_new(NODE_EXTERN, t->line);
            n->extern_decl.name = strdup(nm->value);
            n->extern_decl.param_count = 0;
            if (match(p, TOK_LPAREN)) {
                while (!check(p, TOK_RPAREN) && !check(p, TOK_EOF)) {
                    advance(p); // skip param type/name
                    n->extern_decl.param_count++;
                    if (!match(p, TOK_COMMA)) break;
                }
                expect(p, TOK_RPAREN);
            }
            n->extern_decl.return_type = -1;
            if (match(p, TOK_ARROW))
                n->extern_decl.return_type = parse_type(p);
            return n;
        }
        case TOK_TYPE_KW: {
            // type alias: type Name = BaseType
            if (p->lex->pos + 2 < p->lex->count &&
                p->lex->tokens[p->lex->pos + 1].type == TOK_IDENT &&
                p->lex->tokens[p->lex->pos + 2].type == TOK_ASSIGN) {
                advance(p); // skip 'type'
                Token *nm = advance(p);
                advance(p); // skip '='
                Token *base = advance(p);
                ASTNode *n = ast_new(NODE_TYPE_ALIAS, t->line);
                n->type_alias.alias_name = strdup(nm->value);
                int code = -1;
                if (strcmp(base->value, "int") == 0) code = 0;
                else if (strcmp(base->value, "str") == 0 || strcmp(base->value, "string") == 0) code = 1;
                else if (strcmp(base->value, "float") == 0) code = 5;
                else if (strcmp(base->value, "array") == 0) code = 2;
                else if (strcmp(base->value, "dict") == 0) code = 3;
                else if (strcmp(base->value, "object") == 0) code = 4;
                n->type_alias.base_type = code;
                return n;
            }
            goto parse_as_expr;
        }
        case TOK_MODE: {
            advance(p);
            ASTNode *n = ast_new(NODE_MODE, t->line);
            Token *mt = advance(p);
            n->mode.is_natural = (mt->type == TOK_NATURAL) ? 1 : 0;
            return n;
        }
        // let x = expr  or  let x: type = expr
        case TOK_SET: {
            advance(p); // skip 'set'
            Token *nm = advance(p);
            ASTNode *n = ast_new(NODE_LET, t->line);
            n->let.name = strdup(nm->value);
            n->let.type_code = -1;
            if (match(p, TOK_COLON))
                n->let.type_code = parse_type(p);
            if (match(p, TOK_TO) || match(p, TOK_ASSIGN))
                n->let.init = parse_expr(p);
            else
                n->let.init = NULL;
            return n;
        }
        case TOK_OWN:
        case TOK_BORROW: {
            int is_borrow = (t->type == TOK_BORROW) ? 1 : 0;
            advance(p);
            Token *nm = advance(p);
            ASTNode *n = ast_new(NODE_OWNERSHIP_DECL, t->line);
            n->ownership.name = strdup(nm->value);
            n->ownership.is_borrow = is_borrow;
            n->ownership.init = NULL;
            if (match(p, TOK_ASSIGN) || match(p, TOK_TO))
                n->ownership.init = parse_expr(p);
            return n;
        }
        case TOK_MOVE: {
            advance(p);
            Token *nm = advance(p);
            ASTNode *n = ast_new(NODE_OWNERSHIP_DECL, t->line);
            n->ownership.name = strdup(nm->value);
            n->ownership.is_borrow = 0;
            n->ownership.init = NULL;
            if (match(p, TOK_TO)) {
                // move x to y — reassign ownership
                n->ownership.init = parse_expr(p);
            }
            return n;
        }
        case TOK_PUSH: {
            advance(p);
            ASTNode *val = parse_expr(p);
            ASTNode *arr = NULL;
            if (match(p, TOK_INTO) || match(p, TOK_TO))
                arr = parse_expr(p);
            ASTNode *n = ast_new(NODE_PUSH, t->line);
            n->push.value = val;
            n->push.array = arr;
            return n;
        }
        case TOK_EOF:
            return NULL;
        default:
        parse_as_expr: {
            // Assignment or expression statement
            ASTNode *expr = parse_expr(p);
            if (expr && expr->type == NODE_IDENT &&
                (check(p, TOK_ASSIGN) || check(p, TOK_COLON))) {
                char *name = strdup(expr->str_val);
                int tcode = -1;
                if (match(p, TOK_COLON))
                    tcode = parse_type(p);
                if (match(p, TOK_ASSIGN) || match(p, TOK_TO)) {
                    ASTNode *val = parse_expr(p);
                    ASTNode *n = ast_new(NODE_LET, t->line);
                    n->let.name = name;
                    n->let.type_code = tcode;
                    n->let.init = val;
                    ast_free(expr);
                    return n;
                }
                free(name);
            }
            // Index/dot assignment: a[i] = expr, obj.field = expr
            if (expr && (expr->type == NODE_INDEX || expr->type == NODE_DOT) &&
                match(p, TOK_ASSIGN)) {
                ASTNode *val = parse_expr(p);
                ASTNode *n = ast_new(NODE_ASSIGN, t->line);
                n->assign.target = expr;
                n->assign.value = val;
                return n;
            }
            return expr;
        }
    }
}

// ---- Top-level parser ----

ASTNode *seven_parse(Lexer *lex) {
    Parser p = { .lex = lex, .had_error = 0 };
    ASTNode *program = ast_new(NODE_PROGRAM, 1);
    program->block.stmt_count = 0;

    skip_newlines(&p);
    while (!check(&p, TOK_EOF)) {
        ASTNode *stmt = parse_statement(&p);
        if (stmt && program->block.stmt_count < AST_MAX_CHILDREN)
            program->block.stmts[program->block.stmt_count++] = stmt;
        skip_newlines(&p);
    }
    return program;
}

// ---- AST optimization: constant folding + dead code elimination ----

static ASTNode *ast_fold(ASTNode *node) {
    if (!node) return node;

    switch (node->type) {
    case NODE_BINARY:
        node->binary.left = ast_fold(node->binary.left);
        node->binary.right = ast_fold(node->binary.right);
        // Fold int op int → int
        if (node->binary.left && node->binary.left->type == NODE_INT_LIT &&
            node->binary.right && node->binary.right->type == NODE_INT_LIT) {
            int64_t l = node->binary.left->int_val;
            int64_t r = node->binary.right->int_val;
            int64_t result = 0;
            int can_fold = 1;
            switch (node->binary.op) {
            case OP_ADD: result = l + r; break;
            case OP_SUB: result = l - r; break;
            case OP_MUL: result = l * r; break;
            case OP_DIV: if (r != 0) result = l / r; else can_fold = 0; break;
            case OP_MOD: if (r != 0) result = l % r; else can_fold = 0; break;
            case OP_EQ: result = (l == r); break;
            case OP_NEQ: result = (l != r); break;
            case OP_LT: result = (l < r); break;
            case OP_GT: result = (l > r); break;
            case OP_LTE: result = (l <= r); break;
            case OP_GTE: result = (l >= r); break;
            case OP_BAND: result = l & r; break;
            case OP_BOR: result = l | r; break;
            case OP_BXOR: result = l ^ r; break;
            case OP_SHL: result = l << r; break;
            case OP_SHR: result = l >> r; break;
            case OP_POWER: {
                result = 1;
                for (int64_t i = 0; i < r; i++) result *= l;
                break;
            }
            default: can_fold = 0; break;
            }
            if (can_fold) {
                int line = node->line;
                ast_free(node->binary.left);
                ast_free(node->binary.right);
                node->type = NODE_INT_LIT;
                node->int_val = result;
                node->line = line;
            }
        }
        break;
    case NODE_UNARY:
        node->unary.operand = ast_fold(node->unary.operand);
        if (node->unary.operand && node->unary.operand->type == NODE_INT_LIT) {
            int64_t v = node->unary.operand->int_val;
            if (node->unary.op == UNOP_NEG) {
                ast_free(node->unary.operand);
                node->type = NODE_INT_LIT;
                node->int_val = -v;
            } else if (node->unary.op == UNOP_BNOT) {
                ast_free(node->unary.operand);
                node->type = NODE_INT_LIT;
                node->int_val = ~v;
            }
        }
        break;
    case NODE_IF:
        node->if_stmt.condition = ast_fold(node->if_stmt.condition);
        // Dead branch elimination: if constant true/false
        if (node->if_stmt.condition && node->if_stmt.condition->type == NODE_BOOL_LIT) {
            if (node->if_stmt.condition->bool_val) {
                // Always true: replace with then body
                ASTNode *body = node->if_stmt.then_body;
                ast_free(node->if_stmt.condition);
                ast_free(node->if_stmt.else_body);
                *node = *body;
                free(body);
                ast_fold(node);
                return node;
            } else {
                // Always false: replace with else body (or nothing)
                ASTNode *body = node->if_stmt.else_body;
                ast_free(node->if_stmt.condition);
                ast_free(node->if_stmt.then_body);
                if (body) {
                    *node = *body;
                    free(body);
                    ast_fold(node);
                } else {
                    node->type = NODE_BLOCK;
                    node->block.stmt_count = 0;
                }
                return node;
            }
        }
        ast_fold(node->if_stmt.then_body);
        ast_fold(node->if_stmt.else_body);
        break;
    case NODE_BLOCK:
    case NODE_PROGRAM:
        for (int i = 0; i < node->block.stmt_count; i++)
            node->block.stmts[i] = ast_fold(node->block.stmts[i]);
        break;
    case NODE_SHOW:
    case NODE_WARN:
    case NODE_RETURN:
    case NODE_THROW:
    case NODE_ERROR_STMT:
        node->single.value = ast_fold(node->single.value);
        break;
    case NODE_LET:
        node->let.init = ast_fold(node->let.init);
        break;
    case NODE_ASSIGN:
        node->assign.value = ast_fold(node->assign.value);
        break;
    case NODE_WHILE:
        node->while_stmt.condition = ast_fold(node->while_stmt.condition);
        ast_fold(node->while_stmt.body);
        break;
    case NODE_REPEAT:
        node->repeat_stmt.count = ast_fold(node->repeat_stmt.count);
        ast_fold(node->repeat_stmt.body);
        break;
    case NODE_CALL:
        for (int i = 0; i < node->call.arg_count; i++)
            node->call.args[i] = ast_fold(node->call.args[i]);
        break;
    case NODE_FUNC_DEF:
        ast_fold(node->func_def.body);
        break;
    default:
        break;
    }
    return node;
}

void ast_optimize(ASTNode *node) {
    if (!node) return;
    ast_fold(node);
}

// ---- Borrow checker: use-after-move detection ----

#define BC_MAX_VARS 256
typedef struct {
    char *name;
    int moved;     // 1 if moved away
    int line;      // line of move
} BCVar;

typedef struct {
    BCVar vars[BC_MAX_VARS];
    int count;
    int errors;
} BCContext;

static BCVar *bc_find(BCContext *ctx, const char *name) {
    for (int i = ctx->count - 1; i >= 0; i--)
        if (strcmp(ctx->vars[i].name, name) == 0) return &ctx->vars[i];
    return NULL;
}

static void bc_declare(BCContext *ctx, const char *name) {
    if (ctx->count < BC_MAX_VARS) {
        ctx->vars[ctx->count].name = strdup(name);
        ctx->vars[ctx->count].moved = 0;
        ctx->vars[ctx->count].line = 0;
        ctx->count++;
    }
}

static void bc_check_use(BCContext *ctx, const char *name, int line) {
    BCVar *v = bc_find(ctx, name);
    if (v && v->moved) {
        fprintf(stderr, "ownership error at line %d: variable '%s' used after move (moved at line %d)\n",
            line, name, v->line);
        ctx->errors++;
    }
}

static void bc_check_expr(BCContext *ctx, ASTNode *node);
static void bc_check_stmt(BCContext *ctx, ASTNode *node);

static void bc_check_expr(BCContext *ctx, ASTNode *node) {
    if (!node) return;
    switch (node->type) {
    case NODE_IDENT:
        bc_check_use(ctx, node->str_val, node->line);
        break;
    case NODE_BINARY:
        bc_check_expr(ctx, node->binary.left);
        bc_check_expr(ctx, node->binary.right);
        break;
    case NODE_UNARY:
        bc_check_expr(ctx, node->unary.operand);
        break;
    case NODE_CALL:
        for (int i = 0; i < node->call.arg_count; i++)
            bc_check_expr(ctx, node->call.args[i]);
        break;
    case NODE_INDEX:
        bc_check_expr(ctx, node->index.object);
        bc_check_expr(ctx, node->index.index);
        break;
    case NODE_DOT:
        bc_check_expr(ctx, node->dot.object);
        break;
    default:
        break;
    }
}

static void bc_check_stmt(BCContext *ctx, ASTNode *node) {
    if (!node) return;
    switch (node->type) {
    case NODE_OWNERSHIP_DECL: {
        // Check if this is a "move x" (ownership transfer) or "own x = ..." (declaration)
        BCVar *existing = bc_find(ctx, node->ownership.name);
        if (existing && !node->ownership.is_borrow && node->ownership.init) {
            // "move x to y" — mark x as moved
            existing->moved = 1;
            existing->line = node->line;
        }
        if (!existing) {
            bc_declare(ctx, node->ownership.name);
        }
        if (node->ownership.init) bc_check_expr(ctx, node->ownership.init);
        break;
    }
    case NODE_LET:
        bc_declare(ctx, node->let.name);
        if (node->let.init) bc_check_expr(ctx, node->let.init);
        break;
    case NODE_ASSIGN:
        // Check if target is "move x" pattern — the parser emits this as NODE_OWNERSHIP_DECL
        if (node->assign.value) bc_check_expr(ctx, node->assign.value);
        break;
    case NODE_SHOW:
    case NODE_WARN:
    case NODE_RETURN:
    case NODE_THROW:
        if (node->single.value) bc_check_expr(ctx, node->single.value);
        break;
    case NODE_IF:
        bc_check_expr(ctx, node->if_stmt.condition);
        bc_check_stmt(ctx, node->if_stmt.then_body);
        bc_check_stmt(ctx, node->if_stmt.else_body);
        break;
    case NODE_WHILE:
        bc_check_expr(ctx, node->while_stmt.condition);
        bc_check_stmt(ctx, node->while_stmt.body);
        break;
    case NODE_BLOCK:
    case NODE_PROGRAM:
        for (int i = 0; i < node->block.stmt_count; i++) {
            ASTNode *s = node->block.stmts[i];
            // Handle "move var" — check for use/move pattern
            if (s && s->type == NODE_OWNERSHIP_DECL && !s->ownership.is_borrow) {
                // "own x = expr" — mark x as owned
                bc_check_stmt(ctx, s);
            } else if (s && s->type == NODE_ASSIGN && s->assign.target &&
                       s->assign.target->type == NODE_IDENT) {
                // Check for "move" in source: if assign reads from an owned var
                // The source expression might contain an ident that is being moved
                bc_check_expr(ctx, s->assign.value);
                bc_check_stmt(ctx, s);
            } else {
                bc_check_stmt(ctx, s);
            }
        }
        break;
    default:
        break;
    }
}

int ast_check_ownership(ASTNode *node) {
    BCContext ctx = { .count = 0, .errors = 0 };
    bc_check_stmt(&ctx, node);
    for (int i = 0; i < ctx.count; i++) free(ctx.vars[i].name);
    return ctx.errors;
}

// ---- AST pretty printer ----

static const char *node_type_name(NodeType t) {
    static const char *names[] = {
        [NODE_PROGRAM] = "Program", [NODE_BLOCK] = "Block",
        [NODE_INT_LIT] = "Int", [NODE_FLOAT_LIT] = "Float",
        [NODE_STRING_LIT] = "String", [NODE_BOOL_LIT] = "Bool",
        [NODE_NONE_LIT] = "None", [NODE_ARRAY_LIT] = "Array",
        [NODE_DICT_LIT] = "Dict", [NODE_IDENT] = "Ident",
        [NODE_BINARY] = "Binary", [NODE_UNARY] = "Unary",
        [NODE_CALL] = "Call", [NODE_INDEX] = "Index",
        [NODE_DOT] = "Dot", [NODE_SHOW] = "Show",
        [NODE_WARN] = "Warn", [NODE_LET] = "Let",
        [NODE_ASSIGN] = "Assign", [NODE_IF] = "If",
        [NODE_WHILE] = "While", [NODE_REPEAT] = "Repeat",
        [NODE_EACH] = "Each", [NODE_FOR] = "For",
        [NODE_MATCH] = "Match", [NODE_TRY_CATCH] = "TryCatch",
        [NODE_RETURN] = "Return", [NODE_BREAK] = "Break",
        [NODE_CONTINUE] = "Continue", [NODE_ASSERT] = "Assert",
        [NODE_ERROR_STMT] = "Error", [NODE_THROW] = "Throw",
        [NODE_FUNC_DEF] = "FuncDef", [NODE_CLASS_DEF] = "ClassDef",
        [NODE_STRUCT_DEF] = "StructDef", [NODE_ENUM_DEF] = "EnumDef",
        [NODE_INTERFACE_DEF] = "InterfaceDef",
        [NODE_TYPE_ALIAS] = "TypeAlias", [NODE_EXTERN] = "Extern",
        [NODE_ASK] = "Ask", [NODE_USE] = "Use",
        [NODE_MODE] = "Mode", [NODE_PUSH] = "Push",
        [NODE_POP] = "Pop", [NODE_LAMBDA] = "Lambda",
        [NODE_METHOD_CALL] = "MethodCall",
        [NODE_GENERIC_FUNC] = "GenericFunc",
        [NODE_ASYNC_FUNC] = "AsyncFunc",
        [NODE_AWAIT_EXPR] = "Await",
        [NODE_PIPE_EXPR] = "Pipe",
        [NODE_OWNERSHIP_DECL] = "Ownership",
    };
    if (t >= 0 && t < NODE_COUNT && names[t]) return names[t];
    return "?";
}

static const char *binop_name(BinOp op) {
    static const char *names[] = {
        [OP_ADD] = "+", [OP_SUB] = "-", [OP_MUL] = "*", [OP_DIV] = "/",
        [OP_MOD] = "%", [OP_EQ] = "==", [OP_NEQ] = "!=",
        [OP_LT] = "<", [OP_GT] = ">", [OP_LTE] = "<=", [OP_GTE] = ">=",
        [OP_AND] = "and", [OP_OR] = "or", [OP_IS] = "is", [OP_ISNT] = "isnt",
        [OP_BAND] = "band", [OP_BOR] = "bor", [OP_BXOR] = "bxor",
        [OP_SHL] = "shl", [OP_SHR] = "shr", [OP_IN] = "in",
    };
    return names[op] ? names[op] : "?";
}

void ast_print(ASTNode *node, int indent) {
    if (!node) return;
    for (int i = 0; i < indent; i++) printf("  ");
    printf("%s", node_type_name(node->type));

    switch (node->type) {
        case NODE_INT_LIT: printf(" %lld", (long long)node->int_val); break;
        case NODE_FLOAT_LIT: printf(" %g", node->float_val); break;
        case NODE_STRING_LIT: printf(" \"%s\"", node->str_val); break;
        case NODE_BOOL_LIT: printf(" %s", node->bool_val ? "true" : "false"); break;
        case NODE_IDENT: printf(" %s", node->str_val); break;
        case NODE_BINARY:
            printf(" %s\n", binop_name(node->binary.op));
            ast_print(node->binary.left, indent + 1);
            ast_print(node->binary.right, indent + 1);
            return;
        case NODE_UNARY:
            printf(" %s\n", node->unary.op == UNOP_NEG ? "-" : node->unary.op == UNOP_NOT ? "not" : "bnot");
            ast_print(node->unary.operand, indent + 1);
            return;
        case NODE_CALL:
            printf(" %s (%d args)\n", node->call.func_name, node->call.arg_count);
            if (node->call.receiver) ast_print(node->call.receiver, indent + 1);
            for (int i = 0; i < node->call.arg_count; i++)
                ast_print(node->call.args[i], indent + 1);
            return;
        case NODE_FUNC_DEF:
            printf(" %s (%d params)\n", node->func_def.name, node->func_def.param_count);
            ast_print(node->func_def.body, indent + 1);
            return;
        case NODE_LET:
            printf(" %s\n", node->let.name);
            if (node->let.init) ast_print(node->let.init, indent + 1);
            return;
        case NODE_IF:
            printf("\n");
            ast_print(node->if_stmt.condition, indent + 1);
            ast_print(node->if_stmt.then_body, indent + 1);
            if (node->if_stmt.else_body) ast_print(node->if_stmt.else_body, indent + 1);
            return;
        case NODE_WHILE:
            printf("\n");
            ast_print(node->while_stmt.condition, indent + 1);
            ast_print(node->while_stmt.body, indent + 1);
            return;
        case NODE_SHOW: case NODE_WARN: case NODE_RETURN:
        case NODE_ERROR_STMT: case NODE_THROW:
            printf("\n");
            if (node->single.value) ast_print(node->single.value, indent + 1);
            return;
        case NODE_PROGRAM: case NODE_BLOCK:
            printf(" (%d stmts)\n", node->block.stmt_count);
            for (int i = 0; i < node->block.stmt_count; i++)
                ast_print(node->block.stmts[i], indent + 1);
            return;
        default: break;
    }
    printf("\n");
}
