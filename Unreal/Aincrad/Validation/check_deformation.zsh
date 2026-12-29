#!/bin/zsh
# Native regressions. SAO_DEFORM_SOURCE may point to a compatible Source/Aincrad
# tree for comparison with the current asset formats and test driver.
set -euo pipefail
cd "${0:A:h:h}"
out="${1:-$(mktemp -d "${TMPDIR:-/tmp}/Deformation.XXXXXX")}"
print "$out"
src="${SAO_DEFORM_SOURCE:-$PWD/Source/Aincrad}"
mode="${2:-full}"
[[ "$mode" == full || "$mode" == quick || "$mode" == bank || "$mode" == stress || "$mode" == plain || "$mode" == hair ]] || exit 2
mkdir -p "$out"
flags=(-std=c++17 -O3 -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1 -I"$src" -I"$src/Play" -Wl,-dead_strip)
clang++ "${flags[@]}" Tests/Deformables.cpp -o "$out/Deformables"
if [[ -n "${SAO_DEFORM_SOURCE:-}" ]];then
    "$out/Deformables" "$mode" --measure-only |tee "$out/$mode.log"
else
    "$out/Deformables" "$mode" |tee "$out/$mode.log"
    if [[ "$mode" == full || "$mode" == quick ]];then
        clang++ "${flags[@]}" Tests/DeformationTiming.cpp -o "$out/Timing"
        "$out/Timing" |tee "$out/timing.log"
    fi
fi
if [[ "$mode" == full ]];then
    clang++ "${flags[@]}" Tests/TravelerLocks.cpp -o "$out/Locks"
    flags=()
    if [[ -n "${SAO_DEFORM_SOURCE:-}" ]];then flags=(--measure-only);fi
    "$out/Locks" "${flags[@]}" |tee "$out/player-hair.log"
fi
