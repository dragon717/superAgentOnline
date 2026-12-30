# 艾恩葛朗特

Super Agent Online 的独立 UE 5.9 C++ 工程。使用米制坐标，东、北、上分别是 X、Y、Z，转入 UE 时交换前两轴并乘一百。项目目录外没有运行时资产依赖。旧原型保存在版本历史中，游戏、角色转换与声音检查均可独立运行。

[可重建资源与校验](Docs/可重建资源.md) · [清理与恢复](Docs/可重建资源.md#清理与恢复) · [传送点、脱困和引路女神](Docs/女神像与活点地图.md)

## 角色工具

[打开尺度 GM](打开尺度GM.command) · [打开角色编辑器](打开角色编辑器.command) · [角色与渲染实验](Docs/渲染实验.md) · 光影课（本地图例）

两套角色工具共用项目内的 [ScaleGM](ScaleGM/) 数据。启动时可以重新编译本机程序。复验和新导出使用独立目录，避免覆盖当前配方。

## Vision Pro 固定入口

**打开 [SAO.xcworkspace](SAO.xcworkspace)**，或双击 [打开SAO工程.command](打开SAO工程.command)。在 Xcode 里选 SAO 方案、Development 与自己的 Apple Vision Pro，按 ⌘R。UE 里则打开 [Aincrad.uproject](Aincrad.uproject)。参见 [签名、设备、重建与工程保留说明](Docs/工程保留与真机.md)。

工程一直保存在当前仓库的 `Unreal/Aincrad`。手工配置写入 `Apple/VisionPro`，不要编辑 `Intermediate` 中的临时工程。清缓存要保留工作区、源工程、签名设置、玩家状态和已有交付资源。按木鸟的要求，Git 提交按功能模块拆分。没有明确推送指令时只做本地提交。

在 Vision Pro 入口点右上角齿轮，打开游戏内的「开发模式」，选择桐人或亚丝娜和布衣、软甲、硬甲。横拖预览或点旋转按钮看背面。点「完成」回到入口，再手动进入沉浸空间。关闭开发模式时默认桐人和布衣，上次选择仍会保留。角色和衣装只在进场时生效，切换不会重置楼层、物品和存档。

启动或进入原野遇到 Metal 纹理复制断言，见 [第 29 版故障与第 31 版复验](Docs/VisionPro-纹理越界.md)。

## 角色制作

[居民操作与复测](Docs/GM面板复验.md)　·　八人入场实拍　·　[表情、发型与布光](Docs/角色规范/05-居民表情与毛发.md)　·　[八人可编辑文件](Docs/角色规范/05-居民表情与毛发.md#现用模型)

Mac 回车进场。按 6 选奇点，按住左键或 F 约三秒，松手观察塌缩。按 9 选雷闪，朝完好的立柱或木箱单击，切开时短停。详见[两种法术的复验方法](Docs/十法术迁移对照.md)。出生点右前方是信使，附近有侦察员，集市有另外六位居民。按 F9 打开 GM。「塑形」调整八人的 [50 项脸型参数](Docs/角色规范/12-AF面部精调与术语.md)。「表情」调动作、发型和人像光。「实验」进入 [100 项交互演示](Docs/渲染实验.md)。开发版可用 `-NewVisit` 跳过冒险存档。

[头部、身体、骨骼动作三套本地规范](Docs/角色规范/README.md) · [61 项动作清单](Docs/角色规范/动作清单.md) · [灰模制作与复验](Validation/Atelier/Forms/README.md)

[裁衣与护甲](Docs/裁衣与护甲.md) · [本地试装、改裁、离线动作打包和复验](Validation/Atelier/Forms/Fitting/README.md)

## 当前验证路线

Vision Pro 新档和续玩都在真实房间中确认。点「Link Start」或「继续」后，场景网格从脚下那一圈沿地面和建筑展开，就绪后才呈现完整世界。角色实际走动后才显示「移动成功」。伸出食指即可触碰，眼动捏合、射线和手柄仍可用。

启动齿轮或「水晶 → GM 面板」可以调字下高斯模糊、凸面厚度、折射、按压回弹、减少动态效果、双手骨骼、触达距离、操作柄灵敏度、四步引导和入场。Development 默认显示双手骨骼。详见[进场和设置](Docs/空间界面与手腕摇杆.md)。

**活点地图和 GM 是两扇独立弧窗。** 点小水晶选择地图、GM 或脱困。地图下方的「回到我」恢复跟随，「地图」显示全层。右侧「NPC」和「女神像」分别展开定位列表和传送点。拖动顶部短白条或标题挪窗，拖动地图平移图面。关闭当前窗可露出下面的窗口。Mac 使用 M 和 F9，指向白条滚动滚轮可以调整远近。详见[一臂内的固定窗口](Docs/空间界面与手腕摇杆.md#一臂内的固定窗口)。

**第一人称。** 低头可见所选角色的胸口、衣装和手。头显和演示用同一套[关节映射、手势与抓取代码](Source/Aincrad/Play/HandFrame.h)。捏住或弯指拿起苹果后，果身落到掌心，由五指包住。背包取出与原野拾取共用这一握姿。

**GM 是游戏调试面板。** 在「物品」打开「交互与碰撞显示」，查看原野苹果的手部接触、实际入手和支撑情况。实线显示参与判定的表面，虚线显示抓取范围。见[苹果近手抓取记录](Docs/界面/苹果近手抓取.md)。资产 GM 仍是独立工具。

开发包在启动窗口和入场键左下角显示小号数字。前三位为构建尾号，随后十位为北京时间的年月日时分。例如 `0952612271535` 表示第 95 版于 2026 年 12 月 27 日 15 时 35 分打包。普通发行包不显示。

在原野放松副手，五指虚握，虎口留空。保持约 0.24 秒，当前位置就是零点。前推前进，后拉后退。往左带就向左看，往右带就向右看，斜推时能边走边转。横向停住后不会一直旋转。锁定野猪时横移绕行，举盾时保留横移。松开手指即可停步，下次虚握重新记中。默认左手移动，右手挥剑或施法，切换惯用手后镜像。

点手边小水晶打开菜单。战斗中手册留在你放的位置。「设置」提供灵敏度滑条和「重设操作柄」。指尖、眼动捏合、射线及手柄都可使用。遇到「已到边界」，拖标题或横条移动提示，点「脱离假死」重新定位。游戏只在当前位置过于贴边时校验附近可走的落点，保留角色、物品和战斗状态。

见[空间界面与五指操作柄](Docs/空间界面与手腕摇杆.md)、[微动效取舍](Docs/界面/微动效取舍.md)和[武器与双手](Docs/武器传感.md)。首次体验先做原地回中和松手，再试一边侧移一边举盾。

- 版本和实机验证状态见[复验手册](../../docs/wiki/复验手册.md)。切换分支或更新后，不能只凭构建成功判断游戏已运行。
- [UE 预告与原野实拍](Docs/游戏与出片.md) 给出 1080p 的录制和剪辑方式。[十法术对照](Docs/十法术迁移对照.md) 标明现行施法路径与早先记录的差异。
- 本机回归用 `zsh Validation/check_vr.zsh`、`zsh Validation/check_avatar.zsh`，签名和资源用 `zsh Apple/VisionPro/verify.zsh /完整路径/Aincrad.app`。旁边须有同一次构建的 dSYM。出片脚本和导出工具均保留在本目录。
- 以下路线与 Metal 取景记录用于复核早期版本。当前影片的主渲染来自 UE。只有首层和二层入口做过连续巡行。

## 玩法与参考

- [从入场到第一场战斗](Docs/游戏与出片.md#从入场到第一场战斗) · [手形模型训练与复验](Training/README.md) · [野猪实拍原稿](Design/Animals/SusScrofa/README.md)。
- 真实动物先核对体型、肌肉走向、落蹄和重心，再用转台、侧向移步、变速和受击录像盲审。幻想生物先留设计原稿，独立盲审达到约 90 分再进入模型阶段。
- [第一层声音核查、分轨与验收](Docs/声音/README.md) 收录常规与 Vision Pro Legacy 路由、UE 离线试听、资产清单和实施顺序。音效先听 [Botanica v4 音效库](Docs/Botanica-v4-音效使用说明.md)，按动作裁剪、变调或分层。[战斗换音](Docs/声音/06-战斗换音.md)已移除旧的格挡铃音、起手提示与合成打击。破风沿用原样本。
- 原创音乐与缺失音效可在研发阶段试用 GPT Sound、程序编曲与已有 ElevenLabs 流程。使用前核对授权、额度与使用权，归档提示、版本、分轨和事件映射。凭据留在本机钥匙串，游戏离线播放。免费 Houdini Apprentice 仅用于许可范围内的非商业研究，单独标记来源和输出。

## 外壳与实走范围

- 一百层共用一组几何数据。底盘直径 10 km，楼板间净高 100 m，暂用板厚 8.6 m。F01 起始之城、湖区、北端迷宫和 F02 入口局部有步行核查。更高处只有外观与楼板。实测范围和推定值见[空间与交互验收](../../docs/浮游城/空间与交互验收.md)。
- 桌面默认在南城柱廊下，方向键或鼠标转头，WASD 行走。北塔的六百级楼梯穿过二层真实开口。路线检查使用输入、实体碰撞和独立的三角网格复核。
- 在 `Unreal/Aincrad` 下运行 `zsh check.zsh` 检查引擎与插件。安装完整后用 `zsh check.zsh editor` 构建 Mac 编辑器模块，再运行 `zsh Apple/VisionPro/regions.zsh` 生成首层分区。用 UE 5.9 打开 `Aincrad.uproject`，从 Entry 的运行时 GameMode 开始。头显实际输入和设备性能另作验收。

## 复验和离线取景

```sh
zsh Validation/run.zsh check
zsh Validation/run.zsh all
AINCRAD_ART=1 zsh Validation/run.zsh stills
```

需要 Xcode、macOS Metal 和 FFmpeg。每条命令可在最后另传产物目录，默认写入被忽略的 `LocalProof`。白模和上色复拍请用不同目录。所有帧由共享 C++ 空间和输入记录取样，取景工具没有第二份战斗或移动逻辑。一次步行的逐帧记录包含时间、脚底、朝向、眼高、前进及横移轴。路线 `full` 保存 10 Hz 数据，影片每 24 行取一帧并以 30 fps 播放，相当于 72 倍。

进场取景使用 `Validation/run.zsh check` 的轨迹。在已完成 `all` 的目录中执行以下命令。音频生成需要 Python、NumPy 和 SciPy。

```sh
set -o pipefail
AINCRAD_ART=1 LocalProof/bin/proof 3840 2160 6144 36 welcome LocalProof/trace/welcome.csv | ffmpeg -y -f rawvideo -pixel_format rgba -video_size 3840x2160 -framerate 30 -i pipe:0 -vf 'scale=1920:1080:flags=lanczos:out_color_matrix=bt709,format=yuv420p' -color_primaries bt709 -color_trc bt709 -colorspace bt709 -c:v libx264 -crf 15 -preset fast LocalProof/view.mp4
python3.13 Validation/sound.py LocalProof/clock.wav --cue welcome --trace LocalProof/trace/welcome.csv --stems
ffmpeg -y -i LocalProof/view.mp4 -i LocalProof/clock.wav -map 0:v -map 1:a -c:v copy -c:a aac -b:a 256k -movflags +faststart LocalProof/entry.mp4
```

## 来源

场景、接触网格、镜头和配乐独立制作。[Poly Haven](https://polyhaven.com/license) 的八组 CC0 表面及其校验值见 `Art/Surfaces/sources.json`。[WhisperingEarth 的鸟鸣](https://freesound.org/people/WhisperingEarth/sounds/798842/)和 [Kenney 的脚步](https://cc0-sounds.exi.software/collection/kenney_impactsounds/)按 CC0 使用，来源见 `Art/Field/sources.json`。考据视频、原声和外部作品图没有进入本工程。
