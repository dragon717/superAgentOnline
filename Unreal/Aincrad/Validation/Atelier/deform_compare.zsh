#!/bin/zsh
# Each half is independently simulated from the same time stamps and imports.
set -euo pipefail
[[ $# == 2 ]] || { print -u2 'Usage: deform_compare.zsh original/Source/Aincrad output';exit 2; }
here="${0:A:h}"
original="${1:A}"
out="${2:A}"
[[ -r "$original/Wear/Cloth.h" && ! -e "$out" ]] || { print -u2 'Supply a baseline source tree and an unused output directory.';exit 2; }
unset STILL SHOTS ALTERNATE_VIEW
zsh "$here/deform_proof.zsh" "$out/before" 原版 "$original"
zsh "$here/deform_proof.zsh" "$out/after" 新版
cd "$out"
for shot in turn long wind roll back;do
    ffmpeg -nostdin -v error -i "before/$shot.mp4" -i "after/$shot.mp4" \
        -filter_complex '[0:v][1:v]hstack=inputs=2[v]' -map '[v]' -c:v libx264 -crf 15 -preset fast \
        -pix_fmt yuv420p -movflags +faststart "$shot.mp4"
    print "file '$shot.mp4'" >> shots.txt
done
ffmpeg -nostdin -v error -f concat -safe 1 -i shots.txt -c copy -movflags +faststart '衣发解算对照.mp4'
ffprobe -v error -select_streams v -show_entries stream=width,height,nb_frames,duration,r_frame_rate '衣发解算对照.mp4'
