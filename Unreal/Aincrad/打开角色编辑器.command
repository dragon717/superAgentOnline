#!/bin/zsh
# AF studio and body editor, using the current generated cloth supports.
set -euo pipefail
cd "${0:A:h}"
export PATH="/Library/Frameworks/Python.framework/Versions/3.13/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
plugin="$PWD/Plugins/AetherForge"
port="${AINCRAD_ROOM_PORT:-46186}"
gm="${AINCRAD_SCALE_ROOT:-$PWD/ScaleGM}"
work="$PWD/LocalProof/CharacterRoom-$(uname -m)"
url="http://127.0.0.1:$port/"
identity(){ curl --silent --fail --max-time 1 --noproxy '*' "${url}identity" 2>/dev/null || true; }
[[ "$port" == <1-65535> ]] || {print -u2 "本机端口无效。";exit 64;}
if [[ "$(identity)" == 'aincrad-character-room-v1' ]];then
    [[ "${1:-}" == "--serve" ]] || open "$url"
    print "$url";exit 0
fi
if [[ "$gm" == "$PWD/ScaleGM" ]]; then
    python3.13 -B "$PWD/Plugins/AetherForge/Tools/Residents/cache.py"
    python3.13 -B "$PWD/Editor/derived_assets.py" controls
fi
if [[ ! -f "$gm/cloth/A02.rig" ]];then
    print -u2 "未找到 AF 服装绑定。用 AINCRAD_SCALE_ROOT 指向当前尺度 GM 目录。";exit 1
fi
python3.13 -B -c 'import numpy, scipy' || {print -u2 "请使用已配有 NumPy 和 SciPy 的项目 Python 3.13 环境。";exit 1;}
mkdir -p "$work"
make -s -C "$plugin" -j 5 BUILD="$work" "$work/af_character" "$work/af_cloth"
[[ -x "$work/af_cloth" ]] || {print -u2 "未生成本机布料求解器。";exit 1;}
zsh "$plugin/Tools/CharacterRoom/build_tissue.zsh" "$work"
print "角色参数调整器　$url"
if [[ "${1:-}" != "--serve" ]];then
    (
        for attempt in {1..80};do
            if [[ "$(identity)" == 'aincrad-character-room-v1' ]];then open "$url";exit 0;fi
            sleep .2
        done
    ) &
fi
exec python3.13 -Bu "$plugin/Tools/CharacterRoom/room.py" --gm "$gm" --bin "$work/af_character" --port "$port"
