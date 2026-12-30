# AetherForge

UE 5.9 项目内的人物与怪物程序化建模插件。独立 C++ 核心供原型与命令行复用。第一层八位居民通过 [AF 生产入口](Tools/Residents/build.py)生成，UE 运行时使用 AFH4 两档数据。临时样例由 Mac 编辑器插件展示。

[八人配方与验收](../../Docs/角色规范/11-八位居民程序化建模与盲审.md)　·　[GLSL 精调](../../Docs/角色规范/12-AF面部精调与术语.md)　·　[居民操作与复测](../../Docs/GM面板复验.md)　·　[100 项渲染实验](../../Docs/渲染实验.md)

## 项目规则

先看[资产范围与专业术语](../../Docs/角色规范/06-AetherForge人物与怪物程序化建模.md)。入口只接收 `character` 和 `monster`。生成附属材质时也要指定所属类型。人物先对齐无发原型，再加头发，三排依次是原型、程序化和现用三维网格。

## 在 UE 中看人

在 Mac 编辑器的 Play 会话或 UnrealEditor 的游戏预览中执行以下控制台命令。每条都复用同一个临时人物。长度为倍率，范围 0.65 至 1.28，转角用度，范围 −180 至 180。切换世界或关闭预览后释放状态。

```text
af.Courier bare
af.Courier hair 1.00 45
af.Courier hair 0.75 45
af.Courier hair 1.00 90
af.Courier close
```

[预览入口](Source/AetherForge/Private/AetherForgePreview.cpp)生成一个无碰撞、不参与导航的临时 Actor。正式接线通过 [FAetherForge](Source/AetherForge/Public/AetherForge.h)。给目标 Actor 明确设置 `AetherForge.Character` 或 `AetherForge.Monster` 一种标签。缺标签、双标签、目标和配方不同类均拒绝。保持一个组件对应一个桥实例，热更新期间该组件网格由桥独占。插件不会按普通物件名字自动分类。没有自动替换关卡资产。

- [网格](Source/AetherForge/Private/AetherForgeMesh.cpp) 把厘米坐标从前向 −Y 转至 UE 前向 +X，同时转换左右手约定。按索引写位置、法线、顶点颜色、曲率和 UV 叠层。把 FDynamicMesh3 移交给组件，局部改动只更新命中分区。没有 OBJ 文件中转。SoA 到 UE 的布局转换仍然需要写入各顶点和三角面。
- [材质](Source/AetherForge/Private/AetherForgeCompute.cpp) 在渲染线程经 AddPasses 或 AddDefault 提交两道 RDG 计算。五张输出属当前图，调用方应在图内消费或显式提取。人体饰件和怪物甲片使用不同内置配方。不要把视口中的调试顶点色当成五通道材质成片。
- [Substrate 参数](Shaders/Private/AetherSubstrate.ush) 提供线性 Diffuse Albedo、F0、切线法线与粗糙度。AO 与高度另传。NormalDX 为按行向下的 DirectX 切线空间约定，作为原始通道采样时才做 两倍值减一的解码。若材质采样器已解码，不再调一次解码函数。

## 独立构建

在本目录运行。使用 CMake 3.20 以上、C++20 编译器和系统线程库。CMake 自行选择 NEON 或按 CPU 能力分派 AVX2。`-DAF_SIMD=OFF` 强制纯标量。

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel 6
ctest --test-dir build/release --output-on-failure
build/release/af_inspect out/bare 1024 bare
build/release/af_bench --kind character --mode mesh --tier full --out out/hair --reps 9 --strict 1
build/release/af_bench --kind character --mode mesh --tier 250k --out out/quarter --reps 9 --strict 1
build/release/af_bench --kind character --mode texture --size 4096 --out out/clasp
build/release/af_bench --kind monster --mode texture --size 4096 --out out/carapace
```

本机缺少系统 CMake 时可用 `make -j 4 BUILD=build/release`。不依赖 PNG 库。编译产物包括 libCoreLib.a、af_bench、af_inspect、af_agent、C 客户端和测试程序。头文件入口为 [C ABI](CoreLib/include/af/Api.h)、[几何](CoreLib/include/af/GeoSynth.h)、[材质](CoreLib/include/af/TextureRecipe.h)。C 的视图借用上下文缓冲，下一次生成或销毁后不再有效。Jobs 用原子索引派发不可变批次，同一个 Jobs 由单个生产者串行发批次。

[119 行信使配方](Examples/Bust.h)由 C++ 编译，不解释任意脚本。二进制 AFG 和 AFT 用小端序、版本、归属类别、64 位种子、参数和完整性摘要重建。摘要用于发现损坏。高熵外部资产无法承诺任意无损压缩比。参考图用 `--ref 材质.ppm` 输入 8 位 P6，其他格式用可选的 [参考图解码工具](Tools/reference.py)，通过 --kind character 或 --kind monster 指定归属，额外需要 Pillow。生成过程只依赖提取后的摘要。修改主色复用高度与法线，改变空间图或种子会重算高度场。

## 回归和限时

- `ctest` 默认检查正确性、负例、几何预算、4K 全量输出。CPU 作为后备路径，耗时超限保留 MISS。`--strict 1` 使超时返回 2。输入错误返回 64 或 65，正确性失败返回 1。可用 `--mesh-ms`、`--texture-ms`、`--rss-mib` 明确设定门槛。CMake 的 `AF_PERF_GATES=ON` 会对 CPU 一并执行严格限时。
- `AF_STRICT_GPU=1 zsh Tools/run_ue_proof.zsh /tmp/AetherReview` 创建全新的 Mac UE 测试工程，编译并在离屏关卡实测。使用 `UE_ENGINE_ROOT` 可替换本地 Engine 路径。该工具检查类别拒绝、视口、连续 20 次热改、位置与法线还原、GPU 回读、同步计时及预览命令。单次运行结果存于命令输出的独立目录。
- `python3.13 -B Tools/Residents/schema.py --check` 核对 AF 参数表。`python3.13 -B Tools/Residents/build.py --out /tmp/AF-$(date +%s) --publish` 在新目录输出八人模型、游戏两档与尺度 GM 的网页资源。
- [轮廓量测](Tools/measure_plate.py)使用 Pillow 和 NumPy 只读原型与 C++ 的 bare.png 或 hair.png。带发时加 `--hair`。原图有遮挡，量测解释见[实测](Docs/实测.md)。

## 本地 AI 接口

用 `python3 Tools/aetherforge_mcp.py "$PWD/build/release/af_agent"` 启动 [stdio MCP](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)。仅用标准库。无监听端口，无网络调用。工具请求只能传受限参数和二进制配方，不能指定路径或脚本。用 [mcp_test.py](Tests/mcp_test.py) 在独立子进程中复验。

| 工具 | 请求 | 返回 |
|---|---|---|
| aetherforge_courier | stage 先 bare 再 hair，view 可选 front、angle、side、back、wire、clay、none | 预览与拓扑报告，includeRecipe 可带出配方 |
| aetherforge_inspect | kind 加 Base64 AFG 配方 | 按类型重建、查边和顶点扇区、按视角输出图片 |
| aetherforge_surface | kind 加 seed 或 Base64 AFT 配方 | 512 像素底色预览、物理范围检查和配方大小 |

种子用十进制字符串，避免 JSON 客户端截断 64 位值。工具接口不自动修改服务器配置。源文件分工和选型见[架构与预算](Docs/架构与预算.md)，[复验方法](Docs/架构与预算.md#如何复验)见同一手册。
