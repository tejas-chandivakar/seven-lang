# SEVEN v1.5 — Fix Plan

**Date:** 2026-12-26

---

## Implementation Order

### Phase 1: Lexer fixes (non-breaking)

1. **Single-quote strings** — Add `'...'` tokenization in `llvm_lexer.c`
2. **Triple-quote strings** — Add `"""..."""` multi-line string support in `llvm_lexer.c`
3. **Regression test** — `tests/test_audit_lexer.seven`

### Phase 2: Runtime additions (non-breaking)

4. **`seven_arr_contains()`** — Add array membership check to `llvm_runtime.c`
5. **Header declaration** — Add to `llvm_runtime.h`
6. **Regression test** — `tests/test_audit_in_operator.seven`

### Phase 3: Codegen features (non-breaking)

7. **`in` operator** — Add `TOK_IN` handling in `compile_comparison()` in `llvm_codegen.c`
8. **Dual-variable `each`** — Extend `compile_each()` to support `each arr as i, v`
9. **Wire `seven_arr_contains`** — Declare in `declare_externals()` in `llvm_codegen.c`
10. **Regression tests** — `tests/test_audit_each_dual.seven`

### Phase 4: Cleanup (non-breaking)

11. **Build version** — Update `build.bat` version string
12. **`.gitignore`** — Add root-level artifact patterns

### Phase 5: Validation

13. Rebuild compiler
14. Run full test suite
15. Verify all 5 previously-failing tests now pass
16. Verify no regressions in the 105 previously-passing tests

---

## Risk Assessment

All fixes are **additive** — no existing behavior is modified:

- Single-quote + triple-quote strings: new code paths in lexer, existing `"..."` path unchanged
- `in` operator: new case in `compile_comparison()`, no existing cases touched
- Dual-variable `each`: extends existing function, single-variable path preserved
- Runtime: new function, all existing functions unchanged

**Preservation guarantees:**
- Dynamic typing: untouched
- Static/gradual typing: untouched
- LLVM integration: untouched
- Both compiler pipelines: untouched
- Self-hosted compiler: untouched
- 105 passing tests: must remain passing
