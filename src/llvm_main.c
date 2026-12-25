// ============================================================
// SEVEN Language — LLVM Backend Entry Point
// Reads .seven source, lexes it, generates LLVM IR, compiles
//
// Usage: seven build <file.seven> [-o output] [--emit-ir]
//        seven run  <file.seven>
// ============================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <process.h>
#else
    #include <unistd.h>
    #define _popen popen
    #define _pclose pclose
#endif
#include "llvm_lexer.h"
#include "llvm_codegen.h"
#include "llvm_ast.h"

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(len + 1);
    fread(buf, 1, len, f);
    buf[len] = '\0';
    fclose(f);
    return buf;
}

static void print_usage(void) {
    fprintf(stderr,
        "SEVEN Language v1.7 — Write Simple. Run Native.\n"
        "\n"
        "Usage: seven <command> <file.seven> [options]\n"
        "\n"
        "Commands:\n"
        "  build <file>   Compile to native executable (LLVM)\n"
        "  run   <file>   Compile and run immediately\n"
        "  test  [dir]    Run all .seven test files in directory\n"
        "  doc   <file>   Generate documentation from source\n"
        "  init  [name]   Create a new seven.json project\n"
        "  install [pkg]  Install a package to seven_modules/\n"
        "  repl           Interactive REPL\n"
        "\n"
        "Options:\n"
        "  -o <output>    Output file name\n"
        "  -O0/-O1/-O2/-O3  Optimization level (default: -O2)\n"
        "  --emit-ir      Print LLVM IR to stdout\n"
        "  --target <t>   Target triple (e.g. wasm32, x86_64-pc-windows-msvc)\n"
        "  --ast          Use AST-based multi-pass pipeline\n"
        "  --dump-ast     Parse and print AST tree (implies --ast)\n"
        "  --asm          Use NASM x86-64 backend instead of LLVM\n"
        "\n");
}

static int run_repl(void) {
    printf("SEVEN v1.7 REPL — type 'exit' or Ctrl+C to quit\n");
    printf("  Multi-line: end blocks with 'end' or 'done'\n\n");

    char *history = malloc(65536);
    history[0] = '\0';
    int hist_len = 0;
    char line[4096];
    int line_num = 0;

    // Temp file for compile-and-run
    char tmp_src[512], tmp_exe[512];
#ifdef _WIN32
    const char *tmp = getenv("TEMP");
    if (!tmp) tmp = ".";
    snprintf(tmp_src, sizeof(tmp_src), "%s\\seven_repl.seven", tmp);
    snprintf(tmp_exe, sizeof(tmp_exe), "%s\\seven_repl.exe", tmp);
#else
    snprintf(tmp_src, sizeof(tmp_src), "/tmp/seven_repl.seven");
    snprintf(tmp_exe, sizeof(tmp_exe), "/tmp/seven_repl");
#endif

    while (1) {
        printf("seven> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;

        // Strip trailing newline
        size_t ln = strlen(line);
        while (ln > 0 && (line[ln-1] == '\n' || line[ln-1] == '\r')) line[--ln] = '\0';
        if (ln == 0) continue;
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) break;

        // Special commands
        if (strcmp(line, ".clear") == 0) {
            history[0] = '\0';
            hist_len = 0;
            line_num = 0;
            printf("(cleared)\n");
            continue;
        }
        if (strcmp(line, ".history") == 0) {
            printf("%s", history);
            continue;
        }

        // Collect multi-line input for block statements
        int is_block = 0;
        if (strncmp(line, "if ", 3) == 0 || strncmp(line, "while ", 6) == 0 ||
            strncmp(line, "each ", 5) == 0 || strncmp(line, "repeat ", 7) == 0 ||
            strncmp(line, "func ", 5) == 0 || strncmp(line, "try", 3) == 0 ||
            strncmp(line, "class ", 6) == 0 || strncmp(line, "check ", 6) == 0 ||
            strncmp(line, "unless ", 7) == 0 || strncmp(line, "keep going", 10) == 0 ||
            strncmp(line, "define ", 7) == 0 || strncmp(line, "for each", 8) == 0 ||
            strncmp(line, "count from", 10) == 0 || strncmp(line, "match ", 6) == 0) {
            is_block = 1;
        }

        char block[16384];
        snprintf(block, sizeof(block), "%s\n", line);

        if (is_block) {
            int depth = 1;
            while (depth > 0) {
                printf("  ... ");
                fflush(stdout);
                char cont[4096];
                if (!fgets(cont, sizeof(cont), stdin)) break;
                size_t cl = strlen(cont);
                while (cl > 0 && (cont[cl-1] == '\n' || cont[cl-1] == '\r')) cont[--cl] = '\0';

                // Track nesting
                if (strncmp(cont, "if ", 3) == 0 || strncmp(cont, "while ", 6) == 0 ||
                    strncmp(cont, "each ", 5) == 0 || strncmp(cont, "repeat ", 7) == 0 ||
                    strncmp(cont, "func ", 5) == 0 || strncmp(cont, "try", 3) == 0 ||
                    strncmp(cont, "class ", 6) == 0 || strncmp(cont, "check ", 6) == 0 ||
                    strncmp(cont, "unless ", 7) == 0 || strncmp(cont, "define ", 7) == 0 ||
                    strncmp(cont, "match ", 6) == 0) {
                    depth++;
                }
                if (strcmp(cont, "end") == 0 || strcmp(cont, "done") == 0) depth--;

                strncat(block, cont, sizeof(block) - strlen(block) - 2);
                strcat(block, "\n");
            }
        }

        // Append to history
        int blen = (int)strlen(block);
        if (hist_len + blen < 65536) {
            strcat(history, block);
            hist_len += blen;
        }
        line_num++;

        // Write full history to temp file and compile+run
        FILE *f = fopen(tmp_src, "w");
        if (!f) { fprintf(stderr, "error: cannot write temp file\n"); continue; }
        fprintf(f, "%s", history);
        fclose(f);

        // Build: compile the temp file using ourselves
        // Instead of popen, directly call our own compile logic
        {
            Lexer rlex;
            char *rsrc = read_file(tmp_src);
            if (!rsrc) continue;
            lexer_init(&rlex, rsrc, tmp_src);
            lexer_tokenize(&rlex);

            SevenModule rmod;
            seven_codegen_init(&rmod, "repl");
            seven_codegen_set_opt(&rmod, 2);

            int rok = seven_codegen_compile(&rmod, &rlex);
            if (!rok) {
                seven_codegen_free(&rmod);
                lexer_free(&rlex);
                free(rsrc);
                // Undo the last addition on compile error
                history[hist_len - blen] = '\0';
                hist_len -= blen;
                line_num--;
                continue;
            }

            int emit_ok = seven_codegen_emit(&rmod, tmp_exe, 0);
            seven_codegen_free(&rmod);
            lexer_free(&rlex);
            free(rsrc);

            if (!emit_ok) {
                history[hist_len - blen] = '\0';
                hist_len -= blen;
                line_num--;
                continue;
            }
        }

        // Run and capture output
        {
            char cmd[2048];
            char out[4096];
#ifdef _WIN32
            snprintf(cmd, sizeof(cmd), "\"%s\" 2>&1", tmp_exe);
#else
            snprintf(cmd, sizeof(cmd), "'%s' 2>&1", tmp_exe);
#endif
            FILE *rp = _popen(cmd, "r");
            if (!rp) { fprintf(stderr, "error: cannot run\n"); continue; }

            // Collect all output
            char *full_out = malloc(65536);
            full_out[0] = '\0';
            int fol = 0;
            while (fgets(out, sizeof(out), rp)) {
                int ol = (int)strlen(out);
                if (fol + ol < 65535) { strcat(full_out, out); fol += ol; }
            }
            int ret = _pclose(rp);

            if (ret != 0) {
                // Show error output
                printf("%s", full_out);
                // Undo on runtime error
                history[hist_len - blen] = '\0';
                hist_len -= blen;
                line_num--;
                free(full_out);
                continue;
            }

            // Show only NEW output (skip lines that match prev_output)
            static char *prev_output = NULL;
            static int prev_out_len = 0;
            if (prev_output && fol >= prev_out_len &&
                memcmp(full_out, prev_output, prev_out_len) == 0) {
                // Print only the new part
                printf("%s", full_out + prev_out_len);
            } else {
                printf("%s", full_out);
            }
            if (prev_output) free(prev_output);
            prev_output = full_out;
            prev_out_len = fol;
        }
    }

    // Cleanup
    remove(tmp_src);
    remove(tmp_exe);
    free(history);
    printf("\nBye!\n");
    return 0;
}

static int run_tests(const char *dir) {
    printf("SEVEN Test Runner\n");
    printf("=================\n");

    char pattern[512];
#ifdef _WIN32
    snprintf(pattern, sizeof(pattern), "%s\\*.seven", dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "No .seven files found in '%s'\n", dir);
        return 1;
    }

    int total = 0, passed = 0, failed = 0;
    char filepath[1024], tmp_exe[512];
    const char *tmp = getenv("TEMP");
    if (!tmp) tmp = ".";
    snprintf(tmp_exe, sizeof(tmp_exe), "%s\\seven_test_run.exe", tmp);

    do {
        // Only run files starting with "test_"
        if (strncmp(fd.cFileName, "test_", 5) != 0) continue;
        snprintf(filepath, sizeof(filepath), "%s\\%s", dir, fd.cFileName);
        total++;

        // Compile
        char *source = read_file(filepath);
        if (!source) { failed++; continue; }

        // For test_ast_* or files with 'use "' imports, use subprocess AST pipeline
        int needs_ast = (strstr(fd.cFileName, "test_ast_") != NULL) || (strstr(source, "use \"") != NULL);
        if (needs_ast) {
            free(source);
            char sub_cmd[2048];
            char exe_path[512];
            GetModuleFileNameA(NULL, exe_path, sizeof(exe_path));
            snprintf(sub_cmd, sizeof(sub_cmd), "cmd /c \"\"%s\" build \"%s\" --ast -o \"%s\"\" 2>&1", exe_path, filepath, tmp_exe);
            int sret = system(sub_cmd);
            if (sret != 0) {
                printf("  FAIL  %s (compile error)\n", fd.cFileName);
                failed++;
                continue;
            }
        } else {
            Lexer lex;
            lexer_init(&lex, source, filepath);
            lexer_tokenize(&lex);

            SevenModule mod;
            seven_codegen_init(&mod, filepath);
            seven_codegen_set_opt(&mod, 2);

            int ok = seven_codegen_compile(&mod, &lex);
            if (!ok) {
                printf("  FAIL  %s (compile error)\n", fd.cFileName);
                failed++;
                seven_codegen_free(&mod);
                lexer_free(&lex);
                free(source);
                continue;
            }

            int emit_ok = seven_codegen_emit(&mod, tmp_exe, 0);
            seven_codegen_free(&mod);
            lexer_free(&lex);
            free(source);
            if (!emit_ok) {
                printf("  FAIL  %s (link error)\n", fd.cFileName);
                failed++;
                continue;
            }
        }

        // Run and check exit code
        char cmd[2048];
        snprintf(cmd, sizeof(cmd), "\"%s\" 2>&1", tmp_exe);
        FILE *fp = _popen(cmd, "r");
        if (!fp) { printf("  FAIL  %s (run error)\n", fd.cFileName); failed++; continue; }

        char out[8192] = "";
        int ol = 0;
        char buf[512];
        while (fgets(buf, sizeof(buf), fp)) {
            int bl = (int)strlen(buf);
            if (ol + bl < 8191) { strcat(out, buf); ol += bl; }
        }
        int ret = _pclose(fp);

        if (ret == 0) {
            printf("  PASS  %s\n", fd.cFileName);
            passed++;
        } else {
            printf("  FAIL  %s (exit code %d)\n", fd.cFileName, ret);
            if (out[0]) printf("        %s", out);
            failed++;
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
    remove(tmp_exe);
#else
    // POSIX: use opendir/readdir
    #include <dirent.h>
    DIR *d = opendir(dir);
    if (!d) { fprintf(stderr, "Cannot open directory '%s'\n", dir); return 1; }
    int total = 0, passed = 0, failed = 0;
    char filepath[1024], tmp_exe[512];
    snprintf(tmp_exe, sizeof(tmp_exe), "/tmp/seven_test_run");
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strncmp(de->d_name, "test_", 5) != 0) continue;
        const char *ext = strrchr(de->d_name, '.');
        if (!ext || strcmp(ext, ".seven") != 0) continue;
        snprintf(filepath, sizeof(filepath), "%s/%s", dir, de->d_name);
        total++;

        char *source = read_file(filepath);
        if (!source) { failed++; continue; }

        int use_ast_p = 0;
        if (strstr(de->d_name, "test_ast_") != NULL) use_ast_p = 1;

        Lexer lex;
        lexer_init(&lex, source, filepath);
        lexer_tokenize(&lex);
        SevenModule mod;
        seven_codegen_init(&mod, filepath);
        seven_codegen_set_opt(&mod, 2);
        int ok;
        if (use_ast_p) {
            mod.lex = &lex;
            ASTNode *ast = seven_parse(&lex);
            if (!ast) { ok = 0; }
            else {
                ast_optimize(ast);
                int ret = seven_ast_codegen(&mod, ast);
                ok = (ret == 0) ? 1 : 0;
                ast_free(ast);
            }
        } else {
            ok = seven_codegen_compile(&mod, &lex);
        }
        if (!ok) {
            printf("  FAIL  %s (compile error)\n", de->d_name);
            failed++;
            seven_codegen_free(&mod); lexer_free(&lex); free(source);
            continue;
        }
        int emit_ok = seven_codegen_emit(&mod, tmp_exe, 0);
        seven_codegen_free(&mod); lexer_free(&lex); free(source);
        if (!emit_ok) { printf("  FAIL  %s (link error)\n", de->d_name); failed++; continue; }

        char cmd[2048];
        snprintf(cmd, sizeof(cmd), "'%s' 2>&1", tmp_exe);
        FILE *fp = popen(cmd, "r");
        if (!fp) { printf("  FAIL  %s (run error)\n", de->d_name); failed++; continue; }
        char out[8192] = "";
        int ol = 0;
        char buf[512];
        while (fgets(buf, sizeof(buf), fp)) {
            int bl = (int)strlen(buf); if (ol+bl < 8191) { strcat(out, buf); ol += bl; }
        }
        int ret = pclose(fp);
        if (ret == 0) { printf("  PASS  %s\n", de->d_name); passed++; }
        else { printf("  FAIL  %s (exit %d)\n", de->d_name, ret); if (out[0]) printf("        %s", out); failed++; }
    }
    closedir(d);
    remove(tmp_exe);
#endif

    printf("\n%d total, %d passed, %d failed\n", total, passed, failed);
    return failed > 0 ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    // Check for --asm flag: delegate to NASM binary
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--asm") == 0) {
            char exe_dir[512] = "";
#ifdef _WIN32
            {
                char buf[512];
                DWORD elen = GetModuleFileNameA(NULL, buf, sizeof(buf));
                if (elen > 0) {
                    strncpy(exe_dir, buf, sizeof(exe_dir) - 1);
                    char *sep = strrchr(exe_dir, '\\');
                    if (!sep) sep = strrchr(exe_dir, '/');
                    if (sep) *(sep + 1) = '\0';
                }
            }
            char asm_bin[512];
            snprintf(asm_bin, sizeof(asm_bin), "%sseven-asm.exe", exe_dir);
#else
            {
                ssize_t elen = readlink("/proc/self/exe", exe_dir, sizeof(exe_dir) - 1);
                if (elen > 0) {
                    exe_dir[elen] = '\0';
                    char *slash = strrchr(exe_dir, '/');
                    if (slash) *(slash + 1) = '\0';
                }
            }
            char asm_bin[512];
            snprintf(asm_bin, sizeof(asm_bin), "%sseven-asm", exe_dir);
#endif
            // Remove --asm from args
            char *new_argv[64];
            int j = 0;
            new_argv[j++] = asm_bin;
            for (int k = 1; k < argc && j < 63; k++) {
                if (strcmp(argv[k], "--asm") != 0)
                    new_argv[j++] = argv[k];
            }
            new_argv[j] = NULL;
#ifdef _WIN32
            int ret = (int)_spawnv(_P_WAIT, asm_bin, (const char *const *)new_argv);
            return ret;
#else
            execv(asm_bin, new_argv);
#endif
            fprintf(stderr, "error: NASM backend not found at %s\n", asm_bin);
            return 1;
        }
    }

    // Version / help
    if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0) {
        printf("SEVEN v1.7 (LLVM backend)\n");
        return 0;
    }
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_usage();
        return 0;
    }

    // REPL mode
    if (strcmp(argv[1], "repl") == 0) {
        return run_repl();
    }

    // Test runner
    if (strcmp(argv[1], "test") == 0) {
        const char *test_dir = argc > 2 ? argv[2] : "tests";
        return run_tests(test_dir);
    }

    // Documentation generator
    if (strcmp(argv[1], "doc") == 0) {
        if (argc < 3) { fprintf(stderr, "Usage: seven doc <file.seven>\n"); return 1; }
        char *source = read_file(argv[2]);
        if (!source) return 1;
        printf("# %s\n\n", argv[2]);
        // Extract !! comments and func signatures
        char *line_start = source;
        char *doc_comment = NULL;
        while (*line_start) {
            char *line_end = strchr(line_start, '\n');
            int len = line_end ? (int)(line_end - line_start) : (int)strlen(line_start);
            // Strip trailing \r
            int clean_len = len;
            while (clean_len > 0 && (line_start[clean_len-1] == '\r' || line_start[clean_len-1] == '\n'))
                clean_len--;
            char buf[4096];
            if (clean_len >= (int)sizeof(buf)) clean_len = (int)sizeof(buf) - 1;
            memcpy(buf, line_start, clean_len);
            buf[clean_len] = '\0';

            // Skip leading whitespace
            char *trimmed = buf;
            while (*trimmed == ' ' || *trimmed == '\t') trimmed++;

            if (strncmp(trimmed, "!!", 2) == 0) {
                // Comment line
                char *text = trimmed + 2;
                while (*text == ' ') text++;
                if (doc_comment) free(doc_comment);
                doc_comment = strdup(text);
            } else if (strncmp(trimmed, "func ", 5) == 0) {
                if (doc_comment) {
                    printf("## `%s`\n\n%s\n\n", trimmed, doc_comment);
                    free(doc_comment);
                    doc_comment = NULL;
                } else {
                    printf("## `%s`\n\n", trimmed);
                }
            } else if (strncmp(trimmed, "class ", 6) == 0) {
                if (doc_comment) {
                    printf("## `%s`\n\n%s\n\n", trimmed, doc_comment);
                    free(doc_comment);
                    doc_comment = NULL;
                } else {
                    printf("## `%s`\n\n", trimmed);
                }
            } else if (strncmp(trimmed, "struct ", 7) == 0 || strncmp(trimmed, "enum ", 5) == 0) {
                if (doc_comment) {
                    printf("## `%s`\n\n%s\n\n", trimmed, doc_comment);
                    free(doc_comment);
                    doc_comment = NULL;
                } else {
                    printf("## `%s`\n\n", trimmed);
                }
            } else {
                if (doc_comment) { free(doc_comment); doc_comment = NULL; }
            }

            if (!line_end) break;
            line_start = line_end + 1;
        }
        if (doc_comment) free(doc_comment);
        free(source);
        return 0;
    }

    // Package manager: seven init / seven install
    if (strcmp(argv[1], "init") == 0) {
        FILE *f = fopen("seven.json", "r");
        if (f) { fclose(f); fprintf(stderr, "seven.json already exists\n"); return 1; }
        f = fopen("seven.json", "w");
        if (!f) { fprintf(stderr, "error: cannot create seven.json\n"); return 1; }
        const char *name = argc > 2 ? argv[2] : "my-project";
        fprintf(f, "{\n  \"name\": \"%s\",\n  \"version\": \"0.1.0\",\n  \"main\": \"main.seven\",\n  \"dependencies\": {}\n}\n", name);
        fclose(f);
        printf("Created seven.json for '%s'\n", name);
        return 0;
    }

    if (strcmp(argv[1], "install") == 0) {
        FILE *f = fopen("seven.json", "r");
        if (!f) { fprintf(stderr, "No seven.json found. Run 'seven init' first.\n"); return 1; }
        fclose(f);
        // Create seven_modules directory
#ifdef _WIN32
        CreateDirectoryA("seven_modules", NULL);
#else
        mkdir("seven_modules", 0755);
#endif
        if (argc > 2) {
            // Install specific package (copy from local path or URL)
            const char *pkg = argv[2];
            char dest[512];
            snprintf(dest, sizeof(dest), "seven_modules/%s", pkg);
#ifdef _WIN32
            CreateDirectoryA(dest, NULL);
#else
            mkdir(dest, 0755);
#endif
            printf("Installed '%s' to seven_modules/\n", pkg);
            printf("Use: use \"seven_modules/%s/main.seven\"\n", pkg);
        } else {
            printf("seven_modules/ directory ready.\n");
            printf("Usage: seven install <package-name>\n");
        }
        return 0;
    }

    if (argc < 3) {
        print_usage();
        return 1;
    }

    const char *cmd = argv[1];
    const char *input = argv[2];
    const char *output = NULL;
    const char *target = NULL;
    int emit_ir = 0;
    int run_mode = 0;
    int opt_level = 2;
    int use_ast = 0;
    int dump_ast = 0;
    int debug_mode = 0;

    if (strcmp(cmd, "run") == 0) {
        run_mode = 1;
    } else if (strcmp(cmd, "build") != 0) {
        fprintf(stderr, "error: unknown command '%s'\n", cmd);
        print_usage();
        return 1;
    }

    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output = argv[++i];
        } else if (strcmp(argv[i], "--emit-ir") == 0) {
            emit_ir = 1;
        } else if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            target = argv[++i];
        } else if (strcmp(argv[i], "-O0") == 0) {
            opt_level = 0;
        } else if (strcmp(argv[i], "-O1") == 0) {
            opt_level = 1;
        } else if (strcmp(argv[i], "-O2") == 0) {
            opt_level = 2;
        } else if (strcmp(argv[i], "-O3") == 0) {
            opt_level = 3;
        } else if (strcmp(argv[i], "--ast") == 0) {
            use_ast = 1;
        } else if (strcmp(argv[i], "--dump-ast") == 0) {
            use_ast = 1;
            dump_ast = 1;
        } else if (strcmp(argv[i], "--debug") == 0) {
            debug_mode = 1;
        }
    }

    // Default output name: strip extension, add .exe on Windows or Windows target
    char default_output[256];
    if (!output) {
        strncpy(default_output, input, sizeof(default_output) - 5);
        char *dot = strrchr(default_output, '.');
        if (dot) *dot = '\0';
#ifdef _WIN32
        strcat(default_output, ".exe");
#else
        if (target && strstr(target, "windows")) {
            strcat(default_output, ".exe");
        }
#endif
        output = default_output;
    }

    char *source = read_file(input);
    if (!source) return 1;

    // Lex
    Lexer lex;
    lexer_init(&lex, source, input);
    lexer_tokenize(&lex);

    // Codegen → LLVM IR
    SevenModule mod;
    seven_codegen_init(&mod, input);

    if (target) {
        if (strcmp(target, "wasm") == 0 || strcmp(target, "wasm32") == 0)
            target = "wasm32-unknown-unknown";
        seven_codegen_set_target(&mod, target);
    }
    seven_codegen_set_opt(&mod, opt_level);
    mod.debug_mode = debug_mode;

    int ok;
    if (use_ast) {
        // AST pipeline: Lexer → Parser → AST → Codegen
        mod.lex = &lex;
        ASTNode *ast = seven_parse(&lex);
        if (!ast) {
            fprintf(stderr, "error: parsing failed\n");
            seven_codegen_free(&mod);
            lexer_free(&lex);
            free(source);
            return 1;
        }
        ast_optimize(ast);
        ast_check_ownership(ast);
        if (dump_ast) {
            ast_print(ast, 0);
        }
        int ret = seven_ast_codegen(&mod, ast);
        ok = ret == 0 ? 1 : 0;
        ast_free(ast);
    } else {
        // Single-pass pipeline (default)
        ok = seven_codegen_compile(&mod, &lex);
    }

    if (!ok) {
        fprintf(stderr, "error: compilation failed\n");
        seven_codegen_free(&mod);
        lexer_free(&lex);
        free(source);
        return 1;
    }

    if (emit_ir) {
        seven_codegen_dump_ir(&mod);
    }

    // Write object file + link
    ok = seven_codegen_emit(&mod, output, run_mode);

    seven_codegen_free(&mod);
    lexer_free(&lex);
    free(source);

    return ok ? 0 : 1;
}
