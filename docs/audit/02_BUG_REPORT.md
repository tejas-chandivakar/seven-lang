# SEVEN v1.5 — Bug Report

**Date:** 2026-12-26

---

## BUG-001: Single-quote strings not tokenized

**Severity:** P0 — Critical
**File:** `src/llvm_lexer.c` line 137
**Symptom:** `s = 'hello'` produces `unexpected character '''` warning and compile error
**Root cause:** Lexer only handles `"` as string delimiter, `'` is unrecognized
**Affected tests:** `test_string.seven`, `test_phase2a.seven`
**Fix:** Add `'...'` handling in `lexer_tokenize()`, mirroring `"..."` logic

---

## BUG-002: Triple-quote strings not tokenized

**Severity:** P0 — Critical
**File:** `src/llvm_lexer.c` line 137
**Symptom:** `s = """multi\nline"""` skips tokens and misparses
**Root cause:** `"""` is treated as empty string `""` + stray `"`
**Affected tests:** `test_phase2a.seven`, `test_string.seven`
**Fix:** Detect `"""` sequence and read until closing `"""`

---

## BUG-003: `in` operator not implemented in expression parser

**Severity:** P0 — Critical
**File:** `src/llvm_codegen.c` (expression chain)
**Symptom:** `if x in [1, 2, 3]` produces "skipping token in" warnings
**Root cause:** `TOK_IN` not handled in `compile_comparison()` or any expression function
**Affected tests:** `test_all.seven`, `test_array.seven`
**Fix:** Add `TOK_IN` case to `compile_comparison()` calling `seven_arr_contains()` runtime function

---

## BUG-004: `each...as i, v` dual-variable iteration not supported

**Severity:** P0 — Critical
**File:** `src/llvm_codegen.c` line 3649
**Symptom:** `each arr as i, v` skips the comma, `v` is undefined
**Root cause:** `compile_each()` reads only one `TOK_IDENT` after `as`
**Affected tests:** `test_all.seven`, `test_array.seven`
**Fix:** After reading first ident, check for `TOK_COMMA`; if present, read second ident. First = index, second = value.

---

## BUG-005: Missing `seven_arr_contains()` runtime function

**Severity:** P1 — Important
**File:** `src/llvm_runtime.c`
**Symptom:** N/A (prerequisite for BUG-003 fix)
**Root cause:** NASM runtime has `rt_arr_contains` but LLVM runtime doesn't
**Fix:** Implement `seven_arr_contains(int64_t *arr, int64_t val)` with heuristic string comparison

---

## BUG-006: Build version string outdated

**Severity:** P2 — Minor
**File:** `build.bat` line 11
**Symptom:** Build output says "v1.5" but project is at v2.0
**Fix:** Update version string
