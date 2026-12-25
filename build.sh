#!/bin/bash
# ============================================================
# SEVEN Language — Linux/macOS Build Script
# Requires: LLVM/Clang (apt install llvm clang libllvm-dev)
# ============================================================

set -e

echo ""
echo "  SEVEN Language v1.8 — Unix Build"
echo "  ================================="
echo ""

# Check for clang
if ! command -v clang &>/dev/null; then
    echo "ERROR: clang not found."
    echo "  Install: apt install clang llvm libllvm-dev  (Debian/Ubuntu)"
    echo "           brew install llvm                   (macOS)"
    exit 1
fi

# Check for LLVM headers
LLVM_CONFIG=""
for cmd in llvm-config llvm-config-18 llvm-config-17 llvm-config-16 llvm-config-15; do
    if command -v $cmd &>/dev/null; then
        LLVM_CONFIG=$cmd
        break
    fi
done

if [ -z "$LLVM_CONFIG" ]; then
    echo "ERROR: llvm-config not found."
    echo "  Install: apt install llvm-dev  (Debian/Ubuntu)"
    echo "           brew install llvm     (macOS)"
    exit 1
fi

LLVM_CFLAGS=$($LLVM_CONFIG --cflags 2>/dev/null || echo "")
LLVM_LDFLAGS=$($LLVM_CONFIG --ldflags --libs core 2>/dev/null || echo "-lLLVM")

echo "  Found: $($LLVM_CONFIG --version)"

mkdir -p build

# Compile seven
echo ""
echo "[1/3] Compiling seven..."
clang -O2 src/llvm_main.c src/llvm_lexer.c src/llvm_codegen.c src/llvm_parser.c src/llvm_ast_codegen.c \
    -o build/seven \
    $LLVM_CFLAGS $LLVM_LDFLAGS \
    -Isrc -w

# Compile runtime
echo "[2/3] Compiling runtime..."
clang -O2 -c src/llvm_runtime.c -o build/seven_runtime.o -w

# Compile LSP
echo "[3/3] Compiling seven-lsp..."
clang -O2 src/seven_lsp.c src/llvm_lexer.c -o build/seven-lsp -Isrc -w || echo "  WARNING: LSP build failed (non-critical)"

# Verify
echo ""
build/seven --version
echo ""
echo "  Build successful!"
echo "  Binary:  build/seven"
echo "  Runtime: build/seven_runtime.o"
echo ""
echo "================================="
echo "Usage:"
echo "  ./build/seven run app.seven"
echo "  ./build/seven build app.seven -o app"
echo "================================="
