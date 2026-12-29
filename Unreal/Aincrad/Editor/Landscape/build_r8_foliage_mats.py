"""构建 R8/R9 全套实体植被与雕塑岩苔材质库（全 BLEND_OPAQUE、零 Alpha-Mask、零 PDO、严禁读 VertexColor.A）。

对齐用户 10/10 标杆参考片（`参考/有点吓人.mp4`）与 R9 全植被规范：
- 彻底杜绝发灰发暗发枯！在强晴空日光下呈现明亮通透的暖绿/明黄/绯红/樱粉纯白受光顶冠 + 清冷深邃翡翠蓝绿阴影面；
- 7 树种与藤蔓材质留在 `/Game/Runtime/FoliageR8/`（100% 兼容既有路径零破坏）：
  - `M_R8_FoliageOpaque`（支持 `SpeciesMode 0..12` + 零自发光默认 / `GlowFlora` 温和冷青淡碧自发光芯）
  - `MI_R8_{Maple,Ginkgo,Ivy,Broadleaf,Sakura,Golden,Conifer,Shrub}Leaf`
  - `M_R8_BarkStem` + `MI_R8_{Maple,Ginkgo,Broadleaf,Sakura,Golden,Conifer,Shrub}Bark` + `MI_R8_VineStem`
  - `M_R8_StoneMossTest`
- 新增 6 套 R9 实体地被与雕塑片岩材质产出至 `/Game/Runtime/FloraR9/`：
  - `MI_R9_GrassClump`  (`SpeciesMode=8`,  强日光透光嫩翠绿→向阳明黄绿草海 + 暖金草穗)
  - `MI_R9_Wildflower`  (`SpeciesMode=9`,  鲜绿茎叶绿萼 + `PerInstanceRandom` 五色梦幻花海 + 金黄花蕊)
  - `MI_R9_ReedClump`   (`SpeciesMode=10`, 水岸湿绿芦苇茎叶 + 逆光金银羽毛苇穗)
  - `MI_R9_WaterLily`   (`SpeciesMode=11`, 润泽浮水翠绿微翘莲叶 + 纯白/淡粉盛放莲花 + 嫩黄花蕊)
  - `MI_R9_GlowFlora`   (`SpeciesMode=12`, 基部零发光绒苔 + 冷青/淡碧呼吸微发光伞菌与褶皱菌褶)
  - `M_R9_MossRock` + `MI_R9_MossRock`（世界空间三平面层理片岩法线 + 法线 Z 与 `VCol.G` 驱动顶面绒苔渐变）

数据契约（与 `r8_hero_trees.cpp` / `r9_ground_flora.cpp` / `export_r8_vines.cpp` 严格冻结）：
- UV0 ∈ [0, 1]：柄基/根部 v=0.0 -> 叶尖/梢缘 v=1.0；
- VertexColor.RGB（严禁读 Alpha，防 Nanite Voxels 覆写）：
  - R: 部件分区 / 单叶色偏 ID (0..1)
  - G: 团块内膛 / 根部 / 岩隙烘焙深度 AO (0..1)
  - B: 根部锁死的风场柔性权重 (0..1)
"""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).resolve().parents[1]/'derived_assets.py'))['editor_inputs']('leaves')
import sys
import unreal as u

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "People"))
import material_graph as mg

DEST_R8 = "/Game/Runtime/FoliageR8"
DEST_R9 = "/Game/Runtime/FloraR9"
mg.folder(DEST_R8)
if not u.EditorAssetLibrary.does_directory_exist(DEST_R9):
    u.EditorAssetLibrary.make_directory(DEST_R9)

ed = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
graph = u.MaterialEditingLibrary


def import_tex(filename: str, asset_name: str, dest_dir: str, srgb: bool, compression, wrap: bool):
    """导入并严格锁定采样与压缩设置，避免引擎默认把线性高度/厚度图误当 sRGB。"""
    src = here / filename
    if not src.is_file():
        raise FileNotFoundError(f"Missing texture source: {src}. Run gen_r8_textures.py first.")
    task = mg.settings(
        u.AssetImportTask(),
        filename=str(src),
        destination_path=dest_dir,
        destination_name=asset_name,
        automated=True,
        replace_existing=True,
        replace_existing_settings=True,
        save=False,
    )
    tools.import_asset_tasks([task])
    paths = task.get_editor_property("imported_object_paths")
    if not paths:
        raise RuntimeError(f"Failed to import {src}")
    tex = ed.load_asset(paths[0])
    addr = u.TextureAddress.TA_WRAP if wrap else u.TextureAddress.TA_CLAMP
    mg.settings(
        tex,
        srgb=srgb,
        compression_settings=compression,
        address_x=addr,
        address_y=addr,
        never_stream=False,
    )
    mg.save(tex)
    return tex


def make_mic(parent_mat, dest_dir: str, name: str, scalars: dict, vectors: dict | None = None):
    """创建或幂等更新材质实例常量（MIC）。"""
    path = f"{dest_dir}/{name}"
    if ed.does_asset_exist(path):
        mic = ed.load_asset(path)
        if not isinstance(mic, u.MaterialInstanceConstant):
            raise TypeError(f"Asset exists and is not MIC: {path}")
    else:
        mic = tools.create_asset(name, dest_dir, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    graph.set_material_instance_parent(mic, parent_mat)
    for k, v in scalars.items():
        graph.set_material_instance_scalar_parameter_value(mic, k, float(v))
    if vectors:
        for k, col in vectors.items():
            graph.set_material_instance_vector_parameter_value(mic, k, col)
    graph.update_material_instance(mic)
    mg.save(mic)
    u.log(f"SAO_R9_MIC_OK {path}")
    return mic


def tile_uv_expr(uv_expr, mode_expr):
    """将树皮/藤茎平铺 UV ∈ [0,1] 映射至 2x2 四宫格并内缩 4px 防止 mip 串色。"""
    return mg.custom(
        """
float2 clamped = lerp(float2(0.004, 0.004), float2(0.996, 0.996), frac(UV));
if (Mode < 0.5 || (Mode >= 2.5 && Mode < 3.5) || (Mode >= 5.5 && Mode < 6.5)) {
    return clamped * 0.5;
} else if (Mode < 1.5 || (Mode >= 4.5 && Mode < 5.5)) {
    return clamped * 0.5 + float2(0.5, 0.0);
}
return clamped * 0.5 + float2(0.0, 0.5);
""",
        dict(UV=uv_expr, Mode=mode_expr),
        2,
    )


def clamp_tile_uv_expr(uv_expr, mode_expr):
    """叶片/地被非平铺 UV 映射至 2x2 四宫格：
    - (0,0) Maple / Broadleaf / Conifer
    - (1,0) Ginkgo / Sakura / Golden
    - (0,1) Ivy / Shrub / WaterLily
    - (1,1) R9 平行脉草叶/花瓣/芦苇/微光菌（新增专用细腻中肋与平行条纹法线！）
    """
    return mg.custom(
        """
float2 clamped = lerp(float2(0.004, 0.004), float2(0.996, 0.996), saturate(UV));
if (Mode >= 7.5 && (Mode < 10.5 || Mode >= 11.5)) {
    return clamped * 0.5 + float2(0.5, 0.5);
}
if (Mode < 0.5 || (Mode >= 2.5 && Mode < 3.5) || (Mode >= 5.5 && Mode < 6.5)) {
    return clamped * 0.5;
} else if (Mode < 1.5 || (Mode >= 3.5 && Mode < 5.5)) {
    return clamped * 0.5 + float2(0.5, 0.0);
}
return clamped * 0.5 + float2(0.0, 0.5);
""",
        dict(UV=uv_expr, Mode=mode_expr),
        2,
    )


# 1. 导入全部程序化高精贴图（R8 资产落 FoliageR8，R9 三平面岩苔落 FloraR9）
leaf_thick_tex = import_tex(
    "T_R8_LeafThickness.png",
    "T_R8_LeafThickness",
    DEST_R8,
    srgb=False,
    compression=u.TextureCompressionSettings.TC_DEFAULT,
    wrap=False,
)
leaf_norm_tex = import_tex(
    "T_R8_LeafNormal.png",
    "T_R8_LeafNormal",
    DEST_R8,
    srgb=False,
    compression=u.TextureCompressionSettings.TC_NORMALMAP,
    wrap=False,
)
bark_data_tex = import_tex(
    "T_R8_BarkStem.png",
    "T_R8_BarkStem",
    DEST_R8,
    srgb=False,
    compression=u.TextureCompressionSettings.TC_DEFAULT,
    wrap=True,
)
bark_norm_tex = import_tex(
    "T_R8_BarkNormal.png",
    "T_R8_BarkNormal",
    DEST_R8,
    srgb=False,
    compression=u.TextureCompressionSettings.TC_NORMALMAP,
    wrap=True,
)
rock_detail_tex = import_tex(
    "T_R9_RockDetail.png",
    "T_R9_RockDetail",
    DEST_R9,
    srgb=False,
    compression=u.TextureCompressionSettings.TC_DEFAULT,
    wrap=True,
)
rock_norm_tex = import_tex(
    "T_R9_RockNormal.png",
    "T_R9_RockNormal",
    DEST_R9,
    srgb=False,
    # 使用 TC_MASKS 保持线性 [0,1] UNORM，避免 Metal SM6 下 BC5_SNORM 被 Texture2DSample 手动 *2-1 二次偏移！
    compression=u.TextureCompressionSettings.TC_MASKS,
    wrap=True,
)


# ============================================================================
# 2. M_R8_FoliageOpaque（全几何实体叶片 + R9 实体地被：BLEND_OPAQUE + MSM_TwoSidedFoliage）
# ============================================================================
mg.folder(DEST_R8)
mg.start("M_R8_FoliageOpaque", twosided=True)
mat_leaf = mg.mat
mg.settings(
    mat_leaf,
    # 严禁 BLEND_MASKED 与 PDO，彻底消除过绘开销与 VSM 阴影伪影
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE,
    tangent_space_normal=True,
    two_sided=True,
    # 显式声明 Nanite 与 ISM/HISM 使用标记，严防运行时缺标记回退灰棋盘 DefaultMaterial
    used_with_nanite=True,
    used_with_instanced_static_meshes=True,
)

uv0 = mg.node("TextureCoordinate", coordinate_index=0)
vcol = mg.node("VertexColor")
# 严格仅读取 RGB 分量，绝不触碰 Alpha 通道
vcol_r = (vcol, "R")
vcol_g = (vcol, "G")
vcol_b = (vcol, "B")

two_sign = mg.node("TwoSidedSign")
world_pos = mg.node("WorldPosition")
world_pos_rest = mg.node(
    "WorldPosition",
    world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS,
)
cam_pos = mg.node("CameraPositionWS")
cam_vec = mg.node("CameraVectorWS")
normal_ws = mg.node("VertexNormalWS")
time_node = mg.node("Time")

# 第三/四级变异：每株实例随机值 + 生态自定义浮点（默认值 0.5 防未打包时变黑）
pir = mg.node("PerInstanceRandom")
picd0 = mg.node("PerInstanceCustomData", data_index=0, const_default_value=0.5)

species_mode = mg.node("ScalarParameter", parameter_name="SpeciesMode", default_value=0.0)
backlit_strength = mg.node("ScalarParameter", parameter_name="BacklitStrength", default_value=1.25)
wind_strength = mg.node("ScalarParameter", parameter_name="WindStrength", default_value=1.0)
wind_dir = mg.node(
    "VectorParameter",
    parameter_name="WindDir",
    default_value=u.LinearColor(0.82, 0.57, 0.0, 0.0),
)
fuzz_strength = mg.node("ScalarParameter", parameter_name="FuzzStrength", default_value=0.22)
emissive_strength = mg.node("ScalarParameter", parameter_name="EmissiveStrength", default_value=0.0)
eco_tint = mg.node(
    "VectorParameter",
    parameter_name="EcoTint",
    default_value=u.LinearColor(1.0, 1.0, 1.0, 1.0),
)

thick_sample = mg.node(
    "TextureSample",
    texture=leaf_thick_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
)
mg.wire(uv0, thick_sample, "UVs")

leaf_norm_uv = clamp_tile_uv_expr(uv0, species_mode)
leaf_norm_sample = mg.node(
    "TextureSample",
    texture=leaf_norm_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
)
mg.wire(leaf_norm_uv, leaf_norm_sample, "UVs")

# 根据 SpeciesMode 选出单通道归一化叶脉厚度（R9 草花/苇叶/莲花使用基于 UV0.y 的柔和物理薄度渐变）
thickness_node = mg.custom(
    """
if (Mode >= 7.5) {
    // 地被草叶/花瓣/芦苇/莲瓣：根基/萼部偏厚(0.55) -> 薄透外梢与瓣缘(0.14)，让阳光强力穿透！
    float v = saturate(UV.y);
    float mid = exp(-pow((UV.x - 0.5) / 0.10, 2.0)) * (1.0 - 0.65 * v) * 0.24;
    return clamp(lerp(0.50, 0.14, v) + mid, 0.10, 0.90);
}
if (Mode < 0.5 || (Mode >= 2.5 && Mode < 3.5) || (Mode >= 5.5 && Mode < 6.5)) return ThickRGB.r;
if (Mode < 1.5 || (Mode >= 3.5 && Mode < 5.5)) return ThickRGB.g;
return ThickRGB.b;
""",
    dict(Mode=species_mode, ThickRGB=thick_sample, UV=uv0),
    1,
)

# 2a. BaseColor（R9 Round 2 彻底去塑料感 + 压死二次泛蓝 + 强叶脉微纹理 + 对标 ref_01/ref_05/ref_07！）
# 之所以移除旧版 aoCol 的蓝色偏色并普遍压低绿色/金色/红色物种的 B 通道：
# UE 5.9 的深蓝 SkyAtmosphere + SkyLight 本身就会为阴影面赋予清冷天蓝环境光；
# 旧版在阴影 Albedo 再叠蓝且正面高光粗糙度仅 0.30..0.40，导致冷杉泛薄荷青、草变青灰白、樱花变灰紫橡皮泥！
leaf_base_color = mg.custom(
    """
float id = saturate(LeafID);
float cav = saturate(CavityAO);
// 纯净高动态体块明暗（不向阴影 Albedo 硬叠脏灰或二次蓝，交由 UE 天光自然赋予干净通透的冷阴影！）
float3 aoCol = lerp(float3(0.26, 0.27, 0.25), float3(1.06, 1.05, 1.00), cav);
float shoot = saturate(TipWeight);
float inst = saturate(InstRand);
float eco = saturate(EcoData);
float t = clamp(Thick, 0.10, 1.00);
float uvX = saturate(UV.x);
float uvY = saturate(UV.y);

float3 wpM = RestPos * 0.008;
float ecoWave = 0.5 + 0.5 * sin(wpM.x * 0.73 + wpM.y * 0.59 + wpM.z * 0.41);
// 细腻单叶/单瓣高频脉纹与自然细胞微色阶（消除平板纯色与橡皮泥塑料感！）
float microTex = 0.93 + 0.14 * frac(sin(dot(float2(uvX * 13.7 + id * 7.1, uvY * 19.3 + inst * 5.3), float2(12.9898, 78.233))) * 43758.5453);
float ribVein = smoothstep(0.24, 0.72, t);
float bladeRib = exp(-pow((uvX - 0.5) / 0.08, 2.0)) * (1.0 - 0.45 * uvY);

float3 leafCol = float3(0.16, 0.36, 0.03);
float3 veinTint = float3(0.10, 0.22, 0.02);
float veinMix = 0.45;
float maxClamp = 0.82;

if (Mode < 7.5) {
    float3 colA, colB;
    if (Mode < 0.5) {
        // 0 红枫 Maple：清冷酒红内膛 -> 燃橙宝石绯红阳光外冠（杜绝发暗发紫！）
        colA = float3(0.36, 0.028, 0.012);
        colB = float3(0.86, 0.205, 0.016);
        veinTint = float3(0.24, 0.032, 0.010);
        veinMix = 0.46;
        maxClamp = 0.88;
    } else if (Mode < 1.5) {
        // 1 银杏 Ginkgo：温润琥珀金 -> 灿烂明朗纯阳光黄金（彻底去浑浊橄榄灰）
        colA = float3(0.54, 0.380, 0.018);
        colB = float3(0.94, 0.720, 0.026);
        veinTint = float3(0.38, 0.250, 0.016);
        veinMix = 0.42;
        maxClamp = 0.92;
    } else if (Mode < 2.5) {
        // 2 藤蔓常春藤 Ivy（直供 @r9-vines-art 拱门/石桥/瀑布/浮空岛！）：
        // 之所以引入世界坐标双频斑块（macroPatch）混入叶色选：单实例拱门/石桥全株共享同一个 InstRand，
        // 必须叠加世界斑块 + 单叶 LeafID 才能呈现深森绿 / 墨绿 / 柔暖橄榄绿的丰富自然层次，彻底消灭单一荧光草绿！
        float macroPatch = 0.5 + 0.5 * sin(wpM.x * 1.45 - wpM.y * 1.15 + wpM.z * 0.95) * cos(wpM.x * 0.62 + wpM.z * 1.38);
        float3 deepForest = float3(0.015, 0.072, 0.016); // 深墨森绿阴影老叶
        float3 midIvy     = float3(0.042, 0.145, 0.020); // 沉稳常春藤主色
        float3 oliveYoung = float3(0.118, 0.235, 0.026); // 受光柔暖橄榄嫩叶（绝不荧光塑料绿！）
        colA = lerp(deepForest, midIvy, saturate(macroPatch * 0.65 + id * 0.35));
        colB = lerp(midIvy, oliveYoung, saturate(macroPatch * 0.55 + id * 0.45));
        veinTint = float3(0.095, 0.205, 0.036); // 清晰浅翠常春藤叶脉
        veinMix = 0.52;
        maxClamp = 0.46;
    } else if (Mode < 3.5) {
        // 3 阔叶乔木 Broadleaf（Round 3 重点去荧光亮绿海绵球！）：
        // 大幅压沉冠内深青墨绿阴影，拉大受光顶冠清新森翠绿的立体明暗体块反差！
        colA = float3(0.014, 0.082, 0.022);
        colB = float3(0.148, 0.368, 0.024);
        veinTint = float3(0.052, 0.165, 0.020);
        veinMix = 0.46;
        maxClamp = 0.56;
    } else if (Mode < 4.5) {
        // 4 山樱花 Sakura（Round 3 彻底根除冷灰蓝紫橡皮泥/落霜雪块！）：
        // 压低蓝通道使 R > G > B（暖珊瑚樱桃粉心 -> 暖樱粉白瓣缘），在 UE 蓝天 SkyLight 阴影下
        // 自然中和为高级浪漫樱花蔷薇粉，受光面清透粉白，单瓣暗心与脉纹清晰立体！
        float petalCenter = 1.0 - smoothstep(0.06, 0.56, uvY);
        float petalEdge = smoothstep(0.55, 0.98, uvY);
        colA = float3(0.82, 0.23, 0.21); // 深暖樱桃玫粉花心与内影
        colB = float3(0.99, 0.72, 0.66); // 清透暖樱粉白外瓣（绝不偏冷蓝灰！）
        veinTint = float3(0.70, 0.20, 0.22);
        veinMix = 0.40;
        maxClamp = 0.94;
        colA = lerp(colA, float3(0.92, 0.44, 0.40), 1.0 - petalCenter);
        colB = lerp(colB, float3(0.99, 0.84, 0.78), petalEdge * 0.55);
    } else if (Mode < 5.5) {
        // 5 鎏金圣树 Golden：深蜜琥珀金 -> 明艳流金向阳顶冠
        colA = float3(0.54, 0.31, 0.016);
        colB = float3(0.92, 0.64, 0.024);
        veinTint = float3(0.38, 0.21, 0.014);
        veinMix = 0.42;
        maxClamp = 0.88;
    } else if (Mode < 6.5) {
        // 6 高山针叶 Conifer：沉稳浓郁墨森松绿基底 + 受光顶梢暖松翠
        colA = float3(0.015, 0.082, 0.014);
        colB = float3(0.098, 0.245, 0.020);
        veinTint = float3(0.028, 0.068, 0.014);
        veinMix = 0.40;
        maxClamp = 0.46;
    } else {
        // 7 灌木 Shrub（Round 3 丰富深墨绿->森翠->嫩芽三阶叶色 + 强叶脉，告别单色亮绿大菜叶！）：
        colA = float3(0.016, 0.088, 0.020);
        colB = float3(0.142, 0.338, 0.024);
        veinTint = float3(0.058, 0.165, 0.020);
        veinMix = 0.48;
        maxClamp = 0.52;
    }
    float ageMix = saturate(id * 0.54 + inst * 0.24 + (eco - 0.5) * 0.22 + (ecoWave - 0.5) * 0.10);
    leafCol = lerp(colA, colB, ageMix);
    // 强化冠内深影与外冠受光体块立体感（pow(cav, 1.35) 压实内膛体积，杜绝鸟瞰平面海绵球！）
    float volLift = saturate(shoot * 0.42 + pow(cav, 1.35) * 0.46);
    leafCol = lerp(leafCol * 0.78, colB * 1.12, volLift);
    leafCol = lerp(leafCol, veinTint, ribVein * veinMix);
    leafCol *= lerp(0.90, 1.07, uvY) * lerp(0.95, 1.05, microTex);
} else if (Mode < 8.5) {
    // 8 SM_R9_GrassClump（Round 3 略收束荧光绿，呈现自然清透阳光嫩翠草海！）
    if (id > 0.76) {
        leafCol = lerp(float3(0.62, 0.44, 0.10), float3(0.92, 0.76, 0.22), uvY);
        maxClamp = 0.90;
    } else {
        float3 rootGreen = float3(0.016, 0.118, 0.020);
        float3 midGreen  = lerp(float3(0.088, 0.315, 0.018), float3(0.168, 0.405, 0.022), inst * 0.65 + id * 0.35);
        float3 tipGold   = lerp(float3(0.245, 0.465, 0.022), float3(0.385, 0.555, 0.026), saturate(inst * 0.5 + ecoWave * 0.5));
        leafCol = (uvY < 0.44) ? lerp(rootGreen, midGreen, uvY / 0.44) : lerp(midGreen, tipGold, (uvY - 0.44) / 0.56);
        leafCol *= (1.0 - bladeRib * 0.14) * lerp(0.95, 1.05, microTex);
        maxClamp = 0.70;
    }
} else if (Mode < 9.5) {
    // 9 SM_R9_Wildflower（同时服务大世界花海 + @r9-vines-art 的 L2 石桥 3D 立体桥花！）：
    // 鲜绿茎叶绿萼 + 细腻丝绒微脉五色花瓣（花心浓郁 -> 瓣缘清透）+ 金黄花蕊！
    if (id < 0.32) {
        leafCol = lerp(float3(0.032, 0.165, 0.020), float3(0.165, 0.405, 0.028), uvY);
        maxClamp = 0.66;
    } else if (id < 0.80) {
        // 协同 @r9-vines-art (#186)：将单簇 VCol.R ∈ [0.36..0.76] 线性映射进 pPick，
        // 令单实例整座石桥花藤 SM_R8_Vine_L2Bridge_Flowers 也能自然绽放柔粉/纯白/金橙/绯红/淡蓝五色浪漫花簇！
        float pPick = frac(inst + saturate((id - 0.36) * 2.5) + (eco - 0.5) * 0.15);
        float3 pBase, pTip;
        if (pPick < 0.22) {
            // 明艳金橙虞美人/金盏花
            pBase = float3(0.84, 0.28, 0.015); pTip = float3(0.99, 0.68, 0.06);
        } else if (pPick < 0.44) {
            // 纯净暖奶油白雏菊/蔷薇（微暖底避免蓝天光变冷灰！）
            pBase = float3(0.84, 0.78, 0.64); pTip = float3(0.99, 0.98, 0.94);
        } else if (pPick < 0.66) {
            // 柔暖樱粉波斯菊/蔷薇（去冷紫！）
            pBase = float3(0.78, 0.22, 0.30); pTip = float3(0.98, 0.66, 0.72);
        } else if (pPick < 0.84) {
            // 宝石绯红野罂粟
            pBase = float3(0.74, 0.05, 0.03); pTip = float3(0.96, 0.20, 0.07);
        } else {
            // 清澈晴空矢车菊蓝
            pBase = float3(0.12, 0.36, 0.86); pTip = float3(0.46, 0.76, 0.98);
        }
        leafCol = lerp(pBase, pTip, smoothstep(0.10, 0.88, uvY));
        // 细腻花瓣放射脉络微阴影，近景特写零平板塑料感！
        leafCol *= (0.94 + 0.08 * sin(uvX * 22.0) * (1.0 - uvY * 0.4)) * lerp(0.96, 1.04, microTex);
        maxClamp = 0.98;
    } else {
        leafCol = lerp(float3(0.82, 0.42, 0.02), float3(0.99, 0.78, 0.08), uvY);
        maxClamp = 0.98;
    }
} else if (Mode < 10.5) {
    // 10 SM_R9_ReedClump（Round 3 彻底根除冷灰蓝阴影苇穗！压低蓝通道拉暖至纯净阳光米金->奶油麦白！）
    if (id > 0.66) {
        leafCol = lerp(float3(0.72, 0.50, 0.16), float3(0.96, 0.84, 0.48), saturate(uvY * 0.74 + inst * 0.26));
        leafCol *= lerp(0.92, 1.06, microTex);
        maxClamp = 0.94;
    } else {
        float3 wetBase = float3(0.024, 0.115, 0.020);
        float3 sunBlade = lerp(float3(0.128, 0.325, 0.026), float3(0.235, 0.415, 0.036), inst);
        leafCol = lerp(wetBase, sunBlade, smoothstep(0.08, 0.86, uvY));
        leafCol *= (1.0 - bladeRib * 0.14);
        maxClamp = 0.62;
    }
} else if (Mode < 11.5) {
    // 11 SM_R9_WaterLily：润泽翡翠浮水睡莲叶（微翘古铜叶缘）+ 圣洁白/柔粉盛放立体莲花 + 嫩黄花蕊
    if (id < 0.34) {
        float3 padInner = float3(0.030, 0.215, 0.036);
        float3 padOuter = lerp(float3(0.095, 0.365, 0.048), float3(0.165, 0.415, 0.056), inst);
        float3 bronzeRim = float3(0.32, 0.15, 0.07);
        leafCol = lerp(padInner, padOuter, smoothstep(0.10, 0.84, uvY));
        leafCol = lerp(leafCol, bronzeRim, smoothstep(0.86, 1.00, uvY) * 0.48);
        maxClamp = 0.72;
    } else if (id < 0.80) {
        float3 whitePetal = lerp(float3(0.90, 0.88, 0.82), float3(0.99, 0.98, 0.96), uvY);
        float3 blushPetal = lerp(float3(0.94, 0.76, 0.78), float3(0.98, 0.48, 0.58), smoothstep(0.28, 0.98, uvY));
        leafCol = lerp(whitePetal, blushPetal, smoothstep(0.25, 0.85, inst));
        maxClamp = 0.98;
    } else {
        leafCol = float3(0.98, 0.76, 0.06);
        maxClamp = 0.98;
    }
} else {
    // 12 SM_R9_GlowFlora（Round 3 收束白天荧光塑料感，改为温润珍珠白玉->柔雾浅青碧林间菌！）
    if (id < 0.28) {
        leafCol = lerp(float3(0.022, 0.118, 0.018), float3(0.095, 0.245, 0.024), uvY);
        maxClamp = 0.46;
    } else if (id < 0.60) {
        leafCol = lerp(float3(0.38, 0.48, 0.46), float3(0.66, 0.74, 0.70), uvY);
        maxClamp = 0.78;
    } else if (id < 0.85) {
        float3 cyanCap = lerp(float3(0.14, 0.36, 0.42), float3(0.46, 0.74, 0.74), smoothstep(0.15, 0.96, uvY));
        float3 jadeCap = lerp(float3(0.12, 0.38, 0.32), float3(0.42, 0.76, 0.62), smoothstep(0.15, 0.96, uvY));
        leafCol = lerp(cyanCap, jadeCap, inst);
        maxClamp = 0.78;
    } else {
        leafCol = lerp(float3(0.44, 0.82, 0.80), float3(0.40, 0.84, 0.68), inst);
        maxClamp = 0.84;
    }
}

bool isBack = (TwoSign < 0.0);
float3 sideTint = isBack ? float3(0.95, 0.98, 0.94) : float3(1.02, 1.01, 0.98);
float ndotv = abs(dot(normalize(NormalWS), normalize(CamVec)));
float fuzz = isBack ? (pow(1.0 - saturate(ndotv), 3.2) * clamp(FuzzStr, 0.0, 0.5) * 0.12) : 0.0;

float3 finalCol = (leafCol * sideTint + float3(fuzz, fuzz * 1.02, fuzz * 0.95)) * EcoTint.rgb * aoCol;
return clamp(finalCol, 0.008, maxClamp);
""",
    dict(
        Mode=species_mode,
        Thick=thickness_node,
        LeafID=vcol_r,
        CavityAO=vcol_g,
        TipWeight=vcol_b,
        InstRand=pir,
        EcoData=picd0,
        RestPos=world_pos_rest,
        TwoSign=two_sign,
        NormalWS=normal_ws,
        CamVec=cam_vec,
        FuzzStr=fuzz_strength,
        EcoTint=eco_tint,
        UV=uv0,
    ),
    3,
)
mg.setout(leaf_base_color, "BASE_COLOR")

# 2b. Beer-Lambert 物理次表面透光 T = exp(-d / MFP)（对标参考片阳光强穿透质感）
leaf_subsurface = mg.custom(
    """
float d_mm = clamp(Thick, 0.10, 1.00) * 1.15;
const float mfp_mm = 0.45;
float T = exp(-d_mm / mfp_mm);
float ao = lerp(0.22, 1.00, saturate(CavityAO));
float id = saturate(LeafID);
float inst = saturate(InstRand);

float3 transTint;
if (Mode < 0.5) {
    transTint = float3(1.65, 0.46, 0.08);
} else if (Mode < 1.5) {
    transTint = float3(1.56, 1.24, 0.10);
} else if (Mode < 2.5) {
    // 藤蔓常春藤：柔和自然森绿透光，彻底杜绝荧光绿或红绿圣诞感！
    transTint = float3(0.62, 1.12, 0.14);
} else if (Mode < 3.5) {
    // 阔叶向阳森翠透光（适度收束不发荧光）
    transTint = float3(0.84, 1.32, 0.12);
} else if (Mode < 4.5) {
    // 山樱花暖樱桃粉白珠光透射（强压蓝通道，彻底告别冷蓝雪！）
    transTint = float3(1.68, 0.92, 0.76);
} else if (Mode < 5.5) {
    transTint = float3(1.52, 1.14, 0.10);
} else if (Mode < 6.5) {
    transTint = float3(0.42, 0.92, 0.10);
} else if (Mode < 7.5) {
    transTint = float3(0.76, 1.24, 0.12);
} else if (Mode < 8.5) {
    // GrassClump：阳光清透嫩绿穿透（适度收敛杜绝荧光塑料草）
    transTint = (id > 0.76) ? float3(1.50, 1.20, 0.28) : float3(1.06, 1.44, 0.10);
} else if (Mode < 9.5) {
    // Wildflower（大世界花海 + 桥上 3D 花簇）：花瓣阳光通透感
    if (id < 0.32) transTint = float3(0.86, 1.34, 0.14);
    else if (id < 0.80) {
        float pPick = frac(inst + saturate((id - 0.36) * 2.5) + (saturate(EcoData) - 0.5) * 0.15);
        if (pPick < 0.22) transTint = float3(1.60, 0.90, 0.14);
        else if (pPick < 0.44) transTint = float3(1.52, 1.46, 1.32);
        else if (pPick < 0.66) transTint = float3(1.56, 0.80, 0.86);
        else if (pPick < 0.84) transTint = float3(1.56, 0.30, 0.14);
        else transTint = float3(0.56, 0.98, 1.52);
    } else transTint = float3(1.52, 1.10, 0.16);
} else if (Mode < 10.5) {
    // 苇穗逆光暖米金透光（强压蓝通道杜绝阴面泛蓝灰！）
    transTint = (id > 0.66) ? float3(1.64, 1.28, 0.56) : float3(0.84, 1.24, 0.14);
} else if (Mode < 11.5) {
    transTint = (id < 0.34) ? float3(0.50, 1.12, 0.18) : ((id < 0.80) ? float3(1.56, 1.32, 1.32) : float3(1.50, 1.18, 0.18));
} else {
    transTint = (id < 0.28) ? float3(0.48, 0.92, 0.14) : float3(0.46, 1.40, 1.32);
}

float marginGlow = 1.0 + (1.0 - smoothstep(0.10, 0.24, clamp(Thick, 0.10, 1.00))) * 0.24;
float strength = clamp(Backlit, 0.0, 2.5);
return clamp(transTint * T * strength * ao * marginGlow * 0.72, 0.0, 1.15);
""",
    dict(
        Mode=species_mode,
        Thick=thickness_node,
        CavityAO=vcol_g,
        LeafID=vcol_r,
        InstRand=pir,
        EcoData=picd0,
        Backlit=backlit_strength,
    ),
    3,
)
mg.setout(leaf_subsurface, "SUBSURFACE_COLOR")

# 2c. Emissive（除 MI_R9_GlowFlora 外全部严格返回 0；荧光伞菌在菌褶与薄缘绽放优雅冷青/淡碧柔和呼吸微光！）
leaf_emissive = mg.custom(
    """
float str = clamp(EmisStr, 0.0, 4.0);
if (str <= 0.001 || Mode < 11.5) return float3(0.0, 0.0, 0.0);
float id = saturate(LeafID);
if (id < 0.28) return float3(0.0, 0.0, 0.0); // 基部绒苔与幼蕨严格不发光！
float uvY = saturate(UV.y);
float inst = saturate(InstRand);
float pulse = 0.86 + 0.14 * sin(TimeSec * 1.45 + inst * 6.28318);
float3 glowHue = lerp(float3(0.24, 0.94, 0.98), float3(0.22, 0.98, 0.70), inst);
float mask = 0.0;
if (id >= 0.85) {
    // 发光菌褶核心（优雅柔和不爆死）
    mask = 1.00;
} else if (id >= 0.60) {
    // 菌盖边缘柔和透出微光晕
    mask = 0.18 + 0.42 * smoothstep(0.35, 0.96, uvY);
} else {
    // 菌柄近帽颈微弱泛光
    mask = 0.22 * smoothstep(0.40, 0.98, uvY);
}
return glowHue * (str * mask * pulse);
""",
    dict(
        EmisStr=emissive_strength,
        Mode=species_mode,
        LeafID=vcol_r,
        UV=uv0,
        InstRand=pir,
        TimeSec=time_node,
    ),
    3,
)
mg.setout(leaf_emissive, "EMISSIVE_COLOR")

# 2d. R9 Round 2 全面去塑料感粗糙度与高光收束（抬高至 0.58..0.84 哑光蜡质丝绒，Specular 收束至 0.12..0.28！）
# 之所以大幅抬高正面粗糙度并压低高光：
# 旧版正面 Roughness=0.30..0.40 + Specular=0.46 在强蓝天光下将所有树叶/草/松针/樱花反射成发白青塑料片！
leaf_roughness = mg.custom(
    """
float id = saturate(LeafID);
float t = clamp(Thick, 0.10, 1.00);
float vein = smoothstep(0.26, 0.72, t);
float rJit = (id - 0.5) * 0.08;
if (Mode >= 10.5 && Mode < 11.5 && id < 0.34) {
    // 浮水睡莲叶面保留润泽水膜，花瓣则走丝绒哑光
    return (TwoSign < 0.0) ? 0.74 : 0.28;
}
if (Mode >= 9.5 && Mode < 10.5 && id > 0.66) {
    // 羽毛苇穗高度哑光蓬松绒感，绝不反射蓝天高光变灰白
    return 0.86;
}
if (Mode >= 5.5 && Mode < 6.5) {
    // 高山针叶 Conifer：天然微哑粗糙散射（彻底消灭荧光薄荷反光圣诞树！）
    return clamp(((TwoSign < 0.0) ? 0.88 : lerp(0.74, 0.84, vein)) + rJit * 0.5, 0.70, 0.90);
}
if ((Mode >= 3.5 && Mode < 4.5) || (Mode >= 8.5 && Mode < 9.5 && id >= 0.32) || (Mode >= 10.5 && Mode < 11.5 && id >= 0.34)) {
    // 山樱花瓣 / 野花与桥花瓣 / 睡莲花瓣：柔和丝绒微哑光（彻底告别橡皮泥与塑料反光！）
    return clamp(((TwoSign < 0.0) ? 0.84 : lerp(0.66, 0.78, vein)) + rJit * 0.5, 0.62, 0.86);
}
if (Mode >= 7.5 && Mode < 8.5) {
    // 阳光草海 GrassClump：丝绒哑光草面（消除青白反光塑料草！）
    if (id > 0.76) return 0.84;
    return clamp(((TwoSign < 0.0) ? 0.82 : lerp(0.64, 0.76, vein)) + rJit * 0.6, 0.60, 0.86);
}
if (TwoSign < 0.0) {
    return clamp(lerp(0.78, 0.88, vein) + rJit * 0.5, 0.74, 0.90);
}
// 乔木阔叶/红枫/银杏/金树/常春藤：自然哑光微蜡质分化（0.58..0.72），零塑料油光！
return clamp(lerp(0.58, 0.72, vein) + rJit * 0.6, 0.56, 0.76);
""",
    dict(Mode=species_mode, LeafID=vcol_r, Thick=thickness_node, TwoSign=two_sign),
    1,
)
mg.setout(leaf_roughness, "ROUGHNESS")

leaf_specular = mg.custom(
    """
float id = saturate(LeafID);
float ao = lerp(0.36, 1.00, saturate(CavityAO));
float baseSpec = (TwoSign < 0.0) ? 0.12 : 0.24;
if (Mode >= 5.5 && Mode < 6.5) baseSpec = 0.14;                                        // 冷杉低高光
else if (Mode >= 9.5 && Mode < 10.5 && id > 0.66) baseSpec = 0.10;                     // 羽毛苇穗极低高光
else if (Mode >= 7.5 && Mode < 8.5) baseSpec = 0.18;                                   // 草海柔和丝绒
else if ((Mode >= 3.5 && Mode < 4.5) || (Mode >= 8.5 && Mode < 9.5 && id >= 0.32)) baseSpec = 0.20; // 花瓣丝绒
else if (Mode >= 10.5 && Mode < 11.5 && id < 0.34 && TwoSign > 0.0) baseSpec = 0.56;   // 睡莲润泽水膜
return clamp(baseSpec * ao, 0.06, 0.58);
""",
    dict(Mode=species_mode, LeafID=vcol_r, CavityAO=vcol_g, TwoSign=two_sign),
    1,
)
mg.setout(leaf_specular, "SPECULAR")

# 2e. 切线空间叶脉/平行叶纹法线（强化脉纹微凹凸质感，远景 22..48m 平滑收平防闪烁）
leaf_normal = mg.custom(
    """
float camDistM = length(WorldPos - CamPos) * 0.01;
float distFade = 1.0 - smoothstep(22.0, 48.0, camDistM);
float amp = ((TwoSign < 0.0) ? 1.25 : 1.05) * distFade;
float3 n = float3(NormSample.x * amp, NormSample.y * amp, max(NormSample.z, 0.25));
return normalize(n);
""",
    dict(NormSample=leaf_norm_sample, TwoSign=two_sign, WorldPos=world_pos, CamPos=cam_pos),
    3,
)
mg.setout(leaf_normal, "NORMAL")

# 2f. 烘焙内膛/根部 AO
leaf_ao = mg.custom(
    """
float ao = lerp(0.32, 1.00, saturate(CavityAO));
float veinCrease = lerp(0.93, 1.00, 1.0 - smoothstep(0.25, 0.80, clamp(Thick, 0.10, 1.00)) * 0.40);
return clamp(ao * veinCrease, 0.28, 1.0);
""",
    dict(CavityAO=vcol_g, Thick=thickness_node),
    1,
)
mg.setout(leaf_ao, "AMBIENT_OCCLUSION")

# 2g. 根锁轻柔风场 WPO（严格乘 VCol.B，>= 80m 彻底归零防 VSM 失效风暴）
leaf_wpo = mg.custom(
    """
float w = saturate(WindWeight);
if (w <= 0.001) return float3(0.0, 0.0, 0.0);

float camDistM = length(WorldPos - CamPos) * 0.01;
float distFade = 1.0 - smoothstep(42.0, 80.0, camDistM);
if (distFade <= 0.001) return float3(0.0, 0.0, 0.0);

float strength = clamp(WindStr, 0.0, 2.5);
float2 dir2 = normalize(float2(WindDir.x, WindDir.y) + float2(0.0001, 0.0));
float2 perp2 = float2(-dir2.y, dir2.x);
float phase = frac(LeafID * 3.71 + InstRand * 5.13) * 6.2831853;
float2 posM = WorldPos.xy * 0.01;
float spatial = dot(posM, dir2);

float gust = 0.65 + 0.35 * sin(TimeSec * 0.85 - spatial * 0.14 + phase * 0.4);
float sway = sin(TimeSec * 1.55 - spatial * 0.22 + phase) * 2.5 * w * gust;
float crossSway = sin(TimeSec * 1.18 + phase * 1.7 + spatial * 0.16) * 1.0 * w;
float flutter = sin(TimeSec * 3.8 + dot(WorldPos * 0.08, float3(1.3, 1.9, 1.1)) + phase * 2.1) * 0.50 * w * gust;
float2 horiz = dir2 * sway + perp2 * crossSway;
return (float3(horiz.x, horiz.y, -abs(sway) * 0.10) + NormalWS * flutter) * strength * distFade;
""",
    dict(
        WindWeight=vcol_b,
        LeafID=vcol_r,
        InstRand=pir,
        WorldPos=world_pos,
        CamPos=cam_pos,
        TimeSec=time_node,
        NormalWS=normal_ws,
        WindStr=wind_strength,
        WindDir=wind_dir,
    ),
    3,
)
mg.setout(leaf_wpo, "WORLD_POSITION_OFFSET")

graph.recompile_material(mat_leaf)
mg.done()

# 更新 8 套 R8 乔木/灌木/藤叶 MIC（全部落 /Game/Runtime/FoliageR8/，零路径破坏）
make_mic(mat_leaf, DEST_R8, "MI_R8_MapleLeaf",     {"SpeciesMode": 0.0, "BacklitStrength": 1.32, "FuzzStrength": 0.20, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_GinkgoLeaf",    {"SpeciesMode": 1.0, "BacklitStrength": 1.30, "FuzzStrength": 0.18, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_IvyLeaf",       {"SpeciesMode": 2.0, "BacklitStrength": 1.12, "FuzzStrength": 0.24, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_BroadleafLeaf", {"SpeciesMode": 3.0, "BacklitStrength": 1.28, "FuzzStrength": 0.20, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_SakuraLeaf",    {"SpeciesMode": 4.0, "BacklitStrength": 1.42, "FuzzStrength": 0.26, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_GoldenLeaf",    {"SpeciesMode": 5.0, "BacklitStrength": 1.35, "FuzzStrength": 0.20, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_ConiferLeaf",   {"SpeciesMode": 6.0, "BacklitStrength": 0.80, "FuzzStrength": 0.16, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R8, "MI_R8_ShrubLeaf",     {"SpeciesMode": 7.0, "BacklitStrength": 1.18, "FuzzStrength": 0.22, "EmissiveStrength": 0.0})

# 新增 5 套 R9 有机实体地被 MIC（产出至 /Game/Runtime/FloraR9/）
make_mic(mat_leaf, DEST_R9, "MI_R9_GrassClump", {"SpeciesMode":  8.0, "BacklitStrength": 1.32, "WindStrength": 0.85, "FuzzStrength": 0.18, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R9, "MI_R9_Wildflower", {"SpeciesMode":  9.0, "BacklitStrength": 1.32, "WindStrength": 0.72, "FuzzStrength": 0.22, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R9, "MI_R9_ReedClump",  {"SpeciesMode": 10.0, "BacklitStrength": 1.42, "WindStrength": 1.10, "FuzzStrength": 0.24, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R9, "MI_R9_WaterLily",  {"SpeciesMode": 11.0, "BacklitStrength": 1.25, "WindStrength": 0.22, "FuzzStrength": 0.16, "EmissiveStrength": 0.0})
make_mic(mat_leaf, DEST_R9, "MI_R9_GlowFlora",  {"SpeciesMode": 12.0, "BacklitStrength": 0.92, "WindStrength": 0.18, "FuzzStrength": 0.18, "EmissiveStrength": 0.58})


# ============================================================================
# 3. M_R8_BarkStem（无缝纵裂树皮 / 老木质藤茎，BLEND_OPAQUE + MSM_DefaultLit）
# ============================================================================
mg.folder(DEST_R8)
mg.start("M_R8_BarkStem", twosided=False)
mat_bark = mg.mat
mg.settings(
    mat_bark,
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
    tangent_space_normal=True,
    two_sided=False,
    used_with_nanite=True,
    used_with_instanced_static_meshes=True,
)

b_uv0 = mg.node("TextureCoordinate", coordinate_index=0)
b_vcol = mg.node("VertexColor")
b_vcol_r = (b_vcol, "R")
b_vcol_g = (b_vcol, "G")
b_mode = mg.node("ScalarParameter", parameter_name="BarkMode", default_value=0.0)
b_moss_hint = mg.node("ScalarParameter", parameter_name="MossHint", default_value=0.18)
b_tiling = mg.node("ScalarParameter", parameter_name="UVTiling", default_value=1.0)
b_normal_ws = mg.node("VertexNormalWS")

b_scaled_uv = mg.custom("return UV * max(Tiling, 0.1);", dict(UV=b_uv0, Tiling=b_tiling), 2)
b_data_sample = mg.node(
    "TextureSample",
    texture=bark_data_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
)
mg.wire(b_scaled_uv, b_data_sample, "UVs")

b_norm_uv = tile_uv_expr(b_scaled_uv, b_mode)
b_norm_sample = mg.node(
    "TextureSample",
    texture=bark_norm_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
)
mg.wire(b_norm_uv, b_norm_sample, "UVs")

b_height = mg.custom(
    """
if (Mode < 0.5 || (Mode >= 2.5 && Mode < 3.5) || (Mode >= 5.5 && Mode < 6.5)) return Data.r;
if (Mode < 1.5 || (Mode >= 4.5 && Mode < 5.5)) return Data.g;
return Data.b;
""",
    dict(Mode=b_mode, Data=b_data_sample),
    1,
)

bark_base = mg.custom(
    """
// R9 Round 2 彻底告别焦黑塑料棍！全 8 种树皮与藤茎线性反照率抬升至真实物理木纹区间，
// 强化深纵裂沟壑与皮脊明暗对比 + 柔和地衣微苔斑点，令红枫/银杏/樱花/古藤树皮经得起近景特写！
float h = saturate(H);
float g = saturate(Grain);
float ao = lerp(0.58, 1.00, saturate(CavityAO));
float age = saturate(AgeID);

float3 darkCol;
float3 ridgeCol;
if (Mode < 0.5) {
    // 0 Maple：温润银灰棕微暖红槭皮
    darkCol  = float3(0.145, 0.114, 0.094);
    ridgeCol = float3(0.385, 0.320, 0.265);
} else if (Mode < 1.5) {
    // 1 Ginkgo：苍劲浅灰褐古银杏纵裂软木皮
    darkCol  = float3(0.170, 0.146, 0.118);
    ridgeCol = float3(0.440, 0.388, 0.312);
} else if (Mode < 2.5) {
    // 2 VineStem（供 @r9-vines-art 拱门/石桥老木藤！）：温润古木灰褐纤维皮
    darkCol  = float3(0.140, 0.112, 0.082);
    ridgeCol = float3(0.360, 0.295, 0.215);
} else if (Mode < 3.5) {
    // 3 Broadleaf：温润浅褐灰橡榉皮
    darkCol  = float3(0.155, 0.132, 0.104);
    ridgeCol = float3(0.405, 0.352, 0.282);
} else if (Mode < 4.5) {
    // 4 Sakura：暖红棕紫铜山樱皮
    darkCol  = float3(0.175, 0.112, 0.098);
    ridgeCol = float3(0.415, 0.278, 0.232);
} else if (Mode < 5.5) {
    // 5 Golden：温雅银白桦/淡金木皮
    darkCol  = float3(0.340, 0.315, 0.272);
    ridgeCol = float3(0.660, 0.620, 0.545);
} else if (Mode < 6.5) {
    // 6 Conifer：暖赤棕高山松鳞片皮
    darkCol  = float3(0.168, 0.100, 0.064);
    ridgeCol = float3(0.425, 0.262, 0.162);
} else {
    // 7 Shrub：暖棕褐林下灌木皮
    darkCol  = float3(0.145, 0.125, 0.084);
    ridgeCol = float3(0.355, 0.305, 0.210);
}

// 沟壑深沉、皮脊宽亮，加上纤维颗粒破除单调平滑
float ridgeMix = smoothstep(0.18, 0.80, h);
float3 col = lerp(darkCol, ridgeCol, ridgeMix) * (0.86 + g * 0.28);
float upMask = saturate(normalize(NormalWS).z * 0.65 + 0.35);
float mossMask = smoothstep(0.48, 0.14, h) * upMask * clamp(MossHint, 0.0, 0.55) * (0.65 + age * 0.55);
col = lerp(col, float3(0.072, 0.185, 0.028), mossMask);
return clamp(col * ao, 0.045, 0.72);
""",
    dict(
        Mode=b_mode,
        H=b_height,
        Grain=(b_data_sample, "A"),
        CavityAO=b_vcol_g,
        AgeID=b_vcol_r,
        NormalWS=b_normal_ws,
        MossHint=b_moss_hint,
    ),
    3,
)
mg.setout(bark_base, "BASE_COLOR")

bark_rough = mg.custom("return clamp(lerp(0.95, 0.80, saturate(H)), 0.78, 0.96);", dict(H=b_height), 1)
mg.setout(bark_rough, "ROUGHNESS")
mg.setout(0.18, "SPECULAR")
bark_norm_boost = mg.custom(
    "return normalize(float3(Nrm.x * 1.30, Nrm.y * 1.30, max(Nrm.z, 0.22)));",
    dict(Nrm=b_norm_sample),
    3,
)
mg.setout(bark_norm_boost, "NORMAL")
bark_ao = mg.custom(
    "return clamp(lerp(0.46, 1.00, saturate(CavityAO)) * lerp(0.60, 1.00, saturate(H)), 0.32, 1.0);",
    dict(CavityAO=b_vcol_g, H=b_height),
    1,
)
mg.setout(bark_ao, "AMBIENT_OCCLUSION")

graph.recompile_material(mat_bark)
mg.done()

make_mic(mat_bark, DEST_R8, "MI_R8_MapleBark",     {"BarkMode": 0.0, "MossHint": 0.16, "UVTiling": 2.0})
make_mic(mat_bark, DEST_R8, "MI_R8_GinkgoBark",    {"BarkMode": 1.0, "MossHint": 0.14, "UVTiling": 2.0})
make_mic(mat_bark, DEST_R8, "MI_R8_VineStem",      {"BarkMode": 2.0, "MossHint": 0.28, "UVTiling": 3.0})
make_mic(mat_bark, DEST_R8, "MI_R8_BroadleafBark", {"BarkMode": 3.0, "MossHint": 0.18, "UVTiling": 2.0})
make_mic(mat_bark, DEST_R8, "MI_R8_SakuraBark",    {"BarkMode": 4.0, "MossHint": 0.16, "UVTiling": 2.0})
make_mic(mat_bark, DEST_R8, "MI_R8_GoldenBark",    {"BarkMode": 5.0, "MossHint": 0.10, "UVTiling": 2.0})
make_mic(mat_bark, DEST_R8, "MI_R8_ConiferBark",   {"BarkMode": 6.0, "MossHint": 0.18, "UVTiling": 2.2})
make_mic(mat_bark, DEST_R8, "MI_R8_ShrubBark",     {"BarkMode": 7.0, "MossHint": 0.22, "UVTiling": 2.5})


# ============================================================================
# 4. M_R8_StoneMossTest（保持石灯柱/石拱门验证主材质完整无破损）
# ============================================================================
mg.folder(DEST_R8)
mg.start("M_R8_StoneMossTest", twosided=False)
mat_stone = mg.mat
mg.settings(
    mat_stone,
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
    tangent_space_normal=True,
    two_sided=False,
    used_with_nanite=True,
    used_with_instanced_static_meshes=True,
)

s_wp = mg.node("WorldPosition")
s_normal_ws = mg.node("VertexNormalWS")
s_vcol = mg.node("VertexColor")
s_vcol_g = (s_vcol, "G")
dtns = mg.node("DistanceToNearestSurface")
s_use_df = mg.node("ScalarParameter", parameter_name="UseDistanceField", default_value=0.0)
s_contact_cm = mg.node("ScalarParameter", parameter_name="ContactDistCm", default_value=22.0)
s_moss_str = mg.node("ScalarParameter", parameter_name="MossStrength", default_value=0.85)
s_anchor_ws = mg.node("VectorParameter", parameter_name="MossAnchorWS", default_value=u.LinearColor(0.0, 0.0, 0.0, 0.0))
s_anchor_rad = mg.node("ScalarParameter", parameter_name="MossAnchorRadiusCm", default_value=140.0)

s_noise_sample = mg.node(
    "TextureSample",
    texture=bark_data_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
)
s_noise_uv = mg.custom("return WorldPos.xy * 0.0045 + float2(WorldPos.z * 0.0021, 0.0);", dict(WorldPos=s_wp), 2)
mg.wire(s_noise_uv, s_noise_sample, "UVs")

moss_factor = mg.custom(
    """
float n = saturate(NoiseA * 0.7 + NoiseTex.r * 0.3);
float upFace = smoothstep(0.15, 0.75, normalize(NormalWS).z);
float contactAO = 1.0 - saturate(CavityAO);
float dfDist = max(DFDist, 0.0);
float dfContact = 1.0 - smoothstep(0.0, max(ContactCm, 2.0), dfDist);
float anchorDist = length(WorldPos - AnchorWS.rgb);
float anchorMask = (AnchorRad > 1.0) ? (1.0 - smoothstep(AnchorRad * 0.25, AnchorRad, anchorDist)) : 0.0;
float fallback = saturate(max(contactAO * 1.15, anchorMask * 0.72) + upFace * 0.28);
float rawContact = (UseDF > 0.5) ? max(dfContact, contactAO * 0.35) : fallback;
float edgeNoise = smoothstep(0.28, 0.78, rawContact + (n - 0.5) * 0.42);
return clamp(edgeNoise * clamp(MossStr, 0.0, 1.0), 0.0, 1.0);
""",
    dict(
        NoiseTex=s_noise_sample,
        NoiseA=(s_noise_sample, "A"),
        NormalWS=s_normal_ws,
        CavityAO=s_vcol_g,
        DFDist=dtns,
        ContactCm=s_contact_cm,
        UseDF=s_use_df,
        WorldPos=s_wp,
        AnchorWS=s_anchor_ws,
        AnchorRad=s_anchor_rad,
        MossStr=s_moss_str,
    ),
    1,
)

stone_base = mg.custom(
    """
float n = saturate(NoiseA * 0.65 + NoiseTex.g * 0.35);
float3 dryStone = lerp(float3(0.22, 0.215, 0.20), float3(0.32, 0.305, 0.28), n);
float wetHalo = smoothstep(0.06, 0.42, Moss);
float3 wetStone = dryStone * lerp(1.0, 0.56, wetHalo);
float3 mossCol = lerp(float3(0.052, 0.135, 0.032), float3(0.115, 0.225, 0.046), n);
float mossCover = smoothstep(0.28, 0.78, Moss);
return clamp(lerp(wetStone, mossCol, mossCover), 0.015, 0.44);
""",
    dict(NoiseTex=s_noise_sample, NoiseA=(s_noise_sample, "A"), Moss=moss_factor),
    3,
)
mg.setout(stone_base, "BASE_COLOR")

stone_rough = mg.custom(
    """
float wetHalo = smoothstep(0.05, 0.36, Moss);
float mossCover = smoothstep(0.32, 0.80, Moss);
float r = lerp(0.82, 0.28, wetHalo);
return clamp(lerp(r, 0.76, mossCover), 0.24, 0.88);
""",
    dict(Moss=moss_factor),
    1,
)
mg.setout(stone_rough, "ROUGHNESS")

stone_spec = mg.custom(
    """
float wetHalo = smoothstep(0.05, 0.36, Moss);
float mossCover = smoothstep(0.32, 0.80, Moss);
return clamp(lerp(lerp(0.32, 0.62, wetHalo), 0.22, mossCover), 0.18, 0.68);
""",
    dict(Moss=moss_factor),
    1,
)
mg.setout(stone_spec, "SPECULAR")

graph.recompile_material(mat_stone)
mg.done()


# ============================================================================
# 5. M_R9_MossRock + MI_R9_MossRock（/Game/Runtime/FloraR9/：世界空间三平面层理片岩 + 顶面青苔！）
# 之所以使用世界空间三平面（tangent_space_normal=False）双频采样 T_R9_RockDetail/T_R9_RockNormal：
# 同一资产既作 0.5m 溪岸鹅卵片岩又作 18m 峡谷悬崖巨岩，三平面彻底消除大尺度拉伸与接缝，
# 法线 Z 与 VCol.G 共同驱动阳光翡翠顶面绒苔与湿岩过渡带，严密对标参考片左侧雕塑岩块！
# ============================================================================
mg.folder(DEST_R9)
mg.start("M_R9_MossRock", twosided=False)
mat_rock = mg.mat
mg.settings(
    mat_rock,
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
    # 设为世界空间法线，直接输出三平面融合后的精确世界法线，消除任何 UV 切线接缝！
    tangent_space_normal=False,
    two_sided=False,
    used_with_nanite=True,
    used_with_instanced_static_meshes=True,
)

r_wp = mg.node("WorldPosition")
r_nws = mg.node("VertexNormalWS")
r_vcol = mg.node("VertexColor")
r_vcol_r = (r_vcol, "R")
r_vcol_g = (r_vcol, "G")
r_pir = mg.node("PerInstanceRandom")

r_det_obj = mg.node(
    "TextureObject",
    texture=rock_detail_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
)
r_nrm_obj = mg.node(
    "TextureObject",
    texture=rock_norm_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
)

r_macro_scale = mg.node("ScalarParameter", parameter_name="MacroScale", default_value=0.0042)
r_detail_scale = mg.node("ScalarParameter", parameter_name="DetailScale", default_value=0.0220)
r_micro_scale = mg.node("ScalarParameter", parameter_name="MicroScale", default_value=0.0680)
r_moss_str = mg.node("ScalarParameter", parameter_name="MossStrength", default_value=0.68)
r_norm_str = mg.node("ScalarParameter", parameter_name="NormalStrength", default_value=1.55)

# R9 Round 2 三频三平面综合采样（Macro + Detail + Micro）：返回 float4(rockHeight, crackMask, grain, mossMask)
# 之所以加入高频 MicroScale(0.068 ≈ 15cm 周期) 并在顶棱凸脊主动排斥青苔：
# 旧版低频采样在 0.8m 溪石上只扫到一片平滑噪波，叠加 N.z 直接切出难看的“平顶抹茶奶油帽”！
# 新算法令锐利暖灰岩棱破苔而出，鲜苔自然斑驳盘踞在裂隙与局部缓阶上，彻底去布丁去塑料！
rock_tri_data = mg.custom(
    """
float3 N = normalize(NormalWS);
float3 w = pow(abs(N), 5.0);
w /= max(w.x + w.y + w.z, 1e-4);

float3 pA = WorldPos * max(MacroS, 0.0002);
float3 pB = WorldPos * max(DetailS, 0.0005);
float3 pC = WorldPos * max(MicroS, 0.0010);

float4 dXYa = Texture2DSample(DetTex, DetTexSampler, pA.xy);
float4 dXZa = Texture2DSample(DetTex, DetTexSampler, pA.xz);
float4 dYZa = Texture2DSample(DetTex, DetTexSampler, pA.yz);
float4 macroD = dXYa * w.z + dXZa * w.y + dYZa * w.x;

float4 dXYb = Texture2DSample(DetTex, DetTexSampler, pB.xy);
float4 dXZb = Texture2DSample(DetTex, DetTexSampler, pB.xz);
float4 dYZb = Texture2DSample(DetTex, DetTexSampler, pB.yz);
float4 detailD = dXYb * w.z + dXZb * w.y + dYZb * w.x;

float4 dXYc = Texture2DSample(DetTex, DetTexSampler, pC.xy);
float4 dXZc = Texture2DSample(DetTex, DetTexSampler, pC.xz);
float4 dYZc = Texture2DSample(DetTex, DetTexSampler, pC.yz);
float4 microD = dXYc * w.z + dXZc * w.y + dYZc * w.x;

float rockH = saturate(macroD.r * 0.42 + detailD.r * 0.36 + microD.r * 0.22);
float crack = saturate(macroD.g * 0.38 + detailD.g * 0.38 + microD.g * 0.24);
float grain = saturate(detailD.b * 0.45 + microD.b * 0.55);

// Round 3 彻底根除“平顶抹茶绿帽”：大幅降低 N.z 权重（0.76->0.40）并抬高起苔门槛（0.46->0.64），
// 让 65%~75% 岩顶直接裸露粗糙风化石本身，仅在裂隙与局部高频阴阶藏匿 25%~35% 斑驳深森苔！
float cav = saturate(CavityAO);
float ridgeBare = smoothstep(0.46, 0.78, rockH) * smoothstep(0.50, 0.82, cav);
float patchNoise = (microD.a * 0.56 + detailD.a * 0.30 + macroD.a * 0.14);
float crevicePocket = (1.0 - crack) * 0.34;
float upScore = saturate(N.z) * 0.40 + patchNoise * 0.62 + crevicePocket - ridgeBare * 0.54 + (saturate(InstRand) - 0.5) * 0.18;
float moss = smoothstep(0.64, 0.86, upScore) * clamp(MossStr, 0.0, 1.0);
return float4(rockH, crack, grain, moss);
""",
    dict(
        DetTex=r_det_obj,
        WorldPos=r_wp,
        NormalWS=r_nws,
        CavityAO=r_vcol_g,
        InstRand=r_pir,
        MacroS=r_macro_scale,
        DetailS=r_detail_scale,
        MicroS=r_micro_scale,
        MossStr=r_moss_str,
    ),
    4,
)

# 世界空间三频三平面法线合成（让每颗溪石与巨崖都有犀利矿物雕塑凹凸！）
rock_world_normal = mg.custom(
    """
float3 N = normalize(NormalWS);
float3 w = pow(abs(N), 5.0);
w /= max(w.x + w.y + w.z, 1e-4);

float3 pA = WorldPos * max(MacroS, 0.0002);
float3 pB = WorldPos * max(DetailS, 0.0005);
float3 pC = WorldPos * max(MicroS, 0.0010);

float2 nXYa = Texture2DSample(NrmTex, NrmTexSampler, pA.xy).xy * 2.0 - 1.0;
float2 nXZa = Texture2DSample(NrmTex, NrmTexSampler, pA.xz).xy * 2.0 - 1.0;
float2 nYZa = Texture2DSample(NrmTex, NrmTexSampler, pA.yz).xy * 2.0 - 1.0;

float2 nXYb = Texture2DSample(NrmTex, NrmTexSampler, pB.xy).xy * 2.0 - 1.0;
float2 nXZb = Texture2DSample(NrmTex, NrmTexSampler, pB.xz).xy * 2.0 - 1.0;
float2 nYZb = Texture2DSample(NrmTex, NrmTexSampler, pB.yz).xy * 2.0 - 1.0;

float2 nXYc = Texture2DSample(NrmTex, NrmTexSampler, pC.xy).xy * 2.0 - 1.0;
float2 nXZc = Texture2DSample(NrmTex, NrmTexSampler, pC.xz).xy * 2.0 - 1.0;
float2 nYZc = Texture2DSample(NrmTex, NrmTexSampler, pC.yz).xy * 2.0 - 1.0;

float moss = saturate(TriData.a);
float str = clamp(NrmStr, 0.0, 2.5) * lerp(1.0, 0.50, moss);
float2 tXY = (nXYa * 0.42 + nXYb * 0.36 + nXYc * 0.22) * str;
float2 tXZ = (nXZa * 0.42 + nXZb * 0.36 + nXZc * 0.22) * str;
float2 tYZ = (nYZa * 0.42 + nYZb * 0.36 + nYZc * 0.22) * str;

float3 worldXY = normalize(float3(tXY.x + N.x, tXY.y + N.y, N.z));
float3 worldXZ = normalize(float3(tXZ.x + N.x, N.y, tXZ.y + N.z));
float3 worldYZ = normalize(float3(N.x, tYZ.x + N.y, tYZ.y + N.z));
return normalize(worldXY * w.z + worldXZ * w.y + worldYZ * w.x);
""",
    dict(
        NrmTex=r_nrm_obj,
        WorldPos=r_wp,
        NormalWS=r_nws,
        TriData=rock_tri_data,
        MacroS=r_macro_scale,
        DetailS=r_detail_scale,
        MicroS=r_micro_scale,
        NrmStr=r_norm_str,
    ),
    3,
)
mg.setout(rock_world_normal, "NORMAL")

rock_base_color = mg.custom(
    """
float h = saturate(TriData.r);
float crack = saturate(TriData.g);
float grain = saturate(TriData.b);
float moss = saturate(TriData.a);
float cav = saturate(CavityAO);
float minR = saturate(MineralR);
float inst = saturate(InstRand);

// R9 Round 2 彻底告别深藏青蓝布丁！转为真实风化暖灰花岗岩 / 暖褐层理片岩（R > G > B，
// 在 UE 蓝天环境光阴影下恰好呈现高级清冷石灰蓝而非廉价藏青蓝！）
float3 warmGranite = lerp(float3(0.145, 0.138, 0.126), float3(0.385, 0.365, 0.335), h);
float3 warmSchist  = lerp(float3(0.185, 0.155, 0.125), float3(0.435, 0.378, 0.312), h);
float3 rockCol = lerp(warmGranite, warmSchist, saturate(inst * 0.60 + minR * 0.40));
rockCol *= (0.82 + grain * 0.36);
// 锐利岩缝压暗凸显地质层理，凸起棱刃自然提亮
rockCol *= lerp(0.38, 1.08, crack) * lerp(0.52, 1.08, cav);

// 湿润青苔缘微压暗 + 写实深沉潮湿森苔（彻底告别荧光抹茶奶油绿！）
float wetRim = smoothstep(0.08, 0.42, moss);
rockCol *= lerp(1.0, 0.76, wetRim);
float3 mossCol = lerp(float3(0.020, 0.092, 0.014), float3(0.085, 0.210, 0.020), saturate(grain * 0.55 + cav * 0.45));
float mossCover = smoothstep(0.32, 0.78, moss);
return clamp(lerp(rockCol, mossCol, mossCover), 0.022, 0.56);
""",
    dict(TriData=rock_tri_data, CavityAO=r_vcol_g, MineralR=r_vcol_r, InstRand=r_pir),
    3,
)
mg.setout(rock_base_color, "BASE_COLOR")

rock_roughness = mg.custom(
    """
float h = saturate(TriData.r);
float moss = saturate(TriData.a);
float wetRim = smoothstep(0.05, 0.36, moss);
float mossCover = smoothstep(0.28, 0.74, moss);
// 哑光粗粝写实岩石（0.80..0.94），告别塑料湿亮布丁！
float rockR = lerp(0.94, 0.80, h);
float wetR = lerp(rockR, 0.64, wetRim);
return clamp(lerp(wetR, 0.88, mossCover), 0.60, 0.96);
""",
    dict(TriData=rock_tri_data),
    1,
)
mg.setout(rock_roughness, "ROUGHNESS")

rock_spec = mg.custom(
    """
float moss = saturate(TriData.a);
float wetRim = smoothstep(0.05, 0.36, moss);
float mossCover = smoothstep(0.28, 0.74, moss);
return clamp(lerp(lerp(0.24, 0.34, wetRim), 0.16, mossCover), 0.14, 0.38);
""",
    dict(TriData=rock_tri_data),
    1,
)
mg.setout(rock_spec, "SPECULAR")

rock_ao = mg.custom(
    "return clamp(lerp(0.38, 1.00, saturate(CavityAO)) * lerp(0.50, 1.00, saturate(TriData.g)), 0.24, 1.0);",
    dict(CavityAO=r_vcol_g, TriData=rock_tri_data),
    1,
)
mg.setout(rock_ao, "AMBIENT_OCCLUSION")

graph.recompile_material(mat_rock)
mg.done()

make_mic(
    mat_rock,
    DEST_R9,
    "MI_R9_MossRock",
    {"MacroScale": 0.0042, "DetailScale": 0.0220, "MicroScale": 0.0680, "MossStrength": 0.68, "NormalStrength": 1.55},
)

u.log("SAO_R9_ALL_FLORA_MATERIALS_OK")
