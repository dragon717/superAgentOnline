#!/bin/zsh
# Run from the UE project. Optional third argument is the old Source/Aincrad tree.
set -euo pipefail
cd "${0:A:h:h:h}"
[[ $# -ge 1 ]] || { print -u2 'Usage: deform_proof.zsh output [label] [Source/Aincrad]';exit 2; }
out="${1:A}"
label="${2:-}"
src="${3:-$PWD/Source/Aincrad}"
here="$PWD/Validation/Atelier"
forms="$here/Forms"
fit="$forms/Fitting"
mkdir -p "$out"
flags=(-std=c++17 -O3 -Wall -Wextra -Werror -ffp-contract=off -I"$src" -I"$src/Play" -I"$forms" -I"$fit/src")
clang++ "${flags[@]}" -fobjc-arc -c "$fit/src/Colour.mm" -o "$out/Colour.o"
clang++ "${flags[@]}" "$here/DeformProof.cpp" "$out/Colour.o" -Wl,-dead_strip \
    -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o "$out/replay"
cp "$fit/Woven.metal" "$out"
export SAO_ART="$PWD/Art"
cd "$out"
for shot in ${=SHOTS:-turn long wind roll back};do
    frames=216
    if [[ "$shot" == back ]];then frames=246;fi
    if [[ -n "${STILL:-}" ]];then
        [[ "$STILL" == <-> && "$STILL" -lt "$frames" ]] || { print -u2 "Invalid frame for $shot";exit 2; }
        "$out/replay" "$label" "$shot" "$((STILL+1))" 800 "$out/$shot-$STILL.png"
    else
        "$out/replay" "$label" "$shot" "$frames" 800 | ffmpeg -nostdin -loglevel error -y -f rawvideo \
            -pix_fmt rgba -video_size 800x900 -framerate 60 -i - -an -c:v libx264 -preset fast -crf 14 \
            -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart "$out/$shot.mp4"
    fi
done
