#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
export PYTHONUTF8=1
export PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH"
room="$PWD/Validation/Atelier/Residents/Clay/ScaleGM"
work="$PWD/LocalProof/CharacterRoom-$(uname -m)"
export AINCRAD_SCALE_ROOT="${AINCRAD_SCALE_ROOT:-$PWD/ScaleGM}"
if [[ "$AINCRAD_SCALE_ROOT" == "$PWD/ScaleGM" ]]; then
    python3.13 -B "$PWD/Plugins/AetherForge/Tools/Residents/cache.py"
    python3.13 -B "$PWD/Editor/derived_assets.py" controls boar giants
    python3.13 -B "$PWD/Plugins/AetherForge/Tools/ScaleRoom/roster.py"
fi
for entry in residents/index.json wildlife/index.json cloth/A02.rig ResidentDesk.wasm RenderLab.wasm; do
    [[ -f "$AINCRAD_SCALE_ROOT/$entry" ]] || { print -u2 "尺度 GM 缺少 $entry，请核对 $AINCRAD_SCALE_ROOT。"; exit 1; }
done
make -s -C "$PWD/Plugins/AetherForge" BUILD="$work" "$work/af_cloth"
export AINCRAD_SCALE_SOLVER="$work/af_cloth"
exec /usr/bin/python3 -B "$room/server.py" "$@"
