#!/bin/zsh
# From Unreal/Aincrad. New isolated project, no real audio output.
set -eu
D="$PWD/Validation/AudioAudit"
P="${1:A}"
E="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
B="$P/RouteProbe"
mkdir -p "$B/Source/RouteProbe" "$B/Config" "$B/Content/Runtime/Audio"
cp Content/Runtime/Audio/*.uasset "$B/Content/Runtime/Audio/"
cp -R Content/Runtime/Acoustics "$B/Content/Runtime/"
cp Config/DefaultInput.ini "$B/Config/DefaultInput.ini"
cp "$D/RouteProbe.cpp" "$B/Source/RouteProbe/"
cat > "$B/RouteProbe.uproject" <<'EOF'
{"FileVersion":3,"EngineAssociation":"5.9","Modules":[{"Name":"RouteProbe","Type":"Runtime","LoadingPhase":"Default"}]}
EOF
cat > "$B/Source/RouteProbe/RouteProbe.Build.cs" <<'EOF'
using UnrealBuildTool;
public class RouteProbe:ModuleRules{
    public RouteProbe(ReadOnlyTargetRules Target):base(Target){
        PCHUsage=PCHUsageMode.NoPCHs;
        PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","AudioMixer"});
    }
}
EOF
for name in RouteProbe RouteProbeEditor; do
  sed "s/Aincrad/RouteProbe/g" "Source/${name/RouteProbe/Aincrad}.Target.cs" > "$B/Source/$name.Target.cs"
done
printf '%s\n' '[/Script/EngineSettings.GameMapsSettings]' 'GameDefaultMap=/Engine/Maps/Entry' > "$B/Config/DefaultEngine.ini"
python3.13 - "$P" <<'PY'
from pathlib import Path
import csv,sys
from decimal import Decimal, ROUND_HALF_UP
p=Path(sys.argv[1])
events={(r['scenario'],r['serial']):r for r in csv.DictReader((p/'trace.csv').open())}
with (p/'RouteProbe/shots.csv').open('w') as dest:
    for row in csv.DictReader((p/'试听路由.csv').open(encoding='utf-8-sig')):
        e=events[row['scene'],row['serial']]
        tick=int((Decimal(row['time_s'])*30).to_integral_value(rounding=ROUND_HALF_UP))+{'regular':0,'Legacy':600,'audition':1680}[row['path']]
        ui=int(row['cue'] in ['enter','reveal','touch','dismiss'])
        print(tick,row['file'],100*float(e['y_m']),100*float(e['x_m']),100*(float(e['z_m'])-1.65),row['level'],row['pitch'],ui,sep=',',file=dest)
PY
"$E/Build/BatchFiles/Mac/Build.sh" RouteProbeEditor Mac Development -Project="$B/RouteProbe.uproject" -MaxParallelActions=2 -NoHotReloadFromIDE -WaitMutex >"$P/ubt.log" 2>&1
/usr/bin/time -l "$E/Binaries/Mac/UnrealEditor-Cmd" "$B/RouteProbe.uproject" /Engine/Maps/Entry -game -DeterministicAudio -UseFixedTimeStep -FPS=30 -nullrhi -NoSplash -NoShaderCompile -NoLiveCoding -NoAnalytics -nop4 -unattended -CoreLimit=3 -stdout -abslog="$P/mixer.log" >"$P/mixer.txt" 2>&1
grep 'PROBE ' "$P/mixer.log" |tail -14
test -s "$B/Saved/BouncedWavFiles/Observed.wav"
grep -q 'PROBE clock frame=2048' "$P/mixer.log"
grep -q 'LogExit: Exiting' "$P/mixer.log"
