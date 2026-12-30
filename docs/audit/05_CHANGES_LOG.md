# SEVEN v2.0 Audit — Changes Log

## Summary
- **6 files modified** (source code + build script)
- **3 files created** (regression tests)
- **6 files created** (audit reports in `docs/audit/`)
- **0 files deleted**
- **0 breaking changes**

---

## Source Code Changes

### 1. `src/llvm_lexer.c` — Single-Quote + Triple-Quote String Support
**Bug fixed:** BUG-001, BUG-002

**Changes:**
- Added triple-quote string detection (`"""..."""`) with multi-line support before double-quote check
  - Strips leading/trailing newlines from triple-quote content
  - Scans until closing `"""`
- Changed single-character string detection from `'"'` only to `'"' || '\''`
  - Introduced `quote` variable to track the delimiter character
  - Added `'\''` escape handling inside single-quote strings
  - Both single and double quotes produce identical `TOK_STRING` tokens

**Lines affected:** ~137–180 (string literal scanning block)

### 2. `src/llvm_runtime.c` — Array Contains Function
**Bug fixed:** BUG-003 (prerequisite for `in` operator)

**Changes:**
- Added `seven_arr_contains(int64_t *arr, int64_t val)` function
  - Returns 1 if `val` is found in `arr`, 0 otherwise
  - Uses `is_string_heuristic()` for string comparison within arrays
  - Handles both integer equality and string `strcmp` comparison
  - Null-safe: returns 0 for null arrays

**Lines affected:** Inserted after `seven_smart_add()`

### 3. `src/llvm_runtime.h` — Runtime Header Declaration
**Bug fixed:** BUG-003 (prerequisite)

**Changes:**
- Added declaration: `int64_t seven_arr_contains(int64_t *arr, int64_t val);`

**Lines affected:** Line 43 (after `seven_arr_len`)

### 4. `src/llvm_codegen.c` — `in` Operator + Dual-Variable `each`
**Bugs fixed:** BUG-003, BUG-004, BUG-005

**Changes:**

#### 4a. Static variable declaration
- Added `rt_arr_contains` to the array runtime function pointers

#### 4b. External function declaration
- Added `FN(rt_arr_contains, "seven_arr_contains", i64, 2, i8ptr, i64)` in `declare_externals()`

#### 4c. `in` operator (compile_comparison)
- Added `TOK_IN` handling before natural infix operators
- Compiles `val in arr` to `seven_arr_contains(arr_ptr, val_i64)`
- RHS is compiled as a full expression (supports `x in [1,2,3]` and `x in myArray`)

#### 4d. Dual-variable `each` (compile_each)
- After reading first identifier, checks for `TOK_COMMA`
- If comma found: first ident = index variable, second ident = value variable
- Index variable receives the loop counter (0, 1, 2...)
- Value variable receives the element (same as before)
- Backward compatible: single-variable `each arr as v` still works unchanged

#### 4e. Regression fix (compile_nat_insert)
- Changed `compile_expr(mod)` to `compile_additive(mod)` for index after `at`
- Prevents `in` operator from intercepting `insert X at Y in Z` natural-mode syntax

**Lines affected:** ~31, ~367, ~1605–1618, ~3659–3700, ~3794

### 5. `build.bat` — Version Update
- Changed `echo  SEVEN Language v1.5` to `echo  SEVEN Language v2.0`

---

## Test Files Created

### 6. `tests/test_audit_lexer.seven`
- Tests single-quote strings (`'hello'`)
- Tests triple-quote strings (`"""..."""`)
- Tests escape sequences in single quotes (`'it\'s fine'`)
- Tests empty string equality

### 7. `tests/test_audit_in_operator.seven`
- Tests integer membership (`5 in [1,3,5,7,9]`)
- Tests non-membership (4 not in list)
- Tests variable in array (`x in nums`)
- Tests string membership (`"bob" in names`)

### 8. `tests/test_audit_each_dual.seven`
- Tests `each words as i, w` (index + value)
- Tests backward compatibility: `each nums as n` (single variable)

---

## Audit Reports Created

| File | Description |
|------|-------------|
| `docs/audit/01_CODEBASE_AUDIT.md` | Full architecture, file inventory, test results, bug categories |
| `docs/audit/02_BUG_REPORT.md` | 6 bugs documented (BUG-001 through BUG-006) |
| `docs/audit/03_FIX_PLAN.md` | 5-phase implementation plan with risk assessment |
| `docs/audit/04_TEST_RESULTS.md` | Pre/post-fix test results comparison |
| `docs/audit/05_CHANGES_LOG.md` | This file — all changes documented |
| `docs/audit/06_PRODUCTION_READINESS.md` | Final assessment |
