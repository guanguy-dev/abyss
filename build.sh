#!/bin/sh
# build.sh — build the ABYSS toolchain and regenerate the standard library.
#
#   ./build.sh              full library (220 k functions, a couple of minutes)
#   LIB_LEAN=1 ./build.sh   toolchain + the first generation only (113 k)
set -e
cd "$(dirname "$0")"

echo "[1/6] compiler"
make -j"$(nproc 2>/dev/null || echo 4)"

echo "[2/6] generating library sources (genlib + genlib2)"
rm -rf lib/gen
mkdir -p lib/gen
python3 tools/genlib.py lib/gen
if [ "${LIB_LEAN:-0}" = "1" ]; then
    echo "  LIB_LEAN=1: skipping genlib2"
else
    python3 tools/genlib2.py lib/gen ${LIB_TARGET:+--target "$LIB_TARGET"}
fi

echo "[3/6] static check of every generated instruction"
python3 tools/validate_ab.py lib/gen lib/core.ab

echo "[4/6] concatenating"
mkdir -p build
cat lib/core.ab lib/gen/*.ab > build/lib_all.ab
printf '  %s lines\n' "$(wc -l < build/lib_all.ab)"

echo "[5/6] assembling the library"
./abyss lib build/lib_all.ab build/libabyss.abi -v

echo "[6/6] documentation"
python3 tools/gen_docs.py
python3 tools/gen_libdoc.py

printf '\nbuilt %s functions into build/libabyss.abi\n' \
    "$(grep -c '^\.func' build/lib_all.ab)"
