# 在 Mac 上复验渲染实验

[两个 GM 的实验与限制](../../Docs/渲染实验.md)　·　[全部 100 项](../../Source/Aincrad/Play/RenderLab/Course.inl)　·　[原生程序](Probe.mm)　·　[着色器](Studies.metal)

先在游戏 F9 的「实验」或[尺度 GM](http://127.0.0.1:46183/?lab=7)中调单个变量。需要检查 GPU 真实调用时，在 Unreal/Aincrad 根目录用一台支持 Metal 网格着色器、光线查询与 MetalFX 的 Mac 运行下方命令。使用 Xcode 已安装的 Metal 工具链和 Python 3.13。显示回调需要活动显示器。

```zsh
mkdir -p LocalProof
out="$(mktemp -d "$PWD/LocalProof/RenderGPU.XXXXXX")"
zsh Validation/RenderLab/probe.zsh "$out"
open "$out/Metal.html"
```

命令将程序、GPU 回读图、原始计时和离线图鉴放在指定的新目录里。不会覆盖游戏材质或修改设备刷新设置。原生程序在设备不支持所测功能时退出并说明原因。图鉴由 [gallery.py](gallery.py) 读取 metrics.json、callbacks.json 与同批 PNG 生成。

| 对照 | 实际执行 | 验证重点 |
|---|---|---|
| 002、003 | 三角面加速结构，镜面反射射线、随机漫反射路径 | 反射次数和每像素路径数分别改变。照明来自生成的环境 |
| 005、006 | 顶点位移和片元条纹 | 只变条纹时几何像素覆盖应逐点不变 |
| 007、008 | 网格扩散的计算分派，对象阶段剔除、网格阶段发出三角面 | 逐点比 CPU；逐簇回读中心是否覆盖 |
| 009–014 | 直接着色和延迟光照、双附件、深度模板与面剔除 | 颜色附件和法线附件覆盖一致。单独开启深度、模板和剔除后都要有可测差异 |
| 052、054 | 四倍 MSAA，MetalFX 空间放大 | 检验混合像素和放大后与双线性结果的差异。差异本身不能证明视觉效果一定更好 |
| 062、077 | 65,536 颗粒子，同一缓冲供计算与绘制。浮点位置纹理驱动顶点条带 | 每一颗粒子的第 30 步位置与 CPU 解比对。VAT 的两次相位应产生不同的绘制结果 |
| 091–093 | 72 件分别绘制，每批合并 8 件，一次实例化 72 件 | 分别提交 72、9、1 次，回读图必须逐字节一致 |
| 095、098 | 生成 mip 层、用离屏颜色目标作为片元输入 | 分别检查层级和投影位置 |
| 099、100 | [显示回调](Timing.mm)记录刷新通知、CPU 收到通知的间隔和软件实验内核耗时 | 预热十次，采样一百八十次，分别看中位数和 P95。与 21 项 GPU 命令测试分开统计 |

实现参考包括 Apple 的[光线查询](https://developer.apple.com/documentation/metal/accelerating-ray-tracing-using-metal)、[计算编码](https://developer.apple.com/documentation/metal/performing-calculations-on-a-gpu)、[网格着色](https://developer.apple.com/documentation/metal/adjusting-the-level-of-detail-using-metal-mesh-shaders)、[空间缩放器](https://developer.apple.com/documentation/metalfx/mtlfxspatialscaler)和[显示同步回调](https://developer.apple.com/documentation/appkit/nsscreen/displaylink(target:selector:))。路径积分的背景见 [Physically Based Rendering 第四版](https://pbr-book.org/4ed/Light_Transport_I_Surface_Reflection/Path_Tracing)。
