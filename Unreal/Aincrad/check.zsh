#!/bin/zsh
# No argument performs read-only preflight. "editor" invokes UBT for Mac only.
set -eu
cd "${0:A:h}"
mode=${1:-check}
[[ "$mode" == check || "$mode" == editor ]] || { print -u2 "usage: $0 [check|editor]"; exit 2; }
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
if [[ "$mode" == check ]]; then xcrun --sdk xros --show-sdk-version; fi
python3 - "$engine" "$mode" <<'PY'
import json, sys
from pathlib import Path
engine = Path(sys.argv[1])
project = json.loads(Path("Aincrad.uproject").read_text())
assert project["EngineAssociation"] == "5.9"
plugins = {p["Name"]: p for p in project["Plugins"]}
assert len(plugins) == len(project["Plugins"]), "Duplicate plugin"
assert plugins["AetherForge"]["TargetAllowList"] == ["Editor"]
assert plugins["AetherForge"]["PlatformAllowList"] == ["Mac"]
for plugin in project["Plugins"]:
    # AndroidFileServer is explicitly disabled so the editor does not stage it.
    assert plugin["Enabled"] is (plugin["Name"] != "AndroidFileServer"), plugin["Name"]
    if plugin["Name"].startswith("OpenXR"):
        assert plugin["PlatformAllowList"] == ["VisionOS"]
for target in ("Aincrad", "AincradEditor"):
    assert f"class {target}Target" in Path(f"Source/{target}.Target.cs").read_text()
print("Project descriptors OK", flush=True)
version = engine / "Build/Build.version"
if not version.is_file():
    sys.exit(f"UE 5.9 missing: {version}. Set UE_ROOT to the directory containing Engine.")
v = json.loads(version.read_text())
if (v["MajorVersion"],v["MinorVersion"]) != (5,9):
    sys.exit(f"Wrong engine: {version}")
missing = []
for plugin in project["Plugins"]:
    if not plugin["Enabled"]:
        continue
    if sys.argv[2] == "editor" and plugin.get("PlatformAllowList") == ["VisionOS"]:
        continue
    name = plugin["Name"] + ".uplugin"
    if plugin["Name"] == "AetherForge":
        path = Path("Plugins/AetherForge") / name
        if not path.is_file():
            missing.append(str(path))
            continue
    else:
        path = next((p for root in (engine/"Plugins", engine/"Platforms") for p in root.rglob(name)), None)
    if path:
        print(path)
    else:
        missing.append(name)
if sys.argv[2] == "check" and not (engine / "Platforms/VisionOS").is_dir():
    missing.append("Engine/Platforms/VisionOS")
if missing:
    sys.exit("Missing: " + ", ".join(missing))
PY
if [[ "$mode" == editor ]]; then
    export PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:$PATH"
    python3.13 -B "$PWD/Plugins/AetherForge/Tools/Residents/cache.py"
    python3.13 -B "$PWD/Plugins/AetherForge/Tools/wayfinder_cache.py"
    "$engine/Build/BatchFiles/Mac/Build.sh" AincradEditor Mac Development -Project="$PWD/Aincrad.uproject" -WaitMutex
fi
