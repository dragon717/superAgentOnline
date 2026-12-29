#!/bin/zsh
# CPU geometry and input tests only. Development screenshots use -FieldProof.
set -euo pipefail
cd "${0:A:h:h}"
root=Source/Aincrad
out="${SAO_ENV_TEST_DIR:-LocalProof/EnvironmentTests}"
vision=1
input=SettingSliders
if [[ "${1:-}" == --desktop ]]; then
    vision=0
    input=GmPanels
    out="$out/Desktop"
fi
mkdir -p "$out"
zsh Apple/VisionPro/regions.zsh
PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH" \
  python3.13 -B Editor/derived_assets.py giants
flags=(-O2 -std=c++17 -Wall -Wextra -Werror -DAINCRAD_VISIONOS="$vision" -I"$root" -I"$root/Play")
objects=()
for source in "$root"/{Play,Spatial,Tide}/*.cpp; do
    object="$out/${source:t:r}.o"
    if [[ ! -f "$object" || "$source" -nt "$object" || -n "$(find "$root" \( -name '*.h' -o -name '*.inl' \) -newer "$object" -print -quit)" ]]; then
        clang++ "${flags[@]}" -c "$source" -o "$object"
    fi
    objects+=("$object")
done
for name in "$input" Environment FirstFloorGiants GiantBatches CreekAudio CreekDistance WaterContact BreakableWorld; do
    clang++ "${flags[@]}" "Tests/$name.cpp" "${objects[@]}" -o "$out/$name"
    "$out/$name"
done
