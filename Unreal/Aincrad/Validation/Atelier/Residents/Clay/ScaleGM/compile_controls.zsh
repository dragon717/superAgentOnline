#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
dest="${1:A}"
mkdir -p "$dest"
src="${PWD:h:h:h:h:h}/Source/Aincrad"
linker="${WASM_LD:-$(command -v wasm-ld || true)}"
if [[ ! -x "$linker" ]];then
  candidates=("$HOME"/.rustup/toolchains/stable-*/lib/rustlib/*/bin/gcc-ld/wasm-ld(N))
  linker="${candidates[1]:-}"
  if [[ -e "${linker:h:h:h:h:h}/libLLVM.dylib" ]]; then
    export DYLD_LIBRARY_PATH="${linker:h:h:h:h:h}:${DYLD_LIBRARY_PATH:-}"
  fi
fi
[[ -x "$linker" ]] || { print 'Set WASM_LD to the local wasm-ld executable';exit 1; }
clang++ -std=c++17 -O3 -ffp-contract=off -nostdlib -ffreestanding -fno-exceptions -fno-rtti --target=wasm32 -I"$src" -c ResidentDesk.cpp -o "$dest/ResidentDesk.o"
"$linker" --no-entry --strip-all --export-all --export-memory "$dest/ResidentDesk.o" -o "$dest/ResidentDesk.wasm"
# Separate linear memory. The browser only instantiates the renderer when opened.
clang++ -std=c++17 -O3 -ffp-contract=off -nostdlib -ffreestanding -fno-exceptions -fno-rtti --target=wasm32 -I"$src" -c RenderLab.cpp -o "$dest/RenderLab.o"
"$linker" --no-entry --strip-all --export-all --export-memory "$dest/RenderLab.o" -o "$dest/RenderLab.wasm"
