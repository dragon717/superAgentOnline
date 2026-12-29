# 06　AetherForge 人物与怪物程序化建模

2026-12-28　木鸟确认　·　[角色规范目录](README.md)　·　[代码与示例](../../Plugins/AetherForge/README.md)

**当前仅人物和怪物可使用 AetherForge。先做好人物。** 这条规则约束 AetherForge 的建模和配套材质。八位居民已接入 AF。场景、建筑及其他类别沿用各自的生成器和资产流程。

**2026-12-29**　木鸟指定[引路女神](../女神像与活点地图.md)采用 AF 人形配方，羽翼为独立可开合部件。仅限该人形雕像及其附属层。

## 制作人员先判断资产归属

| 归属 | 允许范围 | 举例 |
|---|---|---|
| 人物 Character | 玩家人物、NPC 及其附属层 | 信使 A02 的颅面、眼睑、眉睫、发束、红绸、金燕、服装和衣扣 |
| 怪物 Monster | 已归类为怪物的个体及附属层 | 该怪物的皮肤、角、骨板、鳞片、鬃毛和装甲 |
| 其余或未分类 | 入口拒绝 | 地形、建筑、路面、树木、场景道具、独立通用材质、未标注的模型 |

野生动物和巨物是尺度 GM 内的展示分组。只有明确归为怪物的资产才使用 Monster 配方。分组、体型和文件名均不能自动授权。饰品、头发及装甲在所属人物或怪物内生成。独立上架的通用物件不沿用原角色的类别。

## 可以直接用于沟通的术语

| 你要说的事 | 制作术语 | 在信使上的用法 |
|---|---|---|
| 用规则写出模型 | 程序化建模 Procedural Modeling | C++ 描述截面、曲线和连接方式，再求出顶点和三角面。程序化角色建模和程序化生物建模分别称为 Procedural Character Modeling 和 Procedural Creature Modeling。 |
| 用数值改形状 | 参数化建模 Parametric Modeling | 固定颅面，只改变马尾长度，能重复观察这一项的影响。 |
| 哪些模型能走这条流程 | 资产分类 Asset Taxonomy 和白名单 Allowlist | 核心只接收 Character、Monster 两类。未知值默认拒绝，目标与配方必须同类。 |
| 三视原稿 | 角色转面设定图 Character Turnaround 或 Model Sheet | A02 原型给的是正面、右斜面、右侧面。验收额外拍后脑和线框。 |
| 没有发型干扰的头 | 无发中性头 Neutral Head / Bald Base Mesh | 固定头长、眼线、鼻底、闭口线、颏底与耳根。颅顶遮挡部分来自无发推定参考。 |
| 给角色梳发、剪发 | 毛发梳理 Grooming 和引导曲线 Guide Curves | 用主发束定剪影，次级发束拆节奏，碎发补发际线。毛发动力学 Hair Dynamics 另验惯性、碰撞和回落。 |
| 让角色可重复生成 | 配方 Recipe 和随机种子 Seed | 配方记录结构与参数，种子决定受控变化。改发长时保持同一个种子。 |
| 改一处算一处 | 增量求值 Incremental Evaluation | 发长变更只重建受影响的分件。用全量重建的网格摘要复验。 |
| 只看轮廓和形体 | 灰模 Clay Render 和剪影 Silhouette | 关颜色、饰物与发饰，正交观察颧弓、下颌、鼻唇和后脑。 |
| 查网格能不能用 | 流形拓扑 Manifold Topology | 各闭合分件的边有两张方向相反的邻面。另查孤点、蝴蝶点、退化三角形与可见穿插。 |

PCG 是 Procedural Content Generation，中文常称程序化内容生成。含义涵盖许多内容类型。本项目只把其中的人物和怪物制作交给 AetherForge。

## 现行验收

居民先看[无发参考](../../Design/Residents/FirstFloor/HeadStudies/Bare/A02.png)，再看[带发原型](../../Design/Residents/FirstFloor/HeadStudies/Hair/A02.png)。[在线对照](http://127.0.0.1:46186/residents/?id=A02&part=jaw&compare=1&hair=off)左边用 AF 当前网格，右边用同方向原画。原画只有正面、斜面和侧面三个角度，旋转时切换至最近一张。发际线后方等原画未显示的结构保留推定标识。

需三排审查时，上排放原型，中排放 AF 精模，下排放游戏运行网格。独立记录姿势、机位、光源与 LOD，明确美术推定和实测的区别。八人已共用 AF，同一源生成的运行网格只能验证适配，不作为一份独立手工基准计分。参见[居民验收](11-八位居民程序化建模与盲审.md)、[五官图谱](12-AF面部精调与术语.md)和游戏实拍。

## 生成入口

[AssetScope.h](../../Plugins/AetherForge/CoreLib/include/af/AssetScope.h) 定义两个有效类别。C 接口创建上下文时必须提供类别。几何和材质配方含类别字节，读取时检查版本、长度、完整性和类别。未知或跨类的请求在应用前拒绝。旧版无类别配方需用已归类的源配方重新生成。规则回归见 [ScopeTests.cpp](../../Plugins/AetherForge/Tests/ScopeTests.cpp)。这条规则用于管线治理，不能自动识别伪装成角色的任意几何内容。
