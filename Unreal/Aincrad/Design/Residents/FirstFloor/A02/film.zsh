#!/bin/zsh
# Replays the actual A02 rig, dressing, solver and accessory constraints in the native QA renderer.
set -euo pipefail
here="${0:A:h}"
project="${here:A:h:h:h:h}"
out="${1:A}"
mkdir -p "$out"
src="$project/Source/Aincrad"
at="$project/Validation/Atelier"
fit="$at/Forms/Fitting"
flags=(-std=c++17 -O3 -Wall -Wextra -Werror -ffp-contract=off -I"$src" -I"$src/Play" -I"$at/Forms" -I"$at/Residents" -I"$fit/src")
clang++ "${flags[@]}" -fobjc-arc -c "$fit/src/Colour.mm" -o "$out/CourierColour.o"
clang++ "${flags[@]}" "$at/Residents/CourierProof.cpp" "$out/CourierColour.o" -Wl,-dead_strip \
    -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o "$out/tryon"
cp "$fit/Woven.metal" "$out"
export SAO_ART="$project/Art"
cd "$out"
for view in front reach profile back; do
    A02_ONLY=1 ./tryon "$view" 60 640 '' "cut-$view.png"
done
for t in 0 60 120 240;do
    ./tryon across "$t" 768 '' "pose-$t.png"
done
if [[ "${2:-}" = still ]];then exit 0;fi
(
  ./tryon front 239 960 '递信与侧风'
  A02_ONLY=1 ./tryon reach 239 960 '披肩与金扣'
) | ffmpeg -loglevel error -nostdin -y -f rawvideo -pixel_format rgba -video_size 960x1080 -framerate 60 -i - \
   -c:v libx264 -preset veryfast -threads 4 -crf 16 -pix_fmt yuv420p -movflags +faststart -an '女二披肩实测.mp4'
ffprobe -v error -count_frames -show_entries stream=width,height,nb_read_frames,r_frame_rate,duration '女二披肩实测.mp4'
