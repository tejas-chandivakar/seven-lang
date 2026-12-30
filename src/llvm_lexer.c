// ============================================================
// SEVEN Language — C Lexer Implementation
// ============================================================

#include "llvm_lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static void lexer_add(Lexer *lex, SevenTokenType type, const char *val, int line, int col) {
    if (lex->count >= lex->capacity) {
        lex->capacity *= 2;
        lex->tokens = realloc(lex->tokens, sizeof(Token) * lex->capacity);
    }
    Token *t = &lex->tokens[lex->count++];
    t->type = type;
    t->value = val ? strdup(val) : NULL;
    t->line = line;
    t->col = col;
}

typedef struct { const char *word; SevenTokenType type; } Keyword;

static const Keyword keywords[] = {
    {"show", TOK_SHOW}, {"set", TOK_SET}, {"to", TOK_TO},
    {"if", TOK_IF}, {"elif", TOK_ELIF}, {"else", TOK_ELSE}, {"end", TOK_END},
    {"while", TOK_WHILE}, {"done", TOK_DONE},
    {"each", TOK_EACH}, {"as", TOK_AS}, {"in", TOK_IN},
    {"repeat", TOK_REPEAT},
    {"func", TOK_FUNC}, {"result", TOK_RESULT}, {"return", TOK_RETURN},
    {"use", TOK_USE},
    {"try", TOK_TRY}, {"catch", TOK_CATCH},
    {"ask", TOK_ASK}, {"assert", TOK_ASSERT}, {"error", TOK_ERRORSTMT},
    {"extern", TOK_EXTERN},
    {"equals", TOK_EQUALS}, {"is", TOK_IS}, {"isnt", TOK_ISNT},
    {"above", TOK_ABOVE}, {"below", TOK_BELOW},
    {"atleast", TOK_ATLEAST}, {"atmost", TOK_ATMOST},
    {"and", TOK_AND}, {"or", TOK_OR}, {"not", TOK_NOT},
    {"band", TOK_BAND}, {"bor", TOK_BOR}, {"bxor", TOK_BXOR},
    {"bnot", TOK_BNOT}, {"shl", TOK_SHL}, {"shr", TOK_SHR},
    {"true", TOK_TRUE}, {"false", TOK_FALSE},
    {"many", TOK_MANY},
    {"push", TOK_PUSH}, {"pop", TOK_POP},
    {"write", TOK_WRITE}, {"read", TOK_READ},
    {"delete", TOK_DELETE}, {"append", TOK_APPEND},
    {"class", TOK_CLASS}, {"new", TOK_NEW},
    {"match", TOK_MATCH}, {"case", TOK_CASE},
    {"struct", TOK_STRUCT}, {"enum", TOK_ENUM},
    {"mode", TOK_MODE}, {"hybrid", TOK_HYBRID}, {"natural", TOK_NATURAL},
    {"add", TOK_ADD}, {"from", TOK_FROM}, {"at", TOK_AT}, {"times", TOK_TIMES},
    {"say", TOK_SAY}, {"warn", TOK_WARN}, {"save", TOK_SAVE},
    {"increase", TOK_INCREASE}, {"decrease", TOK_DECREASE},
    {"multiply", TOK_MULTIPLY}, {"divide", TOK_DIVIDE}, {"by", TOK_BY},
    {"swap", TOK_SWAP}, {"check", TOK_CHECK}, {"otherwise", TOK_OTHERWISE},
    {"unless", TOK_UNLESS}, {"keep", TOK_KEEP}, {"going", TOK_GOING},
    {"for", TOK_FOR}, {"count", TOK_COUNT}, {"break", TOK_BREAKOUT},
    {"skip", TOK_SKIP}, {"clear", TOK_CLEAR}, {"shuffle", TOK_SHUFFLE},
    {"put", TOK_PUT}, {"into", TOK_INTO}, {"get", TOK_GET},
    {"first", TOK_FIRST}, {"last", TOK_LAST}, {"of", TOK_OF},
    {"keys", TOK_KEYS}, {"values", TOK_VALUES},
    {"uppercase", TOK_UPPERCASE}, {"lowercase", TOK_LOWERCASE},
    {"starts", TOK_STARTS}, {"ends", TOK_ENDS}, {"with", TOK_WITH},
    {"define", TOK_DEFINE}, {"give", TOK_GIVE}, {"back", TOK_BACK},
    {"call", TOK_CALL}, {"throw", TOK_THROW},
    {"absolute", TOK_ABSOLUTE}, {"smaller", TOK_SMALLER}, {"bigger", TOK_BIGGER},
    {"between", TOK_BETWEEN}, {"remainder", TOK_REMAINDER},
    {"convert", TOK_CONVERT}, {"text", TOK_TEXT}, {"load", TOK_LOAD},
    {"file", TOK_FILE}, {"secret", TOK_SECRET},
    {"replace", TOK_REPLACE_KW}, {"split", TOK_SPLIT_KW}, {"length", TOK_LENGTH},
    {"contains", TOK_CONTAINS_KW}, {"has", TOK_HAS},
    {"sort", TOK_SORT_KW}, {"reverse", TOK_REVERSE_KW}, {"number", TOK_NUMBER_KW},
    {"duplicates", TOK_DUPLICATES}, {"trim", TOK_TRIM_KW}, {"exists", TOK_EXISTS},
    {"random", TOK_RANDOM}, {"type", TOK_TYPE_KW},
    {"none", TOK_NONE}, {"interface", TOK_INTERFACE},
    {"async", TOK_ASYNC}, {"await", TOK_AWAIT},
    {"own", TOK_OWN}, {"borrow", TOK_BORROW}, {"move", TOK_MOVE}, {"when", TOK_WHEN},
    {NULL, 0}
};

static SevenTokenType lookup_keyword(const char *word) {
    for (int i = 0; keywords[i].word; i++) {
        if (strcmp(word, keywords[i].word) == 0)
            return keywords[i].type;
    }
    return TOK_IDENT;
}

void lexer_init(Lexer *lex, const char *source, const char *filename) {
    lex->tokens = malloc(sizeof(Token) * 256);
    lex->count = 0;
    lex->capacity = 256;
    lex->pos = 0;
    lex->filename = filename;

    // Store source pointer for tokenize
    lex->tokens[0].value = (char *)source;  // temp hack, overwritten in tokenize
}

void lexer_tokenize(Lexer *lex) {
    const char *src = lex->tokens[0].value;  // retrieve source
    lex->count = 0;

    int i = 0;
    int line = 1, col = 1;

    while (src[i]) {
        // Skip spaces and tabs
        if (src[i] == ' ' || src[i] == '\t') {
            i++; col++;
            continue;
        }

        // Skip carriage return
        if (src[i] == '\r') {
            i++;
            continue;
        }

        // Newline
        if (src[i] == '\n') {
            // Only add if last token wasn't a newline
            if (lex->count == 0 || lex->tokens[lex->count - 1].type != TOK_NEWLINE) {
                lexer_add(lex, TOK_NEWLINE, NULL, line, col);
            }
            line++; col = 1; i++;
            continue;
        }

        // Comment: !! to end of line
        if (src[i] == '!' && src[i + 1] == '!') {
            while (src[i] && src[i] != '\n') i++;
            continue;
        }

        // Triple-quote string: """..."""
        if (src[i] == '"' && src[i+1] == '"' && src[i+2] == '"') {
            i += 3; col += 3;
            if (src[i] == '\n') { i++; line++; col = 1; }
            else if (src[i] == '\r' && src[i+1] == '\n') { i += 2; line++; col = 1; }
            char buf[8192];
            int bi = 0;
            while (src[i] && !(src[i] == '"' && src[i+1] == '"' && src[i+2] == '"')) {
                if (src[i] == '\n') { buf[bi++] = '\n'; line++; col = 1; }
                else if (src[i] == '\r') { /* skip CR */ }
                else { buf[bi++] = src[i]; col++; }
                i++;
            }
            while (bi > 0 && (buf[bi-1] == '\n' || buf[bi-1] == '\r')) bi--;
            buf[bi] = '\0';
            if (src[i] == '"') { i += 3; col += 3; }
            lexer_add(lex, TOK_STRING, buf, line, col);
            continue;
        }

        // String literal (double or single quote)
        if (src[i] == '"' || src[i] == '\'') {
            char quote = src[i];
            i++; col++;
            int start = i;
            char buf[4096];
            int bi = 0;
            while (src[i] && src[i] != quote && src[i] != '\n') {
                if (src[i] == '\\' && src[i + 1]) {
                    i++;
                    switch (src[i]) {
                        case 'n': buf[bi++] = '\n'; break;
                        case 't': buf[bi++] = '\t'; break;
                        case '\\': buf[bi++] = '\\'; break;
                        case '"': buf[bi++] = '"'; break;
                        case '\'': buf[bi++] = '\''; break;
                        default: buf[bi++] = src[i]; break;
                    }
                } else {
                    buf[bi++] = src[i];
                }
                i++; col++;
            }
            buf[bi] = '\0';
            if (src[i] == quote) { i++; col++; }
            lexer_add(lex, TOK_STRING, buf, line, col);
            continue;
        }

        // Number (int or float)
        if (isdigit(src[i])) {
            int start = i;
            int is_float = 0;
            while (isdigit(src[i])) { i++; col++; }
            // Float: digit(s) '.' digit(s) — require a digit after the dot
            // so method calls like 5.repeat are not mistaken for floats
            if (src[i] == '.' && isdigit(src[i+1])) {
                is_float = 1;
                i++; col++; // skip '.'
                while (isdigit(src[i])) { i++; col++; }
            }
            char num[64];
            int len = i - start;
            if (len > 63) len = 63;
            memcpy(num, &src[start], len);
            num[len] = '\0';
            lexer_add(lex, is_float ? TOK_FLOAT : TOK_INT, num, line, col);
            continue;
        }

        // Identifier / keyword
        if (isalpha(src[i]) || src[i] == '_') {
            int start = i;
            while (isalnum(src[i]) || src[i] == '_') { i++; col++; }
            // Include trailing ? for optional type annotations (int?, str?)
            if (src[i] == '?') { i++; col++; }
            char word[256];
            int len = i - start;
            if (len > 255) len = 255;
            memcpy(word, &src[start], len);
            word[len] = '\0';
            SevenTokenType tt = lookup_keyword(word);
            lexer_add(lex, tt, word, line, col);
            continue;
        }

        // Operators
        int ocol = col;
        switch (src[i]) {
            case '+': lexer_add(lex, TOK_PLUS, "+", line, col); break;
            case '-':
                if (src[i+1] == '>') { lexer_add(lex, TOK_ARROW, "->", line, col); i++; col++; }
                else lexer_add(lex, TOK_MINUS, "-", line, col);
                break;
            case '*':
                if (src[i+1] == '*') { lexer_add(lex, TOK_STARSTAR, "**", line, col); i++; col++; }
                else lexer_add(lex, TOK_STAR, "*", line, col);
                break;
            case '/': lexer_add(lex, TOK_SLASH, "/", line, col); break;
            case '%': lexer_add(lex, TOK_PERCENT, "%", line, col); break;
            case '(': lexer_add(lex, TOK_LPAREN, "(", line, col); break;
            case ')': lexer_add(lex, TOK_RPAREN, ")", line, col); break;
            case '[': lexer_add(lex, TOK_LBRACKET, "[", line, col); break;
            case ']': lexer_add(lex, TOK_RBRACKET, "]", line, col); break;
            case '{': lexer_add(lex, TOK_LBRACE, "{", line, col); break;
            case '}': lexer_add(lex, TOK_RBRACE, "}", line, col); break;
            case ',': lexer_add(lex, TOK_COMMA, ",", line, col); break;
            case '.': lexer_add(lex, TOK_DOT, ".", line, col); break;
            case ':': lexer_add(lex, TOK_COLON, ":", line, col); break;
            case '=':
                if (src[i+1] == '=') { lexer_add(lex, TOK_EQ, "==", line, col); i++; col++; }
                else if (src[i+1] == '>') { lexer_add(lex, TOK_FAT_ARROW, "=>", line, col); i++; col++; }
                else lexer_add(lex, TOK_ASSIGN, "=", line, col);
                break;
            case '!':
                if (src[i+1] == '=') { lexer_add(lex, TOK_NEQ, "!=", line, col); i++; col++; }
                break;
            case '<':
                if (src[i+1] == '=') { lexer_add(lex, TOK_LTE, "<=", line, col); i++; col++; }
                else if (src[i+1] == '<') { lexer_add(lex, TOK_SHL, "<<", line, col); i++; col++; }
                else lexer_add(lex, TOK_LT, "<", line, col);
                break;
            case '>':
                if (src[i+1] == '=') { lexer_add(lex, TOK_GTE, ">=", line, col); i++; col++; }
                else if (src[i+1] == '>') { lexer_add(lex, TOK_SHR, ">>", line, col); i++; col++; }
                else lexer_add(lex, TOK_GT, ">", line, col);
                break;
            case '&': lexer_add(lex, TOK_BAND, "&", line, col); break;
            case '|':
                if (src[i+1] == '|') { lexer_add(lex, TOK_OR, "||", line, col); i++; col++; }
                else lexer_add(lex, TOK_PIPE, "|", line, col);
                break;
            case '^': lexer_add(lex, TOK_BXOR, "^", line, col); break;
            case '~': lexer_add(lex, TOK_BNOT, "~", line, col); break;
            default:
                fprintf(stderr, "%s:%d:%d: warning: unexpected character '%c'\n",
                        lex->filename, line, col, src[i]);
                break;
        }
        i++; col++;
    }

    lexer_add(lex, TOK_EOF, NULL, line, col);
}

void lexer_free(Lexer *lex) {
    for (int i = 0; i < lex->count; i++) {
        free(lex->tokens[i].value);
    }
    free(lex->tokens);
    lex->tokens = NULL;
    lex->count = 0;
}

Token *lexer_peek(Lexer *lex) {
    if (lex->pos >= lex->count) return &lex->tokens[lex->count - 1]; // EOF
    return &lex->tokens[lex->pos];
}

Token *lexer_next(Lexer *lex) {
    Token *t = lexer_peek(lex);
    if (t->type != TOK_EOF) lex->pos++;
    return t;
}

int lexer_match(Lexer *lex, SevenTokenType type) {
    if (lexer_peek(lex)->type == type) {
        lexer_next(lex);
        return 1;
    }
    return 0;
}

Token *lexer_expect(Lexer *lex, SevenTokenType type) {
    Token *t = lexer_next(lex);
    if (t->type != type) {
        fprintf(stderr, "%s:%d: error: expected %s, got %s",
                lex->filename, t->line, token_type_name(type), token_type_name(t->type));
        if (t->value) fprintf(stderr, " '%s'", t->value);
        fprintf(stderr, "\n");
        exit(1);
    }
    return t;
}

const char *token_type_name(SevenTokenType t) {
    switch (t) {
        case TOK_INT: return "integer";
        case TOK_FLOAT: return "float";
        case TOK_STRING: return "string";
        case TOK_IDENT: return "identifier";
        case TOK_SHOW: return "show";
        case TOK_SET: return "set";
        case TOK_TO: return "to";
        case TOK_IF: return "if";
        case TOK_ELIF: return "elif";
        case TOK_ELSE: return "else";
        case TOK_END: return "end";
        case TOK_WHILE: return "while";
        case TOK_DONE: return "done";
        case TOK_EACH: return "each";
        case TOK_AS: return "as";
        case TOK_IN: return "in";
        case TOK_REPEAT: return "repeat";
        case TOK_FUNC: return "func";
        case TOK_RESULT: return "result";
        case TOK_RETURN: return "return";
        case TOK_USE: return "use";
        case TOK_TRY: return "try";
        case TOK_CATCH: return "catch";
        case TOK_ASK: return "ask";
        case TOK_ASSERT: return "assert";
        case TOK_ERRORSTMT: return "error";
        case TOK_EXTERN: return "extern";
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_PERCENT: return "%";
        case TOK_LPAREN: return "(";
        case TOK_RPAREN: return ")";
        case TOK_LBRACKET: return "[";
        case TOK_RBRACKET: return "]";
        case TOK_LBRACE: return "{";
        case TOK_RBRACE: return "}";
        case TOK_COMMA: return ",";
        case TOK_DOT: return ".";
        case TOK_COLON: return ":";
        case TOK_ARROW: return "->";
        case TOK_ASSIGN: return "=";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_LT: return "<";
        case TOK_GT: return ">";
        case TOK_LTE: return "<=";
        case TOK_GTE: return ">=";
        case TOK_IS: return "is";
        case TOK_ISNT: return "isnt";
        case TOK_ABOVE: return "above";
        case TOK_BELOW: return "below";
        case TOK_ATLEAST: return "atleast";
        case TOK_ATMOST: return "atmost";
        case TOK_AND: return "and";
        case TOK_OR: return "or";
        case TOK_NOT: return "not";
        case TOK_EQUALS: return "equals";
        case TOK_CLASS: return "class";
        case TOK_NEW: return "new";
        case TOK_MATCH: return "match";
        case TOK_CASE: return "case";
        case TOK_STRUCT: return "struct";
        case TOK_ENUM: return "enum";
        case TOK_MODE: return "mode";
        case TOK_HYBRID: return "hybrid";
        case TOK_NATURAL: return "natural";
        case TOK_ADD: return "add";
        case TOK_FROM: return "from";
        case TOK_AT: return "at";
        case TOK_TIMES: return "times";
        case TOK_SAY: return "say";
        case TOK_WARN: return "warn";
        case TOK_SAVE: return "save";
        case TOK_INCREASE: return "increase";
        case TOK_DECREASE: return "decrease";
        case TOK_MULTIPLY: return "multiply";
        case TOK_DIVIDE: return "divide";
        case TOK_BY: return "by";
        case TOK_SWAP: return "swap";
        case TOK_CHECK: return "check";
        case TOK_OTHERWISE: return "otherwise";
        case TOK_UNLESS: return "unless";
        case TOK_KEEP: return "keep";
        case TOK_GOING: return "going";
        case TOK_FOR: return "for";
        case TOK_COUNT: return "count";
        case TOK_BREAKOUT: return "break";
        case TOK_SKIP: return "skip";
        case TOK_CLEAR: return "clear";
        case TOK_SHUFFLE: return "shuffle";
        case TOK_PUT: return "put";
        case TOK_INTO: return "into";
        case TOK_GET: return "get";
        case TOK_FIRST: return "first";
        case TOK_LAST: return "last";
        case TOK_OF: return "of";
        case TOK_KEYS: return "keys";
        case TOK_VALUES: return "values";
        case TOK_UPPERCASE: return "uppercase";
        case TOK_LOWERCASE: return "lowercase";
        case TOK_STARTS: return "starts";
        case TOK_ENDS: return "ends";
        case TOK_WITH: return "with";
        case TOK_DEFINE: return "define";
        case TOK_GIVE: return "give";
        case TOK_BACK: return "back";
        case TOK_CALL: return "call";
        case TOK_THROW: return "throw";
        case TOK_ABSOLUTE: return "absolute";
        case TOK_SMALLER: return "smaller";
        case TOK_BIGGER: return "bigger";
        case TOK_BETWEEN: return "between";
        case TOK_REMAINDER: return "remainder";
        case TOK_CONVERT: return "convert";
        case TOK_TEXT: return "text";
        case TOK_LOAD: return "load";
        case TOK_FILE: return "file";
        case TOK_SECRET: return "secret";
        case TOK_REPLACE_KW: return "replace";
        case TOK_SPLIT_KW: return "split";
        case TOK_LENGTH: return "length";
        case TOK_CONTAINS_KW: return "contains";
        case TOK_HAS: return "has";
        case TOK_SORT_KW: return "sort";
        case TOK_REVERSE_KW: return "reverse";
        case TOK_NUMBER_KW: return "number";
        case TOK_DUPLICATES: return "duplicates";
        case TOK_TRIM_KW: return "trim";
        case TOK_EXISTS: return "exists";
        case TOK_RANDOM: return "random";
        case TOK_TYPE_KW: return "type";
        case TOK_NONE: return "none";
        case TOK_INTERFACE: return "interface";
        case TOK_ASYNC: return "async";
        case TOK_AWAIT: return "await";
        case TOK_OWN: return "own";
        case TOK_BORROW: return "borrow";
        case TOK_MOVE: return "move";
        case TOK_PIPE: return "|";
        case TOK_WHEN: return "when";
        case TOK_NEWLINE: return "newline";
        case TOK_EOF: return "EOF";
        default: return "?";
    }
}
