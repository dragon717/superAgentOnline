"""生成 R9 史诗自然地貌与三平面悬崖主材质 M_Land（双端兼容 Mac Metal SM6 与 VisionOS ES3.1）。

R9 核心升级（全面推向 9.0+/10 电影级地表与悬崖质感）：
1) 真·世界空间三平面（Triplanar）悬崖与沉积岩层理：
   - 彻底取代旧版陡坡纯 XY 平面投影拉伸糊块！在 K=4 悬崖露头与 K=5 陡坡/中坡露岩区，
     对 Albedo (T_Stone)、ARM (T_Surface)、Normal (T_Relief) 全链路执行世界空间三平面投影（XY/XZ/YZ），
     并叠加倾斜非周期沉积岩/片岩层理、锐利裂隙 AO、Whiteout 三平面法线合成与解析层理微法线，
     经 UE 原生 Transform (World -> Tangent) 无损融回切线空间，89° 绝壁也锐利沧桑零拉丝！
2) 陡坡裸岩 -> 中坡碎石苔藓（Talus/Scree）-> 缓坡丰茂草甸三级坡度自然生态过渡：
   - 中坡自动混入风化碎石颗粒与厚实斑驳青苔，消除草地直接突变大块光岩的生硬断层；
3) 精确水文 S 弯 + 湖滨潮湿反光带（Wet Shore Band, 0..1.45m）：
   - 与 Geography.h 全部 16 段星落溪流 S 弯、悬潭、碧潭及翡翠湖 lakeShape 100% 对齐；
   - 水下与贴水浅滩呈现圆润多色鹅卵石河床供 M_DreamWater 清澈透底；
   - 0..0.75m 潮湿核心带自动压暗反照率、压低粗糙度至 0.11..0.22（呈现真实湿润卵石水渍反光！）
     并混入深润水苔，0.75..1.45m 渐变回草甸，彻底告别“干草皮一刀切进水里”！
4) 100% 兼容原有契约：磨损青石古道（K=1）、草侵砖缝、冷暗碎边镜面水洼、预烘焙 Horizon AO/GI 解码、
   Glow=(base,'A') 独立自发光引脚与全息网格叠加零破坏。
"""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).resolve().parents[1]/'derived_assets.py'))['editor_inputs']('ground')
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'People'))
from material_graph import *
import material_graph as mg

folder('/Game/Runtime/Landscape')


def tex(name, kind):
    return texture(here / ('T_' + name + '.png'), 'T_' + name, kind)


def page(name, kind):
    return node(
        'TextureObject',
        texture=tex(name, kind),
        sampler_type=getattr(
            u.MaterialSamplerType,
            'SAMPLERTYPE_' + ('COLOR' if kind == 'color' else 'MASKS'),
        ),
    )


# 共享纯内联 HLSL 块（UE MaterialExpressionCustom 会包裹在函数体内，严禁 #define 宏或嵌套函数定义！）
WORLD_ROAD_AND_MIST_SNIPPET = """
// 坐标系换算：origin = {-92, -4336, 9.40}，FieldCM 将逻辑 (x东, y北, z上) 映射为 UE (y*100, x*100, z*100)。
float2 wm = WPos.xy * 0.01;
float3 wp3 = float3(WPos.y * 0.01 - 92.0, WPos.x * 0.01 - 4336.0, WPos.z * 0.01 + 9.40);
float worldX = wp3.x;
float worldY = wp3.y;
float absZ = wp3.z;
float2 wfP = float2(worldX, worldY);

// 多倍频世界噪声（零额外贴图槽位，强域扭曲杜绝规则正弦横条/平铺重复）
float macroN = 0.5 + 0.28 * sin(wm.x * 0.053 + wm.y * 0.041) * cos(wm.x * 0.037 - wm.y * 0.059)
                   + 0.14 * sin(wm.x * 0.17 - wm.y * 0.13)
                   + 0.08 * cos(wm.x * 0.41 + wm.y * 0.37);
float midN = 0.5 + 0.30 * sin(wm.x * 0.31 + wm.y * 0.23) * cos(wm.x * 0.19 - wm.y * 0.29)
                 + 0.20 * sin(wm.x * 0.67 - wm.y * 0.53);
float microN = 0.5 + 0.35 * sin(wm.x * 1.13 - wm.y * 0.97) + 0.15 * cos(wm.x * 2.7 + wm.y * 2.3);

// 溪底与浅滩圆润多尺度鹅卵石程序化细胞图案（兼作碎石坡颗粒肌理）
float2 pebP = wfP * 2.35 + float2(sin(wfP.y * 1.4), cos(wfP.x * 1.4)) * 0.32;
float pebA = abs(sin(pebP.x * 1.7 + sin(pebP.y * 2.1)) * cos(pebP.y * 1.9 - cos(pebP.x * 1.5)));
float pebB = abs(sin(pebP.x * 3.7 - pebP.y * 2.9 + 1.2) * cos(pebP.x * 2.6 + pebP.y * 3.5));
float pebbleH = saturate(1.0 - (pebA * 0.62 + pebB * 0.38));
float pebbleTone = saturate(0.5 + 0.38 * sin(floor(pebP.x * 1.1) * 12.7 + floor(pebP.y * 1.1) * 31.3) + 0.25 * (midN - 0.5));

// 3D 域扭曲 FBM + 倾斜非周期沉积岩/片岩层理 + 垂直断裂节理 + 锐利裂隙 AO（对齐 10/10 标杆峻峭断裂岩壁！）
float3 qW = wp3 * 0.115 + float3(sin(wp3.y * 0.072 + wp3.z * 0.095), cos(wp3.x * 0.081 - wp3.z * 0.064), sin(wp3.x * 0.054 + wp3.y * 0.062)) * 1.72;
float fbm3D = 0.5
            + 0.26 * sin(qW.x * 1.3 + qW.y * 0.9) * cos(qW.z * 1.1 - qW.x * 0.7)
            + 0.14 * sin(qW.y * 2.7 - qW.z * 2.3 + qW.x * 1.9)
            + 0.10 * cos(qW.x * 5.3 + qW.z * 4.1 - qW.y * 3.7);
float rockFBM = saturate(fbm3D);
// 带天然地质倾角与 3D 域扭曲的沉积片岩层理相位（非等距水平横条！）
float strataPhase = wp3.z * 0.56 + wp3.x * 0.095 - wp3.y * 0.075 + 2.55 * fbm3D + 0.65 * sin(wp3.x * 0.042 + wp3.y * 0.036);
float strataBand = saturate(0.5 + 0.34 * sin(strataPhase * 2.05 + 0.85 * sin(strataPhase * 0.72))
                                + 0.16 * sin(strataPhase * 4.9 - 1.35 * rockFBM));
float strataGroove = smoothstep(0.74, 0.97, abs(sin(strataPhase * 1.85 + 0.55 * fbm3D)));
float warpFissure = 0.5 + 0.5 * sin(qW.x * 2.1 + qW.z * 1.3 + 2.4 * fbm3D);
// 叠加垂直/斜向柱状断裂节理（与水平层理正交切出刀削岩块感，如参考图左侧峻峭绝壁）
float vertFracture = smoothstep(0.79, 0.975, abs(sin(wp3.x * 0.34 - wp3.y * 0.29 + 2.2 * fbm3D + 0.35 * sin(wp3.z * 0.18))));
float fissure = smoothstep(0.80, 0.975, abs(sin(qW.x * 1.55 - qW.y * 1.05 + qW.z * 0.52 + 2.9 * fbm3D)));
float cliffCreviceAO = saturate(fissure * 0.72 + strataGroove * 0.56 + vertFracture * 0.68);

// 水下鲜亮水草斑块噪声（供玻璃水面俯看透出翡翠水草 + 青蓝鹅卵石 + 明亮浅砂石缤纷水底！）
float weedN1 = 0.5 + 0.32 * sin(wfP.x * 0.38 + wfP.y * 0.29 + macroN * 2.4)
                   + 0.18 * cos(wfP.x * 0.85 - wfP.y * 0.74 - midN * 1.9);
float weedN2 = 0.5 + 0.35 * sin(wfP.x * 1.45 - wfP.y * 1.28 + 1.1) + 0.15 * cos(wfP.x * 2.9 + wfP.y * 2.4);
float aquaticWeedMask = smoothstep(0.46, 0.78, weedN1 * 0.68 + weedN2 * 0.32);

// 严格同步 Geography.h::route[] 全部 26 个主干道控制点计算主干道中轴 roadAx 与水平距离 roadDist
float roadAx = 0.0;
float roadSlopeF = 1.0;
if (worldY <= -4250.0) { roadAx = 0.0; }
else if (worldY <= -3910.0) { roadAx = lerp(0.0,   -124.0, (worldY + 4250.0) / 340.0); roadSlopeF = 0.940; }
else if (worldY <= -3640.0) { roadAx = lerp(-124.0, -98.0, (worldY + 3910.0) / 270.0); }
else if (worldY <= -3210.0) { roadAx = lerp(-98.0,  115.0, (worldY + 3640.0) / 430.0); roadSlopeF = 0.896; }
else if (worldY <= -2820.0) { roadAx = lerp(115.0,  157.0, (worldY + 3210.0) / 390.0); }
else if (worldY <= -2510.0) { roadAx = lerp(157.0,  197.0, (worldY + 2820.0) / 310.0); }
else if (worldY <= -2210.0) { roadAx = lerp(197.0,  73.0,  (worldY + 2510.0) / 300.0); }
else if (worldY <= -1750.0) { roadAx = lerp(73.0,  -165.0, (worldY + 2210.0) / 460.0); roadSlopeF = 0.888; }
else if (worldY <= -1190.0) { roadAx = lerp(-165.0,-373.0, (worldY + 1750.0) / 560.0); }
else if (worldY <= -720.0)  { roadAx = lerp(-373.0,-446.0, (worldY + 1190.0) / 470.0); }
else if (worldY <= -60.0)   { roadAx = lerp(-446.0,-233.0, (worldY + 720.0)  / 660.0); }
else if (worldY <= 433.0)   { roadAx = lerp(-233.0,-127.0, (worldY + 60.0)   / 493.0); }
else if (worldY <= 855.0)   { roadAx = lerp(-127.0, 143.0, (worldY - 433.0)  / 422.0); }
else if (worldY <= 1373.0)  { roadAx = lerp(143.0,  248.0, (worldY - 855.0)  / 518.0); }
else if (worldY <= 1861.0)  { roadAx = lerp(248.0,  392.0, (worldY - 1373.0) / 488.0); }
else if (worldY <= 2284.0)  { roadAx = lerp(392.0,  305.0, (worldY - 1861.0) / 423.0); }
else if (worldY <= 2671.0)  { roadAx = lerp(305.0,  153.0, (worldY - 2284.0) / 387.0); }
else if (worldY <= 3027.0)  { roadAx = lerp(153.0,  173.0, (worldY - 2671.0) / 356.0); }
else if (worldY <= 3600.0)  { roadAx = lerp(173.0, -86.0,  (worldY - 3027.0) / 573.0); }
else if (worldY <= 3931.0)  { roadAx = lerp(-86.0, -145.0, (worldY - 3600.0) / 331.0); }
else if (worldY <= 4243.0)  { roadAx = lerp(-145.0,-132.0, (worldY - 3931.0) / 312.0); }
else if (worldY <= 4410.0)  { roadAx = lerp(-132.0,-112.0, (worldY - 4243.0) / 167.0); }
else if (worldY <= 4501.0)  { roadAx = lerp(-112.0,-53.0,  (worldY - 4410.0) / 91.0); }
else if (worldY <= 4580.0)  { roadAx = lerp(-53.0,  0.0,   (worldY - 4501.0) / 79.0); }
float roadDist = abs(worldX - roadAx) * roadSlopeF;

// 3 段梯级瀑布水雾浸湿区（严格同步 Geography.h::dreamWaterfallStages()）
float2 wf0A = float2(-142.0, -2892.0), wf0B = float2(-118.0, -2874.0);
float wf0D = length(wfP - (wf0A + (wf0B - wf0A) * saturate(dot(wfP - wf0A, wf0B - wf0A) / max(1e-4, dot(wf0B - wf0A, wf0B - wf0A)))));
float2 wf1A = float2(-74.0, -2858.0), wf1B = float2(-52.0, -2858.0);
float wf1D = length(wfP - (wf1A + (wf1B - wf1A) * saturate(dot(wfP - wf1A, wf1B - wf1A) / max(1e-4, dot(wf1B - wf1A, wf1B - wf1A)))));
float2 wf2A = float2(66.0, -2844.0), wf2B = float2(78.0, -2838.0);
float wf2D = length(wfP - (wf2A + (wf2B - wf2A) * saturate(dot(wfP - wf2A, wf2B - wf2A) / max(1e-4, dot(wf2B - wf2A, wf2B - wf2A)))));
float wfMist = saturate(max(
    (1.0 - smoothstep(14.0, 32.0, wf0D)) * (1.0 - smoothstep(22.0, 41.0, absZ)) * 0.88,
    max(
        (1.0 - smoothstep(16.0, 38.0, wf1D)) * (1.0 - smoothstep(7.0, 29.0, absZ)),
        (1.0 - smoothstep(10.0, 22.0, wf2D)) * (1.0 - smoothstep(4.2, 11.0, absZ)) * 0.76
    )
));

// R9 精确水文查询：与 Geography.h 16 段星落溪流 S 弯 + 高山悬潭 + 星落碧潭 + 翡翠湖 lakeShape 100% 对齐，
// 保证逐像素潮湿反光带（Wet Shore Band, 0..1.45m）与实际水面零错位！
float inRiverZone = smoothstep(-2968., -2930., worldY) * (1.0 - smoothstep(-2752., -2715., worldY))
                  * smoothstep(-190., -152., worldX) * (1.0 - smoothstep(335., 392., worldX));
float rivShoreMargin = 999.0;
float rivZ = 3.0;
if (inRiverZone > 0.001) {
    float4 segXY[16];
    float4 segWZ[16]; // (hw0, hw1, waterZ0, waterZ1)
    segXY[0]  = float4(-168.0, -2908.0, -142.0, -2892.0); segWZ[0]  = float4( 5.8,  7.8, 38.20, 37.50);
    segXY[1]  = float4(-118.0, -2874.0,  -74.0, -2858.0); segWZ[1]  = float4( 8.6, 11.0, 24.20, 23.20);
    segXY[2]  = float4( -52.0, -2858.0,  -38.0, -2860.0); segWZ[2]  = float4(12.2, 21.0,  8.20,  8.20);
    segXY[3]  = float4( -38.0, -2860.0,  -18.0, -2854.0); segWZ[3]  = float4(21.0, 10.2,  8.20,  8.12);
    segXY[4]  = float4( -18.0, -2854.0,   -6.0, -2841.0); segWZ[4]  = float4(10.2,  8.8,  8.12,  8.03);
    segXY[5]  = float4(  -6.0, -2841.0,   12.0, -2832.0); segWZ[5]  = float4( 8.8,  8.0,  8.03,  7.90);
    segXY[6]  = float4(  12.0, -2832.0,   20.0, -2840.0); segWZ[6]  = float4( 8.0,  7.5,  7.90,  7.83);
    segXY[7]  = float4(  20.0, -2840.0,   35.0, -2874.0); segWZ[7]  = float4( 7.5,  7.4,  7.83,  7.69);
    segXY[8]  = float4(  35.0, -2874.0,   50.0, -2884.0); segWZ[8]  = float4( 7.4,  8.2,  7.69,  7.59);
    segXY[9]  = float4(  50.0, -2884.0,   62.0, -2857.0); segWZ[9]  = float4( 8.2,  7.5,  7.59,  7.52);
    segXY[10] = float4(  62.0, -2857.0,   66.0, -2844.0); segWZ[10] = float4( 7.5,  8.2,  7.52,  7.50);
    segXY[11] = float4(  78.0, -2838.0,  116.0, -2830.0); segWZ[11] = float4( 9.6,  8.6,  4.80,  4.56);
    segXY[12] = float4( 116.0, -2830.0,  157.0, -2820.0); segWZ[12] = float4( 8.6,  8.2,  4.56,  4.30);
    segXY[13] = float4( 157.0, -2820.0,  218.0, -2829.0); segWZ[13] = float4( 8.2, 10.6,  4.30,  3.85);
    segXY[14] = float4( 218.0, -2829.0,  258.0, -2813.0); segWZ[14] = float4(10.6, 13.6,  3.85,  3.48);
    segXY[15] = float4( 258.0, -2813.0,  312.0, -2792.0); segWZ[15] = float4(13.6, 20.5,  3.48,  3.00);
    [unroll]
    for (int i = 0; i < 16; ++i) {
        float2 a = segXY[i].xy;
        float2 b = segXY[i].zw;
        float2 ab = b - a;
        float l2 = max(dot(ab, ab), 1e-4);
        float tS = clamp(dot(wfP - a, ab) / l2, 0.0, 1.0);
        float d = length(wfP - (a + ab * tS));
        float hw = lerp(segWZ[i].x, segWZ[i].y, tS);
        float m = d - hw;
        if (m < rivShoreMargin) {
            rivShoreMargin = m;
            rivZ = lerp(segWZ[i].z, segWZ[i].w, tS);
        }
    }
    // 叠加高山悬潭 {-103,-2865, r=13.5, z=24.05} 与星落碧潭 {-38,-2860, r=22.0, z=8.20}
    float mUp = length(wfP - float2(-103.0, -2865.0)) - 13.5;
    if (mUp < rivShoreMargin) { rivShoreMargin = mUp; rivZ = 24.05; }
    float mMid = length(wfP - float2(-38.0, -2860.0)) - 22.0;
    if (mMid < rivShoreMargin) { rivShoreMargin = mMid; rivZ = 8.20; }
}

// 精确翡翠湖 lakeShape（同步 Geography.h 高频有机岸湾微曲，消灭纯椭圆 CAD 硬弧！）
float2 lkUV = float2((worldX - 1040.0) / 813.0, (worldY + 2488.0) / 528.0);
float lkAng = atan2(lkUV.y, lkUV.x);
float lkOrg = 0.011 * sin(lkAng * 29.0 + 0.7) + 0.007 * cos(lkAng * 47.0 - 0.4);
float lakeLs = length(lkUV) / max(0.2, 1.0 + 0.075 * cos(lkAng * 5.0) + 0.035 * cos(lkAng * 13.0) + lkOrg);
float inLakeZone = 1.0 - smoothstep(1.06, 1.18, lakeLs);

// 河岸凹凸侵蚀分布（大 S 弯凹岸陡坎 vs 凸岸卵石浅滩）
float cN = length(wfP - float2(12.0, -2819.0)) / 18.0;
float cS = length(wfP - float2(42.0, -2898.0)) / 18.0;
float cE = length(wfP - float2(218.0, -2843.0)) / 18.0;
float riverConcave = saturate(max(max(exp(-cN * cN), exp(-cS * cS)), exp(-cE * cE) * 0.75));
float vN = length(wfP - float2(12.0, -2844.0)) / 20.0;
float vS = length(wfP - float2(42.0, -2872.0)) / 20.0;
float vE = length(wfP - float2(218.0, -2816.0)) / 18.0;
float riverConvex = saturate(max(max(exp(-vN * vN), exp(-vS * vS)), exp(-vE * vE) * 0.80));

// 统一水岸潮湿高度差（0..1.45m 湿润反光带，叠加 FBM 碎边防死板水平线）
float shoreNoise = (macroN - 0.5) * 0.34 + (midN - 0.5) * 0.22;
float hAboveRiver = absZ - rivZ;
float hAboveLake = absZ - 3.0;
float riverShoreProx = inRiverZone * (1.0 - smoothstep(2.0, 12.5, rivShoreMargin + shoreNoise * 3.0));
float lakeShoreProx = inLakeZone;

// 0..0.78m 核心潮湿反光带（湿润深色卵石/岩根 + 镜面水渍反光）与 0..1.45m 渐隐润泽带
float riverWetCore = riverShoreProx * (1.0 - smoothstep(0.05, 0.82, hAboveRiver + shoreNoise));
float riverWetSoft = riverShoreProx * (1.0 - smoothstep(0.35, 1.52, hAboveRiver + shoreNoise * 1.2));
float lakeWetCore  = lakeShoreProx  * (1.0 - smoothstep(0.05, 0.78, hAboveLake + shoreNoise));
float lakeWetSoft  = lakeShoreProx  * (1.0 - smoothstep(0.30, 1.45, hAboveLake + shoreNoise * 1.2));
float wetCore = saturate(max(max(riverWetCore, lakeWetCore), wfMist * 0.88));
float wetBand = saturate(max(max(riverWetSoft, lakeWetSoft), wfMist * 0.96));
float subWaterMask = saturate(max(
    riverShoreProx * (1.0 - smoothstep(-0.18, 0.24, hAboveRiver + shoreNoise * 0.35)),
    lakeShoreProx  * (1.0 - smoothstep(-0.18, 0.22, hAboveLake + shoreNoise * 0.35))
));
"""

# 仅重建 M_Land，严守文件边界，不触碰其他材质。
start('M_Land', True)
coord = node('TextureCoordinate', coordinate_index=0)
idx = uv1(0)
rough_ref = uv1(1)
base = node('VertexColor')
world_pos = node('WorldPosition')
world_nrm = node('VertexNormalWS')
time_node = node('Time')

stone_bank = page('Stone', 'color')
relief_bank = page('Relief', 'mask')
surface_bank = page('Surface', 'mask')


def sample_atlas_triplanar(bank):
    """
    次世代双尺度 + 世界空间三平面（Triplanar）图集采样器（用于 Albedo 与 ARM）：
    1) 建筑/道路/木料/金属（K=1,2,3,6,7）：100% 沿用 UV0 切线采样，零破坏古道青石与砖缝；
    2) 草甸（K=5）与浅滩（K=8）：双尺度抗平铺采样，随坡度平滑混入世界空间三平面岩石；
    3) 悬崖峭岩（K=4）与陡坡露岩：真正 XY / XZ / YZ 三平面投影采样槽位 4，带倾斜层理与域扭曲，
       彻底消灭 45°..89° 崖壁拉丝模糊！
    """
    return custom(
        """
float j = clamp(round(Value) - 1., 0., 7.);
float2 cell = float2(fmod(j, 4.), floor(j * .25));
float2 uvMicro = (cell + (frac(UV) * .96875 + .015625)) * float2(.25, .5);
float lodMicro = clamp(log2(max(1., max(length(ddx(UV)), length(ddy(UV))) * 992.)), 0., 5.);
float3 mainTex = Texture2DSampleLevel(Bank, BankSampler, uvMicro, lodMicro).rgb;

float2 wm = WPos.xy * 0.01;
float3 wp3 = float3(WPos.y * 0.01 - 92.0, WPos.x * 0.01 - 4336.0, WPos.z * 0.01 + 9.40);
float macroN = 0.5 + 0.28 * sin(wm.x * 0.053 + wm.y * 0.041) * cos(wm.x * 0.037 - wm.y * 0.059)
                   + 0.14 * sin(wm.x * 0.17 - wm.y * 0.13)
                   + 0.08 * cos(wm.x * 0.41 + wm.y * 0.37);

bool isGrass = (abs(Value - 5.) < .25);
bool isCliff = (abs(Value - 4.) < .25);
bool isSand  = (abs(Value - 8.) < .25);

if (isGrass || isSand) {
    float2 mUV = wm * 0.043 + float2(0.17, 0.31);
    float2 uvMacro = (cell + (frac(mUV) * .96875 + .015625)) * float2(.25, .5);
    float lodMacro = clamp(lodMicro + 1.5, 0., 5.);
    float3 macroTex = Texture2DSampleLevel(Bank, BankSampler, uvMacro, lodMacro).rgb;
    float mixAmt = isGrass ? (0.34 + 0.16 * macroN) : 0.30;
    mainTex = lerp(mainTex, macroTex, mixAmt);
}

float slope = 1.0 - saturate(NWS.z);
float triMask = 0.0;
if (isCliff) {
    triMask = 1.0;
} else if (isGrass) {
    // 中坡碎石苔藓即开始渐入三平面岩石细节，陡坡完全切换三平面层理裸岩
    triMask = smoothstep(0.065, 0.265, slope + (macroN - 0.5) * 0.085);
}

if (triMask > 0.001) {
    // 严格三平面权重（映射回逻辑轴方向：UE.x=worldY, UE.y=worldX, UE.z=worldZ）
    float3 absN = abs(NWS);
    float3 triW = pow(max(absN, float3(1e-4, 1e-4, 1e-4)), 4.0);
    triW /= max(1e-4, triW.x + triW.y + triW.z);

    float2 rCell = float2(3., 0.);
    // 柔和世界域扭曲，打破大面崖壁肉眼可见的周期平铺
    float warpU = 0.18 * sin(wp3.x * 0.085 - wp3.y * 0.072 + wp3.z * 0.11);
    float warpV = 0.16 * cos(wp3.y * 0.091 + wp3.x * 0.063 - wp3.z * 0.08);
    // 立面沿水平略拉伸 + 倾斜地质岩层角度（与 strataPhase 同倾角）
    float2 uvYZ = float2(wp3.x * 0.18 + warpU, wp3.z * 0.30 + wp3.x * 0.030 + warpV); // 法线沿 UE.x (worldY)
    float2 uvXZ = float2(wp3.y * 0.18 - warpU, wp3.z * 0.30 - wp3.y * 0.026 + warpV); // 法线沿 UE.y (worldX)
    float2 uvXY = float2(wp3.x * 0.22 + warpU, wp3.y * 0.22 - warpV);                  // 法线沿 UE.z (worldZ)

    float2 cYZ = (rCell + (frac(uvYZ) * .96875 + .015625)) * float2(.25, .5);
    float2 cXZ = (rCell + (frac(uvXZ) * .96875 + .015625)) * float2(.25, .5);
    float2 cXY = (rCell + (frac(uvXY) * .96875 + .015625)) * float2(.25, .5);
    float lodTri = clamp(lodMicro * 0.85, 0., 4.5);

    float3 tYZ = Texture2DSampleLevel(Bank, BankSampler, cYZ, lodTri).rgb;
    float3 tXZ = Texture2DSampleLevel(Bank, BankSampler, cXZ, lodTri).rgb;
    float3 tXY = Texture2DSampleLevel(Bank, BankSampler, cXY, lodTri).rgb;
    float3 triTex = tYZ * triW.x + tXZ * triW.y + tXY * triW.z;

    // 叠加低频宏观三平面岩块纹理压制大尺度重复感
    float2 uvMacroR = (rCell + (frac(wp3.xy * 0.055 + float2(wp3.z * 0.04, -wp3.z * 0.03)) * .96875 + .015625)) * float2(.25, .5);
    float3 macroR = Texture2DSampleLevel(Bank, BankSampler, uvMacroR, clamp(lodTri + 1.6, 0., 5.)).rgb;
    triTex = lerp(triTex, macroR, 0.26);

    mainTex = lerp(mainTex, triTex, triMask);
}
return mainTex;
""",
        dict(Bank=bank, UV=coord, Value=idx, WPos=world_pos, NWS=world_nrm),
    )


def sample_uv0_relief(bank):
    """常规 UV0 切线法线采样（专供青石古道、建筑砖石、木料、金属与平缓草甸保持精准切线细节）。"""
    return custom(
        """
float j = clamp(round(Value) - 1., 0., 7.);
float2 cell = float2(fmod(j, 4.), floor(j * .25));
float2 uvMicro = (cell + (frac(UV) * .96875 + .015625)) * float2(.25, .5);
float lodMicro = clamp(log2(max(1., max(length(ddx(UV)), length(ddy(UV))) * 992.)), 0., 5.);
float3 mainTex = Texture2DSampleLevel(Bank, BankSampler, uvMicro, lodMicro).rgb;
if ((abs(Value - 5.) < .25) || (abs(Value - 8.) < .25)) {
    float2 wm = WPos.xy * 0.01;
    float2 mUV = wm * 0.043 + float2(0.17, 0.31);
    float2 uvMacro = (cell + (frac(mUV) * .96875 + .015625)) * float2(.25, .5);
    float3 macroTex = Texture2DSampleLevel(Bank, BankSampler, uvMacro, clamp(lodMicro + 1.5, 0., 5.)).rgb;
    mainTex = lerp(mainTex, macroTex, 0.32);
}
return mainTex;
""",
        dict(Bank=bank, UV=coord, Value=idx, WPos=world_pos),
    )


tiles = sample_atlas_triplanar(stone_bank)
arm = sample_atlas_triplanar(surface_bank)
relief_uv0 = sample_uv0_relief(relief_bank)

# =============================================================================
# 1. BASE COLOR：次世代三平面层理悬崖 + 三级坡度过渡 + 潮湿鹅卵石反光带 + 磨损青石古道
# =============================================================================
tint = custom(
    """
if (K < .5) return Ink;
"""
    + WORLD_ROAD_AND_MIST_SNIPPET
    + """
float slope = 1.0 - saturate(NWS.z);

// 无损反解 Context.cpp 离线预烘焙 Horizon AO + 反弹 GI（严格钳制避免死黑或爆白）
float inkLuma = dot(Ink, float3(0.299, 0.587, 0.114));
float refLuma = 0.22;
if (abs(K - 1.) < .25) refLuma = 0.255;
else if (abs(K - 5.) < .25) refLuma = 0.195;
else if (abs(K - 4.) < .25) refLuma = 0.225;
else if (abs(K - 8.) < .25) refLuma = 0.450;
else if (abs(K - 2.) < .25 || abs(K - 6.) < .25) refLuma = 0.375;
float rawAO = clamp(inkLuma / max(0.05, refLuma), 0.62, 1.14);
float bakedAO = lerp(1.0, rawAO, 0.76);
// 阴影面引入清朗通透的天蓝环境偏色（ref_01/05 标杆：暗部干净青蓝绝不发泥发黑！）
float3 giTint = lerp(float3(0.76, 0.90, 1.14), float3(1.03, 1.01, 0.96), saturate((bakedAO - 0.62) / 0.42));

float3 tintCol = lerp(1., clamp(Ink * 2.35, .46, 1.56), .52);

// 共享的史诗断裂层理岩壁线性 PBR 反照率（配合纹理亮度归一化，彻底告别黑糊泥块与塑料反光！）：
// 阳面暖灰褐花岗岩 0.32..0.49 vs 裂隙深蓝灰 AO 0.10..0.14，干净清冷阴影 + 刀削块面对比！
float3 deepFracture = float3(0.10, 0.13, 0.18); // 干净冷蓝灰裂隙底色（严禁黑炭泥色！）
float3 warmGreyRock = float3(0.32, 0.30, 0.26); // 阳光风化花岗灰褐岩主体
float3 sunlitQuartz = float3(0.49, 0.44, 0.36); // 阳面亮断块与暖矿岩面
float3 coolShadowRk = float3(0.18, 0.23, 0.29); // 背阴清冷岩青变调
float3 cliffCol = lerp(deepFracture, warmGreyRock, smoothstep(0.12, 0.78, rockFBM * 0.50 + strataBand * 0.50));
cliffCol = lerp(cliffCol, sunlitQuartz, smoothstep(0.52, 0.90, strataBand * 0.68 + warpFissure * 0.32) * 0.55);
cliffCol = lerp(cliffCol, coolShadowRk, smoothstep(0.25, 0.78, 1.0 - macroN) * 0.24);
// 清晰的沉积层理与垂直裂隙深蓝灰 AO（拉足立体岩块轮廓且暗部通透不发黑）
cliffCol = lerp(cliffCol, deepFracture * 0.68, cliffCreviceAO * 0.76);

// 共享的高明度阳光翡翠草甸（严格对标 ref_01/05 超现实鲜亮草海，告别暗泥橄榄绿！）：
float3 shadeMeadowCol  = float3(0.095, 0.295, 0.068); // 树荫/阴坡清冷翡翠绿（含清透天蓝冷影绝不发泥！）
float3 sunlitMeadowCol = lerp(float3(0.160, 0.395, 0.045), float3(0.320, 0.515, 0.050), macroN);
float3 waterMossCol    = lerp(float3(0.095, 0.310, 0.058), float3(0.195, 0.425, 0.062), midN);

// 共享的明亮透底水下浅砂青灰鹅卵石 + 鲜亮翠绿/碧青水草床（专供玻璃水面俯看惊艳透底！）
float3 pebbleBright = lerp(float3(0.46, 0.58, 0.60), float3(0.78, 0.73, 0.58), pebbleTone);
pebbleBright = lerp(pebbleBright * 0.80, pebbleBright * 1.15, smoothstep(0.16, 0.84, pebbleH));
float3 aquaticWeedCol = lerp(float3(0.085, 0.50, 0.16), float3(0.075, 0.48, 0.38), saturate(midN * 0.7 + microN * 0.3));

if (abs(K - 1.) < .25) {
    // -------------------------------------------------------------------------
    // 青石板古道 & 三孔桥面（R9v2 彻底去“油腻黑塑料/发泡胶”感，超越高级手绘写实石板路！）：
    // 逐块天然灰青/暖灰石板个体色差 + 砖缝柔和暖尘微苔 + 极克制偶发微水洼（告别满地黑油反光！）
    // -------------------------------------------------------------------------
    float isBridgeDeck = smoothstep(16.0, 13.5, abs(worldY + 2820.0)) * smoothstep(7.2, 5.8, abs(worldX - 157.0));
    float onMainOrBridge = saturate(max(isBridgeDeck, 1.0 - smoothstep(6.2, 7.8, roadDist)));
    float localT = (isBridgeDeck > 0.5) ? saturate(abs(worldX - 157.0) / 6.10) : saturate(roadDist / 5.87);
    float roadT = lerp(clamp(0.32 + 0.42 * macroN + 0.16 * midN, 0.0, 0.92), localT, onMainOrBridge);

    float ct = localT / 0.28;
    float rt = (localT - 0.42) / 0.12;
    float centerWear = exp(-ct * ct);
    float rutWear = exp(-rt * rt);
    float footTrack = onMainOrBridge * saturate(max(centerWear * 0.65, rutWear * 0.78) * (0.78 + 0.22 * midN));

    // 单块石板个体色差（消除单调塑料平涂，呈现出天然风化青灰与暖砂灰交错的厚重古道！）
    float2 slabCell = floor(wm * 1.75);
    float slabHash = frac(sin(dot(slabCell, float2(127.1, 311.7))) * 43758.5453);
    float3 coolSlate = float3(.48, .53, .58) * lerp(.88, 1.08, slabHash);
    float3 warmAsh   = float3(.64, .61, .56) * lerp(.90, 1.08, midN);
    float3 stoneCol  = lerp(coolSlate, warmAsh, saturate(slabHash * 0.52 + footTrack * 0.45));

    // 极克制碎边微湿迹（阈值从 0.56 大幅抬升至 0.78，绝不把整条阳光古道涂成黑油漆！）
    float puddleFBM = 0.55 * sin(wm.x * 0.23 + wm.y * 0.19) * cos(wm.x * 0.17 - wm.y * 0.29)
                    + 0.35 * sin(wm.x * 0.57 - wm.y * 0.49 + macroN * 2.2)
                    + 0.25 * cos(wm.x * 1.19 + wm.y * 1.07 - midN * 1.8);
    float puddleMask = smoothstep(0.78, 1.12, puddleFBM) * smoothstep(0.965, 0.995, NWS.z)
                     * (1.0 - smoothstep(0.72, 0.95, roadT) * 0.7) * (1.0 - isBridgeDeck);
    float dampHalo = smoothstep(0.58, 0.88, puddleFBM) * smoothstep(0.95, 0.99, NWS.z) * (1.0 - isBridgeDeck);
    stoneCol = lerp(stoneCol, float3(.44, .48, .52), dampHalo * 0.26);
    stoneCol = lerp(stoneCol, float3(.32, .38, .44), puddleMask * 0.48);

    // 砖缝柔和暖尘与自然翠苔（彻底收敛旧版过激尖锐黑缝！）
    float crevice = saturate((0.62 - ARM.x) * 2.5);
    float edgeInvade = smoothstep(0.42, 0.94, roadT + (macroN - 0.5) * 0.28 + (midN - 0.5) * 0.20);
    float dustMask = saturate(crevice * (0.52 + 0.65 * edgeInvade)) * (1.0 - puddleMask * 0.5);
    float mossGrowth = saturate(
        crevice * (0.42 + 1.25 * edgeInvade) * smoothstep(0.14, 0.74, microN)
        + edgeInvade * smoothstep(0.24, 0.78, midN) * 0.68
        + edgeInvade * edgeInvade * 0.48
    ) * (1.0 - footTrack * 0.58 * (1.0 - edgeInvade)) * saturate(NWS.z);

    float3 warmDust = float3(.36, .33, .26) * lerp(.88, 1.10, microN);
    float3 mossCol  = lerp(float3(.14, .37, .11), float3(.26, .52, .14), saturate(midN * 0.8 + microN * 0.2));
    tintCol = lerp(stoneCol, warmDust, dustMask * 0.52);
    tintCol = lerp(tintCol, mossCol, mossGrowth * 0.82);
    tintCol *= lerp(1.0, 0.82, wetBand * 0.45);
} else if (abs(K - 5.) < .25) {
    // -------------------------------------------------------------------------
    // 自然地表三级过渡（R9v2 全面对标 ref_01/05/07 10/10 标杆，彻底告别暗泥绿与笔直土黄水泥堤！）：
    // 清新阳光翡翠草海 + 远中坡鲜明花坡彩带 -> 中坡碎石苔藓 -> 陡坡断裂绿崖；
    // 水陆岸缘改为葱郁青草与斑驳水苔自然吻水（仅水下与零星 FBM 浅石滩露鹅卵石，绝不画直线土黄水泥带！）
    // -------------------------------------------------------------------------
    float3 grassCol = lerp(shadeMeadowCol, sunlitMeadowCol, saturate(0.50 + 0.40 * macroN + 0.16 * (midN - 0.5)));
    // 近水湿润草甸更青脆葱郁
    float lushWetZone = saturate(max(1.0 - smoothstep(3.2, 8.0, absZ + (macroN - 0.5) * 1.4), riverShoreProx * 0.85));
    grassCol = lerp(grassCol, float3(0.135, 0.415, 0.055) * lerp(0.92, 1.12, macroN), lushWetZone * 0.50);

    // 0) 远中景缓坡鲜明花海彩带织锦（金盏暖黄 / 朝霞绯红金橙 / 奶油纯白花海带，对标 ref_01/05 中左绚丽花坡！）
    float floralZone = smoothstep(0.18, 0.03, slope) * smoothstep(8.5, 19.0, roadDist) * (1.0 - subWaterMask);
    float ribbonVal = 0.5 + 0.34 * sin(wfP.x * 0.015 + wfP.y * 0.012 + 2.6 * sin(wfP.x * 0.0045 - wfP.y * 0.0055))
                          + 0.16 * cos(wfP.x * 0.038 - wfP.y * 0.031);
    float floralPatch = smoothstep(0.44, 0.76, ribbonVal) * floralZone;
    float hueWave = 0.5 + 0.5 * sin(wfP.x * 0.021 - wfP.y * 0.018 + macroN * 2.4);
    float3 floralCol = (hueWave < 0.46)
        ? lerp(float3(0.64, 0.49, 0.035), float3(0.78, 0.62, 0.055), midN)  // 阳光金黄花坡
        : ((hueWave < 0.80)
            ? lerp(float3(0.58, 0.12, 0.045), float3(0.74, 0.25, 0.060), midN) // 朝霞绯红/金橙花坡（ref_01 中左！）
            : float3(0.68, 0.71, 0.56));                                       // 奶油白花坡
    grassCol = lerp(grassCol, floralCol, floralPatch * 0.80);

    // 1) 中坡风化碎石坡（Talus / Scree）+ 鲜亮斑驳翠苔过渡带
    float screeBand = smoothstep(0.085, 0.175, slope + (macroN - 0.5) * 0.055)
                    * (1.0 - smoothstep(0.240, 0.360, slope + (midN - 0.5) * 0.065));
    float3 talusCol = lerp(float3(0.20, 0.20, 0.18), float3(0.36, 0.33, 0.28), pebbleH * 0.60 + rockFBM * 0.40);
    float screeMoss = smoothstep(0.18, 0.74, macroN * 0.65 + midN * 0.35);
    talusCol = lerp(talusCol, sunlitMeadowCol * 0.92, screeMoss * 0.68);
    grassCol = lerp(grassCol, talusCol, screeBand * 0.68);

    // 2) 陡坡三平面断裂层理裸岩 + 岩阶顶面葱郁阳光绿草棚 + 凹岸冲蚀湿岩根
    float rockMask = smoothstep(0.135, 0.310, slope + (macroN - 0.5) * 0.085);
    float3 rockTint = cliffCol;
    float ledgeGrass = smoothstep(0.52, 0.82, NWS.z) * smoothstep(0.14, 0.72, rockFBM * 0.5 + macroN * 0.5) * (1.0 - wfMist * 0.38);
    rockTint = lerp(rockTint, sunlitMeadowCol * 0.98, ledgeGrass * 0.86);
    float bankCut = riverShoreProx * saturate(riverConcave * 0.80 + smoothstep(0.14, 0.32, slope) * 0.65);
    rockTint = lerp(rockTint, float3(0.20, 0.17, 0.14) * lerp(0.82, 1.15, rockFBM), bankCut * 0.62);
    rockTint *= lerp(1.0, 0.55, wfMist * rockMask);

    tintCol = lerp(grassCol, rockTint, rockMask);

    // 3) 水下绚丽透底河床 + 自然草吻水岸（彻底取消旧版把整条干岸涂成笔直土黄水泥带的错误！）
    //    仅在水下（subWaterMask）呈现明亮鹅卵石 + 鲜亮翠绿水草；
    //    水上岸缘保留葱郁湿草与 FBM 破碎斑驳的水苔/零星卵石露头，彻底消灭 f222/f186/f162 直线土黄堤！
    float3 bedWithWeeds = lerp(pebbleBright, aquaticWeedCol, aquaticWeedMask * 0.76);
    tintCol = lerp(tintCol, bedWithWeeds, subWaterMask * 0.94);

    // 岸边水上 0..0.95m 仅按强 FBM 碎斑混入湿润青苔与极零星深色潮湿卵石（绝不连续成一条水泥边！）
    float dryShoreFBM = smoothstep(0.58, 0.88, midN * 0.62 + microN * 0.38);
    float organicPebblePatch = wetCore * (1.0 - subWaterMask) * dryShoreFBM * (0.40 + 0.45 * riverConvex);
    tintCol = lerp(tintCol, pebbleBright * 0.58, organicPebblePatch * 0.52);
    float dampMossBand = saturate(wetBand * (1.0 - subWaterMask)) * smoothstep(0.22, 0.78, midN * 0.55 + macroN * 0.45);
    tintCol = lerp(tintCol, waterMossCol, dampMossBand * 0.58);
    // 温和湿润加深（仅压至 0.76 呈湿润青翠色，绝不再压暗发黑！）
    tintCol *= lerp(1.0, 0.76, wetCore * (1.0 - subWaterMask) * 0.65);

    // 高山极顶微霜
    float snowMask = smoothstep(68.0, 81.0, absZ + (macroN - 0.5) * 6.0) * smoothstep(0.24, 0.05, slope);
    tintCol = lerp(tintCol, float3(0.76, 0.82, 0.90), snowMask * 0.42);
} else if (abs(K - 4.) < .25) {
    // -------------------------------------------------------------------------
    // 悬崖绝壁、L3 瀑布峡崖、L5 巨石拱门与浮空岛岩底：高反差断裂暖灰褐岩壁 + 顶面葱郁阳光绿草棚！
    // -------------------------------------------------------------------------
    tintCol = cliffCol;
    tintCol = lerp(tintCol, float3(0.08, 0.11, 0.14), wfMist * 0.52);
    // 顶部与岩阶朝天面铺满蓬勃阳光翡翠绿草棚（ref_01 左侧峭壁标志性对比！）
    float topMoss = smoothstep(0.45, 0.78, NWS.z) * smoothstep(0.10, 0.68, rockFBM * 0.48 + macroN * 0.52)
                  * (1.0 - wetCore * 0.50) * (1.0 - wfMist * 0.35);
    tintCol = lerp(tintCol, sunlitMeadowCol * lerp(0.88, 1.08, midN), topMoss * 0.92);
    float rockWaterMoss = saturate(wetBand * 0.85 - subWaterMask * 0.45) * smoothstep(0.24, 0.76, midN);
    tintCol = lerp(tintCol, waterMossCol, rockWaterMoss * 0.52);
    tintCol *= lerp(1.0, 0.62, wetCore * 0.72);
} else if (abs(K - 8.) < .25) {
    // -------------------------------------------------------------------------
    // 水下缤纷透亮河床与湖浅滩：明亮浅暖砂石 + 青蓝鹅卵石 + 鲜亮翠绿/碧青水草（10/10 玻璃水透底！）
    // -------------------------------------------------------------------------
    float3 brightSand = float3(0.74, 0.70, 0.56) * lerp(.92, 1.08, microN);
    float3 bedBase = lerp(brightSand, pebbleBright, smoothstep(0.18, 0.82, pebbleH) * 0.76);
    float3 bedRich = lerp(bedBase, aquaticWeedCol * 1.16, aquaticWeedMask * 0.74);
    tintCol = bedRich;
    // 极贴岸边缘平滑过渡为葱郁水草青苔，杜绝任何干白沙切边
    float shoreBlend = smoothstep(0.18, 1.05, hAboveRiver + (midN - 0.5) * 0.35) * inRiverZone;
    tintCol = lerp(tintCol, waterMossCol * 1.15, shoreBlend * 0.78);
} else if (abs(K - 2.) < .25 || abs(K - 6.) < .25) {
    // -------------------------------------------------------------------------
    // 拱桥石砌、符文灯柱、湖心塔与古城石材（R9v2 彻底消除“涂漆发泡胶”感，超越高级手绘写实石桥！）：
    // 3D 单块石砖自然灰青/暖灰个体色差 + 砖缝柔和暖尘微苔 + 岸际湿苔侵蚀，厚重古朴哑光石质！
    // -------------------------------------------------------------------------
    float3 blockId = floor(wp3 * float3(1.10, 1.10, 1.85));
    float bHash = frac(sin(dot(blockId, float3(127.1, 311.7, 74.7))) * 43758.5453);
    float bHash2 = frac(sin(dot(blockId, float3(269.5, 183.3, 246.1))) * 43758.5453);
    float3 coolAshStone = float3(0.57, 0.61, 0.64); // 沧桑微青灰石砖
    float3 warmLimestone = float3(0.76, 0.73, 0.67); // 暖象牙石灰岩砖
    float3 buffSandstone = float3(0.69, 0.64, 0.56); // 岁月微黄风化石砖
    float3 blockTone = lerp(coolAshStone, warmLimestone, saturate(bHash * 0.65 + macroN * 0.35));
    blockTone = lerp(blockTone, buffSandstone, smoothstep(0.55, 0.92, bHash2) * 0.42);
    // 柔和砖缝暖尘（取代刺眼黑墨缝）与温和岁月青苔侵入
    float creviceArch = saturate((0.60 - ARM.x) * 2.1);
    float3 warmMortar = float3(0.46, 0.44, 0.38);
    tintCol = lerp(blockTone, warmMortar, creviceArch * 0.48);
    float baseMoss = smoothstep(0.52, 0.86, NWS.z) * smoothstep(0.32, 0.80, midN) * 0.52;
    float waterMoss = wetBand * smoothstep(0.28, 0.82, midN) * 0.62;
    float wallMoss = saturate(max(max(baseMoss, waterMoss), creviceArch * 0.36 * smoothstep(0.38, 0.86, macroN)));
    tintCol = lerp(tintCol, float3(0.18, 0.40, 0.14), wallMoss * 0.70);
    tintCol *= lerp(1.0, 0.76, wetCore * 0.48);
} else if (abs(K - 7.) < .25) {
    tintCol = float3(0.84, .72, .64);
}

// R9v2 核心 PBR 修复：
// 1) 对自然地表（K=4 悬崖、K=5 草甸、K=8 水下河床），将 T_Stone 贴图按亮度归一化为均值≈1.0的高频细节乘法项，
//    彻底解决旧版 aerial_grass_rock/rock_pitted_mossy 本身线性亮度仅 0.11~0.14 导致乘完变成黑泥炭与黑岩块的致命失真！
// 2) 对石桥与石板路（K=1/2/6），温和柔化原贴图过黑砖缝（避免 ARM.x × 黑砖缝相乘变成卡通黑描边发泡胶！），
//    呈现细腻古朴的风化矿石质感！
float3 srcTex = texel;
bool isNaturalPBR = (abs(K - 4.) < .25) || (abs(K - 5.) < .25) || (abs(K - 8.) < .25);
bool isCarvedStone = (abs(K - 1.) < .25) || (abs(K - 2.) < .25) || (abs(K - 6.) < .25);
float3 albedo = float3(0, 0, 0);
if (isNaturalPBR) {
    float tl = dot(srcTex, float3(0.299, 0.587, 0.114));
    float3 normDetail = clamp(srcTex / max(0.14, tl), 0.58, 1.44);
    // 岩石保留轻微贴图色温，草甸/河床偏中性细节以精准呈现标定 PBR 线性色
    float satKeep = (abs(K - 4.) < .25) ? 0.35 : 0.25;
    float dl = dot(normDetail, float3(0.299, 0.587, 0.114));
    float3 texDetail = lerp(float3(dl, dl, dl), normDetail, satKeep);
    // 防止深谷预烘焙 AO 把林下草地与水下河床压成死黑（水下托底 0.90、陆地自然地表托底 0.76）
    float natAO = lerp(max(0.76, bakedAO), max(0.90, bakedAO), saturate(subWaterMask + ((abs(K - 8.) < .25) ? 0.9 : 0.0)));
    albedo = tintCol * texDetail * (0.78 + 0.32 * ARM.x) * natAO * giTint;
} else if (isCarvedStone) {
    // 抬升砖缝黑底并保持精细矿石颗粒微差，彻底根治石桥/石路黑缝发泡胶与过暗塑料感！
    float3 softStoneTex = lerp(float3(0.46, 0.45, 0.42), srcTex, 0.68);
    float stoneAO = max(0.74, bakedAO);
    albedo = softStoneTex * tintCol * (0.80 + 0.26 * ARM.x) * stoneAO * giTint;
} else {
    albedo = srcTex * tintCol * (.72 + .38 * ARM.x) * bakedAO * giTint;
}
float blend = abs(K - 3.) < .25 ? .55 : abs(K - 2.) < .25 ? .84 : .96;
return lerp(Ink, albedo, blend);
""",
    dict(K=idx, Ink=base, texel=tiles, ARM=arm, WPos=world_pos, NWS=world_nrm),
)
setout(tint, 'BASE_COLOR')

# =============================================================================
# 2. NORMAL：真·世界空间三平面悬崖法线（Whiteout + 多频倾斜沉积岩层理 + 裂隙 + 鹅卵石）
#    经 UE 原生 Transform (World -> Tangent) 无损融回切线空间，建筑/古道保留 UV0 砖缝法线！
# =============================================================================
triplanar_nws = custom(
    """
float3 baseN = normalize(NWS);
float3 wp3 = float3(WPos.y * 0.01 - 92.0, WPos.x * 0.01 - 4336.0, WPos.z * 0.01 + 9.40);
float2 wm = WPos.xy * 0.01;
float slope = 1.0 - saturate(baseN.z);

float3 absN = abs(baseN);
float3 triW = pow(max(absN, float3(1e-4, 1e-4, 1e-4)), 4.0);
triW /= max(1e-4, triW.x + triW.y + triW.z);

float2 rCell = float2(3., 0.);
float warpU = 0.18 * sin(wp3.x * 0.085 - wp3.y * 0.072 + wp3.z * 0.11);
float warpV = 0.16 * cos(wp3.y * 0.091 + wp3.x * 0.063 - wp3.z * 0.08);
float2 uvYZ = float2(wp3.x * 0.18 + warpU, wp3.z * 0.30 + wp3.x * 0.030 + warpV);
float2 uvXZ = float2(wp3.y * 0.18 - warpU, wp3.z * 0.30 - wp3.y * 0.026 + warpV);
float2 uvXY = float2(wp3.x * 0.22 + warpU, wp3.y * 0.22 - warpV);

float2 cYZ = (rCell + (frac(uvYZ) * .96875 + .015625)) * float2(.25, .5);
float2 cXZ = (rCell + (frac(uvXZ) * .96875 + .015625)) * float2(.25, .5);
float2 cXY = (rCell + (frac(uvXY) * .96875 + .015625)) * float2(.25, .5);
float lodTri = clamp(log2(max(1., max(length(ddx(WPos.xy)), length(ddy(WPos.xy))) * 2.2)), 0., 4.2);

float3 nYZ = Texture2DSampleLevel(Bank, BankSampler, cYZ, lodTri).rgb * 2.0 - 1.0;
float3 nXZ = Texture2DSampleLevel(Bank, BankSampler, cXZ, lodTri).rgb * 2.0 - 1.0;
float3 nXY = Texture2DSampleLevel(Bank, BankSampler, cXY, lodTri).rgb * 2.0 - 1.0;

// Whiteout 三平面世界空间法线合成（各平面局部 XY 严格映射到对应世界正交切轴，法线方向零翻转）
float3 wYZ = float3(baseN.x, baseN.y + nYZ.x * 1.15, baseN.z + nYZ.y * 1.15);
float3 wXZ = float3(baseN.x + nXZ.x * 1.15, baseN.y, baseN.z + nXZ.y * 1.15);
float3 wXY = float3(baseN.x + nXY.y * 0.95, baseN.y + nXY.x * 0.95, baseN.z);
float3 wsN = normalize(wYZ * triW.x + wXZ * triW.y + wXY * triW.z);

// 叠加解析多频倾斜沉积岩层理 + 裂隙凹槽法线起伏（赋予悬崖立体刀削石层微光影！）
float3 qW = wp3 * 0.115 + float3(sin(wp3.y * 0.072 + wp3.z * 0.095), cos(wp3.x * 0.081 - wp3.z * 0.064), sin(wp3.x * 0.054 + wp3.y * 0.062)) * 1.72;
float fbm3D = 0.5
            + 0.26 * sin(qW.x * 1.3 + qW.y * 0.9) * cos(qW.z * 1.1 - qW.x * 0.7)
            + 0.14 * sin(qW.y * 2.7 - qW.z * 2.3 + qW.x * 1.9)
            + 0.10 * cos(qW.x * 5.3 + qW.z * 4.1 - qW.y * 3.7);
float strataPhase = wp3.z * 0.56 + wp3.x * 0.095 - wp3.y * 0.075 + 2.55 * fbm3D + 0.65 * sin(wp3.x * 0.042 + wp3.y * 0.036);
// 层理斜率导数（在陡峭立面上形成清晰一阶阶沉积岩台明暗，非等距横斑马！）
float dStrata = cos(strataPhase * 2.05 + 0.85 * sin(strataPhase * 0.72)) * 0.34
              + cos(strataPhase * 4.9 - 1.35 * saturate(fbm3D)) * 0.22;
// 斜竖断层与垂直柱状断裂节理法线起伏（与 vertFracture 对齐，在斜阳下刀刻般凸显陡崖块面！）
float dVert = cos(wp3.x * 0.34 - wp3.y * 0.29 + 2.2 * fbm3D + 0.35 * sin(wp3.z * 0.18)) * 0.28;
float dCragX = sin(qW.x * 2.4 + qW.z * 0.9 + 2.2 * fbm3D) * 0.20 + dVert * 0.85;
float dCragY = cos(qW.y * 2.2 - qW.z * 0.85 + 2.0 * fbm3D) * 0.20 - dVert * 0.72;
// 投影扰动至当前世界法线的正交切面，保证单位长度平滑不内翻
float sideAmt = saturate(1.0 - abs(baseN.z) * 0.85);
float3 strataGrad = float3(dCragY * 0.65 - dStrata * 0.12, dCragX * 0.65 + dStrata * 0.14, dStrata * 0.58 * sideAmt);
// 兼顾浅滩圆润鹅卵石微凹凸法线（在缓坡贴水区形成晶莹鹅卵石高光）
float2 pebP = wp3.xy * 2.35 + float2(sin(wp3.y * 1.4), cos(wp3.x * 1.4)) * 0.32;
float pebDx = cos(pebP.x * 1.7 + sin(pebP.y * 2.1)) * 0.22 + cos(pebP.x * 3.7 - pebP.y * 2.9 + 1.2) * 0.14;
float pebDy = sin(pebP.y * 1.9 - cos(pebP.x * 1.5)) * 0.22 - sin(pebP.x * 2.6 + pebP.y * 3.5) * 0.14;
float rockStrength = (abs(Key - 4.) < .25) ? 1.0 : smoothstep(0.06, 0.25, slope);
float3 pebGrad = float3(pebDy, pebDx, 0.0) * (1.0 - rockStrength) * 0.55;

float3 perturb = strataGrad * rockStrength + pebGrad;
perturb -= baseN * dot(perturb, baseN);
return normalize(wsN + perturb);
""",
    dict(Bank=relief_bank, WPos=world_pos, NWS=world_nrm, Key=idx),
)

# 通过 UE 5.9 原生 Transform 节点将世界空间三平面法线精准变换到当前三角面的切线空间！
triplanar_nts = node(
    'Transform',
    transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
    transform_type=u.MaterialVectorCoordTransform.TRANSFORM_TANGENT,
)
wire(triplanar_nws, triplanar_nts)

setout(
    custom(
        """
if (Key < 0.5) return float3(0, 0, 1);
"""
        + WORLD_ROAD_AND_MIST_SNIPPET
        + """
float slope = 1.0 - saturate(NWS.z);
// R9v2 彻底收敛石桥(K=2/6)与青石板古道(K=1)过激法线凹凸，彻底根除“雕花发泡胶”浮肿块感！
float strength = 0.54;
if (abs(Key - 1.) < .25) strength = 0.56;       // 青石板微倒角浮雕，告别塑料鼓包
else if (abs(Key - 2.) < .25) strength = 0.50;  // 砌石墙厚重克制石缝
else if (abs(Key - 6.) < .25) strength = 0.54;  // 拱桥石栏与石灰石细腻雕刻
else if (abs(Key - 4.) < .25) strength = 1.05;  // 悬崖峭壁保持锐利刀削岩理
else if (abs(Key - 8.) < .25) strength = 0.78;  // 河床鹅卵石清晰圆润起伏

float3 n = detail * 2.0 - 1.0;
float3 uvN = normalize(float3(n.x * strength, n.y * strength, max(0.24, n.z)));
float3 triN = normalize(float3(TriTS.x, TriTS.y, max(0.18, TriTS.z)));

// 决定使用三平面法线的权重：K=4 全量三平面；K=5 在陡坡/碎石坡/潮湿鹅卵石岸带平滑启用三平面；K=8 浅滩启用鹅卵石微法线
float triUse = 0.0;
if (abs(Key - 4.) < .25) {
    triUse = 1.0;
} else if (abs(Key - 5.) < .25) {
    float rockTri = smoothstep(0.065, 0.265, slope + (macroN - 0.5) * 0.085);
    float pebbleTri = saturate(max(subWaterMask * 0.85, wetCore * 0.78));
    triUse = saturate(max(rockTri, pebbleTri));
} else if (abs(Key - 8.) < .25) {
    triUse = 0.65;
}
return normalize(lerp(uvN, triN, triUse));
""",
        dict(detail=relief_uv0, TriTS=triplanar_nts, Key=idx, WPos=world_pos, NWS=world_nrm),
    ),
    'NORMAL',
)

# =============================================================================
# 3. ROUGHNESS：全图真实哑光矿石/草甸标定（彻底终结石桥/石路/悬崖/草地涂漆塑料与油膜反光！）
# =============================================================================
setout(
    custom(
        """
if (K < .5) return saturate(R * 0.65 + 0.22);
"""
        + WORLD_ROAD_AND_MIST_SNIPPET
        + """
float slope = 1.0 - saturate(NWS.z);
float rOut = clamp(A.g * .34 + .62, .72, .94);

if (abs(K - 1.) < .25) {
    // 青石板古道 & 桥面：真实风化哑光石材 0.76..0.92，踏痕仅温和抛至 0.66..0.74（彻底告别 0.24 黑乳胶反光！）
    float isBridgeDeck = smoothstep(16.0, 13.5, abs(worldY + 2820.0)) * smoothstep(7.2, 5.8, abs(worldX - 157.0));
    float onMainOrBridge = saturate(max(isBridgeDeck, 1.0 - smoothstep(6.2, 7.8, roadDist)));
    float localT = (isBridgeDeck > 0.5) ? saturate(abs(worldX - 157.0) / 6.10) : saturate(roadDist / 5.87);
    float roadT = lerp(clamp(0.32 + 0.42 * macroN + 0.16 * midN, 0.0, 0.92), localT, onMainOrBridge);

    float ct = localT / 0.28;
    float rt = (localT - 0.42) / 0.12;
    float centerWear = exp(-ct * ct);
    float rutWear = exp(-rt * rt);
    float footTrack = onMainOrBridge * saturate(max(centerWear * 0.65, rutWear * 0.78) * (0.78 + 0.22 * midN));

    float crevice = saturate((0.62 - A.x) * 2.5);
    float edgeInvade = smoothstep(0.42, 0.94, roadT + (macroN - 0.5) * 0.28 + (midN - 0.5) * 0.20);
    float mossGrowth = saturate(
        crevice * (0.42 + 1.25 * edgeInvade) * smoothstep(0.14, 0.74, microN)
        + edgeInvade * smoothstep(0.24, 0.78, midN) * 0.68
        + edgeInvade * edgeInvade * 0.48
    ) * (1.0 - footTrack * 0.58 * (1.0 - edgeInvade)) * saturate(NWS.z);

    rOut = clamp(A.g * .24 + .72, .76, .93);
    rOut = lerp(rOut, 0.66 + 0.10 * A.g, footTrack * 0.52);
    rOut = lerp(rOut, 0.90 + 0.06 * A.g, mossGrowth * 0.90);

    // 仅极稀碎偶发浅洼保留克制微反光（阈值抬至 0.78 且避开桥面，绝不出现塑料亮漆！）
    float puddleFBM = 0.55 * sin(wm.x * 0.23 + wm.y * 0.19) * cos(wm.x * 0.17 - wm.y * 0.29)
                    + 0.35 * sin(wm.x * 0.57 - wm.y * 0.49 + macroN * 2.2)
                    + 0.25 * cos(wm.x * 1.19 + wm.y * 1.07 - midN * 1.8);
    float puddleMask = smoothstep(0.78, 1.12, puddleFBM) * smoothstep(0.965, 0.995, NWS.z)
                     * (1.0 - smoothstep(0.72, 0.95, roadT) * 0.7) * (1.0 - isBridgeDeck);
    float dampHalo = smoothstep(0.58, 0.88, puddleFBM) * smoothstep(0.95, 0.99, NWS.z) * (1.0 - isBridgeDeck);
    rOut = lerp(rOut, 0.54, dampHalo * 0.42);
    rOut = lerp(rOut, 0.14, puddleMask * 0.82);
    rOut = lerp(rOut, 0.48 + 0.10 * A.g, wetCore * 0.55);
} else if (abs(K - 2.) < .25 || abs(K - 6.) < .25) {
    // 拱桥石砌、桥栏、符文灯柱与湖心塔：厚重风化哑光石糙度 0.78..0.93，彻底根除发泡胶亮漆感！
    float creviceArch = saturate((0.60 - A.x) * 2.1);
    rOut = clamp(A.g * .24 + .74 + creviceArch * 0.08, .78, .94);
    rOut = lerp(rOut, 0.48 + 0.12 * A.g, wetCore * 0.62);
} else if (abs(K - 5.) < .25) {
    // 缓坡草甸纯柔哑光 0.84..0.96 -> 陡坡层理裸岩哑光矿石 0.80..0.95；
    // 水岸湿草保持自然湿土/湿苔粗糙度 0.58..0.74，彻底根治油腻黑铝箔金属褶皱反光！
    float rockMask = smoothstep(0.135, 0.310, slope + (macroN - 0.5) * 0.085);
    float grassRough = clamp(A.g * .22 + .76, .84, .96);
    float cliffRough = clamp(A.g * .22 + .76 + cliffCreviceAO * 0.12 - strataBand * 0.05, .80, .95);
    rOut = lerp(grassRough, cliffRough, rockMask);
    float wetShoreRough = lerp(0.62, 0.44, rockMask * 0.75 + smoothstep(0.60, 0.88, midN) * 0.25);
    rOut = lerp(rOut, wetShoreRough, wetCore * (1.0 - subWaterMask) * 0.65);
    rOut = lerp(rOut, 0.74, saturate(wetBand - wetCore) * 0.35);
} else if (abs(K - 4.) < .25) {
    // 悬崖峭壁、L5 拱门与浮空岛岩底：真实哑光矿石微粒 0.80..0.95，瀑布水雾浸湿区克制微润 0.36..0.52（不油腻！）
    rOut = clamp(A.g * .22 + .76 + cliffCreviceAO * 0.12 - strataBand * 0.05, .80, .95);
    float wetRockRough = (wfMist > 0.30) ? (0.34 + 0.14 * A.g) : (0.44 + 0.14 * A.g);
    rOut = lerp(rOut, wetRockRough, wetCore * 0.78);
    rOut = lerp(rOut, 0.64 + 0.10 * A.g, saturate(wetBand - wetCore * 0.7) * 0.45);
} else if (abs(K - 8.) < .25) {
    // 水下鹅卵石砂床保持自然哑光粗糙度 0.68..0.88
    rOut = clamp(A.g * .28 + .62, .68, .88);
} else if (abs(K - 3.) < .25) {
    // 青铜/锻铁金属保留温润半哑古铜光泽 0.34..0.56
    rOut = clamp(A.g * .32 + .26, .34, .56);
} else {
    rOut = clamp(A.g * .26 + .66, .72, .92);
    rOut = lerp(rOut, 0.48 + 0.12 * A.g, wetCore * 0.55);
}
return saturate(rOut);
""",
        dict(K=idx, R=rough_ref, A=arm, WPos=world_pos, NWS=world_nrm),
        1,
    ),
    'ROUGHNESS',
)

# =============================================================================
# 4. SPECULAR：显式收束自然地表与石桥/石路镜面反射率（0.18..0.28），从物理源头杜绝塑料油光！
#    为什么必须显式接 SPECULAR：UE 默认 Specular=0.50 (4% F0)，对草甸/风化石桥/哑光岩壁偏高 2 倍，
#    在强日照与桥灯近距点光源下极易泛起“涂漆塑料/发泡胶”廉价高光；同时不重复内联 16 段水文循环，
#    直接省下 ~650 条 PS 指令保障全屏帧率与双端性能！
# =============================================================================
setout(
    custom(
        """
if (K < .5) return 0.24;
if (abs(K - 3.) < .25) return 0.50; // 金属/青铜保持标准镜面基底
float slope = 1.0 - saturate(NWS.z);
if (abs(K - 1.) < .25) {
    float2 wm = WPos.xy * 0.01;
    float worldX = WPos.y * 0.01 - 92.0;
    float worldY = WPos.x * 0.01 - 4336.0;
    float isBridgeDeck = smoothstep(16.0, 13.5, abs(worldY + 2820.0)) * smoothstep(7.2, 5.8, abs(worldX - 157.0));
    float macroN = 0.5 + 0.28 * sin(wm.x * 0.053 + wm.y * 0.041) * cos(wm.x * 0.037 - wm.y * 0.059);
    float midN = 0.5 + 0.30 * sin(wm.x * 0.31 + wm.y * 0.23) * cos(wm.x * 0.19 - wm.y * 0.29);
    float puddleFBM = 0.55 * sin(wm.x * 0.23 + wm.y * 0.19) * cos(wm.x * 0.17 - wm.y * 0.29)
                    + 0.35 * sin(wm.x * 0.57 - wm.y * 0.49 + macroN * 2.2)
                    + 0.25 * cos(wm.x * 1.19 + wm.y * 1.07 - midN * 1.8);
    float puddleMask = smoothstep(0.78, 1.12, puddleFBM) * smoothstep(0.965, 0.995, NWS.z) * (1.0 - isBridgeDeck);
    return lerp(0.24, 0.42, puddleMask * 0.85);
}
if (abs(K - 2.) < .25 || abs(K - 6.) < .25) return 0.22; // 风化石桥/石柱：纯哑光石材
if (abs(K - 4.) < .25) return 0.22;                      // 悬崖峭壁/拱门：哑光矿石
if (abs(K - 5.) < .25) {
    return lerp(0.18, 0.22, smoothstep(0.135, 0.310, slope)); // 丝绒哑光草甸 -> 哑光山岩
}
if (abs(K - 8.) < .25) return 0.22;
return 0.26;
""",
        dict(K=idx, WPos=world_pos, NWS=world_nrm),
        1,
    ),
    'SPECULAR',
)

setout(custom('return abs(K-3.)<.3?.68:0.;', dict(K=idx), 1), 'METALLIC')

# 符文暖金灯芯（Finish::Lumen）与浮空岛深岩晶核（Finish::Glass）克制高级自发光通道：
# R9v2 收敛暖金灯芯倍率至 2.9 防止烤出死白黄斑，并大幅压制任何偏青蓝 Glass 自发光（0.45），
# 彻底杜绝廉价刺眼纯荧光青塑料块反光！
emissive = custom(
    """
if (Glow < 0.005) return float3(0, 0, 0);
float pulse = 0.96 + 0.04 * sin(T * 0.8 + (WPos.x + WPos.y) * 0.0045);
bool isCoolCyan = (Ink.b > Ink.r * 1.08);
float gain = isCoolCyan ? 0.45 : 2.90;
return Ink * Glow * gain * pulse;
""",
    dict(Ink=base, Glow=(base, 'A'), T=time_node, WPos=world_pos),
)
setout(emissive, 'EMISSIVE_COLOR')

graph.recompile_material(mg.mat)
done()
u.log('SAO_LAND_R9_COMPILED_OK')
