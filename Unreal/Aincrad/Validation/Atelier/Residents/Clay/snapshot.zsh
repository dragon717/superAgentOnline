#!/bin/zsh
# Run with a new output location to preserve locally saved art and evidence.
set -euo pipefail
S="${0:A:h}"
R="${S:h}"
UE="${R:h:h:h}"
F="$UE/Validation/Atelier/Forms"
P="$UE/Source/Aincrad"
W="${1:A}"
[[ -n "$W" && ! -f "$W/Pre/A01/fit.dat" ]] || { echo 'Choose a new folder.'; exit 1; }
mkdir -p "$W"/{Inputs/{Content,Config},Build,Logs,Pre,Archive,Reference}
cd "$W/Inputs"
if [[ ! -d Mesh ]]; then
    echo '{"FileVersion":3,"Plugins":[{"Name":"GeometryScripting","Enabled":true},{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"MetaHumanCharacter","Enabled":true},{"Name":"AndroidFileServer","Enabled":false}]}' > Studio.uproject
    cp "$R/extract_neutral.py" .
    SAO_NEUTRAL_SOURCES="Aera Vivian Tuya Jelena Ada Celeste Kelvin Bruce Mateo" \
      "${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine/Binaries/Mac/UnrealEditor-Cmd" \
      "$PWD/Studio.uproject" -run=pythonscript -script="$PWD/extract_neutral.py" -unattended \
      -nop4 -nosound -nullrhi -NoSplash -NoLiveCoding -NoAnalytics -NoShaderCompile -corelimit=3 \
      -stdout -FullStdOutLogOutput > "$W/Logs/presets.log" 2>&1
    python3.13 -B "$R/source.py" "$PWD" "$PWD/Mesh"
fi
cd "$W/Build"
flags=(-std=c++17 -O3 -ffp-contract=off -DAINCRAD_VISIONOS=1 -I"$P" -I"$P/Play" -I"$F" -I"$R")
clang++ "${flags[@]}" "$S/Snapshot.cpp" "$P/Spatial/Space.cpp" "$P/Play/Draw.cpp" -Wl,-dead_strip -o Snapshot
./Snapshot "$W/Inputs/Mesh" "$W/Pre" "$UE/Art/People" | tee "$W/Logs/old.txt"
cp "$F/Proof.metal" .
clang++ "${flags[@]}" -fobjc-arc -c "$F/Render.mm" -o Render.o
for name in BindCheck Styles BodyProof Heads; do
    clang++ "${flags[@]}" "$R/$name.cpp" Render.o -Wl,-dead_strip \
      -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o "$name"
    if [[ $name == BindCheck ]]; then
        ./BindCheck "$W/Inputs/Mesh" | tee "$W/Logs/bind.txt"
    elif [[ ! -d "$W/Pre/$name" ]]; then
        ./"$name" "$W/Inputs/Mesh" "$W/Pre/$name"
    fi
done
