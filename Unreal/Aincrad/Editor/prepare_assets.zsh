#!/bin/zsh
# These tools always run on the build Mac, including builds started by Xcode.
set -euo pipefail
cd "${0:A:h:h}"
export PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH"
unset XROS_DEPLOYMENT_TARGET IPHONEOS_DEPLOYMENT_TARGET PYTHONPATH PYTHONHOME __PYVENV_LAUNCHER__
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
# Build independently. Reap every worker and propagate failures before UBT proceeds.
python3.13 -B Editor/derived_assets.py game & assets=$!
python3.13 -B Plugins/AetherForge/Tools/wayfinder_cache.py & shrine=$!
OPENBLAS_NUM_THREADS=1 python3.13 -B Plugins/AetherForge/Tools/Creatures/game.py & saurian=$!
rc=0
python3.13 -B Plugins/AetherForge/Tools/Residents/cache.py || rc=$?
wait "$shrine" || rc=$?
wait "$saurian" || rc=$?
wait "$assets" || rc=$?
exit "$rc"
