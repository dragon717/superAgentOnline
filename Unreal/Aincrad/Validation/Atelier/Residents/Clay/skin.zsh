#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
export ATELIER="${1:A}"
PREPARE_SKIN=1 python3.13 -B -c "from portrait import *;[face_mesh(get_fit(i)) for i in range(8)]"
"${BLENDER_BIN:-/Applications/Blender.app/Contents/MacOS/Blender}" -b --factory-startup --disable-autoexec --offline-mode \
    --python-exit-code 1 -P "$PWD/contact.py" -- "$ATELIER"/Build/Skin/???.npz
