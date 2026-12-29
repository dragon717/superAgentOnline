"""生成梦幻国度多重散射体积云材质 /Game/Runtime/Atmosphere/M_DreamCloud（仅 Mac SM6 使用）。

R9 Round-2 彻底重构（根治 R9 首轮“油画刮刀拉丝片”与“橡皮泥扁煎饼”，直对 参考/有点吓人.mp4 10/10 菜花积云塔）：
1. 为什么彻底淘汰大域扭曲值噪声、改用 3D 各向同性倒置 Worley 球泡堆叠（Isotropic 3D Cellular Cumulus）：
   - 首轮盲审（#179）指出：旧版 1.28 倍大水平域扭曲 + 垂直压扁坐标在俯瞰与斜视下产生强烈旋涡拉丝条纹与橡皮泥切片感，
     且地平线斜视堆满碎云毯抢走湖心塔焦点；
   - 新版严格采用 1:1:1 真实千米各向同性 3D 坐标（LayerHeight=2.60km），通过 3 级 2x2x2 最近邻 3D 倒置 Worley 球泡
     天然堆叠出饱满鼓胀的菜花积云球团，外缘以高频细球泡减法雕刻出蓬松细腻棉花绒毛，彻底消灭任何旋涡拉丝与扁平切片！
2. 为什么加入孤立积云塔门槛与远距柔和收口：
   - 以独立塔核定位大小错落的积云群落，保证全天穹保留 62%~70% 纯净深钴宝石蓝晴空；
   - 保持 multi_scattering_approximation_octave_count=1（严守 Mac DisableCompute=1 零黑三角铁律），
     将 occlusion 调至 0.28、搭配纯净雪白阳面与清冷天蓝灰云腹阴影，雕出参考片级的强烈立体高反差！
"""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'People'))
from material_graph import *
import material_graph as mg

folder('/Game/Runtime/Atmosphere')

start('M_DreamCloud', False)
settings(
    mg.mat,
    material_domain=u.MaterialDomain.MD_VOLUME,
    blend_mode=u.BlendMode.BLEND_ADDITIVE,
    used_with_volumetric_cloud=True,
)

wpos = node('WorldPosition')
time_node = node('Time')
cloud_attr = node('CloudSampleAttribute')
norm_h_pin = (cloud_attr, 'NormAltitudeInLayer')

coverage_p = node('ScalarParameter', parameter_name='CloudCoverage', default_value=0.30)
density_p = node('ScalarParameter', parameter_name='CloudDensity', default_value=0.052)
speed_p = node('ScalarParameter', parameter_name='CloudSpeed', default_value=1.0)
albedo_p = node('VectorParameter', parameter_name='CloudAlbedoTint', default_value=u.LinearColor(1.0, 1.0, 1.0, 1.0))
emissive_p = node('VectorParameter', parameter_name='CloudEmissiveTint', default_value=u.LinearColor(0.0, 0.0, 0.0, 1.0))
rim_tint_p = node('VectorParameter', parameter_name='CloudRimTint', default_value=u.LinearColor(1.0, 0.96, 0.94, 1.0))

# 纯 3D 各向同性球形菜花积云塔生成器：返回 float2(extinction, puffCrest)
extinction_and_bump = custom(
    """
float nh = saturate(NormH);

// 1:1:1 真实千米各向同性 3D 坐标（与 DreamLighting.inl LayerHeight=2.60km 严格对齐），
// 彻底根治水平拉伸煎饼与旋涡油画刮刀条纹！
float2 pKmXY = WPos.xy * 0.00001 + float2(TimeSec * 0.0024 * Speed, TimeSec * 0.0011 * Speed);
float3 p3 = float3(pKmXY.x, pKmXY.y, nh * 2.60);

// 极快 2x2x2 最近邻 3D 倒置 Worley 球泡（8 格抖动球心）：天然长出圆滚饱满的立体菜花棉花球！
#define SAOWORLEY(P, OUTV) { \
    float3 _b = floor((P) - 0.5); \
    float _md = 4.0; \
    [unroll] for (int _z = 0; _z <= 1; ++_z) { \
        [unroll] for (int _y = 0; _y <= 1; ++_y) { \
            [unroll] for (int _x = 0; _x <= 1; ++_x) { \
                float3 _c = _b + float3(_x, _y, _z); \
                float3 _h = frac(sin(float3(dot(_c, float3(127.1, 311.7, 74.7)), \
                                            dot(_c, float3(269.5, 183.3, 246.1)), \
                                            dot(_c, float3(113.5, 271.9, 124.6)))) * 43758.5453); \
                float3 _pt = _c + 0.16 + 0.68 * _h; \
                float3 _d = (P) - _pt; \
                _md = min(_md, dot(_d, _d)); \
            } \
        } \
    } \
    OUTV = saturate(1.0 - sqrt(_md) * 1.12); \
}

// 2D 平滑值噪声用于定位独立积云塔群落（低频干净，不引入高频拉丝噪点）
#define SAOVN2(P2, OUT2) { \
    float2 _i = floor(P2); float2 _f = frac(P2); _f = _f * _f * (3.0 - 2.0 * _f); \
    float _a = frac(sin(dot(_i + float2(0,0), float2(127.1, 311.7))) * 43758.5453); \
    float _b = frac(sin(dot(_i + float2(1,0), float2(127.1, 311.7))) * 43758.5453); \
    float _c = frac(sin(dot(_i + float2(0,1), float2(127.1, 311.7))) * 43758.5453); \
    float _d = frac(sin(dot(_i + float2(1,1), float2(127.1, 311.7))) * 43758.5453); \
    OUT2 = lerp(lerp(_a, _b, _f.x), lerp(_c, _d, _f.x), _f.y); \
}

// 1) 独立积云塔定位包络：每座云塔宽 ~1.6..2.6km，留出 62%~70% 纯净深钴蓝晴空，
//    并仅加极轻（0.16km）扰动破除网格对齐感，绝不产生油画拉丝旋涡！
float m1 = 0.0, m2 = 0.0, m3 = 0.0;
SAOVN2(pKmXY * 0.24 + float2(2.7, 5.1), m1);
SAOVN2(pKmXY * 0.52 + float2(11.3, 3.8), m2);
SAOVN2(pKmXY * 1.05 + float2(6.4, 14.9), m3);
float towerField = saturate(pow(max(m1 * 0.62 + m2 * 0.30 + m3 * 0.08, 1e-4), 1.45) * 1.28);

// 2) 3 级各向同性 3D 菜花球泡（大泡体块 + 中泡攒团 + 细泡棉花绒毛）
float w1 = 0.0, w2 = 0.0, w3 = 0.0;
float3 pW = p3 + float3((m2 - 0.5) * 0.22, (m3 - 0.5) * 0.22, 0.0);
SAOWORLEY(pW * 0.85, w1);
SAOWORLEY(pW * 1.85 + float3(7.3, 2.1, 4.9), w2);
SAOWORLEY(pW * 4.10 + float3(3.1, 11.7, 8.2), w3);
#undef SAOWORLEY
#undef SAOVN2

// 平底蓬顶高耸积云塔高度包络：云核越强窜升越高（nh 最高至 0.94），云底圆润托平
float towerTop = lerp(0.30, 0.94, smoothstep(0.42, 0.80, towerField));
float baseProf = smoothstep(0.03, 0.14, nh);
float topProf  = 1.0 - smoothstep(towerTop - 0.22, towerTop + 0.08, nh);
// 上部略收拢成多峰菜花攒塔，防止顶部齐平切刀
float taper = lerp(1.0, 0.72, smoothstep(0.35, 0.92, nh));
float heightEnv = baseProf * topProf;

// 组合饱满立体球泡：主泡构成厚实菜花凸包，中/细泡在外缘清晰雕出蓬松碎花边
float mainPuff = saturate(w1 * 0.58 + w2 * 0.30 + w3 * 0.12);
float fineErode = saturate(1.0 - (w2 * 0.55 + w3 * 0.45));

// 精确控制晴空负空间（Coverage=0.30 时云占 ~32%，露出 68% 深钴宝石蓝晴空）
float covThresh = lerp(0.82, 0.28, saturate(Coverage));
float shapeRaw = towerField * taper * (0.62 + 0.56 * mainPuff) * heightEnv;
float coreFill = smoothstep(covThresh - 0.04, covThresh + 0.24, shapeRaw);

// 减法球泡雕刻：边缘强蓬松雕刻告别橡皮泥光滑轮廓，内部保留饱满厚实体积
float carved = shapeRaw - fineErode * lerp(0.28, 0.06, coreFill);
float cloud = smoothstep(covThresh - 0.01, covThresh + 0.12, carved);

// 极轻度点缀少量独立小白碎云絮（绝不铺满背景蓝天）
float wispBand = smoothstep(0.18, 0.30, nh) * (1.0 - smoothstep(0.55, 0.70, nh));
float wisp = smoothstep(0.74, 0.88, w1 * 0.55 + w2 * 0.45) * smoothstep(0.36, 0.62, m2) * wispBand * 0.35 * saturate(Coverage * 2.0);

// 远距离（>28km 极低仰角天际线）轻柔衰减密度，彻底消除鸟瞰地平线堆成杂乱碎云毯！
float horizDistKm = length(WPos.xy * 0.00001);
float farCleanFade = 1.0 - 0.42 * smoothstep(26.0, 68.0, horizDistKm);

float finalDensity = saturate((cloud + wisp) * heightEnv) * farCleanFade;
float safeDens = clamp(Density, 0.0, 0.09);
float ext = clamp(finalDensity * safeDens * 2.15 * (0.85 + 0.35 * smoothstep(0.08, 0.60, nh)), 0.0, 0.165);

float puffCrest = saturate(w1 * 0.48 + w2 * 0.34 + w3 * 0.18);
return float2(ext, puffCrest);
""",
    dict(
        WPos=wpos,
        NormH=norm_h_pin,
        TimeSec=time_node,
        Speed=speed_p,
        Coverage=coverage_p,
        Density=density_p,
    ),
    2,
)

extinction_expr = wire(extinction_and_bump, node('ComponentMask', r=True, g=False, b=False, a=False))
puff_crest_expr = wire(extinction_and_bump, node('ComponentMask', r=False, g=True, b=False, a=False))

# 耀眼纯净雪白受光云冠 + 柔和清冷天蓝灰云腹阴影（对标 ref_01/ref_05 高反差雕塑立体感）
albedo_expr = custom(
    """
float nh = saturate(NormH);
float b = saturate(Bump);
float3 safeTint = clamp(Tint, 0.05, 1.0);
float isTwilight = smoothstep(0.10, 0.30, safeTint.b - safeTint.r);

// 晴天与晨曦顶冠保持纯粹雪白，黄昏呈现柔和玫瑰粉紫云顶
float3 brightTop = lerp(float3(1.00, 1.00, 1.00), lerp(safeTint, float3(0.96, 0.80, 0.94), 0.55), isTwilight);
// 球泡暗沟与云底注入清冷天蓝灰阴影（绝不发黄发泥）
float3 coolShadow = lerp(float3(0.74, 0.84, 0.99), float3(0.56, 0.52, 0.84), isTwilight);
float sunCrest = saturate(smoothstep(0.08, 0.46, nh) * 0.62 + smoothstep(0.28, 0.72, b) * 0.55);
return clamp(lerp(brightTop * coolShadow, brightTop, sunCrest), 0.0, 1.0);
""",
    dict(NormH=norm_h_pin, Tint=albedo_p, Bump=puff_crest_expr),
    3,
)

# 极度克制的云底瑞利防死黑托光与边缘银辉（彻底压低防止洗平立体阴影与产生黄昏噪点）
emissive_expr = custom(
    """
float nh = saturate(NormH);
float b = saturate(Bump);
float safeExt = saturate(Ext * 14.0);
float lowerGlow = 1.0 - smoothstep(0.05, 0.42, nh);
float rimBand = smoothstep(0.04, 0.24, safeExt) * (1.0 - smoothstep(0.45, 0.92, safeExt));

float isDay = smoothstep(0.72, 0.94, AlbedoTint.g);
float3 coolLift = float3(0.003, 0.007, 0.018) * isDay * lowerGlow * safeExt;
float3 crestSilver = float3(0.012, 0.014, 0.018) * isDay * smoothstep(0.58, 0.94, b) * rimBand * smoothstep(0.14, 0.76, nh);

float3 baseEm = clamp(EmissiveTint, 0.0, 0.14) * lowerGlow * safeExt;
float3 rimEm  = clamp(RimTint, 0.0, 1.0) * (EmissiveTint.r + EmissiveTint.g + EmissiveTint.b) * rimBand * 0.95;
return clamp(baseEm + rimEm + coolLift + crestSilver, 0.0, 0.22);
""",
    dict(NormH=norm_h_pin, AlbedoTint=albedo_p, EmissiveTint=emissive_p, RimTint=rim_tint_p, Ext=extinction_expr, Bump=puff_crest_expr),
    3,
)

# 严守 octave_count=1 防 Mac DisableCompute=1 云腹黑三角破洞；
# occlusion=0.28 + contribution=0.88 + phase_g=0.68 雕出高反差耀白球冠 + 清冷立体云腹阴影！
vol_adv = node(
    'VolumetricAdvancedMaterialOutput',
    multi_scattering_approximation_octave_count=1,
    const_phase_g=0.68,
    const_phase_g2=-0.28,
    const_phase_blend=0.40,
    const_multi_scattering_contribution=0.88,
    const_multi_scattering_occlusion=0.28,
    const_multi_scattering_eccentricity=0.62,
    ground_contribution=True,
    gray_scale_material=False,
    ray_march_volume_shadow=False,
    clamp_multi_scattering_contribution=True,
)

setout(albedo_expr, 'BASE_COLOR')
setout(emissive_expr, 'EMISSIVE_COLOR')
setout(extinction_expr, 'SUBSURFACE_COLOR')

graph.recompile_material(mg.mat)
done()
u.log('SAO_DREAM_CLOUD_R9_V2_COMPILED_OK')
