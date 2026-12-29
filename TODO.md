# superAgentOnline 迁移 TODO

正式仓库为 [dragon717/superAgentOnline](https://github.com/dragon717/superAgentOnline)，默认分支为 `codex/aincrad-ue59-vision-pro`。旧的 SAO 仓库保留作历史对照。

**按源码优先交付。** [尺度 GM](Unreal/Aincrad/ScaleGM/)和[角色编辑器](Unreal/Aincrad/打开角色编辑器.command)使用同一套试衣数据。

## 第一层法术与工程收尾

- [x] 工程只保留 Unreal。移除旧游戏、资产工作台及四个根启动脚本。UE 的声音复验、角色转换和固定 Xcode 工作区可独立使用。
- [x] 将[奇点和雷闪术语](docs/wiki/渲染与角色术语.md#用奇点看懂动效分层)写入知识库。旧原型源和对照时序可在 `bdb89ff` 中回查。
- [x] 北门第一层实际施法。6 号奇点长短按、吸入、塌缩、弹射和余波，9 号雷闪直接触发、实体切割、命中停顿和恢复。在 Mac UE 的普通玩家视角以模拟输入复验，见[操作与差异](Unreal/Aincrad/Docs/十法术迁移对照.md)。
- [x] 雷闪保留同一刀的切面、木纹、石芯和中空陶壁。奇点在持咒期间破坏物体并伤害居民。八位居民死亡后各自经过 5 秒世界时间回原站位，暂用这一规则。重启、时停、时溯和原任务站位已复验。
- [ ] Vision Pro 佩戴时复验近眼遮挡、左右眼投影中心、上方和侧方视角、连续施法与实际帧时间。Mac 回放和签名包不代表佩戴实测。
- [ ] 后续法术逐项沿用真实输入、命中、物理和时间状态。核对短按、持咒、释放、取消、切区、时停、时溯和恢复。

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
