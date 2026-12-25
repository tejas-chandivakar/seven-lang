// ============================================================
// SEVEN Language — C Lexer (for LLVM backend)
// Tokenizes .seven source into a token array
// ============================================================
#ifndef SEVEN_LEXER_H
#define SEVEN_LEXER_H

#include <stddef.h>

typedef enum {
    // Literals
    TOK_INT,          // 42
    TOK_FLOAT,        // 3.14
    TOK_STRING,       // "hello"
    TOK_IDENT,        // variable/function name
    TOK_TRUE,         // true
    TOK_FALSE,        // false

    // Keywords
    TOK_SHOW,         // show
    TOK_SET,          // set
    TOK_TO,           // to
    TOK_IF,           // if
    TOK_ELIF,         // elif
    TOK_ELSE,         // else
    TOK_END,          // end
    TOK_WHILE,        // while
    TOK_DONE,         // done
    TOK_EACH,         // each
    TOK_AS,           // as
    TOK_IN,           // in
    TOK_REPEAT,       // repeat
    TOK_FUNC,         // func
    TOK_RESULT,       // result
    TOK_RETURN,       // return
    TOK_USE,          // use
    TOK_TRY,          // try
    TOK_CATCH,        // catch
    TOK_ASK,          // ask
    TOK_ASSERT,       // assert
    TOK_ERRORSTMT,    // error (throw)
    TOK_EXTERN,       // extern (C FFI)

    // Operators
    TOK_PLUS,         // +
    TOK_MINUS,        // -
    TOK_STAR,         // *
    TOK_STARSTAR,     // **
    TOK_SLASH,        // /
    TOK_PERCENT,      // %
    TOK_LPAREN,       // (
    TOK_RPAREN,       // )
    TOK_LBRACKET,     // [
    TOK_RBRACKET,     // ]
    TOK_LBRACE,       // {
    TOK_RBRACE,       // }
    TOK_COMMA,        // ,
    TOK_DOT,          // .
    TOK_COLON,        // :
    TOK_ARROW,        // ->
    TOK_FAT_ARROW,    // =>
    TOK_ASSIGN,       // =
    TOK_EQ,           // ==
    TOK_NEQ,          // !=
    TOK_LT,           // <
    TOK_GT,           // >
    TOK_LTE,          // <=
    TOK_GTE,          // >=

    // Comparison (word-based)
    TOK_EQUALS,       // equals
    TOK_IS,           // is
    TOK_ISNT,         // isnt
    TOK_ABOVE,        // above
    TOK_BELOW,        // below
    TOK_ATLEAST,      // atleast
    TOK_ATMOST,       // atmost

    // Logical
    TOK_AND,          // and
    TOK_OR,           // or
    TOK_NOT,          // not

    // Bitwise
    TOK_BAND,         // band
    TOK_BOR,          // bor
    TOK_BXOR,         // bxor
    TOK_BNOT,         // bnot
    TOK_SHL,          // shl
    TOK_SHR,          // shr

    // Special
    TOK_MANY,         // many (variadic)
    TOK_PUSH,         // push
    TOK_POP,          // pop
    TOK_WRITE,        // write (file)
    TOK_READ,         // read (file)
    TOK_DELETE,       // delete (file)
    TOK_APPEND,       // append (file)

    // OOP
    TOK_CLASS,        // class
    TOK_NEW,          // new

    // Type system (Phase 2-3)
    TOK_MATCH,        // match
    TOK_CASE,         // case
    TOK_STRUCT,       // struct
    TOK_ENUM,         // enum

    // Natural mode
    TOK_MODE,         // mode
    TOK_HYBRID,       // hybrid
    TOK_NATURAL,      // natural
    TOK_ADD,          // add
    TOK_FROM,         // from
    TOK_AT,           // at
    TOK_TIMES,        // times

    // Natural mode extensions
    TOK_SAY,          // say (alias for show)
    TOK_WARN,         // warn (alias for err)
    TOK_SAVE,         // save
    TOK_INCREASE,     // increase
    TOK_DECREASE,     // decrease
    TOK_MULTIPLY,     // multiply
    TOK_DIVIDE,       // divide
    TOK_BY,           // by
    TOK_SWAP,         // swap
    TOK_CHECK,        // check
    TOK_OTHERWISE,    // otherwise (alias for else)
    TOK_UNLESS,       // unless
    TOK_KEEP,         // keep
    TOK_GOING,        // going
    TOK_FOR,          // for
    TOK_COUNT,        // count
    TOK_BREAKOUT,     // break
    TOK_SKIP,         // skip
    TOK_CLEAR,        // clear
    TOK_SHUFFLE,      // shuffle
    TOK_PUT,          // put
    TOK_INTO,         // into
    TOK_GET,          // get
    TOK_FIRST,        // first
    TOK_LAST,         // last
    TOK_OF,           // of
    TOK_KEYS,         // keys
    TOK_VALUES,       // values
    TOK_UPPERCASE,    // uppercase
    TOK_LOWERCASE,    // lowercase
    TOK_STARTS,       // starts
    TOK_ENDS,         // ends
    TOK_WITH,         // with
    TOK_DEFINE,       // define
    TOK_GIVE,         // give
    TOK_BACK,         // back
    TOK_CALL,         // call
    TOK_THROW,        // throw (alias for error)
    TOK_ABSOLUTE,     // absolute
    TOK_SMALLER,      // smaller
    TOK_BIGGER,       // bigger
    TOK_BETWEEN,      // between
    TOK_REMAINDER,    // remainder
    TOK_CONVERT,      // convert
    TOK_TEXT,         // text
    TOK_LOAD,         // load
    TOK_FILE,         // file
    TOK_SECRET,       // secret
    TOK_REPLACE_KW,   // replace (statement form)
    TOK_SPLIT_KW,     // split (statement form)
    TOK_LENGTH,       // length
    TOK_CONTAINS_KW,  // contains (expression)
    TOK_HAS,          // has (expression)
    TOK_SORT_KW,      // sort (statement form)
    TOK_REVERSE_KW,   // reverse (statement form)
    TOK_NUMBER_KW,    // number (conversion target)
    TOK_DUPLICATES,   // duplicates (remove duplicates from ...)
    TOK_TRIM_KW,      // trim (statement form)
    TOK_EXISTS,       // exists (file "x" exists)
    TOK_RANDOM,       // random (random between ... and ...)
    TOK_TYPE_KW,      // type (type of x)
    TOK_NONE,         // none (optional null value)
    TOK_INTERFACE,    // interface

    // Phase 20: Generics, Ownership, Async
    TOK_ASYNC,        // async
    TOK_AWAIT,        // await
    TOK_OWN,          // own (ownership annotation)
    TOK_BORROW,       // borrow / ref annotation
    TOK_MOVE,         // move (transfer ownership)
    TOK_PIPE,         // |
    TOK_WHEN,         // when (guard clause)

    TOK_NEWLINE,      // end of statement
    TOK_EOF,          // end of input
} SevenTokenType;

typedef struct {
    SevenTokenType type;
    char *value;       // heap-allocated string value
    int line;
    int col;
} Token;

typedef struct {
    Token *tokens;
    int count;
    int capacity;
    int pos;           // current read position
    const char *filename;
} Lexer;

// Initialize lexer with source code
void lexer_init(Lexer *lex, const char *source, const char *filename);

// Tokenize the source
void lexer_tokenize(Lexer *lex);

// Free lexer resources
void lexer_free(Lexer *lex);

// Token access
Token *lexer_peek(Lexer *lex);
Token *lexer_next(Lexer *lex);
int lexer_match(Lexer *lex, SevenTokenType type);
Token *lexer_expect(Lexer *lex, SevenTokenType type);

// Debug
const char *token_type_name(SevenTokenType t);

#endif
