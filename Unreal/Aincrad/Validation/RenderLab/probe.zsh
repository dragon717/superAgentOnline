#!/bin/zsh
# Mac GPU experiments. Keep recorded results out of the game installation.
set -euo pipefail
cd "${0:A:h}"
u="${PWD:h:h}"
out="${1:-$u/LocalProof/RenderLab-$(date +%Y%m%d-%H%M%S)}"
mkdir -p "$out"
xcrun -sdk macosx metal -std=metal3.1 -O2 -c Studies.metal -o "$out/Studies.air"
xcrun -sdk macosx metallib "$out/Studies.air" -o "$out/Studies.metallib"
xcrun clang++ -std=c++17 -fobjc-arc -O2 -Wall -Wextra -Werror -I"$u/Source/Aincrad" Probe.mm \
  -framework Foundation -framework CoreGraphics -framework ImageIO -framework Metal -framework MetalFX -o "$out/Probe"
"$out/Probe" "$out/Studies.metallib" "$out"
print "$out/metrics.json"
xcrun clang++ -std=c++17 -fobjc-arc -O2 -ffp-contract=off -Wall -Wextra -Werror -I"$u/Source/Aincrad" Timing.mm \
  -framework AppKit -framework QuartzCore -o "$out/Timing"
"$out/Timing" "$out/callbacks.json"
python3.13 -B gallery.py "$out"
