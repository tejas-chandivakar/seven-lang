# SEVEN

> **Fast as Assembly. Simple as Python. Powered by LLVM.**

**S**peed · **E**asy · **V**ersatile · **E**fficient · **N**ative

[Website](https://tejas-chandivakar.github.io/seven-lang/) · [Download](https://github.com/tejas-chandivakar/seven-lang/releases) · [Documentation](https://tejas-chandivakar.github.io/seven-lang/docs.html) · [Playground](https://tejas-chandivakar.github.io/seven-lang/playground.html)

---

## What is SEVEN?

SEVEN is a compiled, general-purpose programming language that compiles to native machine code through LLVM. It combines Python-level readability with C-level performance — no VM, no garbage collector, no runtime overhead.

```
!! hello.seven
show "Hello, World!"

name = ask "What is your name? "
show "Welcome, " + name + "!"
```

```bash
seven run hello.seven
```

### Key Features

| Category | Features |
|----------|----------|
| **Compilation** | Dual pipeline: single-pass and multi-pass AST, LLVM backend, native x86-64 binaries, WebAssembly target, LLVM IR output, -O0 to -O3 optimization |
| **Type System** | Gradual typing, generics (`func map<T>`), optional types (`int?`), `none`, Result types (`ok`/`err`), type aliases, interfaces |
| **Data Types** | Integers, floats (IEEE 754), strings (interpolation: `"{name}"`), arrays, dictionaries, structs, enums, sets |
| **OOP** | Classes with inheritance, constructors, methods, instance type tracking through returns |
| **Control Flow** | if/elif/else, while, for, each, match/case with guards (`when`), try/catch, pipe (`\|>`) |
| **Functions** | First-class functions, default parameters, variadic args, closures, async/await, lambdas |
| **Modules** | `use` imports, C FFI (`extern`), package manager (`seven init` / `seven install`) |
| **Standard Library** | 150+ built-in functions — math, string, array, dict, file I/O, JSON, OS, time, crypto, network, threading, collections |
| **Ownership** | `own` / `borrow` / `move` semantics with borrow checker and use-after-move detection |
| **Concurrency** | Real OS-thread async runtime (`async func`, `await`, `spawn`), mutexes |
| **Tooling** | Test runner (`seven test`), doc generator (`seven doc`), debugger (`--debug`), LSP server, VS Code extension |
| **Dual Syntax** | Hybrid mode (traditional) and Natural mode (English-like) |
| **Self-hosted** | Lexer, parser, and codegen written in SEVEN (x86-64 NASM target) |

---

## Install

### Windows (Installer)

Download and run — includes the compiler + LLVM runtime, adds to PATH automatically:

**[Download SEVEN v1.0.0 (Windows x64, 19 MB)](https://github.com/tejas-chandivakar/seven-lang/releases/download/v1.0.0/seven-setup-1.0.0-win64.exe)**

Requires: Windows 10+ (64-bit), [LLVM](https://github.com/llvm/llvm-project/releases) pre-installed.

### Linux / WSL

```bash
curl -fsSL https://raw.githubusercontent.com/tejas-chandivakar/seven-lang/main/install.sh | sh
```

### Build from Source

```bash
git clone https://github.com/tejas-chandivakar/seven-lang.git
cd seven-lang

# Linux / macOS
make

# Windows (requires Clang + MSVC)
build.bat
```

---

## Usage

```bash
seven run app.seven              # Compile and run
seven build app.seven -o app     # Build native executable
seven build app.seven --ast      # Use multi-pass AST pipeline
seven build app.seven --emit-ir  # Print LLVM IR
seven build app.seven -O3        # Maximum optimization
seven test tests/                # Run test suite
seven doc src/                   # Generate documentation
seven init                       # Initialize package (seven.json)
seven install                    # Install dependencies
seven run app.seven --debug      # Run with debug trace
```

---

## Language Overview

### Variables and Types

```
!! Dynamic (inferred)
x = 42
name = "SEVEN"
pi = 3.14159

!! Static (declared)
let count: int = 0
let label: string = "hello"
let ratio: float = 0.75
```

### Functions

```
func add(a: int, b: int) -> int
    give back a + b
end

func greet(name, greeting = "Hello")
    show greeting + ", " + name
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
        give back hypot(float(self.x), float(self.y))
    end
end

let v = new Vector(3, 4)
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

### JSON

```
data = json_parse("{\"name\": \"SEVEN\", \"version\": 1}")
show json_stringify(data)
```

### File I/O

```
write "output.txt", "Hello, file!"
content = read "output.txt"
show content

!! Extended
show file_size("output.txt")
file_copy("output.txt", "backup.txt")
files = dir_list(".")
```

### Natural Mode

SEVEN supports an English-like syntax for readability:

```
!! natural.seven (run with: seven run natural.seven --mode natural)

create age as 25
display "Age is: " followed by age

define greet with name
    display "Hello, " followed by name
stop

perform greet with "World"
```

### Generics

```
func identity<T>(x: T) -> T
    return x
end

func map<T>(arr, fn)
    result = []
    each item in arr
        push(result, fn(item))
    end
    return result
end
```

### Async / Await

```
async func fetch_data(url)
    result = http_get(url)
    return result
end

task = spawn fetch_data("https://api.example.com")
data = await task
show data
```

### Ownership

```
own x = [1, 2, 3]       !! x owns the value
borrow y = x            !! y borrows (read-only)
move z = x              !! ownership transfers to z
!! x is now invalid — use-after-move detected by borrow checker
```

### String Interpolation

```
name = "SEVEN"
version = 2
show "Welcome to {name} v{version}!"
```

### Pipe Operator

```
result = [1, 2, 3, 4, 5]
    |> filter(is_even)
    |> map(double)
    |> sum
```

### Pattern Matching with Guards

```
match score
    case x when x >= 90
        show "A"
    case x when x >= 80
        show "B"
    case x when x >= 70
        show "C"
    default
        show "F"
end
```

---

## Standard Library

### Math (35+ functions)

`abs` `sqrt` `pow` `min` `max` `clamp` `gcd` `sign` `random` `sum` `avg`
`sin` `cos` `tan` `asin` `acos` `atan` `atan2`
`log` `log2` `log10` `exp` `pi` `euler`
`hypot` `degrees` `radians` `fmod` `fmin` `fmax`
`floor` `ceil` `round` `float` `int`
`factorial` `fib` `is_prime` `lcm` `map_val`
`inf` `nan_val` `is_nan` `is_inf`

### String (28+ functions)

`len` `upper` `lower` `trim` `lstrip` `rstrip`
`contains` `replace` `substr` `find` `count` `split` `join`
`startswith` `endswith` `repeat` `pad` `center` `zfill`
`title` `capitalize` `str_reverse`
`is_digit` `is_alpha` `is_space`
`char_at` `ord` `chr`
`str_match` `matches` `str_slice`

### Array (27+ functions)

`push` `pop` `insert` `remove` `sort` `reverse` `shuffle`
`slice` `concat` `unique` `fill` `range` `step`
`find` `index` `len` `join` `clear`
`arr_min` `arr_max` `zip` `flat` `flatten`
`every` `some` `arr_count`

### Dictionary

`keys` `values` `has` `remove_key` `merge` `len`
`map_new` `map_set` `map_get` `map_has` `map_keys`
`map_from_arrays`

### Crypto (pure C, zero dependencies)

`sha256` `md5` `base64_encode` `base64_decode` `hash`

### Network

`http_get` `http_post` `url_encode` `url_decode`

### Collections

`set_new` `set_add` `set_has` `set_remove` `set_size`
`set_to_arr` `set_union` `set_intersect` `set_diff`

### Process

`exec_cmd`

### Threading / Async

`mutex_new` `mutex_lock` `mutex_unlock` `mutex_free`
`async_spawn` `async_await` `async_run_all` `async_sleep`

### File / OS

`read` `write` `append` `delete` `exists`
`file_size` `file_copy` `file_rename`
`dir_create` `dir_exists` `dir_list`
`time` `clock` `sleep` `time_format`
`env` `system` `cwd` `pid` `platform` `exit` `args`

### JSON

`json_parse` `json_stringify`

### Type

`type` `bool` `str` `int` `float` `number` `hex` `bin`

### Type Aliases

```
type Age = int
type Name = string
type Score = float
```

### Optional Types

`none` `is_none` `is_some`

```
let x: int? = none
if is_some(x)
    show x
end
```

### Result Type

`ok` `err_result` `is_ok` `is_err` `unwrap` `unwrap_err`

```
func divide(a, b)
    if b == 0
        return err_result("division by zero")
    end
    return ok(a / b)
end
let r = divide(10, 2)
show unwrap(r)      !! 5
```

### Interfaces

```
interface Printable
    func to_string()
    func display()
end
```

---

## Performance

100 million integer loop iterations:

| Language | Time | vs Python |
|----------|------|-----------|
| **SEVEN** | **0.003s** | **1600x faster** |
| Rust | 0.004s | 1250x faster |
| C# .NET | 0.12s | 41x faster |
| Node.js | 0.52s | 9.6x faster |
| Perl | 1.75s | 2.8x faster |
| Python | 5.0s | baseline |

SEVEN compiles through LLVM with optimizations enabled by default.

---

## Compiler Architecture

SEVEN has two compilation pipelines:

```
Default Pipeline (single-pass):       AST Pipeline (--ast):

Source (.seven)                        Source (.seven)
     |                                      |
   Lexer                                  Lexer
     |                                      |
   Codegen (token → IR)                  Parser → AST
     |                                      |
   LLVM IR                              Optimizer (constant folding)
     |                                      |
   Native x86-64 / WASM               AST Codegen → LLVM IR
                                            |
                                       Native x86-64 / WASM
```

The compiler is written in C and links against LLVM-C. The runtime library (`llvm_runtime.c`) provides string management, array/dict operations, and all standard library functions. An arena allocator handles string memory with 1 MB bump-alloc blocks. The async runtime uses real OS threads (CreateThread on Windows, pthreads on POSIX).

---

## Repository Layout

```
seven-lang/
├── src/           Compiler: lexer, parser, AST, codegen, runtime (C + LLVM-C)
├── self/          Self-hosted compiler (lexer + parser + codegen in SEVEN)
├── site/          Website and documentation
├── tests/         Test suite (110 tests, 105 passing)
├── examples/      Example programs
├── installer/     Windows installer (Inno Setup)
├── editor/        VS Code syntax highlighting + LSP extension
├── docs/          Language specification
├── tools/         Build tools and package manager
└── .github/       CI/CD workflows
```

---

## Documentation

- **[Language Reference](https://tejas-chandivakar.github.io/seven-lang/docs.html)** — Full documentation with examples
- **[Playground](https://tejas-chandivakar.github.io/seven-lang/playground.html)** — Try SEVEN in the browser
- **[Examples](https://tejas-chandivakar.github.io/seven-lang/examples.html)** — Annotated example programs
- **[Syntax Guide](docs/syntax.md)** — Quick reference
- **[Language Spec](docs/spec.md)** — Formal specification

---

## License

MIT

---

Created by [Tejas Chandivakar](https://github.com/tejas-chandivakar)
