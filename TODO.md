# superAgentOnline 迁移 TODO

正式仓库为 [dragon717/superAgentOnline](https://github.com/dragon717/superAgentOnline)，默认分支为 `codex/aincrad-ue59-vision-pro`。旧的 SAO 仓库保留作历史对照。

**按源码优先交付。** [尺度 GM](Unreal/Aincrad/ScaleGM/)和[角色编辑器](Unreal/Aincrad/打开角色编辑器.command)使用同一套试衣数据。

## 待办优先级 1 · 奇点法术动画与动效

- [ ] **先让 UE 的第 6 号法术「奇点」达到 Godot 的演出效果。** 从手上成形、场中吸入到松手爆发，要能读出力的方向和蓄积过程。玩法已有引力和抛射，先分开核对画面、道具运动和音效时刻。
- [ ] **起手。** 固定法杖、目标和相机，短按、长按各看一次。黑核在约 0.6 秒内展开，亮环贴住核边，符文沿环逐步写出，约 1.3 秒写完。
- [ ] **持续吸入。** 对照黑核边缘约 1.07 倍半径的光环、倾斜吸积盘、内快外慢的旋流和背景弯折。把墙线放在黑洞后方，横移和侧看时检查透镜中心、近侧遮挡和远侧盘面。让粒子和真实碎块指向同一个中心。
- [ ] **松手塌缩。** 以松手为零点，对照 0、0.25、0.55 秒。先向内收紧，再向外释放。核、盘和透镜同时收束，检查碎块弹射是否过早。
- [ ] **爆发。** 核对首次亮闪、粒子喷出、符文和声音的先后。Godot 参考为 420 个火花、34 枚符文和一次中心闪光。以画面密度与运动轨迹为准。
- [ ] **余波。** 冲击环向外扩散并在约 1.1 秒内消退。检查接续施法、取消、时停、时溯、换区和失去追踪后无残影、无重复爆发。
- [ ] **验收。** 用相同距离、持咒时长和角色视角复看 Godot 与 UE 的完整动作。分别记录桌面近远景和头显双眼的投影中心、遮挡、帧时间。通过现有游戏操作验证，临时对照不新增启动器。

**Godot 对照**　[法术编号](scripts/gameplay/arts.gd) · [杖端与手势](scripts/gameplay/spell_form.gd) · [黑核与环](scripts/gameplay/small_magic_forms.gd) · [引力透镜](shaders/small_magic/horizon.gdshader) · [吸积盘](shaders/small_magic/accretion.gdshader) · [收缩时序](scripts/gameplay/effects.gd) · [爆发粒子](scripts/gameplay/spell_emission.gd)

**UE 现状**　[交互与受力](Unreal/Aincrad/Source/Aincrad/Play/Arts.cpp) · [施法和收尾事件](Unreal/Aincrad/Source/Aincrad/Play/LegacySpell.h) · [实际调用的吸积盘绘制](Unreal/Aincrad/Source/Aincrad/Play/Aether.h) · [双眼投影](Unreal/Aincrad/Source/Aincrad/Vision/Optics.inl) · [场景采样](Unreal/Aincrad/Shaders/Private/SpatialLens.usf) · [十法术对照](Unreal/Aincrad/Docs/十法术迁移对照.md)

## 后续 · 分批迁移 Godot 表现

- [ ] 按法术与交互逐项列出现有差异。沿用实际输入、命中、受力和时间状态，一项通过再迁下一项。
- [x] 新仓库只保留 UE 主线分支。本地保留 `godot-sao`、制作原稿和现有 Godot 对照源码。两份旧场景原稿不在本次上传清单中。


## 发布清单

- [x] 源码、八人 C++ 参数、游戏和工具界面、音效与植被小资源。新仓库默认分支是 `codex/aincrad-ue59-vision-pro`。
- [x] 新版本不跟踪居民 GLB、人像、衣物绑定、游戏头部包或本地数据库。默认从[结构化配方](Unreal/Aincrad/Source/Aincrad/Play/AF/ResidentCards.inl)重建，工作目录是项目内的 ScaleGM 与 Art/People。
- [x] 删除纯验收截图。保留制作原型、光影课和实验资料的本地原件。
- [ ] 巨物后续先验证程序化公式。现有巡行者与守滩兽网格只在制作机保留。未安装时尺度 GM 隐藏巨物分组。
- [ ] 暂缓三份地形贴图更新。T_Relief 19.5 MiB、T_Stone 15.5 MiB、T_Surface 14.1 MiB 分别对应法线、颜色和表面通道。新仓库沿用上次已提交的版本。
- [ ] 对照同一设备的冷构建、热加载与失效回退时间。完整读取加校验更快时优先读，重建更快则现场生成。居民整批重建按分钟计，制作机已验证热读取约 0.3 秒。后续按角色拆分，使单一参数改动只刷新相关居民。

## 复建和续传

1. 在 Unreal/Aincrad 下运行 `python3.13 -B Plugins/AetherForge/Tools/Residents/cache.py`。第一次构建生成当前八人的资源，再运行一次核对热加载。详见[尺度 GM](Unreal/Aincrad/ScaleGM/README.md)。
2. 发布前在项目根目录执行 `git fetch origin`、`git remote get-url --push origin` 和 `git diff --stat origin/codex/aincrad-ue59-vision-pro HEAD`，只选择已获准的路径。不得把本地保留分支、数据库、生成物或临时工作区整体上传。
3. 暂缓项仍在本机时，先从远端主线创建独立工作树，用 `git restore --source=本地提交号 -- 已批准路径` 取文件。在该工作树中按模块提交，再用 `git push origin HEAD:refs/heads/codex/aincrad-ue59-vision-pro` 快进。每批成功后执行 `git ls-remote --symref origin HEAD` 核对。中断后从最后一个确认的提交继续，禁止强推和镜像推送。
