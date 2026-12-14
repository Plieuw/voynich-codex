#!/bin/sh
# CODEX 2's engine: the host tests and the firmware's rules (no 64-bit division; clang's warnings as errors)
set -e
CC=${CC:-cc}
mkdir -p build/host
python3 tools/c2_gen_tables.py build/host/c2_tables_check.h
cmp -s build/host/c2_tables_check.h firmware/codex2/c2_tables.h || { echo "c2_tables.h is stale: python3 tools/c2_gen_tables.py"; exit 1; }
$CC -O2 -Wall -Wno-unused-function -o build/host/c2_test tests/c2_test.c -lm
build/host/c2_test
clang --target=i386-unknown-none -ffreestanding -fsyntax-only -Wall -Wextra -Werror -Wno-unused-function firmware/codex2/c2_unit.c
clang --target=i386-unknown-none -ffreestanding -O2 -S -emit-llvm -o build/host/c2.ll firmware/codex2/c2_unit.c
if grep -qE "(u|s)(div|rem) i64" build/host/c2.ll; then echo "codex2: a 64-bit division (the FM-1's toolchain has none)"; exit 1; fi
echo "codex2: no 64-bit division"
