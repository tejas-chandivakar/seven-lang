# SEVEN v1.5 — Codebase Audit Report

**Date:** 2026-12-26
**Auditor:** Automated deep audit
**Repository:** E:\SEVEN language

---

## 1. Architecture Overview

SEVEN is a compiled programming language with LLVM backend. It has two compilation pipelines:

| Pipeline | Mode | Flow |
|----------|------|------|
| Default (single-pass) | `seven run file.seven` | Source → Lexer → Codegen → LLVM IR → Native |
| AST (multi-pass) | `seven run file.seven --ast` | Source → Lexer → Parser → AST → AST Codegen → LLVM IR → Native |

**Core files (14,280 lines of C):**

| File | Lines | Purpose |
|------|-------|---------|
| `src/llvm_codegen.c` | 5,913 | Default pipeline codegen (single-pass, token-driven) |
| `src/llvm_runtime.c` | 2,465 | Runtime library (strings, arrays, dicts, I/O, math, async) |
| `src/llvm_parser.c` | 1,437 | AST parser (recursive descent) |
| `src/llvm_ast_codegen.c` | 1,329 | AST pipeline codegen |
| `src/llvm_main.c` | 752 | CLI, test runner, build orchestration |
| `src/llvm_lexer.c` | 447 | Tokenizer |
| `src/llvm_runtime_wasm.c` | 412 | WASM-specific runtime |
| `src/seven_lsp.c` | 394 | LSP server |
| `src/llvm_runtime.h` | 301 | Runtime header |
| `src/llvm_ast.h` | 385 | AST node definitions |
| `src/llvm_codegen.h` | 214 | Codegen shared header |
| `src/llvm_lexer.h` | 231 | Lexer header |

**Self-hosted compiler (5,610 lines of SEVEN):**

| File | Lines | Purpose |
|------|-------|---------|
| `self/compiler.seven` | 1,529 | Single-pass compiler (lexer + codegen → NASM) |
| `self/parser.seven` | 616 | Recursive descent AST parser |
| `self/codegen.seven` | 495 | AST → x86-64 NASM code generator |
| `self/lexer.seven` | 262 | Standalone lexer module |
| `src/self/parser.seven` | 825 | Multi-pass AST parser (for `use` imports) |
| `src/self/codegen.seven` | 511 | Multi-pass code generator |
| `src/self/irgen.seven` | 585 | IR generator |
| `src/self/analyzer.seven` | 392 | Semantic analyzer |
| `src/self/lexer.seven` | 320 | Lexer for multi-pass pipeline |
| `src/self/compile.seven` | 68 | Compilation driver |

**Tests:** 110 test files in `tests/`
**Tools:** REPL, formatter, linter, profiler, test runner, package manager (all in `tools/`)
**Editor:** VS Code extension with syntax highlighting, snippets, LSP integration

---

## 2. Build System

- **Windows:** `build.bat` — requires LLVM/Clang + Visual Studio (MSVC CRT)
- **Linux:** `build.sh` + `Makefile` + `CMakeLists.txt`
- **Output:** `build/seven.exe`, `build/seven_runtime_win.o`, `build/seven-lsp.exe`

**Build status:** Compiles successfully on Windows.

---

## 3. Test Suite Results (Pre-Fix Baseline)

**110 total, 105 passed, 5 failed**

| Test | Status | Root Cause |
|------|--------|------------|
| `test_all.seven` | FAIL | `in` operator + `each...as i, v` not supported in default pipeline |
| `test_array.seven` | FAIL | `each...as i, n` (dual-variable) + `in` operator not supported |
| `test_phase2a.seven` | FAIL | Single-quote strings + triple-quote strings not in lexer |
| `test_string.seven` | FAIL | Single-quote strings not in lexer |
| `test_use_minimal.seven` | FAIL | `use "..."` requires AST pipeline (expected behavior) |

---

## 4. Bug Categories Found

### P0 — Critical (Language features advertised but broken in default pipeline)

1. **Single-quote strings not tokenized** — Lexer only handles `"..."`, not `'...'`
2. **Triple-quote strings not tokenized** — `"""..."""` multi-line strings not handled
3. **`in` operator missing from expression parser** — `x in [1, 2, 3]` skips tokens
4. **`each...as i, v` dual-variable not implemented** — Only single variable supported

### P1 — Important (Missing runtime functions)

5. **No `seven_arr_contains()` in LLVM runtime** — Needed for `in` operator
6. **Build script version mismatch** — `build.bat` says v1.5, website says v2.0

### P2 — Minor (Cleanup)

7. **100+ stale .asm/.o/.exe files in repo root** — Build artifacts not gitignored
8. **Two duplicate self-hosted compiler trees** — `self/` and `src/self/` with overlapping functionality

---

## 5. Files Requiring Changes

| Priority | File | Change |
|----------|------|--------|
| P0 | `src/llvm_lexer.c` | Add single-quote + triple-quote string support |
| P0 | `src/llvm_codegen.c` | Add `in` operator + dual-variable `each` |
| P1 | `src/llvm_runtime.c` | Add `seven_arr_contains()` function |
| P1 | `src/llvm_runtime.h` | Declare `seven_arr_contains()` |
| P1 | `src/llvm_codegen.c` | Declare + wire `seven_arr_contains` external |
| P2 | `build.bat` | Version string update |
| P2 | `.gitignore` | Add stale artifact patterns |
