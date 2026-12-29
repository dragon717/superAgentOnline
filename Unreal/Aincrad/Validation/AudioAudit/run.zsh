#!/bin/zsh
# Audit a signed app or a staged IoStore container in a fresh directory.
set -eu
set -o pipefail
cd "${0:A:h:h:h}"
T="$PWD/Validation/AudioAudit"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
godot="${SAO_GODOT_DIR:-$HOME/Library/Application Support/SAO/Godot/4.8-rc1}/Godot.app/Contents/MacOS/Godot"
app="${1:-$PWD/Saved/StagedBuilds/VisionOS/cookeddata/aincrad/content/paks/aincrad-visionos.utoc}"
utoc="${app:A}/cookeddata/aincrad/content/paks/aincrad-visionos.utoc"
if [[ "$app" == *.utoc ]]; then utoc="${app:A}"; fi
[[ -f "$utoc" && -x "$godot" && -x "$engine/Binaries/Mac/UnrealEditor-Cmd" ]] || { print -u2 "Check the signed app path, UE_ROOT and SAO_GODOT_DIR."; exit 2; }
output="${SAO_TEST_DIR:-$PWD/LocalProof}"
mkdir -p "$output"
P=$(mktemp -d "${output:A}/AudioAudit.XXXXXX")
print "Audio audit $P"
export OPENBLAS_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1
git rev-parse HEAD > "$P/commit.txt"
git -c core.quotepath=false status --short --branch > "$P/status-initial.txt"
cp "$engine/Build/Build.version" "$P/"
mkdir -p "$P/Source" "$P/Tests"
cp -R Source/Aincrad "$P/Source/"
mkdir -p "$P/Source/AincradOptics"
cp -R Source/AincradOptics/Public "$P/Source/AincradOptics/"
cp Tests/Play.cpp "$P/Tests/"
diff -qr Source/Aincrad "$P/Source/Aincrad"
diff -qr Source/AincradOptics/Public "$P/Source/AincradOptics/Public"
if [[ "$app" == *.utoc ]]; then
  print 'IoStore only. No signature was checked.' > "$P/app.txt"
else
  codesign --verify --strict "$app"
  /usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' "$app/Info.plist" > "$P/app.txt"
  xcrun dwarfdump --uuid "$app/Aincrad" >> "$P/app.txt"
fi
shasum -a 256 "$utoc" >> "$P/app.txt"
"$engine/Binaries/Mac/UnrealPak" -ListContainer="$utoc" -Csv="$P/ios.csv" -stdout -abslog="$P/container.log" > "$P/container.txt" 2>&1
python3.13 -B Validation/effects.py --bank "$P/generated"
mkdir -p "$P/Audit/Content/Runtime/Audio" "$P/Audit/Config" "$P/godot" "$P/obj"
cp Content/Runtime/Audio/*.uasset "$P/Audit/Content/Runtime/Audio/"
cp -R Content/Runtime/Acoustics "$P/Audit/Content/Runtime/"
printf '%s\n' '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true}]}' > "$P/Audit/Audit.uproject"
"$engine/Binaries/Mac/UnrealEditor-Cmd" "$P/Audit/Audit.uproject" -run=pythonscript -script="$T/read_waves.py" -nullrhi -nosound -Unattended -NoSplash -NoLiveCoding -NoAnalytics -NoShaderCompile -NoP4 -CoreLimit=3 -stdout -abslog="$P/waves.log" > "$P/ue_read.txt" 2>&1
python3.13 -B "$T/routes.py" "$P" | tee "$P/routes.log"
src="$P/Source/Aincrad"
args=(-I"$P" -O2 -std=c++17 -DAINCRAD_VISIONOS=1 -I"$src" -I"$src/Play")
for f in "$src"/{Play,Spatial}/*.cpp;do
  clang++ "${args[@]}" -c "$f" -o "$P/obj/${f:t:r}.o"
done
python3.13 -B "$T/dispatch.py" "$P" > "$P/dispatch.log" 2>&1
clang++ "${args[@]}" "$P"/obj/*.o "$P/Tests/Play.cpp" -o "$P/play"
"$P/play" > "$P/play.log"
clang++ "${args[@]}" "$P"/obj/*.o "$T/trace.cpp" -o "$P/trace"
/usr/bin/time -l "$P/trace" > "$P/trace.csv" 2>"$P/probe.log"
python3.13 -B "$T/listen.py" "$P" | tee "$P/listen.log"
zsh "$T/engine_probe.zsh" "$P" > "$P/engine.log" 2>&1
python3.13 -B "$T/measure.py" "$P" | tee "$P/metrics.log"
cp ../../art/music/aincrad/{hymn,stride,summit}.res "$T/extract_reference.gd" "$P/godot/"
printf '%s\n' 'config_version=5' '[application]' 'config/name="Audio Audit"' > "$P/godot/project.godot"
"$godot" --headless --path "$P/godot" --log-file "$P/godot/log.txt" --script res://extract_reference.gd
python3.13 -B "$T/score.py" "$P" > "$P/score.log"
python3.13 -B "$T/inventory.py" "$P" |tee "$P/inventory.log"
python3.13 -B "$T/selection.py" "$P"
mkdir -p "$P/recheck"; cp "$P/取证版本.csv" "$P/recheck/initial.csv"
python3.13 -B "$T/routes.py" "$P" > "$P/recheck/final.log"
diff -q "$P/recheck/initial.csv" "$P/取证版本.csv"
{
  diff -qr Source/Aincrad "$P/Source/Aincrad" || [[ $? == 1 ]]
  diff -qr Source/AincradOptics/Public "$P/Source/AincradOptics/Public" || [[ $? == 1 ]]
} > "$P/recheck/drift.txt"
[[ ! -s "$P/recheck/drift.txt" ]] || print -u2 "Live tree moved. Audit uses the snapshot. See recheck/drift.txt."
print "Finished $P"
