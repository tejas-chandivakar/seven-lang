# Self-Hosted Compilers

SEVEN has two self-hosted compiler implementations:

## `self/` — Single-Pass Compiler
- `compiler.seven` — Full single-pass compiler (lexer + codegen → x86-64 NASM)
- `parser.seven` — Recursive descent AST parser
- `codegen.seven` — AST → NASM code generator  
- `lexer.seven` — Standalone lexer module

## `src/self/` — Multi-Pass Pipeline
- `compile.seven` — Compilation driver (uses `use` imports)
- `lexer.seven` — Lexer for multi-pass pipeline
- `parser.seven` — Multi-pass AST parser
- `analyzer.seven` — Semantic analyzer
- `codegen.seven` — Multi-pass code generator
- `irgen.seven` — IR generator

Both trees are intentional — they demonstrate different compiler architectures written in SEVEN itself.
