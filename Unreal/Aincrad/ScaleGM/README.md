# 尺度 GM

在项目中双击[打开尺度 GM](../打开尺度GM.command)。启动器编译本机布料求解器，默认打开 [米制标尺](http://127.0.0.1:46183/)。如默认端口被占用，以终端打印的地址为准。

| 入口 | 可以看什么 |
| --- | --- |
| [两位主角](http://127.0.0.1:46183/?group=hero&look=material) | 对照 P01、P02 的布衣、头发和原骨架 |
| [北门野猪](http://127.0.0.1:46183/?group=wildlife&view=iso) | 对照 M01 实际肩高、眼眶与鼻盘，切换正面或侧面核对[原始三视图](../Design/Characters/AF/ThreeViews/M01.png) |
| [类人蜥蜴](http://127.0.0.1:46183/?group=monster&view=side&look=material) | 点「行走」检查落脚、尾链和 NeDO 衣片，点「暂停」看当前姿态，再点「回到量体」恢复测量 |
| [两只巨物](http://127.0.0.1:46183/?group=giant) | 对照 G01 与 G02 的肩高和完整轮廓 |
| [八位居民](http://127.0.0.1:46183/?group=npc) | 同一平面上的赤足 T 姿，选中人物后可调五官、发型与服装 |
| [卫队长](http://127.0.0.1:46186/residents/?id=K03&part=brow&hair=off) | 先打开[角色编辑器](../打开角色编辑器.command)，拖动眉峰，检查眉丝与眉底是否同步 |
| [渲染实验](http://127.0.0.1:46183/?lab=3) | 比较 100 个图形技术示例，见[实验说明](../Docs/渲染实验.md) |
| [光影课](http://127.0.0.1:46183/study/) | 固定视角，对比光照、材质和接触阴影 |

## 生成与缓存

[居民卡](../Source/Aincrad/Play/AF/ResidentCards.inl)与[结构定义](../Source/Aincrad/Play/AF/ResidentCards.h)保存体尺、五官、发型、职业、配色和面部轮廓。游戏和编辑器使用相同的 AF 数据。版本库保存参数和生成算法。居民精模、远景、面部网格、发束、试衣绑定与游戏头部包都由本机生成。

首次启动角色工具或执行 `zsh check.zsh editor` 时，[缓存模块](../Plugins/AetherForge/Tools/Residents/cache.py)会从参数重建八人。冷构建使用 Python 3.13、NumPy、SciPy、Numba 和 Clang。最多三位同时生成，之后并行校验 51 份产物的完整摘要。只改一张卡时，重算对应居民并按原顺序装配游戏头部包。体尺变动时需先复核 ResidentDimensions.h。数据保存在项目目录，缓存不随 Git 推送。

[尺度房间生成器](../Plugins/AetherForge/Tools/ScaleRoom/roster.py)分组验证主角和类人蜥蜴。默认量体使用赤足 T 形站姿，行走时把髋部的前进量留在原地，保留侧移和垂直起伏。运动中关闭静态头顶标线，面板上的量体身高仍取自原模型。换组、重载或复位后重新使用量体姿态。野猪在自然站姿测肩高，头部位置取自[同一份 AF 配方](../Source/Aincrad/Play/AF/BoarCard.h)。原野里的成形和跑动见 [AF 创生](../Docs/角色规范/14-AF创生.md)。

独立运行数据可用 AINCRAD_SCALE_ROOT 指定。[制作与复验](../Validation/Atelier/Residents/Clay/ScaleGM/README.md)列出更多细节。


在 UE 工程根目录运行 `python3.13 -B Tests/ResidentCache.py` 可在独立临时副本里检查冷构建、热校验、信使眉峰单改、并发修复与加载。复验用完整 `build.py --publish` 路径作为独立对照，包含彩色 GLB、控制台模块和衣物测试，因此需要 wasm-ld。相同配方的 51 份游戏与 GM 产物必须逐字节一致。相同长度、原修改时间不变的内容损坏，也要检出并恢复。
