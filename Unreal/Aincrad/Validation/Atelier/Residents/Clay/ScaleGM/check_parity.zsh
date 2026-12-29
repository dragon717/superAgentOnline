#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
dest="${1:A}"
zsh compile_controls.zsh "$dest"
src="${PWD:h:h:h:h:h}/Source/Aincrad"
clang++ -std=c++17 -Wall -Wextra -Werror -O3 -ffp-contract=off -I"$src" parity.cpp -o "$dest/compare"
"$dest/compare" > "$dest/native.txt"
node check_controls.cjs "$dest"
if (( $#>=2 ));then
  node probe_strands.cjs "$dest" "$2"
  node check_experiments.cjs "$dest" "$2"
fi
