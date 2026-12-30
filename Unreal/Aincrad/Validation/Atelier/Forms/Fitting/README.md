# 角色剪裁、护具与动作复验

工程内入口为 `Validation/Atelier/Forms/Fitting/run.zsh`，从 `Unreal/Aincrad` 运行。每次复拍在项目的 `LocalProof/Atelier/Forms/Fitting/Run-*` 新建目录，保留既有试片。用 `FIT_OUTPUT` 可指定另一个独立目录。C++ 负责解算、蒙皮和几何，Metal 负责取景，FFmpeg 负责视频编码。

| 命令 | 操作 |
|---|---|
| `zsh Validation/Atelier/Forms/Fitting/run.zsh boards` | 用相同视角检查便装、绗缝软甲、分片硬甲和抬臂、深蹲姿势 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh cut` | 对照两具人台的原版与短摆版，导出实际裁片 SVG |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh cut Kirito "$PWD/Validation/Atelier/Forms/Fitting/cuts/Kirito-scout.cut"` | 对指定角色和指定版型改裁，第三个参数给绝对路径 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh models` | 从本地动作包导出六件分层静态 GLB 并用 cgltf 独立回读 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh cloth` | 记录布料约束、位移、耗时和关节角度 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh film` | 生成双人衣装与关节限位试片 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh cook` | 将两人的 61 项动作分别烘焙成 ACM2，逐帧和制作姿态比对 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh audit` | 校验握柄、落脚、支撑窗口、背包和靴底 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh sheets` | 输出双人同相位连拍。翻滚副机位独立去除发型遮挡，主机位保留发型 |
| `zsh Validation/Atelier/Forms/Fitting/run.zsh actions` | 从动作包制作双人审片。正式交付另按逐项审查记录验收 |

## 本机输入与迁移

- 工作目录的模型和参考动作是本机制作材料。使用获授权的两人 GLB 放到 `LocalProof/Atelier/Forms/Fitting/glb/Kirito.glb`、`Asuna.glb`。仅重建本机素体时用 `bodies` 从同级历史批次 Mia 的锁定文件创建新副本。身体修形保留头、发、骨架和表情的原始数据块。
- `clips/Source.acm` 是本机七条 60 Hz 来源动作的离线输入，`source` 从下载目录读取已获授权的 FBX。文件名见脚本，`FIT_ORIGINALS` 可改源目录。使用随 UE 5.9 安装的 FBX SDK，不把它引入游戏模块。翻滚参考来自 `Art/People/Motion.bin`。
- `cook` 输出 `Kirito-61.acm` 和 `Asuna-61.acm`。回读验证后将新批次放到上述 Fitting 目录的 clips 下，保留前一版。导出成品模型与双人动作播放只读打包数据，不再解析源 FBX。单独运行 `audit` 时，额外的靴底检查会从原始动作重新求解。
- Mac 需要 Apple Silicon、Xcode、Metal、已安装的 UE 5.9 与 FFmpeg。仅重做模型使用 NumPy。引擎目录默认为 `/Users/Shared/Epic Games/UE_5.9`，可设置 `UE_ROOT`。
- 本机授权来源、缓存、成片及个人签名设置不入 Git。头身基准和源动作也不属于通用游戏包。运行时保留原有角色数据与手部追踪，试装镜头与头显镜头分别验收。

## 第一人称双手

从 UE 工程目录执行下列命令。输入目录中保留各自的 `Kirito.glb` 和 `Asuna.glb`。先在独立复验目录中放入待匹配的 `Traveler0.bin` 和 `Traveler1.bin`，脚本会检查每一侧腕骨的位置。完整 GLB 留在制作区。

```sh
python3 Validation/Atelier/Forms/Fitting/pack_hands.py "$FITTED_GLB_DIR" "$HAND_PROOF_DIR"
```

每位角色输出 Left 和 Right 两份数据。使用原始掌面、指尖、骨段法线及蒙皮，保留腕后 52 毫米以内可被袖口覆盖的连接。游戏实际读取 `Art/People/Traveler0Left.bin` 至 `Traveler1Right.bin`。打包后核对四份二进制与资源清单。详见[手部规范](../../../../Docs/角色规范/03-骨骼动作规范.md) 和 [输入测试](../../../../Tests/HandFrame.cpp)。

## 修改与测试

先改 cuts 下的参数副本，检查缝合边、摆长和袖宽。版型和解算在 `Source/Aincrad/Wear`，紧凑读取在 `Source/Aincrad/Animation`。衣物几何在 `Tailor.h`，分层护甲在 `Armour.h`，保护和限位参数在 `Protection.h`。不要把美术试片的帧率当作设备帧率。详见[服装和护甲规范](../../../../Docs/裁衣与护甲.md)。


## 第一层居民试身

在 `Unreal/Aincrad` 执行。角色在同一地面做各自的职业动作，按 A01 至 A04、K01 至 K04 排列，每人六秒。影片使用游戏 C++ 网格与默认动态发束，在 Mac Metal 工作室中渲染，无音轨。头显舒适度与 UE 场景的实际材质需分别复验。

```zsh
zsh Validation/Atelier/Forms/Fitting/plates.zsh residents full
zsh Validation/Atelier/Forms/Fitting/plates.zsh residents neck 7c7c21b
zsh Validation/Atelier/Forms/Fitting/plates.zsh residents tailoring 9151b27
zsh Validation/Atelier/Forms/Fitting/plates.zsh residents hands 62868a7
zsh Validation/Atelier/Forms/Fitting/plates.zsh residents wind 62868a7
```

最后一项是可选的本地基线提交。给出时，在本批次的独立目录编译该版本与当前源码。两边读取同一套当前 AFH4、动作、手部和机位，可对照剪裁、握持、动态和衣料着色。人物、道具和机位都以米为单位。基线须与当前资产接口兼容。省略时只输出当前版本。文件在命令末尾打印的 `LocalProof/Atelier/Field-*/Residents-*.mp4`。脚本检查完整解码和 1,440 帧。

`Townsfolk --fittings` 检查衣片在真实网格上共用同一圈袖窿索引、缝线两侧面朝向和袖山吃势。另有八组变化肩宽和纸样的试穿。`Townsfolk --levels` 复查完整动作的远近轮廓。两项复验需用本轮编译的 `Townsfolk`，并从 UE 工程目录运行。

### 握持和活动衣片

在第一层绕到居民正前方和手侧，看制陶师的手掌托住壶底、药师的手指环住瓶颈、铁匠的锤头落在工件上、卫队长的双手露在胸甲外、乐师从下方托住琴颈。退远再走近。受击或搬运时看双手能否自然离开工作道具，回到原位后重新握持。信使受击护住信，和普通递信分开看。

手片用同一只手的骨骼和蒙皮，远景只合并沿网格相邻的点。手指先适应器物，掌面再检查接触。琴颈的正面按琴弦高度算，背面按指板算。拨弦手的衣袖碰到琴沿后向外折回。录像中的手部机位会依次跟两手中点或递物手，左右画面分别跟各自的动作。

`wind` 固定机位，保留原动作。每个六秒片段约 0.9 秒起风，3.36 秒开始停风。沿袖山、腰节和后领向下看，检查放开后的余摆。刺绣和折边读同一块布的位移。胸甲、扣件和武器保留独立硬表面。

在工程根目录 `Unreal/Aincrad`，以下命令使用 `Validation/check_vr.zsh` 编译的本轮测试程序。若设置了 `SAO_TEST_DIR`，将路径换成对应目录。

```zsh
LocalProof/VisionTests/Townsfolk --panels
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --disable-autoexec \
  --python-exit-code 1 --python Tests/ResidentContacts.py -- LocalProof/VisionTests/Townsfolk 116
```

第一项对照每块裁片的 NeDO 接受记录与实际可见顶点，复测同一时刻重复读、时间回退和长间隔重置。第二项把衣片、左手、右手和道具的三角面逐帧送入 Blender 的包围体层次结构（BVH），检查运动中的面相交。每位居民每档采样 116 次，依次覆盖待机和说话，叠加风和雨。支撑手最近的已引用顶点到道具表面的间隙，近景上限 4 毫米，远景上限 5 毫米。空手打印 0。双手逐面检查相交。手与衣物相交时，计算两片三角面交段相对腕横纹的有向距离。袖口可以接入腕后，越过腕面 0.1 毫米就记为失败。结果只覆盖采样时刻，不能代替观察角色能否拿稳、手势是否自然和动作之间是否滑移。

### 固定姿势的受风对照

在 `Unreal/Aincrad` 执行 `zsh Validation/Atelier/Forms/Fitting/plates.zsh response`。默认输出八段、每段六秒的 1080p 无声对照。左边没有阵风，右边在 0.8 秒开始加风，达到 4.1 米每秒后保持，3.15 秒开始停风，3.44 秒起看余摆。机位锁定，骨骼姿势相同，两侧保留独立的求解历史。

| 片内起点 | 看哪里 |
|---|---|
| 0 秒 | 药师的垂袖及随袖转向的绣边 |
| 6 秒 | 卫队长披风下缘相对腿甲的位移 |
| 12 秒 | 信使的发尾、扎带和披肩 |
| 18 秒 | 第一位主角额发的细小偏移 |
| 24 秒 | 第二位主角长发与后腰的间隔 |
| 30 秒 | 野猪耳后与背脊的鬃毛 |
| 36 秒 | 巡行者下颌的须束 |
| 42 秒 | 经幡的悬挂端与自由端 |

这是游戏网格在 Mac 模型工作室的复验。光照、摄影机和强制阵风只用于此片。第一层真实环境、头显双眼和帧耗要分别检查。工作室与 UE 居民材质共用 [面料着色函数](../../../../Editor/People/Weave.ush)。`Townsfolk --finishes` 检查两档可见裁片是否携带正确通道，以及去色试身是否保留原有形体。`TravelerLocks`、`AFQuadruped`、`GiantBatches` 分别检查双主角、野猪和巨物，包含停风、重复读取或姿势恢复对照。
