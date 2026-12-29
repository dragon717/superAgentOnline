# 第一层声音复跑

[结果与边界](../../Docs/声音/README.md) · [测试清单](../../Docs/声音/04-实施与验收.md)

从 `Unreal/Aincrad` 运行。验证套件只在新建的 `LocalProof/AudioAudit.XXXXXX` 输出，终端首尾打印实际目录。保留当前工作区、源库、签名包和旧结果。需要本机现有 UE 5.9、Xcode、Python 3.13 + NumPy/SciPy、FFmpeg/ffprobe 和外部 Botanica v4。不下载工具、不签名、不部署，不会从正式存档读取或写入数据。

```zsh
zsh Validation/AudioAudit/run.zsh
```

默认读取项目内 Saved/StagedBuilds/VisionOS 的免签 IoStore 目录，检查包内条目。要验签时，把同批次的 Aincrad.app 路径作为参数传入。也可直接传入新烘焙的 aincrad-visionos.utoc。复验当前包时检查 package_delta.json 的两个清单都为空。设置 SAO_TEST_DIR 可更换临时输出的父目录。使用 `UE_ROOT` 指定引擎目录。沿用的 9 条音效都由项目内的 Python 配方生成。素材库按 [Botanica 说明](../../Docs/Botanica-v4-音效使用说明.md)定位。单独盘点可运行 `python3.13 -B Validation/AudioAudit/inventory.py 新空目录 "素材库根路径"`。结果目录不要用发布批次。

1. 保存提交号与工作区状态。把 `Source/Aincrad`、`Source/AincradOptics/Public` 和测试入口复制到本次目录并核对差异。末尾的 `recheck/drift.txt` 用于识别并行修改。核心游戏对象必须和头文件来自同一快照，禁止跨次复用 `.o`。
2. 用 UnrealPak 的 `-ListContainer` 读取包名、块类型和哈希。重建普通音效到独立目录，比较源件、现行导入记录与包内条目。`read_waves.py` 仅在隔离内容工程中运行，打开当前声音目录的 uasset 副本和相应衰减设置，不保存。它以 `-nosound` 查属性，后面另有开启混音器的进程。
3. 复用当前游戏 Play 与 Spatial 源，单独运行 `Tests/Play.cpp`。`dispatch.py` 从本轮 FieldPawn 抽取实际消费循环，按两种宏编译，`dispatch.cpp` 仅模拟可用指针与播放终点。换枚举、播放逻辑或包布局时，检查提取位置与断言后再建立新基线。`trace.cpp` 验按键、扫剑、野猪、格挡致死、陨落及队列压力。这里的 `AINCRAD_VISIONOS=1` 是 Mac 的纯 C++ 测试条件。
   桌面与头显的雷闪掠风、切开、奇点吸入和喷发优先使用 `Legacy_sweep`、`Legacy_ink`、`Legacy_lift`、`Legacy_collapse`。两端各测两组资源同时存在、单独缺失和全部缺失。53 个输入各跑 8 组配置，共 424 组。重复消费同一事件不得多播。普通剑挥、其他风声与爆鸣继续走原有分支。
4. `listen.py` 用实际事件、现行增益与音高制作两条单声道离线干声。它不模拟空间、总线、引擎插值或时钟，只服务早期匿名听审。`engine_probe.zsh` 在新的 RouteProbe 临时 C++ 工程搭出固定听点，使用当前波形副本，按同一时序调用 UE 的 2D 和位置播放。在 `-game -DeterministicAudio -UseFixedTimeStep -FPS=30 -nullrhi` 下从总线录制 PCM。探针不绑定正式地图、手势、麦克风或玩家存档，不进入 Aincrad 源模块。
5. `measure.py` 校验输出 48 kHz、立体声、3,276,800 帧、调用数、每帧波形名和阳性对照，导出独立试听、各窗口 RMS、活跃源与日志。0–40 秒是相同动作的两种路由，40–56 秒比较资产自带与显式空间设置，56–68 秒用于听打铁和连续钝击。录制到第 2048 测试帧，与音频缓冲边界对齐。新版本要求资产自身能表现左右与距离。`PROBE issued` 是在播放函数返回后记录的请求，`active_sources` 是每次游戏测试帧读取的混音器活跃源数。二者都不能替代最终可闻性。
6. `Design/Audio/render_legacy.py` 从配方重建 9 条沿用音效。`score.py` 直接对照 `Design/Audio/Reference` 中的三条原始 MP3、源指纹和节拍，核对七种组合。`inventory.py` 读取素材头与全段信号。`selection.py` 将试听笔记按精确哈希匹配，库版本不同时须重听。`*.csv` 留在输出目录，评审通过后才有选择地更新文档快照。
7. 正式盲测前运行 `python3.13 -B Validation/AudioAudit/assign.py LocalProof/本轮盲听新目录`。生成 12 人、36 试次的平衡顺序与盲码。每个盲码对应一个人一次完整母片。分配表和音频须由组织者分别保管，受试端只见随机码，不能把密钥表放进播放设备。没有得到用户授权时不得向任何人发送。分配成功不代表已完成测试。

**复核文件**为 `trace.csv`、`分支故障注入.csv`、`probe.log`、`play.log`、`RouteProbe/shots.csv`、`UE提交帧.csv`、`mixer.log`、`metrics.log`、`UE空间测量.csv`、`UE活跃源变化.csv`、`RouteProbe/Saved/BouncedWavFiles/Observed.wav` 及各种清单。若跨版本录音哈希变化，先对序号、样本、排程、采样率、缓冲和听点，保留失败版。完整复跑后只比较新旧输出，不要将大文件和临时工程提交到 Git。
