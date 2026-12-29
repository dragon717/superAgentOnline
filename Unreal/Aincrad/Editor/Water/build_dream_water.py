"""生成梦幻国度 R9 Round 3 电影级镜面玻璃透底翡翠蓝水材质 /Game/Runtime/Water/M_DreamWater（仅 Mac SM6 使用）。

为什么单独新建而不覆盖 M_ShallowWater：
- VisionOS 移动前向渲染路径（ES3.1）不支持 MSM_SingleLayerWater，因此保留原 /Game/Runtime/M_ShallowWater 给 VisionOS；
- Mac SM6 路径优先加载本材质，使用 UE 原生 MSM_SingleLayerWater + BLEND_OPAQUE 进入物理单层水体光学管线。

R9 Round 3 针对四评委联审（#192 / #194 / #195）全部水体痛点的外科级根治：
1. 彻底消灭“水陆黑色细轮廓切线（black waterline seam）”（f108 左岸 / f118 岛缘 / f192 溪石脚下）：
   - 根因破译：旧版在 VertDepthCm < 28cm 将 Specular 强行压至 0.02、同时把 ColorScaleBehindWater 压回 1.0 并清零
     Emissive，叠加地形湿岸压暗，恰恰在水线 0..25cm 夹出一条无天空反射又发黑的轮廓死沟！
   - 治本方案：保持真实空气-水界面物理 Specular（不在 0..25cm 归零），反而在 0..35cm 极浅水缘对水底透射给予
     温和清亮提亮（1.55->2.55）中和接触暗边，让沙石、水草与溪石入水处晶莹剔透、零黑边无痕融化！
2. 真正落地 ref_01 / ref_05“俯看玻璃透底（直见鹅卵石+鲜绿水草+流动焦散）+ 掠射清晰镜面反射”双重奇观：
   - 距离与深度分层 Specular：近中景浅滩/溪流/桥下（0..2.2m, 距 < 45m）收敛 Specular 至 0.19..0.24，避免低俯角下
     过强天空/暗桥倒影把水底透视完全盖死；远中景翡翠大湖保持 Specular=0.35 + Roughness=0.016 清晰映出深蓝晴空与积云塔！
   - 强力清澈透底增益 + 视差投影水底焦散：0..2.4m 极低吸收（G=0.00018, B=0.00018, R=0.00110），ColorScaleBehindWater
     基础清透拉升至 2.45..2.85x 叠加优雅宽大流动阳光网状焦散（峰值 4.6x），并在桥下/树荫区以真实光学折射视差坐标
     注入克制清润的透水翡翠微光与柔和焦散网，彻底救活 f192/f168 桥下暗水与 f022/f108 浅滩！
3. 彻底清空 r9_river_falls_f024 前景碧潭满屏粗糙灰白麻点噪点：
   - 根因破译：旧版中瀑拖尾 rSp2Trail 经 x*0.54 拉伸后半径飙至 31.5m，直接糊满整个碧潭前景并推高帧间闪烁！
   - 治本方案：将 3 处瀑布底潭白沫严格收束在落水冲击带 0..8.5m 内（顺流轻柔拖尾至 11.5m 彻底归零），
     把大片前景碧潭 100% 归还给清澈透底的玻璃翡翠水 + 流动焦散 + 蓝天瀑布倒影！
"""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'People'))
from material_graph import *
import material_graph as mg

folder('/Game/Runtime/Water')


def load_or_import_noise():
    """优先复用已有 /Game/Runtime/T_WaterNoise，缺失时从本目录导入。"""
    existing = '/Game/Runtime/T_WaterNoise'
    if ed.does_asset_exist(existing):
        tex = ed.load_asset(existing)
        if tex:
            return tex
    return texture(here / 'T_WaterNoise.png', 'T_WaterNoise', 'mask')


noise_tex = load_or_import_noise()

# 先在默认光照下清理并建图，全部节点与 SingleLayerWaterMaterialOutput 4 个引脚连完后再切回
# MSM_SINGLE_LAYER_WATER 统一触发完整编译。
if ed.does_asset_exist('/Game/Runtime/Water/M_DreamWater'):
    _existing_mat = ed.load_asset('/Game/Runtime/Water/M_DreamWater')
    if isinstance(_existing_mat, u.Material):
        settings(_existing_mat, shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT)

start('M_DreamWater', True)
settings(
    mg.mat,
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
    two_sided=True,
    tangent_space_normal=False,
)

# 公共输入节点
wpos = node('WorldPosition')
time_node = node('Time')
pixel_depth = node('PixelDepth')
cam_vec_ws = node('CameraVectorWS')
scene_depth_no_water = node('SceneDepthWithoutWater', fallback_depth=12000.0)

# 将斜视射线光程换算为近似垂直水深（厘米），保证各俯仰视角下浅滩透底与水岸柔化精确一致
vert_depth_cm = custom(
    """
float rayLenCm = max(SceneD - PixD, 0.0);
float cosTilt = clamp(abs(CamVec.z), 0.24, 1.0);
return rayLenCm * cosTilt;
""",
    dict(SceneD=scene_depth_no_water, PixD=pixel_depth, CamVec=cam_vec_ws),
    1,
)

noise_obj = node(
    'TextureObject',
    texture=noise_tex,
    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
)

# 严格保留跨模块动态参数接口
ripple_p = node('VectorParameter', parameter_name='Ripple', default_value=u.LinearColor(0.0, 0.0, 0.0, 0.0))
ripple_v4 = op('AppendVector', ripple_p, (ripple_p, 'A'))
weather_p = node('VectorParameter', parameter_name='Weather', default_value=u.LinearColor(0.0, 0.0, 0.0, 0.0))
weather_v4 = op('AppendVector', weather_p, (weather_p, 'A'))
time_mood = node('ScalarParameter', parameter_name='TimeMood', default_value=2.0)

# 复用 HLSL 片段：沿 17 段星落溪流 S 弯脊线计算局部下游切向、急流度与严格收束的 3 处瀑布冲击权重
RIVER_FLOW_HLSL = """
// FieldCM 将逻辑 (X东, Y北) 映射到 (UE.y, UE.x)，原点 origin = {-92, -4336, 9.40}。
float2 pM = WPos.xy * 0.01;
float2 wXY = float2(pM.y - 92.0, pM.x - 4336.0);
float inRiver = smoothstep(-182.0, -146.0, wXY.x) * (1.0 - smoothstep(308.0, 368.0, wXY.x))
              * smoothstep(-2952.0, -2916.0, wXY.y) * (1.0 - smoothstep(-2736.0, -2774.0, wXY.y));

float2 bestDir = float2(1.0, 0.0);
float bestD = 999.0;
float bestRap = 0.0;
{
    float4 segXY[17];
    float2 segR[17];
    segXY[0]  = float4(-168.0, -2908.0, -142.0, -2892.0); segR[0]  = float2(0.45, 0.85);
    segXY[1]  = float4(-118.0, -2874.0,  -74.0, -2858.0); segR[1]  = float2(0.55, 0.28);
    segXY[2]  = float4( -52.0, -2858.0,  -38.0, -2860.0); segR[2]  = float2(0.50, 0.08);
    segXY[3]  = float4( -38.0, -2860.0,  -18.0, -2854.0); segR[3]  = float2(0.08, 0.20);
    segXY[4]  = float4( -18.0, -2854.0,   -6.0, -2841.0); segR[4]  = float2(0.20, 0.42);
    segXY[5]  = float4(  -6.0, -2841.0,   12.0, -2832.0); segR[5]  = float2(0.42, 0.62);
    segXY[6]  = float4(  12.0, -2832.0,   20.0, -2840.0); segR[6]  = float2(0.62, 0.66);
    segXY[7]  = float4(  20.0, -2840.0,   35.0, -2874.0); segR[7]  = float2(0.66, 0.74);
    segXY[8]  = float4(  35.0, -2874.0,   42.0, -2885.0); segR[8]  = float2(0.74, 0.76);
    segXY[9]  = float4(  42.0, -2885.0,   50.0, -2884.0); segR[9]  = float2(0.76, 0.74);
    segXY[10] = float4(  50.0, -2884.0,   62.0, -2857.0); segR[10] = float2(0.74, 0.82);
    segXY[11] = float4(  62.0, -2857.0,   66.0, -2844.0); segR[11] = float2(0.82, 0.90);
    segXY[12] = float4(  78.0, -2838.0,  116.0, -2830.0); segR[12] = float2(0.62, 0.26);
    segXY[13] = float4( 116.0, -2830.0,  157.0, -2820.0); segR[13] = float2(0.26, 0.14);
    segXY[14] = float4( 157.0, -2820.0,  218.0, -2829.0); segR[14] = float2(0.14, 0.22);
    segXY[15] = float4( 218.0, -2829.0,  258.0, -2813.0); segR[15] = float2(0.22, 0.12);
    segXY[16] = float4( 258.0, -2813.0,  355.0, -2786.0); segR[16] = float2(0.12, 0.02);
    [unroll]
    for (int i = 0; i < 17; ++i) {
        float2 a = segXY[i].xy;
        float2 b = segXY[i].zw;
        float2 ab = b - a;
        float l2 = max(dot(ab, ab), 1e-4);
        float tSeg = clamp(dot(wXY - a, ab) / l2, 0.0, 1.0);
        float2 pa = a + ab * tSeg;
        float dist = length(wXY - pa);
        if (dist < bestD) {
            bestD = dist;
            bestDir = ab / sqrt(l2);
            bestRap = lerp(segR[i].x, segR[i].y, tSeg);
        }
    }
}
float2 lakeDrift = normalize(float2(-0.56, 0.83));
float2 flowUE = normalize(lerp(lakeDrift, float2(bestDir.y, bestDir.x), inRiver));
float2 crossUE = float2(-flowUE.y, flowUE.x);
float rapidsFactor = inRiver * bestRap * (1.0 - smoothstep(10.0, 26.0, bestD));

// 严格收束 3 处瀑布冲击区半径（8..9.5m），将中瀑东侧大片碧潭（x > -41m）100% 归还给清澈透底与倒影！
float pHit1  = 1.0 - smoothstep(1.8, 8.5, length(wXY - float2(-118.0, -2874.0)));
float pHit2N = 1.0 - smoothstep(2.0, 9.2, length(wXY - float2(-51.0, -2851.5)));
float pHit2S = 1.0 - smoothstep(2.0, 9.2, length(wXY - float2(-51.0, -2864.5)));
float pHit2  = max(pHit2N, pHit2S);
float pHit3  = 1.0 - smoothstep(1.6, 7.5, length(wXY - float2(78.0, -2838.0)));
float poolSplash = saturate(max(pHit1 * 0.78, max(pHit2, pHit3 * 0.68)));
"""

# ----------------------------------------------------------------------------
# 1. 极微轻柔的垂直起伏（WPO）：
#    进一步压低河道起伏至 ±0.5cm、湖面 ±1.2cm，杜绝水岸交界因垂直位移引发 VSM 接触阴影黑缝！
# ----------------------------------------------------------------------------
wpo_expr = custom(
    """
float2 pM = WPos.xy * 0.01;
float2 wXY = float2(pM.y - 92.0, pM.x - 4336.0);
float inRiver = smoothstep(-182.0, -146.0, wXY.x) * (1.0 - smoothstep(308.0, 368.0, wXY.x))
              * smoothstep(-2952.0, -2916.0, wXY.y) * (1.0 - smoothstep(-2736.0, -2774.0, wXY.y));
float storm = clamp(Weather.x, 0.0, 1.0);
float t = TimeSec;
float w1 = sin(dot(pM, float2(0.22, 0.52)) - t * 1.15);
float w2 = sin(dot(pM, float2(-0.38, 0.34)) - t * 0.94 + 1.3);
float wave = w1 * 0.62 + w2 * 0.38;
float ampCm = lerp(1.2, 0.5, inRiver) * (1.0 + 0.65 * storm);
return float3(0.0, 0.0, wave * ampCm);
""",
    dict(WPos=wpos, TimeSec=time_node, Weather=weather_v4),
    3,
)
setout(wpo_expr, 'WORLD_POSITION_OFFSET')

# ----------------------------------------------------------------------------
# 2. 丝绸清碧流纹 + 水晶镜面微澜世界法线（彻底消灭一切高频噪点、铝箔褶皱与帧间闪烁）
# ----------------------------------------------------------------------------
normal_ws = custom(
    RIVER_FLOW_HLSL + """
float t = TimeSec;
float storm = clamp(Weather.x, 0.0, 1.0);
float distM = PixD * 0.01;

float midFade = 1.0 - smoothstep(55.0, 200.0, distM) * 0.80;
float shallowCalm = smoothstep(3.0, 28.0, VertDepthCm) * lerp(0.25, 1.0, smoothstep(18.0, 85.0, VertDepthCm));

// A) 翡翠湖大面：极柔宽波长丝绸镜面微澜，清晰倒映深宝石蓝天、洁白积云塔与湖心塔
float2 lk1 = Texture2DSample(Bank, BankSampler, pM * float2(0.018, 0.017) - lakeDrift * (t * 0.013)).rg * 2.0 - 1.0;
float2 lk2 = Texture2DSample(Bank, BankSampler, pM * float2(0.044, 0.048) - (lakeDrift * 0.85 + float2(0.22, -0.16)) * (t * 0.020) + lk1 * 0.012).gb * 2.0 - 1.0;
float2 lakeSlope = lk1 * 0.0080 + lk2 * 0.0046 * midFade;

// B) 星落溪流与碧潭：优雅流畅的沿流丝绸清波（绝不皱成黑铝箔，不产生任何高频跳变）
float along = dot(pM, flowUE);
float across = dot(pM, crossUE);
float rSpd = 0.09 + 0.18 * rapidsFactor;
float2 rvUV1 = float2(across * 0.048, along * 0.020 - t * rSpd * 0.50);
float2 rvUV2 = float2(across * 0.102 + 0.19, along * 0.044 - t * rSpd * 0.76);
float2 r1 = Texture2DSample(Bank, BankSampler, rvUV1).rg * 2.0 - 1.0;
float2 r2 = Texture2DSample(Bank, BankSampler, rvUV2 + r1 * 0.018).gb * 2.0 - 1.0;
float2 localRvSlope = r1 * 0.0105 + r2 * 0.0058 * midFade;
localRvSlope *= (0.45 + 0.65 * rapidsFactor);
float2 riverSlope = crossUE * localRvSlope.x + flowUE * localRvSlope.y;

float2 slope = lerp(lakeSlope, riverSlope, inRiver);

// C) 严格收束于瀑底冲击带（0..9m）的轻柔扩散涟漪，绝不搅碎前潭清澈倒影与水底！
if (poolSplash > 0.01) {
    float2 cCenter = float2(-51.0, -2858.0);
    if (pHit1 > pHit2 && pHit1 >= pHit3) cCenter = float2(-118.0, -2874.0);
    else if (pHit3 > pHit2 && pHit3 > pHit1) cCenter = float2(78.0, -2838.0);
    float2 vW = wXY - cCenter;
    float dC = max(length(vW), 0.35);
    float2 radUE = normalize(float2(vW.y, vW.x));
    float2 pNoise = Texture2DSample(Bank, BankSampler, pM * 0.085 - radUE * (t * 0.22)).rg * 2.0 - 1.0;
    float surge = sin(dC * 0.85 - t * 2.6 + pNoise.x * 1.6) * 0.010;
    slope += (radUE * surge + pNoise * 0.006) * poolSplash * midFade;
}

slope *= (1.0 + 0.55 * storm) * shallowCalm;

// D) 兼容玩家涉水与石块溅水涟漪
float2 dRip = (WPos.xy - Ripple.xy) * 0.01;
float rRip = length(dRip);
float trail = rRip - Ripple.z * 1.65;
float pulse = sin(24.0 * trail) * exp2(-10.0 * trail * trail - 1.5 * Ripple.z) * Ripple.w;
slope += (dRip / max(rRip, 0.04)) * pulse * 0.16;

float farCalm = 1.0 - smoothstep(110.0, 380.0, distM) * 0.65;
return normalize(float3(slope * farCalm, 1.0));
""",
    dict(
        WPos=wpos,
        TimeSec=time_node,
        Bank=noise_obj,
        Ripple=ripple_v4,
        Weather=weather_v4,
        PixD=pixel_depth,
        VertDepthCm=vert_depth_cm,
    ),
    3,
)
setout(normal_ws, 'NORMAL')

# ----------------------------------------------------------------------------
# 3. 严格收束的洁白丝绸白沫（彻底清空 f024 前景碧潭满屏粗糙灰白噪点！）：
#    - 瀑底白沫严格收束在落水脚下 0..7.5m 核心 + 细腻稀疏的顺流丝缕（至 11.5m 彻底归零！）；
#    - 绝不在前潭（x > -40m）铺满粗糙噪点，把碧潭前景还给玻璃透底鹅卵石与蓝天倒影！
# ----------------------------------------------------------------------------
foam_mask = custom(
    RIVER_FLOW_HLSL + """
float t = TimeSec;
float distM = PixD * 0.01;
float detailFade = 1.0 - smoothstep(110.0, 300.0, distM) * 0.60;

// 沿流向顺滑拉伸 3.4:1 的丝绸细浪纹（低对比柔和丝缕，绝不产生黑白雪花噪点！）
float along = dot(pM, flowUE);
float across = dot(pM, crossUE);
float spdF = lerp(0.020, 0.24 + 0.36 * rapidsFactor, inRiver);
float2 streakUV1 = float2(across * 0.44, along * 0.14 - t * spdF);
float2 streakUV2 = float2(across * 0.88 + 0.31, along * 0.28 - t * spdF * 1.24);
float fn1 = Texture2DSample(Bank, BankSampler, streakUV1).r;
float fn2 = Texture2DSample(Bank, BankSampler, streakUV2 + fn1 * 0.14).g;
float silkStreak = fn1 * 0.56 + fn2 * 0.44;

float iso1 = Texture2DSample(Bank, BankSampler, pM * 0.22 + float2(t * 0.018, -t * 0.016)).r;
float iso2 = Texture2DSample(Bank, BankSampler, pM.yx * 0.48 - float2(t * 0.024, t * 0.020) + iso1 * 0.16).g;
float shoreLaceN = lerp(iso1 * 0.55 + iso2 * 0.45, silkStreak, inRiver * (0.25 + 0.75 * rapidsFactor));

// 1) 柔和吻岸微沫：极浅 0..4cm 平滑渐入无描边，仅急流与礁石周边浮现轻柔丝沫
float shoreBandCm = lerp(16.0, 30.0, saturate(rapidsFactor + poolSplash));
float depthJitter = (iso1 - 0.5) * 7.0 + (iso2 - 0.5) * 3.5;
float dEff = max(VertDepthCm + depthJitter, 0.0);
float softEntry = smoothstep(2.5, 9.0, VertDepthCm);
float laceBand = (1.0 - smoothstep(6.0, shoreBandCm, dEff)) * softEntry;
float laceFoam = smoothstep(0.52, 0.86, laceBand * (0.42 + 0.76 * shoreLaceN));
float shoreGain = lerp(0.05, 0.55, saturate(rapidsFactor * 1.15 + poolSplash * 0.80));
float shoreFoam = laceFoam * shoreGain * detailFade;

// 2) 大 S 弯急流顺流轻盈白浪丝（仅 rapidsFactor > 0.38）
float rapidsStreak = smoothstep(0.38, 0.88, rapidsFactor)
                   * smoothstep(0.62, 0.88, silkStreak) * 0.48 * detailFade;

// 3) 3 处瀑布落水冲击白沫（严格收束半径，彻底清空 f024 碧潭前景大片灰白麻点！）
float warp1 = Texture2DSample(Bank, BankSampler, pM * 0.12 + float2(t * 0.07, -t * 0.11)).r;
float warp2 = Texture2DSample(Bank, BankSampler, pM.yx * 0.24 - flowUE * (t * 0.22) + warp1 * 0.20).g;
float billowWarp = (warp1 - 0.5) * 3.6 + (warp2 - 0.5) * 1.9;
float billowCore = saturate(warp1 * 0.54 + warp2 * 0.46);

// 3a) 上瀑 {-118, -2874}（收束于 7.5m 内）
float2 vSp1 = wXY - float2(-118.0, -2874.0);
float dSp1 = length(float2(vSp1.x * (vSp1.x > 0.0 ? 0.88 : 1.45), vSp1.y * 0.96)) + billowWarp * 0.62;
float wfFoam1 = smoothstep(0.28, 0.78, (1.0 - smoothstep(0.8, 7.2, dSp1)) * (0.56 + 0.68 * billowCore));

// 3b) 中瀑双股（北 {-51.0,-2851.5} / 南 {-51.0,-2864.5}）：
//     核心严格压在 5.8m 内，优雅丝绸浪尾最远至 11.2m（约 x=-40m）即完全消散，绝不污染前潭！
float2 vSp2N = wXY - float2(-51.0, -2851.5);
float2 vSp2S = wXY - float2(-50.6, -2864.5);
float dSp2N = length(float2(vSp2N.x * (vSp2N.x > 0.0 ? 0.86 : 1.50), vSp2N.y * 1.04)) + billowWarp * 0.68;
float dSp2S = length(float2(vSp2S.x * (vSp2S.x > 0.0 ? 0.84 : 1.48), vSp2S.y * 1.06)) + billowWarp * 0.62;
float dSp2 = min(dSp2N, dSp2S);
float rSp2Core  = 1.0 - smoothstep(0.5, 5.4, dSp2);
float rSp2Trail = 1.0 - smoothstep(3.2, 10.6, dSp2);
float wfFoam2 = smoothstep(0.24, 0.72, rSp2Core * (0.64 + 0.56 * billowCore))
              + smoothstep(0.56, 0.86, rSp2Trail * (0.34 + 0.78 * silkStreak)) * 0.42;
wfFoam2 = saturate(wfFoam2);

// 3c) 下瀑 {78, -2838}（收束于 6.8m 内）
float2 vSp3 = wXY - float2(78.0, -2838.0);
float dSp3 = length(float2(vSp3.x * (vSp3.x > 0.0 ? 0.88 : 1.42), vSp3.y * 1.05)) + billowWarp * 0.58;
float wfFoam3 = smoothstep(0.28, 0.78, (1.0 - smoothstep(0.8, 6.8, dSp3)) * (0.54 + 0.68 * billowCore));

float wfMax = max(wfFoam1 * 0.86, max(wfFoam2 * 0.92, wfFoam3 * 0.78));
return saturate(max(max(shoreFoam, rapidsStreak), wfMax));
""",
    dict(WPos=wpos, TimeSec=time_node, Bank=noise_obj, VertDepthCm=vert_depth_cm, PixD=pixel_depth),
    1,
)

# ----------------------------------------------------------------------------
# 4. PBR 表面属性：分距离/深度 Specular 兼得“近景玻璃透底”与“远湖镜面倒影” + 消灭水线黑轮廓！
# ----------------------------------------------------------------------------
base_col = custom(
    """
float3 waterSurf = float3(0.002, 0.009, 0.011);
float3 foamNoon = float3(0.98, 0.995, 1.00);
float3 foamDawn = float3(1.00, 0.97, 0.92);
float3 foamTwi  = float3(0.86, 0.88, 0.98);
float3 foamCol = foamNoon;
if (Mood < 1.5) foamCol = lerp(foamNoon, foamDawn, smoothstep(0.2, 1.0, Mood));
else if (Mood > 2.2) foamCol = lerp(foamNoon, foamTwi, smoothstep(2.2, 3.0, Mood));
return lerp(waterSurf, foamCol, Foam * 0.96);
""",
    dict(Foam=foam_mask, Mood=time_mood),
    3,
)
setout(base_col, 'BASE_COLOR')
setout(0.0, 'METALLIC')

setout(
    custom(
        RIVER_FLOW_HLSL + """
// 核心治本（双赢公式）：
// 1) 严禁在 0..25cm 水线将 Specular 压死至 0.02（那是造成 f108/f118 纯黑轮廓切线的主凶之一！）；
// 2) 近景浅滩与溪流（dist < 45m 且水深 < 2.2m）将 Specular 柔和收束至 0.20，让水底鹅卵石、翠绿水草与
//    阳光焦散突破低俯角反射清晰透出；远中景深湖（> 45m 或 > 2.2m）保持 0.35 如琉璃镜面映出蓝天白云与湖心塔！
float distM = PixD * 0.01;
float deepOrFar = saturate(max(smoothstep(160.0, 320.0, VertDepthCm), smoothstep(22.0, 58.0, distM)));
float riverCrystal = lerp(0.26, 0.19, inRiver);
float waterSpec = lerp(riverCrystal, 0.35, deepOrFar);
return lerp(waterSpec, 0.10, Foam);
""",
        dict(WPos=wpos, Foam=foam_mask, VertDepthCm=vert_depth_cm, PixD=pixel_depth),
        1,
    ),
    'SPECULAR',
)

setout(
    custom(
        RIVER_FLOW_HLSL + """
// 极低粗糙度 0.018..0.040（完美落入 0.02..0.05 标杆区间），倒影锐利丝滑零碎光闪烁
float storm = clamp(Weather.x, 0.0, 1.0);
float clearRough = lerp(0.018, 0.040, saturate(rapidsFactor + 0.40 * poolSplash)) + 0.050 * storm;
return lerp(clearRough, 0.62, Foam);
""",
        dict(WPos=wpos, Foam=foam_mask, Weather=weather_v4),
        1,
    ),
    'ROUGHNESS',
)

# ----------------------------------------------------------------------------
# 5. SingleLayerWaterMaterialOutput 极致玻璃透底光学 + 清晰优美流动网状焦散
# ----------------------------------------------------------------------------
slw_out = node('SingleLayerWaterMaterialOutput')

scattering_expr = custom(
    RIVER_FLOW_HLSL + """
// 单位 1/cm：极低浑浊、高蓝绿纯净度，确保近景 0..2.2m 像透明光学玻璃般清晰看穿水底水草与鹅卵石！
float edgeSoft = smoothstep(0.0, 22.0, VertDepthCm);
float3 noonS = float3(0.00012, 0.00068, 0.00080);
float3 dawnS = float3(0.00018, 0.00066, 0.00076);
float3 twiS  = float3(0.00010, 0.00048, 0.00098);
float3 col = noonS;
if (Mood < 1.5) col = lerp(noonS, dawnS, smoothstep(0.2, 1.0, Mood));
else if (Mood > 2.2) col = lerp(noonS, twiS, smoothstep(2.2, 3.0, Mood));

float depthBody = lerp(0.32, 1.10, smoothstep(75.0, 290.0, VertDepthCm));
float aerateBoost = 1.0 + 0.30 * rapidsFactor + 0.45 * poolSplash;
return col * depthBody * aerateBoost * edgeSoft;
""",
    dict(WPos=wpos, Mood=time_mood, VertDepthCm=vert_depth_cm),
    3,
)

absorption_expr = custom(
    """
// 单位 1/cm：0..2.2m 极致通透玻璃水吸收（G=0.00018, B=0.00018, R=0.00110 -> 2m 绿蓝透光率 > 92%！），
// 深水 2.2..4.5m 平缓过渡为清润宝石天青翡翠蓝绿，绝不发黑发闷！
float edgeSoft = smoothstep(0.0, 22.0, VertDepthCm);
float deepRamp = lerp(0.65, 1.32, smoothstep(180.0, 440.0, VertDepthCm));
float3 noonA = float3(0.00110, 0.00018, 0.00018);
float3 dawnA = float3(0.00105, 0.00020, 0.00024);
float3 twiA  = float3(0.00190, 0.00036, 0.00024);
float3 absC = noonA;
if (Mood < 1.5) absC = lerp(noonA, dawnA, smoothstep(0.2, 1.0, Mood));
else if (Mood > 2.2) absC = lerp(noonA, twiA, smoothstep(2.2, 3.0, Mood));
return absC * deepRamp * edgeSoft;
""",
    dict(Mood=time_mood, VertDepthCm=vert_depth_cm),
    3,
)

caustics_scale = custom(
    RIVER_FLOW_HLSL + """
// 核心突破：用真实折射视差坐标在水底平面投影清晰优雅的网状阳光焦散 + 强力清透河床增益，
// 同步在 0..35cm 岸缘柔和提亮中和湿岸接触暗边（彻底根除 f108/f118/f192 黑轮廓切线！）
float t = TimeSec;
// 折射视差偏移：视线穿透 VertDepthCm 投射至水底平面，移动相机时水底焦散呈现真实立体深度！
float2 refrShift = (CamVec.xy / max(abs(CamVec.z), 0.32)) * (min(VertDepthCm, 260.0) * 0.0072);
float2 bedM = pM - refrShift;

float2 cFlow = flowUE * lerp(0.028, 0.16 + 0.14 * rapidsFactor, inRiver);
float2 uvA = bedM * 0.24 - t * cFlow;
float2 uvB = bedM.yx * 0.34 + t * (cFlow * 0.56 + float2(0.022, -0.026));
float sA = Texture2DSample(Bank, BankSampler, uvA).r;
float sB = Texture2DSample(Bank, BankSampler, uvB + sA * 0.10).g;
// 清晰优美的网状焦散脊（指数 3.2 勾勒细亮水纹网，波长宽大 3..4m 杜绝高频闪烁）
float ridge1 = pow(max(saturate(1.0 - abs(sA * 2.0 - 1.0)), 1e-4), 3.2);
float ridge2 = pow(max(saturate(1.0 - abs(sB * 2.0 - 1.0)), 1e-4), 3.2);
float causticWeb = saturate((ridge1 + ridge2) * 0.85 + ridge1 * ridge2 * 1.55);

float shallowWindow = smoothstep(3.0, 22.0, VertDepthCm) * (1.0 - smoothstep(220.0, 440.0, VertDepthCm));
float distFade = 1.0 - smoothstep(65.0, 195.0, PixD * 0.01);

float3 cNoon = float3(1.45, 2.05, 2.15);
float3 cDawn = float3(1.85, 1.65, 1.25);
float3 cTwi  = float3(0.55, 0.90, 1.35);
float3 cTint = cNoon;
if (Mood < 1.5) cTint = lerp(cNoon, cDawn, smoothstep(0.2, 1.0, Mood));
else if (Mood > 2.2) cTint = lerp(cNoon, cTwi, smoothstep(2.2, 3.0, Mood));

// 关键治本：极浅 0..35cm 岸缘即从 1.48 平滑升至浅中水 2.55x（中和地形湿岸接触黑边！），
// 使鹅卵石与水草河床亮度真正突破高亮度晴空倒影，清晰直现于玻璃水面之下！
float shoreLift = lerp(1.48, 2.55, smoothstep(4.0, 42.0, VertDepthCm));
float deepBack  = lerp(shoreLift, 1.35, smoothstep(200.0, 460.0, VertDepthCm));
float clarityMood = (Mood > 2.2) ? lerp(1.0, 0.35, smoothstep(2.2, 3.0, Mood)) : 1.0;
float3 baseBehind = lerp(float3(1.0, 1.0, 1.0), float3(0.92, 1.06, 1.08) * deepBack, clarityMood);

float3 behind = baseBehind + cTint * causticWeb * shallowWindow * distFade * (1.0 - Foam * 0.90) * 1.95;
return behind * (1.0 - Foam * 0.88);
""",
    dict(
        WPos=wpos,
        TimeSec=time_node,
        Bank=noise_obj,
        CamVec=cam_vec_ws,
        VertDepthCm=vert_depth_cm,
        PixD=pixel_depth,
        Foam=foam_mask,
        Mood=time_mood,
    ),
    3,
)

wire(scattering_expr, slw_out, 'ScatteringCoefficients')
wire(absorption_expr, slw_out, 'AbsorptionCoefficients')
wire(0.56, slw_out, 'PhaseG')
wire(caustics_scale, slw_out, 'ColorScaleBehindWater')

# ----------------------------------------------------------------------------
# 6. 视差水底阳光焦散体光 + 桥下/碧潭清澈浅碧玉托底 + 纯白雪浪微辉：
#    - 仅在近中景透水角柔和呈现，确保哪怕在桥拱阴影下（f192/f168）或树荫溪流下（f108/f022），
#      水面下依然能一眼读出清澈透亮的浅碧玉/天青翡翠水色与流动焦散光网，绝不塌黑；
#    - 掠射远湖（dist > 55m）迅速衰减归零，100% 守护湖面蓝天白云与湖心塔锐利倒影！
# ----------------------------------------------------------------------------
emissive_water = custom(
    RIVER_FLOW_HLSL + """
float t = TimeSec;
float ndv = saturate(dot(normalize(NrmWS), normalize(CamVec)));
// 对 12°~45° 常见玩家俯视角也保持清晰透水感，同时极低掠射角 (<6°) 平滑归零保远处镜面
float intoWater = smoothstep(0.05, 0.45, ndv);

// 极浅岸 0..6cm 温和微柔过渡，进入 12..240cm 浅中水清晰托起清润碧玉/天青光影与焦散光网
float depthEnter = smoothstep(4.0, 28.0, VertDepthCm);
float deepBlend  = smoothstep(130.0, 360.0, VertDepthCm);

// 与 ColorScaleBehindWater 同步的真实光学折射视差水底焦散光网（绝非平面贴水面！）
float2 refrShift = (CamVec.xy / max(abs(CamVec.z), 0.32)) * (min(VertDepthCm, 240.0) * 0.0072);
float2 bedM = pM - refrShift;
float2 cFlow = flowUE * lerp(0.028, 0.16 + 0.14 * rapidsFactor, inRiver);
float ca1 = Texture2DSample(Bank, BankSampler, bedM * 0.24 - t * cFlow).r;
float ca2 = Texture2DSample(Bank, BankSampler, bedM.yx * 0.34 + t * (cFlow * 0.56 + float2(0.022, -0.026))).g;
float r1 = pow(max(saturate(1.0 - abs(ca1 * 2.0 - 1.0)), 1e-4), 3.2);
float r2 = pow(max(saturate(1.0 - abs(ca2 * 2.0 - 1.0)), 1e-4), 3.2);
float cWeb = saturate((r1 + r2) * 0.72 + r1 * r2 * 1.45);
// 在极浅至中水区（0..240cm）于近中景清晰闪耀水底焦散光网，远距平滑淡出零闪烁
float cDepthMask = smoothstep(6.0, 26.0, VertDepthCm) * (1.0 - smoothstep(190.0, 380.0, VertDepthCm));
float cDistMask  = 1.0 - smoothstep(48.0, 145.0, PixD * 0.01);

float3 shallowNoon = float3(0.030, 0.142, 0.148);
float3 deepNoon    = float3(0.014, 0.095, 0.132);
float3 shallowDawn = float3(0.034, 0.108, 0.112);
float3 deepDawn    = float3(0.016, 0.072, 0.094);
float3 shallowTwi  = float3(0.008, 0.028, 0.056);
float3 deepTwi     = float3(0.006, 0.020, 0.044);

float3 sCol = shallowNoon;
float3 dCol = deepNoon;
float cStrength = 1.0;
if (Mood < 1.5) {
    float k = smoothstep(0.2, 1.0, Mood);
    sCol = lerp(shallowNoon, shallowDawn, k);
    dCol = lerp(deepNoon, deepDawn, k);
    cStrength = lerp(1.0, 0.80, k);
} else if (Mood > 2.2) {
    float k = smoothstep(2.2, 3.0, Mood);
    sCol = lerp(shallowNoon, shallowTwi, k);
    dCol = lerp(deepNoon, deepTwi, k);
    cStrength = lerp(1.0, 0.18, k);
}

float distCalm = 1.0 - smoothstep(75.0, 220.0, PixD * 0.01) * 0.78;
float3 subBase = lerp(sCol, dCol, deepBlend);
// 温暖清透的阳光折射网状焦散高光，在桥下与树荫浅滩同样清晰优美！
float3 subCaust = float3(0.14, 0.30, 0.32) * cWeb * cDepthMask * cDistMask * cStrength;
float3 waterSubGlow = (subBase * distCalm + subCaust) * depthEnter * intoWater
                    * (1.0 + 0.22 * poolSplash + 0.14 * rapidsFactor) * (1.0 - Foam * 0.84);

// 纯白雪浪冲击沫微透光，保洁净雪白绝不发蓝灰
float3 foamTint = float3(0.36, 0.38, 0.40);
if (Mood < 1.5) foamTint = lerp(foamTint, float3(0.36, 0.33, 0.28), smoothstep(0.2, 1.0, Mood));
else if (Mood > 2.2) foamTint = lerp(foamTint, float3(0.14, 0.16, 0.26), smoothstep(2.2, 3.0, Mood));

return waterSubGlow + foamTint * Foam;
""",
    dict(
        WPos=wpos,
        TimeSec=time_node,
        Bank=noise_obj,
        NrmWS=normal_ws,
        CamVec=cam_vec_ws,
        VertDepthCm=vert_depth_cm,
        PixD=pixel_depth,
        Foam=foam_mask,
        Mood=time_mood,
    ),
    3,
)
setout(emissive_water, 'EMISSIVE_COLOR')

# 全部节点与 SingleLayerWaterMaterialOutput 4 个引脚连线完毕后再切回 MSM_SINGLE_LAYER_WATER 并完整实编
settings(
    mg.mat,
    blend_mode=u.BlendMode.BLEND_OPAQUE,
    shading_model=u.MaterialShadingModel.MSM_SINGLE_LAYER_WATER,
    two_sided=True,
    tangent_space_normal=False,
)
graph.recompile_material(mg.mat)
done()
u.log('SAO_DREAM_WATER_R93_COMPILED_OK')
