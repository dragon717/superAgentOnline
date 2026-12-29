# 居民发束的 C++ 解算与复验

[造型与术语](../../../../Docs/角色规范/13-自然发束与定型.md) · [居民精调](../../../../Docs/角色规范/12-AF面部精调与术语.md) · [AFH2 同风测试记录](../../../../Docs/角色规范/图例/居民/NeDO/复测.json)

## 输入与执行

从 `Unreal/Aincrad` 执行。输入目录下每位居民有一个子目录，如 `K03/left-full.buf` 和 `K03/hair.npz`。两者来自同一次 AF 导出。若眉睫密度、顶点顺序或发型改变，连同绑定一起重新生成。测试输出使用独立目录。

```zsh
tool=Validation/Atelier/Residents/NeDO
out=$(mktemp -d "${TMPDIR:-/tmp}/Hair.XXXXXXXX") || exit 1
python3.13 -B Plugins/AetherForge/Tools/Residents/build.py --out "$out/actors"
source_dir="$out/actors/stage"
export NUMBA_CACHE_DIR="$out/jit"
python3.13 -B "$tool/solve.py" "$source_dir" "$out/default"
node "$tool/verify.mjs" "$out/default" --matrix "$out/matrix"
for run in default matrix; do
  python3.13 -B "$tool/check_mesh.py" "$source_dir" "$out/$run" --strict
  python3.13 -B "$tool/check_mesh.py" "$source_dir" "$out/$run" --face --strict
done
```

只复验一位时，给 [AF 生成器](../../../../Plugins/AetherForge/Tools/Residents/build.py) 追加 `--id K03`，在 solve.py 的输出目录后、verify.mjs 的矩阵目录后和 check_mesh.py 的缓存目录后分别追加 `K03`。仅制作单人绑定可用 `python3.13 -B "$tool/bind.py" "$source_dir/K03" "$out/K03.bind"`。只需要原生程序时可给 solve.py 追加 `--native`。默认编译同时需要 clang++、wasm-ld、Node，以及含 NumPy、SciPy、Numba 的 Python。临时目录包含可再生的中间网格和浮点轨迹。完整矩阵需要数 GB 空间，复核后可移除此轮输出。

## 运行路径

- [bind.py](bind.py) 检查输入和父子顺序，按实际三角面和睫毛等薄部件生成头、衣面和袖口的有符号距离场，并保留发束边缘的偏心采样点。只在准备和编辑模型时执行。AFD4 额外覆盖到左右 804 毫米的袖子，读取端保留 AFD1–3 兼容。
- [Groom.cpp](Groom.cpp) 调用 [Groom.h](../../../../Source/Aincrad/Deform/Groom.h)。相同的 C++ 核心编译为桌面程序与无外部导入的 WebAssembly。固定物理步长 1/120 秒，常规输出 60 Hz。NeDO 先提出基于梯度历史的候选修正，再投影段长、固定点和接触。材料由 [HairMaterial.h](../../../../Source/Aincrad/Deform/HairMaterial.h) 提供。
- 游戏读取 AFH4 两档模型。[ResidentStrands.h](../../../../Source/Aincrad/Play/ResidentStrands.h) 的 solveGuides 按父子顺序推进。游戏用 60 Hz、完整头部运动和轻量肩领代理。AF 拟合试验用偏航和高密度碰撞场，数值与游戏逐帧结果不作等同。
- [check_mesh.py](check_mesh.py) 和 [GroomProbe.cpp](GroomProbe.cpp) 独立复现每个绑定顶点的两次仿射变换和线性混合。BVH 逐面检测穿越，不读取解算距离场。面部前侧按眼点局部毫米选三角面，三个顶点均在 `|x| < 70`、`y > -26`、`-85 < z < 35`。有意植入头皮的发根、共面接触、细丝着色和逐发自碰撞不在此口径内。
- 游戏在新头包上运行 `zsh Validation/check_deformation.zsh "$out/game" full` 和 `zsh Validation/check_courier.zsh`，后一项同时检查动态、静态、近远档、反向风与居民动作。

## 浏览器调用

```js
const {instance} = await WebAssembly.instantiate(wasmBytes, {});
const e = instance.exports;
const data = new Uint8Array(bindingBuffer);
if (data.byteLength > e.groomCapacity()) throw Error("Binding too large");
new Uint8Array(e.memory.buffer, e.groomInput(), data.byteLength).set(data);
const count = e.groomBind(data.byteLength);
if (!count || !e.groomStyle(0) || !e.groomTune(1,1,1)) throw Error("Invalid groom");
if (!e.groomStep(time, yaw, Math.cos(yaw), Math.sin(yaw), wx, wy, wz))
    throw Error("Invalid frame");
const transforms = new Float32Array(e.memory.buffer,e.groomOutput(),count*9*8);
```

时间用秒，连续偏航用弧度，风使用世界坐标米每秒。每结点存四元数 xyzw、全局原点下的平移 xyz 米和一个保留值。对子束静止点分别应用父束相邻两结点的刚体变换，按分叉位置插值。渲染时最后绕 manifest 中的 pivot 施加头部偏航。groomReset 清空运动历史，保留材料。重新绑定恢复默认。输出视图会被下一帧覆盖，回拖缓存须复制数据并按形状、定型、刚度、阻尼和风力失效。

## 验收口径

每段四秒，含首尾共 241 帧。常规三段为无风转头、反向急停、侧风撤风。每人额外生成 12 组刚度和阻尼的四角极值、三组强定型、软硬两组同时转头和侧风、反向风与快速甩头。八人共 176 段、42,416 帧。verify.mjs 逐字节比较常规原生与 WebAssembly 输出，并检查回退、暂停、材料强度、关风和复位。矩阵为 WebAssembly 输出。检查主发网穿衣和前脸、段长、根部贴合、亲子连接与收稳分别记录。有限动作内零穿越不代表任意造型与任意动作都不会相交。
