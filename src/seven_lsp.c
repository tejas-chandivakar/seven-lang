// ============================================================
// SEVEN Language — LSP Server (Language Server Protocol)
// Provides diagnostics, hover, and completion over stdio
// ============================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "llvm_lexer.h"
#include "llvm_ast.h"

// ---- JSON helpers ----

static void send_response(const char *id, const char *result_json) {
    char buf[65536];
    int len = snprintf(buf, sizeof(buf),
        "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":%s}", id, result_json);
    fprintf(stdout, "Content-Length: %d\r\n\r\n%s", len, buf);
    fflush(stdout);
}

static void send_notification(const char *method, const char *params_json) {
    char buf[65536];
    int len = snprintf(buf, sizeof(buf),
        "{\"jsonrpc\":\"2.0\",\"method\":\"%s\",\"params\":%s}", method, params_json);
    fprintf(stdout, "Content-Length: %d\r\n\r\n%s", len, buf);
    fflush(stdout);
}

static const char *find_field(const char *json, const char *field) {
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", field);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == ':' || *p == '\t')) p++;
    return p;
}

static char *extract_string(const char *p) {
    if (!p || *p != '"') return NULL;
    p++;
    const char *end = strchr(p, '"');
    if (!end) return NULL;
    int len = (int)(end - p);
    char *s = malloc(len + 1);
    memcpy(s, p, len);
    s[len] = '\0';
    return s;
}

static char *extract_id(const char *json) {
    const char *p = find_field(json, "id");
    if (!p) return strdup("null");
    if (*p == '"') return extract_string(p);
    char buf[64];
    int i = 0;
    while (*p && *p != ',' && *p != '}' && i < 63) buf[i++] = *p++;
    buf[i] = '\0';
    return strdup(buf);
}

static char *extract_method(const char *json) {
    return extract_string(find_field(json, "method"));
}

// ---- SEVEN Diagnostics ----

static const char *seven_keywords[] = {
    "show", "set", "to", "if", "elif", "else", "end", "while", "done",
    "each", "as", "in", "repeat", "func", "return", "use", "try", "catch",
    "ask", "assert", "error", "extern", "true", "false", "none",
    "and", "or", "not", "match", "case", "class", "new", "struct", "enum",
    "interface", "break", "skip", "push", "pop", "throw", "async", "await",
    "own", "borrow", "move", "type", "mode", "for",
    NULL
};

static const char *seven_builtins[] = {
    "len", "slice", "range", "sort", "join", "split", "replace",
    "upper", "lower", "trim", "contains", "reverse", "abs", "min", "max",
    "sqrt", "random", "type", "keys", "values", "push", "pop",
    "sha256", "md5", "base64_encode", "base64_decode",
    "http_get", "http_post", "url_encode", "url_decode",
    "set_new", "set_add", "set_has", "set_union", "set_intersect",
    "mutex_new", "mutex_lock", "mutex_unlock",
    "exec_cmd", "factorial", "fib", "is_prime",
    NULL
};

static void publish_diagnostics(const char *uri, const char *text) {
    Lexer lex;
    lexer_init(&lex, text, "input.seven");
    lexer_tokenize(&lex);

    char diags[32768];
    int dlen = 0;
    dlen += snprintf(diags + dlen, sizeof(diags) - dlen, "[");

    int diag_count = 0;

    // Check for basic parse errors (unmatched blocks, etc.)
    int block_depth = 0;
    for (int i = 0; i < lex.count; i++) {
        Token *t = &lex.tokens[i];
        if (t->type == TOK_IF || t->type == TOK_WHILE || t->type == TOK_EACH ||
            t->type == TOK_REPEAT || t->type == TOK_FUNC || t->type == TOK_MATCH ||
            t->type == TOK_TRY || t->type == TOK_CLASS || t->type == TOK_STRUCT ||
            t->type == TOK_ENUM || t->type == TOK_INTERFACE) {
            block_depth++;
        }
        if (t->type == TOK_END || t->type == TOK_DONE) {
            block_depth--;
            if (block_depth < 0) {
                if (diag_count > 0) dlen += snprintf(diags + dlen, sizeof(diags) - dlen, ",");
                dlen += snprintf(diags + dlen, sizeof(diags) - dlen,
                    "{\"range\":{\"start\":{\"line\":%d,\"character\":0},"
                    "\"end\":{\"line\":%d,\"character\":3}},"
                    "\"severity\":1,\"source\":\"seven\","
                    "\"message\":\"Unexpected 'end' without matching block\"}", t->line - 1, t->line - 1);
                diag_count++;
                block_depth = 0;
            }
        }
    }

    if (block_depth > 0) {
        int last_line = lex.count > 0 ? lex.tokens[lex.count - 1].line : 1;
        if (diag_count > 0) dlen += snprintf(diags + dlen, sizeof(diags) - dlen, ",");
        dlen += snprintf(diags + dlen, sizeof(diags) - dlen,
            "{\"range\":{\"start\":{\"line\":%d,\"character\":0},"
            "\"end\":{\"line\":%d,\"character\":0}},"
            "\"severity\":1,\"source\":\"seven\","
            "\"message\":\"Missing 'end' — %d unclosed block(s)\"}",
            last_line - 1, last_line - 1, block_depth);
    }

    dlen += snprintf(diags + dlen, sizeof(diags) - dlen, "]");

    char params[65536];
    snprintf(params, sizeof(params),
        "{\"uri\":\"%s\",\"diagnostics\":%s}", uri, diags);
    send_notification("textDocument/publishDiagnostics", params);
    lexer_free(&lex);
}

// ---- Hover ----

static int is_keyword(const char *word) {
    for (int i = 0; seven_keywords[i]; i++)
        if (strcmp(word, seven_keywords[i]) == 0) return 1;
    return 0;
}

static int is_builtin(const char *word) {
    for (int i = 0; seven_builtins[i]; i++)
        if (strcmp(word, seven_builtins[i]) == 0) return 1;
    return 0;
}

static void handle_hover(const char *json, const char *id) {
    const char *pos_field = find_field(json, "position");
    if (!pos_field) { send_response(id, "null"); return; }

    const char *line_p = find_field(pos_field, "line");
    const char *char_p = find_field(pos_field, "character");
    if (!line_p || !char_p) { send_response(id, "null"); return; }

    int hover_line = atoi(line_p);
    int hover_char = atoi(char_p);

    // For now, provide keyword/builtin documentation
    // In production, we'd look up the document text and find the word at position
    char result[4096];
    snprintf(result, sizeof(result),
        "{\"contents\":{\"kind\":\"markdown\","
        "\"value\":\"**SEVEN Language**\\n\\n"
        "Line %d, Col %d\\n\\n"
        "Use `--ast` flag for the multi-pass pipeline.\"}}", hover_line, hover_char);
    send_response(id, result);
}

// ---- Completion ----

static void handle_completion(const char *json, const char *id) {
    char items[32768];
    int len = 0;
    len += snprintf(items + len, sizeof(items) - len, "{\"isIncomplete\":false,\"items\":[");

    int first = 1;
    for (int i = 0; seven_keywords[i]; i++) {
        if (!first) len += snprintf(items + len, sizeof(items) - len, ",");
        len += snprintf(items + len, sizeof(items) - len,
            "{\"label\":\"%s\",\"kind\":14,\"detail\":\"keyword\"}", seven_keywords[i]);
        first = 0;
    }
    for (int i = 0; seven_builtins[i]; i++) {
        if (!first) len += snprintf(items + len, sizeof(items) - len, ",");
        len += snprintf(items + len, sizeof(items) - len,
            "{\"label\":\"%s\",\"kind\":3,\"detail\":\"builtin function\"}", seven_builtins[i]);
        first = 0;
    }

    len += snprintf(items + len, sizeof(items) - len, "]}");
    send_response(id, items);
}

// ---- Document storage ----

#define MAX_DOCS 64
static struct { char *uri; char *text; } docs[MAX_DOCS];
static int doc_count = 0;

static void store_doc(const char *uri, const char *text) {
    for (int i = 0; i < doc_count; i++) {
        if (strcmp(docs[i].uri, uri) == 0) {
            free(docs[i].text);
            docs[i].text = strdup(text);
            return;
        }
    }
    if (doc_count < MAX_DOCS) {
        docs[doc_count].uri = strdup(uri);
        docs[doc_count].text = strdup(text);
        doc_count++;
    }
}

static void remove_doc(const char *uri) {
    for (int i = 0; i < doc_count; i++) {
        if (strcmp(docs[i].uri, uri) == 0) {
            free(docs[i].uri);
            free(docs[i].text);
            docs[i] = docs[--doc_count];
            return;
        }
    }
}

// ---- Unescape JSON string in-place ----

static void json_unescape(char *s) {
    char *r = s, *w = s;
    while (*r) {
        if (*r == '\\' && r[1]) {
            r++;
            switch (*r) {
                case 'n': *w++ = '\n'; break;
                case 't': *w++ = '\t'; break;
                case 'r': *w++ = '\r'; break;
                case '\\': *w++ = '\\'; break;
                case '"': *w++ = '"'; break;
                default: *w++ = '\\'; *w++ = *r; break;
            }
        } else {
            *w++ = *r;
        }
        r++;
    }
    *w = '\0';
}

// ---- Main loop ----

int main(int argc, char **argv) {
    // Log to stderr
    fprintf(stderr, "SEVEN LSP server starting...\n");

    char header[256];
    char *body = NULL;
    int body_cap = 0;

    while (1) {
        // Read headers
        int content_length = -1;
        while (fgets(header, sizeof(header), stdin)) {
            if (strncmp(header, "Content-Length:", 15) == 0) {
                content_length = atoi(header + 15);
            }
            if (header[0] == '\r' || header[0] == '\n') break;
        }

        if (content_length < 0) break;

        // Read body
        if (content_length + 1 > body_cap) {
            body_cap = content_length + 1;
            body = realloc(body, body_cap);
        }
        int read_total = 0;
        while (read_total < content_length) {
            int n = (int)fread(body + read_total, 1, content_length - read_total, stdin);
            if (n <= 0) break;
            read_total += n;
        }
        body[content_length] = '\0';

        fprintf(stderr, "LSP recv: %.200s\n", body);

        char *id = extract_id(body);
        char *method = extract_method(body);

        if (!method) { free(id); continue; }

        if (strcmp(method, "initialize") == 0) {
            send_response(id,
                "{\"capabilities\":{"
                    "\"textDocumentSync\":1,"
                    "\"completionProvider\":{\"triggerCharacters\":[\".\",\"(\"]},"
                    "\"hoverProvider\":true,"
                    "\"diagnosticProvider\":{\"interFileDependencies\":false,\"workspaceDiagnostics\":false}"
                "},"
                "\"serverInfo\":{\"name\":\"seven-lsp\",\"version\":\"1.0.0\"}}");
        }
        else if (strcmp(method, "initialized") == 0) {
            fprintf(stderr, "LSP initialized\n");
        }
        else if (strcmp(method, "shutdown") == 0) {
            send_response(id, "null");
        }
        else if (strcmp(method, "exit") == 0) {
            break;
        }
        else if (strcmp(method, "textDocument/didOpen") == 0) {
            char *uri = extract_string(find_field(body, "uri"));
            const char *text_p = find_field(body, "text");
            if (uri && text_p) {
                char *text = extract_string(text_p);
                if (text) {
                    json_unescape(text);
                    store_doc(uri, text);
                    publish_diagnostics(uri, text);
                    free(text);
                }
            }
            free(uri);
        }
        else if (strcmp(method, "textDocument/didChange") == 0) {
            char *uri = extract_string(find_field(body, "uri"));
            // Full document sync: get the text from contentChanges[0].text
            const char *changes = strstr(body, "contentChanges");
            if (uri && changes) {
                const char *text_p = find_field(changes, "text");
                if (text_p) {
                    char *text = extract_string(text_p);
                    if (text) {
                        json_unescape(text);
                        store_doc(uri, text);
                        publish_diagnostics(uri, text);
                        free(text);
                    }
                }
            }
            free(uri);
        }
        else if (strcmp(method, "textDocument/didClose") == 0) {
            char *uri = extract_string(find_field(body, "uri"));
            if (uri) {
                remove_doc(uri);
                // Clear diagnostics
                char params[1024];
                snprintf(params, sizeof(params),
                    "{\"uri\":\"%s\",\"diagnostics\":[]}", uri);
                send_notification("textDocument/publishDiagnostics", params);
            }
            free(uri);
        }
        else if (strcmp(method, "textDocument/hover") == 0) {
            handle_hover(body, id);
        }
        else if (strcmp(method, "textDocument/completion") == 0) {
            handle_completion(body, id);
        }
        else {
            // Unknown method with id — send null result
            if (strcmp(id, "null") != 0) {
                send_response(id, "null");
            }
        }

        free(id);
        free(method);
    }

    free(body);
    for (int i = 0; i < doc_count; i++) {
        free(docs[i].uri);
        free(docs[i].text);
    }

    fprintf(stderr, "SEVEN LSP server exiting.\n");
    return 0;
}
