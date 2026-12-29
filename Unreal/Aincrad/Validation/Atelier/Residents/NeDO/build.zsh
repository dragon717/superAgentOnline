#!/bin/zsh
set -euo pipefail
here="${0:A:h}"
out="${1:A}"
src="$here/../../../.."/Source/Aincrad
mkdir -p "$out"
opts=(-std=c++17 -O3 -Wall -Wextra -Werror -Wshadow -ffp-contract=off -fno-fast-math -I"$src")
clang++ "${opts[@]}" "$here/Groom.cpp" -o "$out/groom"
[[ "${2:-}" != --native ]] || exit 0
linker="${WASM_LD:-$(command -v wasm-ld || true)}"
if [[ ! -x "$linker" ]];then
    candidates=("$HOME"/.rustup/toolchains/stable-*/lib/rustlib/*/bin/gcc-ld/wasm-ld(N))
    linker="${candidates[1]:-}"
    if [[ -e "${linker:h:h:h:h:h}/libLLVM.dylib" ]];then
        export DYLD_LIBRARY_PATH="${linker:h:h:h:h:h}:${DYLD_LIBRARY_PATH:-}"
    fi
fi
[[ -x "$linker" ]] || { print -u2 'Native solver built. wasm-ld unavailable.';exit 1; }
clang++ "${opts[@]}" -nostdlib -ffreestanding -fno-exceptions -fno-rtti --target=wasm32 -c "$here/Groom.cpp" -o "$out/Groom.o"
"$linker" --no-entry --strip-all --export-memory --export=groomInput --export=groomOutput \
  --export=groomStyle --export=groomTune --export=groomCapacity --export=groomBind --export=groomStep --export=groomReset --export=groomSteps \
  "$out/Groom.o" -o "$out/Groom.wasm"
