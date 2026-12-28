#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Coral37 (the SMK-37) for the browser: smk_desk.c as one WebAssembly module, for the desktop page (desk).
#   sh tools/emu/web/build_desk.sh VERSION [OUT.wasm]     -> build/desk/coral37.wasm
# Plain clang with wasi-libc, no Emscripten: WASMCC is a folder with Ubuntu's clang-18, lld-18, libllvm18, libclang-cpp18,
# libclang-common-18-dev, libclang-rt-18-dev-wasm32 and wasi-libc unpacked (dpkg-deb -x), default ~/smk37/wasm-cc/root.
set -e
cd "$(dirname "$0")/../../.."
VER=${1:?version}
OUT=${2:-build/desk/coral37.wasm}
R=${WASMCC:-$HOME/smk37/wasm-cc/root}
B=$R/usr/lib/llvm-18
export LD_LIBRARY_PATH="$R/usr/lib/x86_64-linux-gnu:$B/lib"
[ -f build/gen/cf_fonts.h ] || { echo "build/gen is missing: run build.sh smk37 first"; exit 1; }
mkdir -p "$(dirname "$OUT")"
O=$(dirname "$OUT")/smk_desk.o
"$B/bin/clang-18" --target=wasm32-wasi -resource-dir "$B/lib/clang/18" -isystem "$R/usr/include/wasm32-wasi" \
    -O3 -w -std=gnu11 -fvisibility=hidden -mbulk-memory -msimd128 -mnontrapping-fptoint \
    -Itools/emu/web/compat -Itools/emu/web/compat_wasi -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
    -DEMU_WEB -DBOARD_SMK37=1 "-DFELUCCA_VERSION=\"$VER\"" -c tools/emu/web/smk_desk.c -o "$O"
L=$R/usr/lib/wasm32-wasi
"$B/bin/wasm-ld" --export-dynamic --entry=_initialize -z stack-size=1048576 --stack-first --initial-memory=33554432 --strip-all \
    -L"$L" "$L/crt1-reactor.o" "$O" -lc "$B/lib/clang/18/lib/wasi/libclang_rt.builtins-wasm32.a" -o "$OUT"
rm -f "$O"
ls -l "$OUT"
