# 居民 GM 制作与复验

[玩家与网页操作](../../../../../Docs/角色规范/05-居民表情与毛发.md)　·　[居民操作与复测](../../../../../Docs/GM面板复验.md)　·　[网页人像](http://127.0.0.1:46183/?group=npc&id=A02&portrait=1&hair=1)

## 体尺与妆面

尺度房间保留两组分段控件。第一组选择素体或完整着装。第二组选择灰模、材质或布料仿真。启动仿真后穿上完整服装。切回素体或切换居民会卸掉当前的试穿形变。人像工作台的妆容与毛发按人保存到本次会话，点击素颜可只撤掉叠妆。清透预设可通过 [A02](http://127.0.0.1:46183/?group=npc&id=A02&portrait=1&lookPreset=natural) 或 [K01](http://127.0.0.1:46183/?group=npc&id=K01&portrait=1&lookPreset=natural) 试用。

[角色编辑器](../../../../../打开角色编辑器.command)用于 C++ 素体与原始资产的同机位对照。配方、批量导出、六个妆区和感知映射见[制作说明](../../../../../Docs/角色规范/07-参数化角色与感知.md)。安装器统一装配七个网页文件，在原安装命令后追加 `--check` 可只校验部署结果。

## 脸型和渲染

点「人像工作台 → AF 塑形」查看五区 50 项。普通人像和发束对照继续使用表情和毛发通道。在网页中使用「交换脸型」，在桌面 F9 中使用「复制 / 粘贴」。三个入口共享相同居民编号、参数名和范围。详见[精调与术语](../../../../../Docs/角色规范/12-AF面部精调与术语.md)。

[渲染实验](http://127.0.0.1:46183/?lab=3)载入独立 Wasm 内存。实验用的灯光、投影、曝光、风场与动作不写入当前世界。单帧链接附带实验编号、参数、帧号和对照状态。参见[运行与验证](../../../../../Docs/渲染实验.md)。

## 数据来源与边界

玩家端通过 `Art/People/ResidentHeads.bin` 读入八份头部、眉眼、头发、发带和两档游戏网格。表情参数、位移、灯光和发束计算分别在 [ResidentControls.h](../../../../../Source/Aincrad/Play/ResidentControls.h) 与 [ResidentStrands.h](../../../../../Source/Aincrad/Play/ResidentStrands.h)。[ResidentDesk.cpp](ResidentDesk.cpp) 编译同一套 C++ 为 WebAssembly，随人像模块加载。共用设置范围以 [SpatialSettings.h](../../../../../Source/Aincrad/Play/SpatialSettings.h) 为准。

尺度 GM 使用项目 [ScaleGM](../../../../../ScaleGM/) 下的 `residents/<ID>.glb`、`<ID>.overview.glb` 与 `<ID>.face`。前两份供精模和远景使用，第三份保存顶点颜色、眼睑缝合位移、发流切线和引导曲线。海拔与轮廓只在基准姿势复尺。毛发形变、表情、衣料试穿均按当前角色装入，退出时释放临时缓冲。游戏与网页各自保存环境偏好。居民造型按角色保存在当前会话里。

## 发束单项试验

在尺度视图用 `?group=npc&id=A02&focus=1&trial=1&view=rear` 试风。用 `?group=npc&id=A02&portrait=1&ab=length&a=80&b=125&view=rear&wind=80&frame=42` 在同一时间比较两侧。可选的 ab 值为 `length`、`root`、`volume`、`flare`、`hold`、`stiffness`、`damping`、`gravity` 和 `wind`。范围从 C++ 表读取。frame 为 0 至 192 的 60 Hz 步数，省略 frame 并设置 `gust=1` 可自动播放。链接传入的是试验参数，精模与导向曲线仍由本地 GM 提供。

[对照面板](portrait_compare.js)只选择一个通道。[ResidentDesk.cpp](ResidentDesk.cpp)按本人的控制状态构造临时参数，维护两份独立的速度与位置。着色器复用同一份网格，按视口分别绘制当前发束与阴影。[check_experiments.cjs](check_experiments.cjs)读取八人现用数据，与分开运行的单人解算对齐。下方 check_parity 命令同时写出 `ab.json` 和 `hair_metrics.json`。

## 本机复验

[项目入口](../../../../../打开尺度GM.command)默认读取同级 ScaleGM 目录。修改原型与体尺后，成套更新居民网格、人像和服装绑定。只替换其中一项会使试衣顶点索引失效。

以下命令从 `Unreal/Aincrad` 运行。制作机使用 Python 3.13、NumPy、SciPy、Numba、Clang、wasm-ld、Node 和 UE 5.9。网页服务由[本机启动器](../../../../../打开尺度GM.command)提供。

```zsh
clay="$PWD/Validation/Atelier/Residents/Clay"
gm="$PWD/ScaleGM"
mkdir -p "$PWD/LocalProof"
out="$(mktemp -d "$PWD/LocalProof/ResidentGM.XXXXXX")"
zsh "$clay/ScaleGM/check_parity.zsh" "$out" "$gm"
python3.13 -B "$clay/scale_audit.py" "$gm" --out "$out/verified.json"
python3.13 -B "$clay/ScaleGM/body_measures.py" "$gm" --check
python3.13 -B Editor/FieldLight/sync_controls.py "$gm/world-light.js" --check
"${UE_ENGINE_DIR:-/Users/Shared/Epic Games/UE_5.9/Engine}/Binaries/Mac/UnrealEditor" \
  "$PWD/Aincrad.uproject" /Engine/Maps/Entry -game -FieldProof -FieldRun=gmpeople \
  -NoSplash -NoLiveCoding -NoAnalytics -windowed -ResX=1440 -ResY=810
```

最后一项运行 Mac Development 的 `gmpeople`，依次来到八位居民原本的场景位置，全程关闭 GM。终端应有 8 条 `RESIDENT_WORLD`，每条为 `gm=0 ok=1`，最后一条为 `FIELD_DONE mode=gmpeople ok=1`。原始截图在 `Saved/QA/World/resident-00.png` 到 `resident-07.png`。常规试玩直接进入第一层。

## 发布同一份 AF 数据

1. 从[八人角色卡](../../../../../Source/Aincrad/Play/AF/ResidentCards.inl)生成新批次。完整命令见[八人复建](../../../../../Docs/角色规范/11-八位居民程序化建模与盲审.md)。
2. 一同验证 AF 目录里的居民 GLB、人像 .face、试衣 .map、.rig、绑定元数据与求解器。人像文件含 AF 构造坐标、眼睑闭合位移、毛流、子束索引、眉根颜色和眉弓支撑图。只替换网格会让绑定顶点顺序失效。
3. 游戏使用同批的 ResidentHeads.bin 和 ResidentDimensions.h。变动眉睫、头面或服装后重建相应缓存，实测游戏的眼位、颈圈和近远距离切换。原画与离线证据不进入游戏包。
4. 网页资源由 [enable_portrait.py](enable_portrait.py)组装。`compile_controls.zsh` 同时生成 ResidentDesk.wasm 和 RenderLab.wasm。[服务](server.py)启动时读取两个模块与界面源码，在内存中组装网页。试衣求解器由启动器在本机编译。下面第一条 Python 命令只核对部署。去掉 --check 会更新指定目录里的两个模块，重启服务后生效。

```zsh
zsh "$clay/ScaleGM/compile_controls.zsh" "$out"
python3.13 -B "$clay/ScaleGM/enable_portrait.py" "$gm" "$out" --check
python3.13 -B "$clay/ScaleGM/enable_portrait.py" --standalone "$out" "$out/AF-100.html"
```
