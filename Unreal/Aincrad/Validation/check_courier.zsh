#!/bin/zsh
# Compare one four-panel A02 garment in the current and optional opening tree.
set -euo pipefail
cd "${0:A:h:h}"
out="$(mktemp -d "${TMPDIR:-/tmp}/Courier.XXXXXX")"
print "$out"
src="$PWD/Source/Aincrad"
common=(-std=c++17 -O3 -Wall -Wextra -Werror -Wshadow -DAINCRAD_VISIONOS=1 -Wl,-dead_strip)
clang++ "${common[@]}" -I"$src" Tests/CourierMantle.cpp -o "$out/solver"
"$out/solver" "$out/A02.jsonl" | tee "$out/metrics.log"
check_surfaces(){
    local folder="$1" tag="$2"
    local run=(60)
    if [[ "$tag" == old ]];then run+=(--measure-only);fi
    clang++ "${common[@]}" -I"$folder" Validation/Atelier/Residents/CourierSurfaces.cpp -o "$out/$tag"
    for action in reach reverse resident;do
        for level in near far;do
            unset A02_FAR A02_STATIC_HAIR
            if [[ "$level" == far ]];then export A02_FAR=1;fi
            "$out/$tag" 1 "$action" "${run[@]}" >"$out/$tag-$action-$level.log" || {
                tail -15 "$out/$tag-$action-$level.log"; return 1
            }
            print "$tag  $action  $level"
            grep 'Hz upper' "$out/$tag-$action-$level.log"
            if [[ "$tag" == now ]];then
                local report="$out/$tag-$action-$level-static.log"
                A02_STATIC_HAIR=1 "$out/$tag" 1 "$action" "${run[@]}" >"$report" || {
                    tail -15 "$report";return 1
                }
                print "$tag  $action  $level  static hair"
                grep 'Hz upper' "$report"
            fi
        done
    done
    unset A02_FAR
}
if [[ -n "${1:-}" ]];then check_surfaces "${1:A}" old;fi
check_surfaces "$src" now
"$out/now" 1 reach 90 |tee "$out/90.log"
