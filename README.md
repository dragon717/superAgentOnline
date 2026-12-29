# superAgentOnline · 艾恩葛朗特第一层

Super Agent Online is a single-player Unreal Engine 5.9 project for Mac and Apple Vision Pro. Explore Aincrad’s first floor, meet its residents, and use gestures and spells to change the world. AetherForge builds characters from shared rules and individual recipes.

[统一知识库](docs/wiki/知识库.md) · [中英文术语](docs/wiki/渲染与角色术语.md) · [开发进度与复验](TODO.md) · [项目文档](docs/wiki/README.md)

[UE 5.9 工程](Unreal/Aincrad/README.md) · [尺度 GM](Unreal/Aincrad/打开尺度GM.command) · [角色编辑器](Unreal/Aincrad/打开角色编辑器.command) · [角色与渲染实验](Unreal/Aincrad/Docs/渲染实验.md)

## 进入第一层

- **Mac**　用 Unreal Engine 5.9 打开 [Aincrad.uproject](Unreal/Aincrad/Aincrad.uproject)，运行游戏并按回车进场。首次构建与地形准备见 [UE 工程说明](Unreal/Aincrad/README.md)。
- **Vision Pro**　打开 [SAO.xcworkspace](Unreal/Aincrad/SAO.xcworkspace)，选择 SAO、Development 与自己的头显。操作和构建见[头显说明](Unreal/Aincrad/Docs/工程保留与真机.md)。
- **奇点**　北门原野面向拱廊，按 **6**，按住左键或 **F** 约三秒，再松开。横移看黑洞弯折柱线、吸入构件，松手时看收束和反向喷发。
- **雷闪**　按 **9**，对准完好侧柱或木箱，单击左键或按 **F**。一击切开，命中时世界短暂停顿，断块随后分离。对空挥一次比较。
- **头显施法**　从法术手册选术，握杖前送、回收，雷闪直接挥击。手柄、裸手和惯用手见[武器与动作](Unreal/Aincrad/Docs/武器传感.md)。可从 [动效术语](docs/wiki/渲染与角色术语.md#用奇点看懂动效分层)了解光带和命中停顿。

## 工程范围

仓库只维护 [Unreal/Aincrad](Unreal/Aincrad/)。Mac 与头显共用第一层、施法、切割和世界历史。根目录不设启动脚本。旧 Godot 原型最后一次在本主线的完整快照是 `bdb89ff`，仅供版本回查。正式工程和复验不需要安装 Godot。

[十法术迁移对照](Unreal/Aincrad/Docs/十法术迁移对照.md) · [交互与画面复拍](Unreal/Aincrad/Docs/游戏与出片.md) · [美术来源](docs/美术来源.md)

## 许可

本项目有权授权的原创代码、文档与资源采用 [MIT + NO CLAUDE（MITNC-1.0）](LICENSE)，标识为 `LicenseRef-MITNC-1.0`。第 2 条列出了排除对象和使用限制。版本原文见 [The Shop 的 v1.0](https://github.com/the-shop/mitnc/blob/v1.0/LICENSE)。

第三方代码、素材、角色、商标及相关权利由各自权利人保留。请查阅[素材来源](docs/美术来源.md)、[第三方许可目录](Unreal/Aincrad/Design/Licenses/)及各资源随附的声明，含 [Three.js](docs/wiki/vendor/three/LICENSE)、[Quaternius](Unreal/Aincrad/Design/Animation/Quaternius/LICENSE.txt) 和 [Small Magic](Unreal/Aincrad/Design/Licenses/SmallMagic-MIT.txt)。
