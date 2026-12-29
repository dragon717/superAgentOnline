#!/bin/zsh
set -euo pipefail
S="${0:A:h}"; UE="${S:h:h:h:h}"; P="$UE/Source/Aincrad"; F="$UE/Validation/Atelier/Forms"
W="${1:A}"
mkdir -p "$W/Build/Studio"
cd "$W/Build/Studio"
U="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
G="$U/Engine/Source/ThirdParty/MaterialX/Deploy/MaterialX-1.39.4/include/MaterialXRender/External/Cgltf"
flags=(-std=c++17 -O3 -ffp-contract=off -DAINCRAD_VISIONOS=1 -I"$P" -I"$P/Play" -I"$F" -I"$G")
sed '/^inline float tone(/,$d' "$F/Proof.metal" > Proof.metal
cat "$S/Clay.metal" >> Proof.metal
sed -n '/^kernel void composite/,$p' "$F/Proof.metal" >> Proof.metal
clang++ "${flags[@]}" -fobjc-arc -c "$F/Render.mm" -o Render.o
clang++ "${flags[@]}" "$S/Camera.cpp" Render.o -Wl,-dead_strip -lz \
    -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework ImageIO -o Camera
