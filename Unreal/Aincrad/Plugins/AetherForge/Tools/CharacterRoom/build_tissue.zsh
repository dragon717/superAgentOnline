#!/bin/zsh
set -euo pipefail
here="${0:A:h}"
out="${1:A}"
src="${2:-${here:h:h:h:h}/Source/Aincrad}"
mkdir -p "$out"
linker="${WASM_LD:-$(command -v wasm-ld || true)}"
if [[ ! -x "$linker" ]];then
  tools=("$HOME"/.rustup/toolchains/stable-*/lib/rustlib/*/bin/gcc-ld/wasm-ld(N))
  linker="${tools[1]:-}"
  if [[ -e "${linker:h:h:h:h:h}/libLLVM.dylib" ]];then
     export DYLD_LIBRARY_PATH="${linker:h:h:h:h:h}:${DYLD_LIBRARY_PATH:-}"
  fi
fi
[[ -x "$linker" ]] || {print -u2 '需要 wasm-ld。';exit 1;}
if [[ "$out/Tissue.wasm" -nt "$here/Tissue.cpp" && "$out/Tissue.wasm" -nt "$src/Deform/Torso.h" && "$out/Tissue.wasm" -nt "$0" ]];then exit 0;fi
clang++ -std=c++17 -O3 -ffp-contract=off -nostdlib -ffreestanding -fno-exceptions -fno-rtti --target=wasm32 -I"$src" -c "$here/Tissue.cpp" -o "$out/Tissue.o"
"$linker" --no-entry --strip-all --export-all --export-memory "$out/Tissue.o" -o "$out/Tissue.wasm"
