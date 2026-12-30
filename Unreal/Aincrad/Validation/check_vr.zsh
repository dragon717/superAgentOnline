#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h}"
src=Source/Aincrad
out="${SAO_TEST_DIR:-LocalProof/VisionTests}"
mkdir -p "$out"
zsh Apple/VisionPro/regions.zsh
PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH" \
  python3.13 -B Plugins/AetherForge/Tools/wayfinder_cache.py
PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH" \
  OPENBLAS_NUM_THREADS=1 python3.13 -B Plugins/AetherForge/Tools/Creatures/game.py
clang++ -fobjc-arc -std=c++17 -O2 -Wall -Wextra -Werror -I"$src" Tests/GestureAppearance.mm -o "$out/GestureAppearance" \
    -framework Foundation -framework CoreText -framework CoreGraphics -framework ImageIO
"$out/GestureAppearance"
for f in "$src"/{Play,Spatial}/*.cpp "$src"/Tide/TideSim.cpp;do
  name="$out/${f:t:r}.o"
  if [[ ! -e "$name" || "$f" -nt "$name" || -n "$(find "$src" \( -name '*.h' -o -name '*.inl' \) -newer "$name" -print -quit)" ]];then
    clang++ -O2 -std=c++17 -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1 -I"$src" -I"$src/Play" -c "$f" -o "$name"
  fi
done
for name in LensBounds Immersion SpatialBook GlassMotion SpatialFlow Unstuck Wayflight Wayfinder AFQuadruped SettingSliders TabMotion MicroMotion AtlasContacts HandFrame TorsoResponse FrameGeometry WeaponTest Drag FieldGesture ResumeMovement WristRoll SupportCombat CombatXR TargetedCombat HandClutch GripScene MenuSurvival ReelPlay Play Residents Travelers Armory Townsfolk StaffSpeech LegacySpell SpellMotion SpellWind Reconstruction CreatureReturn Saurian Weight Turn Contact;do
  clang++ -O2 -std=c++17 -Wall -Wextra -Werror -DAINCRAD_VISIONOS=1 -I"$src" -I"$src/Play" "$out"/*.o "Tests/$name.cpp" -o "$out/$name"
  if [[ "$name" == Immersion && -n "${2:-}" ]];then "$out/$name" "$2";else "$out/$name";fi
done
sh Native/SpatialInput/test_grammar.sh
if [[ -n "${1:-}" ]];then
    clang++ -O2 -std=c++17 -Wall -Wextra -Werror -I"$src/Play" Tests/PullConfusions.cpp -o "$out/PullConfusions"
    "$out/PullConfusions" "$1"
fi
