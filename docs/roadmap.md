# SEVEN Development Roadmap

## Phase 1 — Mini Bootstrap Compiler (COMPLETE)
**Language:** x86-64 NASM Assembly
**Goal:** First working `seven build main.seven → executable`

- [x] Lexer (tokenizer)
- [x] Code Generator (single-pass, no AST)
- [x] Runtime library (print, strings, arrays, file I/O)
- [x] 39 core tests passing

---

## Phase 2 — Core Language Features (COMPLETE)
**Goal:** Expand language with practical features

- [x] String methods (.upper, .lower, .trim, .contains, .replace, .split, etc.)
- [x] Array operations (push, pop, sort, join, range, slice, reverse, step)
- [x] Comparison operators (above, below, atleast, atmost, is, isnt)
- [x] Error handling (try/catch/done)
- [x] File I/O (write/read statements)

---

## Phase 3 — Expression System (COMPLETE)
**Goal:** Full expression evaluation

- [x] Operator precedence (or → and → compare → add → mul → unary → primary)
- [x] Boolean operators (and, or, not)
- [x] String interpolation
- [x] Negative indexing

---

## Phase 4 — Advanced Features (COMPLETE)
**Goal:** Functions, classes, natural mode

- [x] User-defined functions with parameters
- [x] Variadic parameters (many)
- [x] Array subscript assignment
- [x] Each/as iteration with index
- [x] Inline assembly (asm: block)

---

## Phase 5 — Self-Hosted Compiler (COMPLETE)
**Goal:** Compiler written in SEVEN itself

- [x] Self-hosted compiler bootstraps successfully
- [x] 46 tests passing

---

## Phase 6 — Standard Library (COMPLETE)
**Goal:** Expand built-in functions for real-world programs

### String Functions
- [x] `replace(str, old, new)` — replace substring
- [x] `upper(str)` / `lower(str)` — case conversion
- [x] `trim(str)` — strip whitespace
- [x] `find(str, sub)` — find substring index
- [x] `count(str, sub)` — count occurrences
- [x] `pad(str, width, char)` — left-pad to width

### Math Functions
- [x] `pow(base, exp)` — integer exponentiation
- [x] `clamp(val, lo, hi)` — clamp to range
- [x] `sign(n)` — returns -1, 0, or 1
- [x] `gcd(a, b)` — greatest common divisor
- [x] `sum(arr)` — sum array elements
- [x] `avg(arr)` — average (integer division)

### Array Functions
- [x] `find(arr, val)` — find index of element
- [x] `fill(n, val)` — create array of n copies
- [x] `concat(arr1, arr2)` — merge arrays
- [x] `unique(arr)` — deduplicate
- [x] `insert(arr, idx, val)` — insert at index
- [x] `remove(arr, idx)` — remove at index

### Conversion Functions
- [x] `hex(n)` — integer to hex string
- [x] `bin(n)` — integer to binary string
- [x] `bool(val)` — convert to boolean (1/0)
- [x] `number(str)` — string to integer

### File I/O Functions
- [x] `exists(path)` — check if file exists
- [x] `append(path, data)` — append to file
- [x] `delete(path)` — delete file
- [x] `lines(path)` — read file as array of lines

### OS/System Functions
- [x] `time()` — unix timestamp (seconds)
- [x] `clock()` — monotonic nanoseconds
- [x] `sleep(seconds)` — pause execution
- [x] `args()` — command-line arguments as array
- [x] `env(name)` — get environment variable
- [x] `system(cmd)` — execute shell command

**Total: 28 new built-in functions, 51 tests passing**

---

## Phase 7 — Developer Tools (COMPLETE)
**Goal:** Tools for writing and debugging SEVEN code

- [x] REPL — interactive shell (`tools/repl`)
- [x] Formatter — auto-indent (`tools/fmt`, `--check` mode)
- [x] VS Code Extension — syntax highlighting, snippets (v0.2.0)
- [x] Linter — block matching, style checks, variable usage (`tools/lint`)
- [x] Profiler — compile/asm/execution timing (`tools/profile`)

## Phase 8 — Package Manager (SPM) (COMPLETE)
**Goal:** Package management for SEVEN projects

- [x] `spm init` — create seven.pkg manifest
- [x] `spm install <pkg>` — install from local path, GitHub, or registry
- [x] `spm uninstall <pkg>` — remove installed packages
- [x] `spm list` — list installed packages
- [x] `spm info [pkg]` — show package/project info
- [x] `spm publish` — package as tarball for distribution
- [x] `spm search <query>` — search the registry
- [x] `spm update` — update all installed packages
- [x] `spm run <script>` — run named scripts from seven.pkg
- [x] Lock file (spm.lock) for reproducible installs
- [x] GitHub-based package registry (seven-packages org)
- [x] Example package (mathext) with fibonacci, is_prime, abs, min, max

## Phase 9 — Testing Framework (COMPLETE)
**Goal:** Assert-based testing with automated test runner

- [x] `assert(cond, msg)` — builtin keyword (runtime + codegen)
- [x] Test runner — auto-discovers `test_*.seven` files (`tools/test`)
- [x] Colored pass/fail/skip output with failure details
- [x] Assert-based test suite — math, strings, arrays, control flow, functions, conversions
- [x] 54 tests passing (7 new assert-based + 47 existing)

## Phase 10 — Advanced Features (COMPLETE)
**Goal:** Bitwise operators, string indexing, ord/chr, substr

- [x] Bitwise operators (band, bor, bxor, bnot, shl, shr)
- [x] `substr(str, start, len)` — substring extraction
- [x] `ord(char)` / `chr(code)` — character ↔ ASCII conversion
- [x] String indexing with `char_at`
- [x] 60+ tests passing

---

## Phase 11 — Self-Hosted Compiler Modules (COMPLETE)
**Goal:** Full self-hosted compiler pipeline written in SEVEN

- [x] Self-hosted lexer (`src/self/lexer.seven`)
- [x] Self-hosted parser (`src/self/parser.seven`) — map-based AST
- [x] Self-hosted semantic analyzer (`src/self/analyzer.seven`)
- [x] Self-hosted IR generator (`src/self/irgen.seven`)
- [x] Self-hosted code generator (`src/self/codegen.seven`) — IR → x86-64 assembly
- [x] Full test coverage for each module

---

## Phase 12 — Imports & Compiler Pipeline (COMPLETE)
**Goal:** `use` keyword for imports, full pipeline driver

- [x] `use "path.seven"` — import/include with duplicate-guard
- [x] `compile.seven` — connects all 5 modules into end-to-end pipeline
- [x] Runtime hardening: heap 16MB → 64MB, OOM error messages, variable overflow checking
- [x] Interpreter buffer increases: 4096 variables, 524288 scope stack entries
- [x] 70 tests passing (zero regressions)

---

## Phase 13 — LLVM Backend (COMPLETE)
**Goal:** High-performance native compilation via LLVM

### 13a — LLVM Setup + Basic Features
- [x] C lexer (`llvm_lexer.c`) — tokenizes .seven source
- [x] LLVM codegen (`llvm_codegen.c`) — generates LLVM IR
- [x] Variables, math, if/elif/else, while, repeat, func, assert
- [x] Expression precedence: primary → mul → add → compare → and → or
- [x] 33x faster than NASM interpreter (0.05s vs 1.67s on 100M loop benchmark)

### 13b — Strings & Arrays
- [x] String concatenation with `+` operator
- [x] String comparison with `is`/`isnt`
- [x] Array literals `[1, 2, 3]`
- [x] Array subscript `arr[i]`
- [x] `each`/`as` loop over arrays
- [x] `push`/`pop` statements
- [x] Method syntax: `.len()`, `.upper()`, `.lower()`, `.push()`, `.sort()`, etc.

### 13c — Standard Library (28 builtins)
- [x] C runtime library (`llvm_runtime.c`) — all stdlib functions
- [x] String: `len`, `upper`, `lower`, `trim`, `contains`, `replace`, `substr`, `find`, `count`, `pad`, `ord`, `chr`, `char_at`, `str`
- [x] Math: `pow`, `abs`, `clamp`, `sign`, `gcd`, `sum`, `avg`
- [x] Arrays: `range`, `fill`, `join`, `unique`, `sort`, `reverse`, `slice`, `get`, `set`, `insert`, `remove`, `concat`
- [x] Conversion: `hex`, `bin`, `bool`, `number`, `int`, `str`
- [x] File I/O: `file_exists`, `file_read`, `write`, `delete`, `append`
- [x] OS: `time`, `clock_ns`, `env`, `system`, `sleep`
- [x] I/O: `ask`

### 13d — Cross-Platform Build
- [x] `--target <triple>` flag for cross-compilation
- [x] Runtime object file pre-compiled for linking
- [x] Path handling for spaces in directory names

### 13e — CLI Integration
- [x] `--asm` flag delegates to NASM backend
- [x] `--version` / `--help` flags
- [x] `--emit-ir` for LLVM IR inspection
- [x] Version bump to v1.4

---

## Phase 14 — Platform Support (IN PROGRESS)
**Goal:** Native support on all major platforms

### 14a — Windows Native (COMPLETE)
- [x] Cross-platform runtime (`llvm_runtime.c`) — Win32 API + POSIX
- [x] Cross-platform codegen (`llvm_codegen.c`) — exe detection, clang detection, linking
- [x] Cross-platform CLI (`llvm_main.c`) — `--asm` delegation, `.exe` extension
- [x] CMake build system (`CMakeLists.txt`) for Windows builds
- [x] `build.bat` — auto-detects LLVM, configures and builds
- [x] `install-windows.bat` — one-command setup (installs LLVM + CMake + builds)
- [x] Portable format specifiers (`PRId64`/`PRIx64`) for MSVC compatibility
- [x] Windows path handling (backslash + forward slash)

### 14b — Cross-Compilation (COMPLETE)
- [x] `--target <triple>` flag for LLVM IR target triple
- [x] WASM target (`--target wasm32` → `wasm32-unknown-unknown`)
- [x] Target-aware output extension (`.exe` for Windows targets, `.wasm` for wasm)
- [x] Target-aware IR generation verified for `wasm32`

### 14c — Future
- [ ] macOS native builds (Apple Silicon + x86_64)
- [ ] Linux ARM64 builds
- [ ] Package manager integration (winget, brew, apt)

## Phase 15 — LLVM Backend Feature Completion (COMPLETE)
**Goal:** Fill feature gaps in LLVM backend to match NASM backend

- [x] Try/catch with setjmp/longjmp (MSVC 2-arg `_setjmp` fix)
- [x] `error "msg"` throw statement (TOK_ERRORSTMT)
- [x] `or if` elif syntax
- [x] Variadic functions (`many` keyword) — packs args into array at call site
- [x] Bitwise operators as both keywords (`band`/`bor`/`bxor`) AND symbols (`&`/`|`/`^`/`~`/`<<`/`>>`)
- [x] Function-call array builtins: `sort`, `reverse`, `unique`, `slice`, `step`, `push`, `pop`, `insert`, `remove`, `index`
- [x] String methods: `.startswith`, `.endswith`, `.split`, `.equals`, `.index`, `.repeat`
- [x] String literal method dispatch (`"ab".repeat(3)`)
- [x] Math builtins: `min`, `max`, `sqrt`, `random`
- [x] Default parameter values (int and string literals)
- [x] Function-local variable scoping (prevents cross-function alloca references)
- [x] Runtime auto-detection in `show` (strings vs integers)
- [x] Keyword tokens usable as variable names (`result`, `push`, `pop`)
- [x] Runtime: `repeat`, `step`, `remove_ret`, `insert_ret` helpers
- [x] 29/29 core tests passing (vars, math, if, func, loops, string, array, OOP, bitwise, try/catch, or-if, variadic, assertions, natural mode)

## Phase 16 — Polish & Ship (COMPLETE)
**Goal:** Fix type coercion bugs, improve robustness for real programs

- [x] Return statement i64 coercion (functions always return i64)
- [x] String comparison ptr coercion (i64 ↔ ptr for `==` / `is` / `isnt`)
- [x] Array/dict/string subscript ptr coercion (val_to_ptr for all runtime calls)
- [x] Dict growth beyond 16 entries (realloc + return new pointer)
- [x] `assert` supports both `assert(cond, msg)` and `assert expr` forms
- [x] If/while/assert truthiness coercion (val_to_i64 before ICmp)
- [x] Forward function references (predeclare_functions + reuse in compile_func_def)
- [x] Float support: literals, arithmetic, unary neg, builtins (floor/ceil/round/sqrt/pow)
- [x] C FFI via `extern` declarations
- [x] Global variable scoping with real LLVM globals
- [x] `not` operator in expression chain
- [x] 79/85 tests passing (93% — remaining 6 need `use` module system or Unix paths)
- [x] Version bump to v1.5

## Phase 17 — Extended Standard Library (COMPLETE)
**Goal:** Add Process, Crypto, Collections, Network, Threading, and Math modules

### Process Module
- [x] `exec_cmd(cmd)` — execute command, capture stdout as string

### Crypto Module (pure C, no deps)
- [x] `sha256(str)` — SHA-256 hash → 64-char hex string
- [x] `md5(str)` — MD5 hash → 32-char hex string
- [x] `base64_encode(str)` — Base64 encode
- [x] `base64_decode(str)` — Base64 decode
- [x] `hash(str)` — FNV-1a hash → int64

### Collections Module
- [x] `set_new()` — create empty set
- [x] `set_add(set, val)` / `set_has(set, val)` / `set_remove(set, val)` / `set_size(set)`
- [x] `set_to_arr(set)` — convert to array
- [x] `set_union(a, b)` / `set_intersect(a, b)` / `set_diff(a, b)` — set operations

### Network Module
- [x] `http_get(url)` — HTTP GET → response body (WinINet on Windows, curl on Linux)
- [x] `http_post(url, data)` — HTTP POST
- [x] `url_encode(str)` / `url_decode(str)` — URL encoding/decoding

### Threading Module
- [x] `mutex_new()` / `mutex_lock(m)` / `mutex_unlock(m)` / `mutex_free(m)` — mutual exclusion

### Math Extensions
- [x] `factorial(n)` — n!
- [x] `fib(n)` — Fibonacci
- [x] `is_prime(n)` — primality test
- [x] `lcm(a, b)` — least common multiple
- [x] `map_val(x, in_min, in_max, out_min, out_max)` — linear interpolation
- [x] `is_nan(x)` / `is_inf(x)` — float checks

### Array Extensions
- [x] `arr_min(arr)` / `arr_max(arr)` — min/max of array
- [x] `zip(a, b)` — zip two arrays into array of pairs
- [x] `flat(arr)` / `flatten(arr)` — flatten nested arrays
- [x] `every(arr, val)` / `some(arr, val)` — predicate checks
- [x] `arr_count(arr, val)` — count occurrences

### String Extensions
- [x] `str_match(s, pattern)` / `matches(s, pattern)` — substring match
- [x] `str_slice(s, start, end)` — slice with negative index support

### Type System
- [x] `type Name = BaseType` — type aliases (int, str, float, array, dict, object)
- [x] Type alias chaining (alias of alias)
- [x] Alias resolution in function parameters, return types, struct fields

### Build & Integration
- [x] WinINet auto-linked for HTTP support on Windows
- [x] 97 test files, 90+ passing (zero regressions)
- [x] Version bump to v1.6

## Phase 18 — Optional Types, Result Type, Interfaces (COMPLETE)
**Goal:** Add none/optional, Result monad, interface definitions

### Optional Types
- [x] `none` keyword — sentinel value for absent/null
- [x] `is_none(x)` / `is_some(x)` — check if value is none
- [x] `int?`, `str?`, `float?` — optional type annotation syntax
- [x] Functions can return `none` for missing values

### Result Type
- [x] `ok(val)` — wrap success value
- [x] `err_result(msg)` — wrap error message
- [x] `is_ok(r)` / `is_err(r)` — check result status
- [x] `unwrap(r)` — extract value (panics on error)
- [x] `unwrap_err(r)` — extract error message

### Interfaces
- [x] `interface Name ... end` — define method signatures
- [x] Interface storage in compiler module
- [x] Multiple method declarations per interface

### Build
- [x] 99 test files, 95 passing (zero regressions)
- [x] Version bump to v1.7

---

## Future — Performance
- [x] LLVM optimization passes (O2/O3) — already implemented via `-O0/-O1/-O2/-O3` flags
- [x] Constant folding — handled by LLVM IRBuilder automatically
- [ ] Register-based expression evaluation for NASM backend
- [ ] Peephole optimization for NASM (redundant push/pop removal)
- [ ] Loop invariant hoisting

## Future — Features
- [ ] Generics (`Array<int>`, `Dict<string, int>`)
- [x] Interfaces — `interface Name ... end` definition syntax
- [x] Optional types (`int?`) with `none` value
- [x] Result types — `ok(val)`, `err_result(msg)`, `unwrap(r)`
- [ ] AST-based parser (replace single-pass codegen)
- [ ] Ownership / borrowing memory model
- [ ] Async / Await
- [ ] Language Server Protocol (LSP)
- [ ] Debugger integration
- [ ] Custom backend (like Rust's Cranelift — eventually replace LLVM)
- [ ] Documentation website: sevenlang.org, tutorials
- [ ] Garbage collector or arena-reset allocator
- [ ] macOS native builds (Apple Silicon + x86_64)
- [ ] Linux ARM64 builds
- [ ] Package manager integration (winget, brew, apt)
