<h1 align="center">SEVEN</h1>

<p align="center">
  <strong>Fast as Assembly. Simple as Python. Powered by LLVM.</strong>
</p>

<p align="center">
  <strong>S</strong>peed · <strong>E</strong>asy · <strong>V</strong>ersatile · <strong>E</strong>fficient · <strong>N</strong>ative
</p>

<p align="center">
  <a href="https://github.com/tejas-chandivakar/seven-lang/actions"><img src="https://github.com/tejas-chandivakar/seven-lang/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/tejas-chandivakar/seven-lang/releases"><img src="https://img.shields.io/github/v/release/tejas-chandivakar/seven-lang?color=blue&label=release" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/tejas-chandivakar/seven-lang" alt="License"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-brightgreen" alt="Platform">
  <img src="https://img.shields.io/badge/backend-LLVM-orange" alt="LLVM">
  <img src="https://img.shields.io/badge/tests-114%20passing-success" alt="Tests">
  <img src="https://img.shields.io/github/languages/code-size/tejas-chandivakar/seven-lang" alt="Code Size">
  <img src="https://img.shields.io/github/last-commit/tejas-chandivakar/seven-lang" alt="Last Commit">
</p>

<p align="center">
  <a href="https://tejas-chandivakar.github.io/seven-lang/">Website</a> ·
  <a href="https://github.com/tejas-chandivakar/seven-lang/releases">Download</a> ·
  <a href="https://tejas-chandivakar.github.io/seven-lang/docs.html">Docs</a> ·
  <a href="https://tejas-chandivakar.github.io/seven-lang/playground.html">Playground</a>
</p>

---

## What is SEVEN?

SEVEN is a compiled, general-purpose programming language that generates native machine code through LLVM. It combines Python-level readability with C-level performance — no VM, no garbage collector, no runtime overhead.

```
!! hello.seven
show "Hello, World!"

name = ask "What is your name? "
show "Welcome, {name}!"
```

```bash
seven run hello.seven
```

---

## Features

| Category | Details |
|----------|---------|
| **Compilation** | Dual pipeline (single-pass + AST), LLVM backend, native x86-64, WebAssembly, `-O0` to `-O3` |
| **Type System** | Gradual typing (`x: int = 42`), generics (`func map<T>`), optional types (`int?`), type aliases |
| **Data Types** | Integers, floats (IEEE 754), strings (interpolation: `"{name}"`), arrays, dicts, structs, enums |
| **OOP** | Classes, inheritance, constructors, methods, instance tracking |
| **Control Flow** | `if`/`elif`/`else`, `while`, `repeat`, `each`, `match`/`case` with guards, `try`/`catch`, pipe (`\|>`) |
| **Functions** | First-class, default params, variadic args, closures, lambdas |
| **Modules** | `use` imports, C FFI (`extern`), package manager (`seven init` / `seven install`) |
| **Standard Library** | 150+ builtins — math, string, array, dict, file I/O, JSON, OS, time, crypto, networking |
| **Memory** | `own` / `borrow` / `move` ownership annotations |
| **Concurrency** | `async func` / `await` syntax (AST pipeline) |
| **Tooling** | Test runner, debugger (`--debug`), LSP server, VS Code extension |
| **Dual Syntax** | Hybrid mode (traditional) and Natural mode (English-like) |
| **Self-hosted** | Compiler written in SEVEN itself (lexer + parser + codegen) |

---

## Install

### Windows (Installer)

Download and run — includes the compiler + LLVM runtime:

**[Download SEVEN v1.0.0 (Windows x64, 19 MB)](https://github.com/tejas-chandivakar/seven-lang/releases/download/v1.0.0/seven-setup-1.0.0-win64.exe)**

> Requires: Windows 10+ (64-bit), [LLVM 18+](https://github.com/llvm/llvm-project/releases) installed.

### Build from Source

```bash
git clone https://github.com/tejas-chandivakar/seven-lang.git
cd seven-lang

# Windows (requires Clang + MSVC + LLVM)
build.bat

# Linux / macOS (CMake)
mkdir build && cd build
cmake .. && make
```

---

## Quick Start

```bash
seven run app.seven              # Compile and run
seven build app.seven -o app     # Build native executable
seven build app.seven --ast      # Use multi-pass AST pipeline
seven build app.seven --emit-ir  # Output LLVM IR
seven build app.seven -O3        # Maximum optimization
seven test                       # Run test suite
seven init                       # Initialize package (seven.json)
seven install <pkg>              # Install a package
seven run app.seven --debug      # Debug trace mode
```

---

## Language Overview

### Variables and Types

```
!! Dynamic (inferred)
x = 42
name = "SEVEN"
pi = 3.14159

!! Gradual typing (annotated)
count: int = 0
label: str = "hello"
ratio: float = 0.75
```

### Functions

```
func add(a: int, b: int)
    return a + b
end

func greet(name, greeting = "Hello")
    show "{greeting}, {name}"
end

greet("World")
greet("SEVEN", "Welcome")
```

### Classes

```
class Vector
    set x to 0
    set y to 0

    method init(x, y)
        self.x = x
        self.y = y
    end

    method magnitude()
        return hypot(float(self.x), float(self.y))
    end
end

v = new Vector(3, 4)
show v.magnitude()           !! 5.0
```

### Structs and Enums

```
struct Point
    x: int
    y: int
end

enum Color
    Red
    Green
    Blue
end
```

### Match / Case

```
match status
    case 200
        show "OK"
    case 404
        show "Not Found"
    case 500
        show "Server Error"
    default
        show "Unknown"
end
```

### Error Handling

```
try
    result = risky_operation()
catch
    show "Error: " + error()
end
```

### Arrays and the `in` Operator

```
fruits = ["apple", "banana", "cherry"]

if "banana" in fruits
    show "Found it!"
end

each fruits as index, fruit
    show "{index}: {fruit}"
end
```

### String Interpolation

```
name = "SEVEN"
version = 2
show "Welcome to {name} v{version}!"
```

### Natural Mode

SEVEN supports an English-like syntax for readability:

```
!! Run with: seven run script.seven --mode natural

create age as 25
display "Age is: " followed by age

define greet with name
    display "Hello, " followed by name
stop

perform greet with "World"
```

### Generics (AST pipeline)

```
func identity<T>(x: T)
    return x
end
```

### Ownership Annotations

```
own data = [1, 2, 3]

func process(borrow arr)
    show len(arr)
end

process(data)
```

### Pipe Operator

```
result = [1, 2, 3, 4, 5]
    |> filter(is_even)
    |> map(double)
    |> sum
```

---

## Standard Library (150+ builtins)

<details>
<summary><strong>Math</strong> — 35+ functions</summary>

`abs` `sqrt` `pow` `min` `max` `clamp` `gcd` `sign` `random` `sum` `avg`
`sin` `cos` `tan` `asin` `acos` `atan` `atan2`
`log` `log2` `log10` `exp` `pi` `euler`
`hypot` `degrees` `radians` `fmod` `fmin` `fmax`
`floor` `ceil` `round` `float` `int`
`factorial` `fib` `is_prime` `lcm`
`inf` `nan_val` `is_nan` `is_inf`
</details>

<details>
<summary><strong>String</strong> — 28+ functions</summary>

`len` `upper` `lower` `trim` `lstrip` `rstrip`
`contains` `replace` `substr` `find` `count` `split` `join`
`startswith` `endswith` `repeat` `pad` `center` `zfill`
`title` `capitalize` `str_reverse`
`is_digit` `is_alpha` `is_space`
`char_at` `ord` `chr`
</details>

<details>
<summary><strong>Array</strong> — 27+ functions</summary>

`push` `pop` `insert` `remove` `sort` `reverse` `shuffle`
`slice` `concat` `unique` `fill` `range` `step`
`find` `index` `len` `join` `clear`
`arr_min` `arr_max` `zip` `flat` `flatten`
`every` `some` `arr_count`
</details>

<details>
<summary><strong>Dictionary</strong></summary>

`keys` `values` `has` `remove_key` `merge` `len`
`map_new` `map_set` `map_get` `map_has` `map_keys`
</details>

<details>
<summary><strong>File / OS</strong></summary>

`read` `write` `append` `delete` `exists`
`file_size` `file_copy` `file_rename`
`dir_create` `dir_exists` `dir_list`
`time` `clock` `sleep` `time_format`
`env` `system` `cwd` `pid` `platform` `exit` `args`
</details>

<details>
<summary><strong>JSON / Crypto / Network / Collections</strong></summary>

**JSON:** `json_parse` `json_stringify`

**Crypto:** `sha256` `md5` `base64_encode` `base64_decode` `hash`

**Network:** `http_get` `http_post` `url_encode` `url_decode`

**Collections:** `set_new` `set_add` `set_has` `set_remove` `set_size` `set_union` `set_intersect` `set_diff`

**Type:** `type` `bool` `str` `int` `float` `number` `hex` `bin`
</details>

---

## Performance

100 million integer loop iterations:

| Language | Time | vs Python |
|----------|------|-----------|
| **SEVEN** | **0.003s** | **1600x faster** |
| Rust | 0.004s | 1250x faster |
| C# .NET | 0.12s | 41x faster |
| Node.js | 0.52s | 9.6x faster |
| Python | 5.0s | baseline |

> SEVEN compiles through LLVM with `-O2` optimization by default.

---

## Architecture

```
Default Pipeline (single-pass):         AST Pipeline (--ast):

Source (.seven)                          Source (.seven)
     │                                        │
   Lexer (llvm_lexer.c)                     Lexer
     │                                        │
   Codegen (llvm_codegen.c)              Parser → AST (llvm_parser.c)
     │                                        │
   LLVM IR                              AST Codegen (llvm_ast_codegen.c)
     │                                        │
   Native x86-64 / WASM                   LLVM IR
                                              │
                                         Native x86-64 / WASM
```

The compiler is written in C (~14,000 lines) and links against the LLVM-C API. The runtime library provides string management, array/dict operations, and all 150+ standard library functions. An arena allocator handles string memory with 1 MB bump-alloc blocks.

---

## Repository Layout

```
seven-lang/
├── src/             Compiler source (C + LLVM-C)
│   ├── llvm_lexer.c/.h       Tokenizer
│   ├── llvm_codegen.c/.h     Default pipeline codegen
│   ├── llvm_parser.c         AST parser
│   ├── llvm_ast.h            AST node definitions
│   ├── llvm_ast_codegen.c    AST pipeline codegen
│   ├── llvm_runtime.c/.h     Runtime library (150+ builtins)
│   ├── llvm_main.c           CLI, test runner, REPL
│   └── seven_lsp.c           LSP server
├── self/            Self-hosted compiler (SEVEN-in-SEVEN)
├── site/            Website (GitHub Pages)
├── tests/           Test suite (115 tests)
├── examples/        Example programs
├── editor/          VS Code extension + LSP
├── installer/       Windows installer (Inno Setup)
├── docs/            Specification, audit reports
└── .github/         CI/CD workflows
```

---

## Contributing

```bash
git clone https://github.com/tejas-chandivakar/seven-lang.git
cd seven-lang
build.bat                    # Build the compiler
seven test                   # Run all tests (115 tests, 114 passing)
```

Report bugs and feature requests via [Issues](https://github.com/tejas-chandivakar/seven-lang/issues).

---

## License

[MIT](LICENSE)

---

<p align="center">
  Created by <a href="https://github.com/tejas-chandivakar">Tejas Chandivakar</a>
</p>
