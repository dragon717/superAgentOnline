# SAO 构建与验收清理

在 macOS 双击 [一键清理验收工程.command](一键清理验收工程.command)。它会永久删除当前检出的空闲构建产物和已完成的临时验收批次，包含本机当天。文件不经过废纸篓。想先看逐项依据，可在仓库根目录执行以下命令。

```zsh
/usr/bin/python3 -B tools/acceptance/acceptance.py list --details
```

## 清理范围

| 对象 | 识别依据 | 保留条件 |
| --- | --- | --- |
| UE、插件和原生输入构建 | 限 Git 忽略且未跟踪的编译、烘焙、暂存和着色器目录，按生成路径选文件 | 源工程、签名、版本计数、用户设置、存档和正在使用的文件 |
| 地图和资源 | 地图由 [regions.zsh](../../Unreal/Aincrad/Apple/VisionPro/regions.zsh) 生成。角色、纹理和包按[生成清单](../../Unreal/Aincrad/Docs/可重建资源.md)核对 SHA-256 | 手改、没有对应记录的旧版本、运行中的 GM 和角色编辑器所需的资源 |
| 验收工程与产物 | `build/report` 中明确的复测目录和报告，`LocalProof` 下的试装、渲染、法术、拍摄及 AF 对照批次。包括旧工程副本、目标文件、MKV、帧序列和日志。`Validation/run.zsh` 的 bin、trace、checks、stills 和 film 按生成名称识别 | 未识别目录、正式交付批次、原件、签名包及符号。旧源码副本先核对 Git 对象 |
| Xcode | `info.plist` 必须指向本检出的工作区，仅清索引、构建日志与中间缓存 | 调试器正在使用的目录、构建产品、归档、符号和共享缓存 |

不会执行工程内的生成脚本。清理前逐项复查占用、文件身份和 Git 状态。下次构建耗时会增加，恢复方法见[工程保留与真机](../../Unreal/Aincrad/Docs/工程保留与真机.md)。清理明细在本目录的 `清理清单/` 和 `清理记录.tsv`，不纳入版本库。

## 新的验收任务

同一任务复用一个批次。把临时工程、编译目录、录屏、报告和日志都输出到批次内，记录版本、命令、输入、结果与反例。正式数据和交给用户的成片另存。停止临时进程，确认无唯一资料、正式入口能脱离缓存后再标记完成。

```zsh
tool="$PWD/tools/acceptance/acceptance.py"
run=$(/usr/bin/python3 -B "$tool" new field)
# 在这里使用现有验证入口，把临时产物写到 "$run"。离开该目录后再结束。
/usr/bin/python3 -B "$tool" done "$run"
/usr/bin/python3 -B "$tool" list
```

标记完成不会自动删除。执行 `clean` 或双击才删除。结束后再次变化的批次必须重新核查。新生成器有固定的项目内输出时，在 [outputs.py](outputs.py) 补充路径、来源与保护条件，再用 `/usr/bin/python3 -B tools/acceptance/test_acceptance.py` 运行隔离测试。禁止按目录名或扩展名全盘删除。
