# 第一层战斗拟音 · 铁、皮革与蹄步

2026-12-26，版本 1。游戏使用 [Art/Audio](../../../Art/Audio/) 下的短音和 UE 已导入的波形。原件、工程、生成提示、临时试听都不进游戏。分层在离线完成，每次接触最多请求一条对应的成品音效。

## 来源

- [Botanica 选材与全文件校验](botanica.json)登记本机 11 条原件。来源与使用范围沿用[授权说明](../../../Docs/Botanica-v4-音效使用说明.md)。文件仍在作者提供的本地库中。脚本读取原件后裁剪，降混为单声道，按用途调音高与滤波。没有复制整库进工程。
- 金属主体来自三段在 Freesound 标注 CC0 的声音。用的是各自页面的 HQ MP3 预览，按新文件名保存。[SamsterBirdies 的 Hammering on Anvil](https://freesound.org/people/SamsterBirdies/sounds/363169/)提供敲击头，[Duasun 的 Hammer and anvil](https://freesound.org/people/Duasun/sounds/321889/)提供短金属共鸣，[Kastenfrosch 的 Blacksmith Hammer](https://freesound.org/people/Kastenfrosch/sounds/521972/)提供护具和硬表面的碰擦。见[来源、地址和校验](sources.json)。
- OpenAI Sound 生成野猪鼻息、金属擦响、皮革沙袋钝击三份原始 WAV。声音仅作拟音材料，未经实地采录。保留[原始描述和种子](prompts.json)及本地续作文件，具体模型版本由服务决定。发布前按实际账户条款复核。运行时无网络生成、密钥或模型依赖。

## 回做

从 `Unreal/Aincrad` 运行。`render.py` 对每个源核对 SHA-256。编辑单位为毫秒，`layer` 参数依次表示源、起点、长度、相对增益、变速、延迟、通带和衰减时间。`mix` 对齐各层，平滑前后沿，保留峰值余量，导出 48 kHz 单声道 PCM16。每个输出由[配方](render.py)和源哈希共同定义。

```zsh
dest=$(mktemp -d "$PWD/LocalProof/CombatTakes.XXXXXX")
python3.13 -B Design/Audio/Combat/render.py "$dest"
for wav in "$dest"/*.wav; do cmp "$wav" "Art/Audio/${wav:t}" || exit 1; done
```

同名波形更新要重导。[导入脚本](../../../Editor/Audio/import_combat.py)在隔离 UE 工程内运行，保持 `Art/Audio → Content/Runtime/Audio` 的相对目录。选定 18 条后写入 Sound Wave。16 条现场音引用 `/Game/Runtime/Acoustics/CombatNear`，轻点与短蓄力独立。核对导入的 FileMD5 后同步对应的 WAV、uasset 及衰减设置。变更后要重新烘焙，核实际包中 BulkData 和源清单。不要直接替换已签名的应用文件。

`guard_iron` 用实际铁锤攻击头、钝击重量和很短的余响。`blade_bind` 更短、更粗糙。`strike_body` 保留皮革低频，同时用 Botanica 短促纤维声穿过刀风。`armor_thump` 有护具卡扣与沉闷的回弹。`boar_hooves` 用三套起落间隔，`boar_warning` 以短鼻息预告。单声试听之外，还需按[游戏内路线](../../../Docs/声音/06-战斗换音.md)做遮蔽复听。
