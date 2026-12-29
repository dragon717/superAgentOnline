#!/bin/zsh
# Isolated development target. No project settings, save slots or game assets are touched.
set -euo pipefail
here="${0:A:h:h}"
engine="${UE_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.9/Engine}"
work="${1:-$here/build/validation}"
mkdir -p "$work"
work="$(cd "$work" && pwd)"
lab="$(mktemp -d "$work/ForgeLab.XXXXXXXX")"
print -r -- "$lab"
host="$here/Tests/Host"
mkdir -p "$lab"/{Content,Config,Plugins/AetherForge,Source/ForgeLab}
for name in ForgeLab.Target.cs ForgeLabEditor.Target.cs;do cp "$host/$name.in" "$lab/Source/$name";done
for name in DefaultInput.ini DefaultEngine.ini;do cp "$host/$name.in" "$lab/Config/$name";done
cp "$host/ForgeLab.Build.cs.in" "$lab/Source/ForgeLab/ForgeLab.Build.cs"
cp "$host/ForgeLab.uproject.in" "$lab/ForgeLab.uproject"
mkdir -p "$lab/Source/Aincrad/Wear"
cp -R "$here/../../Source/Aincrad/Wear/A02" "$lab/Source/Aincrad/Wear/"
cp "$here/Tests/UEProof.cpp" "$lab/Source/ForgeLab/ForgeLab.cpp"
cp -R "$here"/{CoreLib,Source,Examples,Shaders,AetherForge.uplugin} "$lab/Plugins/AetherForge/"
cp "$here/Tests/UEGPUProof.cpp" "$lab/Plugins/AetherForge/Source/AetherForge/Private/UEGPUProof.cpp"
cd "$lab"
"$engine/Build/BatchFiles/Mac/Build.sh" ForgeLabEditor Mac Development -Project="$lab/ForgeLab.uproject" \
    -WaitMutex -MaxParallelActions=4 -NoHotReloadFromIDE >build.log 2>&1 || { tail -40 build.log;exit 1; }
budget=()
if [[ "${AF_STRICT_GPU:-0}" = 1 ]];then budget+=(-AetherStrictBudget);fi
"$engine/Binaries/Mac/UnrealEditor" "$lab/ForgeLab.uproject" /Engine/Maps/Entry -game -NoLiveCoding -NoSound -NoVSync \
    -NoScreenMessages -NoSplash -NoAnalytics -unattended -RenderOffscreen -windowed -ForceRes -ResX=1152 -ResY=1152 \
    -stdout -FullStdOutLogOutput -NoTextureStreaming -NoCrashDialog -AetherProof -AetherGPUProof "${budget[@]}" \
    "-ExecCmds=r.MotionBlurQuality 0,r.DepthOfFieldQuality 0,r.ScreenPercentage 100,r.AntiAliasingMethod 2" \
    >proof.log 2>&1 || { tail -45 proof.log;exit 1; }
grep -E 'AF_(PROOF|FIGURE|VIEW|MATCH|EDITS|PREVIEW|GPU|BUDGET|DONE)' proof.log
grep -q 'AF_DONE ok=1' proof.log
test "$(grep -c 'AF_FIGURE .*ok=1' proof.log)" = 4
grep -q 'AF_MATCH restoring=1 .*moved=0 different_normals=0' proof.log
for label in 01-bare 02-hair 03-profile 04-short 05-restore;do test -s "Saved/AetherForge/$label.png";done
