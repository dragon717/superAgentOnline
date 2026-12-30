#!/bin/zsh
set -euo pipefail
here="${0:A:h}"
root="${here:h:h:h:h}"
src="$root/Source/Aincrad"
export PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH"
python3.13 -B "$root/Plugins/AetherForge/Tools/Residents/cache.py"
batch="$root/LocalProof/Atelier/Field-$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$batch"
cd "$batch"
cp "$here/Woven.metal" .
if [[ "${1:-}" == residents || "${1:-}" == response ]];then
    # Both UE and the resident proof use the same filtered yarn function.
    awk -v lib="$root/Editor/People/Weave.ush" '/\/\/ AF_WEAVE$/ {
        while ((getline line < lib)>0) { print line; ++n }; next
    } {print} END {if (!n)exit 2}' "$here/Woven.metal" > Woven.metal
fi
if [[ "${1:-}" == response ]];then
    python3.13 -B "$root/Editor/derived_assets.py" giants
    flags=(-std=c++17 -O3 -ffp-contract=off -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1
        -I"$src" -I"$src/Play" -I"${here:h}" -I"$here/src")
    clang++ "${flags[@]}" -fobjc-arc "$here/src/GustFilm.cpp" "$here/src/Colour.mm" \
        "$src/Spatial/Space.cpp" "$src/Play/"{Draw,Boar,Wildlife,Water}.cpp "$src/Tide/TideSim.cpp" \
        -Wl,-dead_strip -framework Foundation -framework Metal -framework CoreText \
        -framework CoreGraphics -framework ImageIO -o GustFilm
    name="NeDO-response.mp4"
    ./GustFilm "$root/Art/People" "$root/Art/Tide" | \
        ffmpeg -nostdin -v error -f rawvideo -pixel_format rgba -video_size 1920x1080 -framerate 30 -i pipe:0 \
            -vf 'scale=out_color_matrix=bt709,format=yuv420p' -color_primaries bt709 -colorspace bt709 \
            -color_trc bt709 -an -c:v libx264 -crf 15 -preset fast -g 30 -threads 5 -movflags +faststart "$name"
    ffmpeg -nostdin -v error -xerror -i "$name" -f null -
    frames="$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$name")"
    [[ "$frames" == 1440 ]] || { print -u2 "Incomplete film ($frames frames)";exit 1; }
    print "Proof $batch/$name"
    exit 0
fi
# Compare real meshes at the same pose, including the field's active
# guide solver. Optional baseline is a local commit, never a remote fetch.
if [[ "${1:-}" == residents ]];then
    view="${2:-tailoring}"
    case "$view" in neck|tailoring|hands|wind|full) ;; *) print -u2 'Expected neck, tailoring, hands, wind or full';exit 2;; esac
    render_residents(){
        local folder="$1" name="$2" caption="$3" model="$1/Source/Aincrad"
        local opts=(-std=c++17 -O3 -ffp-contract=off -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1
            -I"$model" -I"$model/Play" -I"${here:h}" -I"$here/src")
        clang++ "${opts[@]}" -fobjc-arc "$here/src/ResidentFilm.cpp" "$here/src/Colour.mm" \
            "$model/Spatial/Space.cpp" "$model/Play/Draw.cpp" -Wl,-dead_strip \
            -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o "$name"
        "./$name" "$root/Art/People" "$caption" "$view" | \
            ffmpeg -nostdin -v error -f rawvideo -pixel_format rgba -video_size 960x1080 -framerate 30 -i pipe:0 \
                -an -c:v ffv1 -level 3 -threads 4 -pix_fmt bgr0 "$name.mkv"
    }
    inputs=()
    if [[ -n "${3:-}" ]];then
        commit="$(git -C "$root" rev-parse --verify --end-of-options "${3}^{commit}")"
        prefix="$(git -C "$root" rev-parse --show-prefix)"
        mkdir Old
        git -C "$(git -C "$root" rev-parse --show-toplevel)" archive "$commit:${prefix%/}" Source/Aincrad Plugins/AetherForge/CoreLib/include |tar -xf - -C Old
        render_residents "$PWD/Old" Previous "修正前"
        inputs=(-i Previous.mkv)
    fi
    render_residents "$root" Current "当前版"
    filter="scale=out_color_matrix=bt709,format=yuv420p"
    if (( ${#inputs} ));then filter="[0:v][1:v]hstack=inputs=2,$filter";fi
    name="Residents-$view.mp4"
    ffmpeg -nostdin -v error "${inputs[@]}" -i Current.mkv -filter_complex "${filter}[screen]" -map '[screen]' \
        -color_primaries bt709 -colorspace bt709 -color_trc bt709 -an -c:v libx264 -crf 15 -preset fast -g 30 \
        -threads 5 -movflags +faststart "$name"
    ffmpeg -nostdin -v error -xerror -i "$name" -f null -
    frames="$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$name")"
    [[ "$frames" == 1440 ]] || { print -u2 "Incomplete film ($frames frames)";exit 1; }
    print "Proof $batch/$name"
    exit 0
fi
flags=(-std=c++17 -O3 -ffp-contract=off -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1
    -I"$src" -I"$src/Play" -I"${here:h}" -I"$here/src")
clang++ "${flags[@]}" -fobjc-arc -c "$here/src/Colour.mm" -o Colour.o
clang++ "${flags[@]}" -c "$src/Spatial/Space.cpp" -o Space.o
clang++ "${flags[@]}" -c "$src/Play/Draw.cpp" -o Draw.o
for tool in TravelerProof EyesProof ArmoryProof HandProof ResidentsProof GazeFilm;do
    clang++ "${flags[@]}" "$here/src/$tool.cpp" Colour.o Draw.o Space.o -Wl,-dead_strip \
        -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o "$tool"
    if [[ "$tool" != GazeFilm ]];then "./$tool" "$root/Art/People" "$tool";fi
done
print "Proof $batch"
[[ "${1:-}" == film ]] || exit 0
encode_film(){
    ffmpeg -v error -f rawvideo -pix_fmt rgba -s "$1" -r 60 -i pipe:0 -an -c:v libx264 -threads 5 \
        -preset fast -crf 15 -pix_fmt yuv420p -movflags +faststart "$2"
}
./GazeFilm "$root/Art/People" | encode_film 1728x960 eyes.mp4
./ArmoryProof "$root/Art/People" film | encode_film 1728x972 gear.mp4
cd "$root"
[[ -s Art/Score/clock-air.wav ]] || python3.13 -B Editor/derived_assets.py score
ffmpeg -v error -y -i "$batch/gear.mp4" -ss 2 -i Art/Score/clock-air.wav -i Art/Audio/grip.wav -i Art/Audio/swipe_light.wav -i Art/Audio/ice.wav -i Art/Audio/blade_bind_a.wav -i Art/Audio/ignition.wav -i Art/Audio/grip_draw.wav -i Art/Audio/arc.wav -filter_complex '[1:a]atrim=duration=15.5,afade=in:st=0:d=0.46,afade=out:st=14.75:d=0.74,volume=0.24[bed];[2:a]adelay=130:all=1,volume=0.26[g];[3:a]asplit=2[a0][a1];[a0]adelay=2900:all=1,volume=.32[sw1];[a1]adelay=9950:all=1,volume=.28[sw2];[4:a]adelay=3550:all=1,volume=.18[ice];[5:a]adelay=7040:all=1,volume=.26[edge];[6:a]adelay=10510:all=1,volume=.10[mag];[7:a]adelay=12550:all=1,volume=.37[charge];[8:a]adelay=14800:all=1,volume=.24[out];[bed][g][sw1][sw2][ice][edge][mag][charge][out]amix=inputs=9:normalize=0:duration=first,alimiter=level_in=1.4:limit=.88:latency=true,afade=out:st=15.28:d=0.21[a]' -map 0:v -map '[a]' -c:v copy -c:a aac -b:a 192k -t 15.5 -movflags faststart "$batch/armory-sound.mp4"
ffprobe -v error -show_entries stream=codec_name,duration,nb_frames,r_frame_rate,width,height -of csv=p=0 "$batch/armory-sound.mp4"
