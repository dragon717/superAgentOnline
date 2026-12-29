#!/bin/zsh
# Run with a second argument to compare against the opening Source/Aincrad snapshot.
set -euo pipefail
here="${0:A:h}"
cd "$here/../../.."
[[ $# -ge 1 && $# -le 2 ]] || { print -u2 'Usage: courier_film.zsh output [compatible/Source/Aincrad]';exit 2; }
out="${1:A}"
[[ -n "$out" && ! -e "$out" ]] || { print -u2 'Use a new output directory.'; exit 2; }
mkdir -p "$out"
forms="$PWD/Validation/Atelier/Forms"
fit="$forms/Fitting"
export SAO_ART="$PWD/Art"
unset A02_CLAY A02_ONLY A02_FAR
original="${2:-}"
flags=(-std=c++17 -O3 -Wall -Wextra -Werror -Wshadow -DAINCRAD_VISIONOS=1 -I"$forms" -I"$fit/src")
clang++ "${flags[@]}" -I"$PWD/Source/Aincrad" -fobjc-arc -c "$fit/src/Colour.mm" -o "$out/Colour.o"
compile_courier(){
    local folder="$1" executable="$2"
    clang++ "${flags[@]}" -I"$folder" -I"$folder/Play" "$here/CourierProof.cpp" "$out/Colour.o" \
        -Wl,-dead_strip -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics \
        -framework ImageIO -o "$out/$executable"
}
compile_courier "$PWD/Source/Aincrad" fitting
if [[ -n "$original" ]];then compile_courier "${original:A}" opening;fi
cp "$fit/Woven.metal" "$out/"
cd "$out"
if [[ -n "${STILL:-}" ]];then
    [[ "$STILL" == <0-240> ]] || { print -u2 'Use a frame from 0 through 240.';exit 2; }
    for view in across rear above;do
        ./fitting "$view" "$STILL" 800 '' "$view-$STILL.png"
    done
    exit 0
fi
enc=(-an -c:v libx264 -threads 3 -preset fast -pix_fmt yuv420p -crf 14 -colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart)
take(){
    local engine="$1" shot="$2" note="$3" file="$4"
    "./$engine" "$shot" 239 800 "$note" | ffmpeg -v error -nostdin -f rawvideo -pix_fmt rgba \
        -video_size 800x900 -framerate 60 -i - "${enc[@]}" "$file.mp4"
}
pair(){
    ffmpeg -v error -nostdin -i "$1.mp4" -i "$2.mp4" -filter_complex '[0:v][1:v]hstack=inputs=2[v]' \
        -map '[v]' "${enc[@]}" "$3.mp4"
    print "file '$3.mp4'" >> list.txt
}
if [[ -n "$original" ]];then
    for camera in across rear;do
        take opening "$camera" 旧版 "$camera-a"
        take fitting "$camera" 四片披肩 "$camera-b"
        pair "$camera-a" "$camera-b" "$camera"
    done
fi
take fitting turn 新版试穿 dressed
A02_ONLY=1 take fitting turn 单看披肩 cut
pair dressed cut orbit
ffmpeg -v error -nostdin -f concat -safe 1 -i list.txt -c copy -movflags +faststart '女二信使-披肩试穿.mp4'
ffprobe -v error -select_streams v -show_entries stream=width,height,nb_frames,duration,r_frame_rate '女二信使-披肩试穿.mp4'
./fitting front 60 960 '' '递信.png'
./fitting above 0 800 '' '内领.png'
./fitting rear 120 960 '' '横风.png'
./fitting reach 60 960 '' '卷袖.png'
A02_ONLY=1 ./fitting front 60 960 '' '抬臂披肩.png'
A02_CLAY=1 ./fitting across 60 800 '' '灰模.png'
