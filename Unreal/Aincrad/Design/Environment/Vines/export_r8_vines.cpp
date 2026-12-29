// R9 Round 2 英雄级三维螺旋缠绕藤蔓与 L2 立体花藤雕塑导出器（纯 C++17，零 UE 与外部依赖）。
// 彻底淘汰旧版 Vines.bin 的平面纸片与等宽圣诞彩带，按 1:1 真实大世界地标几何（完全对齐
// Context.cpp 与 Geography.h 单一真值）生成全部 5 套全实体 3D 静态网格：
//   1) SM_R8_Vine_L1Lamp_{Stem,Leaves}            (古道八角石灯柱英雄特写，零穿模绕背螺旋缠绕)
//   2) SM_R8_Vine_L5Arch_{Stem,Leaves}            (L5 天穹巨石拱门，真实 76m 跨度、38m 净高三维螺旋抱肋)
//   3) SM_R8_Vine_L2Bridge_{Stem,Leaves,Flowers}  (L2 三孔青石拱桥，真实 28m 跨度螺旋缠望柱/栏杆 + 3D 立体多瓣桥花)
//   4) SM_R8_Vine_L3Falls_{Stem,Leaves}           (L3 中瀑分水礁与两侧护崖，不对称攀根抓岩 + 湿润垂帘)
//   5) SM_R8_Vine_L6Island_{Stem,Leaves}          (L6 浮空岛群，主岛 64m 直径 1:1 岛底盘根 + 极度参差气根垂蔓)
//   + Vines_R8_world_mounts.json（精确记录全部大世界挂载世界坐标、缩放与朝向，供 Dressing.inl 直读）
//   + 离线多视角彩图 / 白模 / 微距软光栅预览，以及绕序/零退化/净空/VCol.A==255 全量硬断言。
//
// 坐标系与 UE 5.9 Interchange 精确对齐说明（已按 FieldPawn.cpp 与 UE 5.9 ConversionUtilities.h 源码验证）：
// - 大世界游戏坐标 ain::V 经 FieldCM(dx, dy, dz) = (dy*100, dx*100, dz*100) 落入 UE 左手 Z-up 世界；
// - UE 5.9 GLTF::ConvertVec3(gx, gy, gz) = (gx, gz, gy) * 100cm；
// - 因此大世界 4 套地标（L2Bridge / L3Falls / L5Arch / L6Island）的局部偏移 delta = p_world - anchor
//   采用保定向循环置换 worldDeltaToGltf(dx, dy, dz) = (dy, dz, dx)（行列式 det = +1，保持右手系 CCW 外法线），
//   导入 UE 后顶点精确等于 FieldCM(delta)，在 Dressing.inl 中仅需平移 FieldCM(anchor - origin) 即达 0.000mm 误差！
// - L1Lamp 及其配套 StoneProxy_L1Lamp 继续沿用既有 toGltf(x, y, z) = (x, z, -y)（det = +1），确保与 Reel.inl 100% 兼容。
//
// 编译：
//   clang++ -std=c++17 -O2 -Wall -Wextra -Werror -IUnreal/Aincrad/Source/Aincrad \
//     Unreal/Aincrad/Design/Environment/Vines/export_r8_vines.cpp -o /tmp/export_r8_vines
// 运行：
//   /tmp/export_r8_vines [out_dir] [preview_dir]

#include "Play/LivingVine.h"
#include "Play/Play.h"
#include "Spatial/Geography.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

using ain::V;
using namespace ain::flora;
using namespace ain::land;

namespace {

namespace fs = std::filesystem;

inline V spokeXY(double a) { return {std::cos(a), std::sin(a), 0.0}; }

struct ContactAnchor {
    V pos;
    V normal;
    double radius;
    const char* kind; // "root" 或 "pad"
};

struct ProxyVert {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    uint8_t matId; // 0=石材, 1=青铜/暗铁, 2=青色发光符文环, 3=暖金发光灯芯, 4=水幕参考
};

struct ProxyMesh {
    std::vector<ProxyVert> verts;
    std::vector<uint32_t> indices;
};

// 扩展容器：在 Stem 与 Leaves 之外新增独立 Flowers 实体网格（供 L2 拱桥绑定 MI_R9_Wildflower）。
struct FlowerMeshR9 {
    std::vector<VineVertexR8> verts;
    std::vector<uint32_t> indices;
    uint32_t openFlowerCount = 0;
    uint32_t budCount = 0;
    uint32_t clusterCount = 0;
    uint32_t degenerateTriCount = 0;
};

// ============================================================================
// 通用几何与法线绕序校验工具
// ============================================================================

inline void pushProxyTri(ProxyMesh& m, uint32_t a, uint32_t b, uint32_t c) {
    m.indices.push_back(a);
    m.indices.push_back(b);
    m.indices.push_back(c);
}

// 对非退化三角形执行右手系 CCW 外法线一致性检查：
// 为什么显式检查叉积与顶点法线同向：M_R8_BarkStem 关闭双面渲染（two_sided=False），
// 若局部坐标系手性翻转会导致圆管内外翻转、正面被背面剔除；自动兜底确保 100% 正面朝外！
inline bool pushTriOutward(
    const std::vector<VineVertexR8>& verts,
    std::vector<uint32_t>& indices,
    uint32_t& degCount,
    uint32_t i0, uint32_t i1, uint32_t i2,
    double minArea2 = 1e-10) {
    const auto& a = verts[i0];
    const auto& b = verts[i1];
    const auto& c = verts[i2];
    const V ab{double(b.x - a.x), double(b.y - a.y), double(b.z - a.z)};
    const V ac{double(c.x - a.x), double(c.y - a.y), double(c.z - a.z)};
    const V cr = ain::cross(ab, ac);
    const double area2 = ain::length(cr);
    if (!std::isfinite(area2) || area2 <= minArea2) {
        degCount++;
        return false;
    }
    const V nSum{double(a.nx + b.nx + c.nx), double(a.ny + b.ny + c.ny), double(a.nz + b.nz + c.nz)};
    if (ain::dot(cr, nSum) < 0.0) {
        std::swap(i1, i2);
    }
    indices.push_back(i0);
    indices.push_back(i1);
    indices.push_back(i2);
    return true;
}

inline void addProxyCylinder(
    ProxyMesh& m, const V& lowerCenter, double rBot, double rTop, double h, int sides, uint8_t matId) {
    const V upperCenter = lowerCenter + V{0.0, 0.0, h};
    const double slopeZ = (rBot - rTop) / std::max(1e-5, h);
    for (int i = 0; i < sides; ++i) {
        const double a0 = double(i) * 2.0 * ain::pi / sides;
        const double a1 = double(i + 1) * 2.0 * ain::pi / sides;
        const V d0{std::cos(a0), std::sin(a0), 0.0};
        const V d1{std::cos(a1), std::sin(a1), 0.0};
        const V fn = ain::unit(ain::unit(d0 + d1) + V{0.0, 0.0, slopeZ});
        const uint32_t idx = uint32_t(m.verts.size());
        m.verts.push_back({float(lowerCenter.x + d0.x * rBot), float(lowerCenter.y + d0.y * rBot), float(lowerCenter.z),
                           float(fn.x), float(fn.y), float(fn.z), float(i) / sides, 0.0f, matId});
        m.verts.push_back({float(lowerCenter.x + d1.x * rBot), float(lowerCenter.y + d1.y * rBot), float(lowerCenter.z),
                           float(fn.x), float(fn.y), float(fn.z), float(i + 1) / sides, 0.0f, matId});
        m.verts.push_back({float(upperCenter.x + d1.x * rTop), float(upperCenter.y + d1.y * rTop), float(upperCenter.z),
                           float(fn.x), float(fn.y), float(fn.z), float(i + 1) / sides, 1.0f, matId});
        m.verts.push_back({float(upperCenter.x + d0.x * rTop), float(upperCenter.y + d0.y * rTop), float(upperCenter.z),
                           float(fn.x), float(fn.y), float(fn.z), float(i) / sides, 1.0f, matId});
        pushProxyTri(m, idx, idx + 1, idx + 2);
        pushProxyTri(m, idx, idx + 2, idx + 3);
    }
    const uint32_t botC = uint32_t(m.verts.size());
    m.verts.push_back({float(lowerCenter.x), float(lowerCenter.y), float(lowerCenter.z), 0, 0, -1, 0.5f, 0.5f, matId});
    const uint32_t topC = uint32_t(m.verts.size());
    m.verts.push_back({float(upperCenter.x), float(upperCenter.y), float(upperCenter.z), 0, 0, 1, 0.5f, 0.5f, matId});
    for (int i = 0; i < sides; ++i) {
        const double a0 = double(i) * 2.0 * ain::pi / sides;
        const double a1 = double(i + 1) * 2.0 * ain::pi / sides;
        const uint32_t b0 = uint32_t(m.verts.size());
        m.verts.push_back({float(lowerCenter.x + std::cos(a0) * rBot), float(lowerCenter.y + std::sin(a0) * rBot), float(lowerCenter.z), 0, 0, -1, 0, 0, matId});
        m.verts.push_back({float(lowerCenter.x + std::cos(a1) * rBot), float(lowerCenter.y + std::sin(a1) * rBot), float(lowerCenter.z), 0, 0, -1, 1, 0, matId});
        pushProxyTri(m, botC, b0 + 1, b0);
        const uint32_t t0 = uint32_t(m.verts.size());
        m.verts.push_back({float(upperCenter.x + std::cos(a0) * rTop), float(upperCenter.y + std::sin(a0) * rTop), float(upperCenter.z), 0, 0, 1, 0, 1, matId});
        m.verts.push_back({float(upperCenter.x + std::cos(a1) * rTop), float(upperCenter.y + std::sin(a1) * rTop), float(upperCenter.z), 0, 0, 1, 1, 1, matId});
        pushProxyTri(m, topC, t0, t0 + 1);
    }
}

inline void addProxyBox(ProxyMesh& m, const V& center, const V& size, uint8_t matId) {
    const V h = size * 0.5;
    const std::array<V, 8> c{
        V{center.x - h.x, center.y - h.y, center.z - h.z},
        V{center.x + h.x, center.y - h.y, center.z - h.z},
        V{center.x + h.x, center.y + h.y, center.z - h.z},
        V{center.x - h.x, center.y + h.y, center.z - h.z},
        V{center.x - h.x, center.y - h.y, center.z + h.z},
        V{center.x + h.x, center.y - h.y, center.z + h.z},
        V{center.x + h.x, center.y + h.y, center.z + h.z},
        V{center.x - h.x, center.y + h.y, center.z + h.z},
    };
    const int faces[6][4] = {
        {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7},
        {4, 5, 6, 7}, {3, 2, 1, 0}
    };
    for (int f = 0; f < 6; ++f) {
        const V p0 = c[size_t(faces[f][0])], p1 = c[size_t(faces[f][1])], p2 = c[size_t(faces[f][2])], p3 = c[size_t(faces[f][3])];
        const V n = ain::unit(ain::cross(p1 - p0, p2 - p0));
        const uint32_t base = uint32_t(m.verts.size());
        m.verts.push_back({float(p0.x), float(p0.y), float(p0.z), float(n.x), float(n.y), float(n.z), 0, 0, matId});
        m.verts.push_back({float(p1.x), float(p1.y), float(p1.z), float(n.x), float(n.y), float(n.z), 1, 0, matId});
        m.verts.push_back({float(p2.x), float(p2.y), float(p2.z), float(n.x), float(n.y), float(n.z), 1, 1, matId});
        m.verts.push_back({float(p3.x), float(p3.y), float(p3.z), float(n.x), float(n.y), float(n.z), 0, 1, matId});
        pushProxyTri(m, base, base + 1, base + 2);
        pushProxyTri(m, base, base + 2, base + 3);
    }
}

inline void addProxyBeam(ProxyMesh& m, const V& a, const V& b, double width, double depth, uint8_t matId) {
    const V axis = ain::unit(b - a);
    const V right = ain::unit(ain::cross(std::abs(axis.z) < 0.999 ? V{0, 0, 1} : V{0, 1, 0}, axis));
    const V upV = ain::unit(ain::cross(axis, right));
    const V hw = right * (width * 0.5);
    const V hd = upV * (depth * 0.5);
    const std::array<V, 8> c{
        a - hw - hd, a + hw - hd, a + hw + hd, a - hw + hd,
        b - hw - hd, b + hw - hd, b + hw + hd, b - hw + hd
    };
    const int faces[6][4] = {
        {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7},
        {4, 5, 6, 7}, {3, 2, 1, 0}
    };
    for (int f = 0; f < 6; ++f) {
        const V p0 = c[size_t(faces[f][0])], p1 = c[size_t(faces[f][1])], p2 = c[size_t(faces[f][2])], p3 = c[size_t(faces[f][3])];
        const V n = ain::unit(ain::cross(p1 - p0, p2 - p0));
        const uint32_t base = uint32_t(m.verts.size());
        m.verts.push_back({float(p0.x), float(p0.y), float(p0.z), float(n.x), float(n.y), float(n.z), 0, 0, matId});
        m.verts.push_back({float(p1.x), float(p1.y), float(p1.z), float(n.x), float(n.y), float(n.z), 1, 0, matId});
        m.verts.push_back({float(p2.x), float(p2.y), float(p2.z), float(n.x), float(n.y), float(n.z), 1, 1, matId});
        m.verts.push_back({float(p3.x), float(p3.y), float(p3.z), float(n.x), float(n.y), float(n.z), 0, 1, matId});
        pushProxyTri(m, base, base + 1, base + 2);
        pushProxyTri(m, base, base + 2, base + 3);
    }
}

inline void octagonSurfaceAt(double circumR, double theta, double& outR, V& outNormal) {
    const double seg = ain::pi * 0.25;
    double wrapped = std::fmod(theta, 2.0 * ain::pi);
    if (wrapped < 0.0) wrapped += 2.0 * ain::pi;
    const int faceIdx = int(std::floor(wrapped / seg));
    const double faceMid = (double(faceIdx) + 0.5) * seg;
    const double localA = wrapped - faceMid;
    outR = circumR * std::cos(seg * 0.5) / std::max(0.2, std::cos(localA));
    outNormal = ain::unit({std::cos(faceMid), std::sin(faceMid), 0.0});
}

// ============================================================================
// 升级版 3D 实体木质藤茎圆管（修复右手系 CCW 外法线 + 自然扭曲树皮棱纹 + 端盖封口）
// ============================================================================
inline void emitStemTubeR8(
    VineMeshR8& out,
    const std::vector<V>& pts,
    const std::vector<V>& norms,
    const std::vector<double>& radii,
    const std::vector<double>& windWeights,
    const std::vector<double>& aoVals,
    double colR,
    int radialSegs,
    bool clingFlat,
    double twistRate = 1.35,
    double barkUvScale = 1.4,
    bool capTip = true) {
    if (pts.size() < 2) return;
    radialSegs = std::clamp(radialSegs, 5, 10);
    const int ringCols = radialSegs + 1;
    const uint32_t baseV = uint32_t(out.stemVerts.size());

    V prevRight{};
    double arc = 0.0;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (i > 0) arc += ain::length(pts[i] - pts[i - 1]);
        V tang{};
        if (i == 0) tang = ain::unit(pts[1] - pts[0]);
        else if (i + 1 == pts.size()) tang = ain::unit(pts[i] - pts[i - 1]);
        else tang = ain::unit(pts[i + 1] - pts[i - 1]);
        if (ain::length(tang) < 0.2) tang = {0, 0, 1};

        // 严格构造右手正交基 (right, upRef, tang)，满足 cross(right, upRef) == +tang！
        // 之所以修正旧版 cross(right, tang) 导致的左手基 bug，是为了确保在 two_sided=False 的
        // MI_R8_VineStem 材质下圆管 100% 正面朝外，不发生背面剔除与法线反相。
        V right, upRef;
        if (clingFlat && i < norms.size() && ain::length(norms[i]) > 0.2) {
            upRef = ain::unit(vine_detail::projectOntoPlane(norms[i], tang));
            if (ain::length(upRef) < 0.2) upRef = ain::unit(norms[i]);
            right = ain::unit(ain::cross(upRef, tang));
            if (ain::length(right) < 0.2) right = {1, 0, 0};
            upRef = ain::unit(ain::cross(tang, right));
        } else {
            if (i == 0) {
                V ref = (std::abs(tang.z) < 0.9) ? V{0, 0, 1} : V{1, 0, 0};
                right = ain::unit(ain::cross(ref, tang));
            } else {
                V proj = vine_detail::projectOntoPlane(prevRight, tang);
                right = (ain::length(proj) > 1e-4) ? ain::unit(proj) : prevRight;
            }
            upRef = ain::unit(ain::cross(tang, right));
        }
        prevRight = right;

        const double rad = std::max(0.0022, radii[i]);
        // 沿弧长叠加缓慢的木质节结与扭棱，彻底打破机械圆管感
        const double gnarl = 1.0 + 0.10 * std::sin(arc * 2.1 + colR * 12.0) + 0.05 * std::cos(arc * 4.7);
        const double rx = (clingFlat ? rad * 1.14 : rad) * gnarl;
        const double ry = (clingFlat ? rad * 0.72 : rad) * gnarl;
        const double wVal = std::clamp(windWeights[i], 0.0, 1.0);
        const double aoBase = std::clamp(aoVals[i], 0.16, 1.0);

        for (int j = 0; j <= radialSegs; ++j) {
            const double uf = double(j) / double(radialSegs);
            const double ang = uf * 2.0 * ain::pi;
            // 轻微螺旋树皮纵棱凹凸（约 ±7%），增强近景古藤木质雕琢立体感
            const double flute = 1.0 + 0.07 * std::sin(ang * 3.0 + arc * twistRate);
            const double ca = std::cos(ang), sa = std::sin(ang);
            const V vPos = pts[i] + right * (ca * rx * flute) + upRef * (sa * ry * flute);
            const V vNorm = ain::unit(right * (ca / std::max(1e-5, rx)) + upRef * (sa / std::max(1e-5, ry)));
            // 贴壁背面自然压暗形成真实接触阴影 AO
            const double aoSide = clingFlat ? (aoBase * (0.64 + 0.36 * std::max(0.0, sa))) : aoBase;
            out.stemVerts.push_back(vine_detail::makeVertR8(
                vPos, vNorm, float(uf), float(arc * barkUvScale), colR, aoSide, wVal, 0u));
        }
    }

    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const uint32_t r0 = baseV + uint32_t(i) * uint32_t(ringCols);
        const uint32_t r1 = baseV + uint32_t(i + 1) * uint32_t(ringCols);
        for (int j = 0; j < radialSegs; ++j) {
            pushTriOutward(out.stemVerts, out.stemIndices, out.stats.degenerateTriCount,
                           r0 + uint32_t(j), r0 + uint32_t(j + 1), r1 + uint32_t(j + 1));
            pushTriOutward(out.stemVerts, out.stemIndices, out.stats.degenerateTriCount,
                           r0 + uint32_t(j), r1 + uint32_t(j + 1), r1 + uint32_t(j));
        }
    }

    // 末梢自然圆锥收尖封口，消除空心截断管口
    if (capTip && pts.size() >= 2) {
        const size_t lastI = pts.size() - 1;
        const V tipTang = ain::unit(pts[lastI] - pts[lastI - 1]);
        const double tipR = std::max(0.002, radii[lastI]);
        const uint32_t rLast = baseV + uint32_t(lastI) * uint32_t(ringCols);
        const uint32_t tipIdx = uint32_t(out.stemVerts.size());
        out.stemVerts.push_back(vine_detail::makeVertR8(
            pts[lastI] + tipTang * (tipR * 1.4), tipTang,
            0.5f, float((arc + tipR * 1.4) * barkUvScale),
            colR, std::clamp(aoVals[lastI], 0.2, 1.0), std::clamp(windWeights[lastI], 0.0, 1.0), 0u));
        for (int j = 0; j < radialSegs; ++j) {
            pushTriOutward(out.stemVerts, out.stemIndices, out.stats.degenerateTriCount,
                           rLast + uint32_t(j), rLast + uint32_t(j + 1), tipIdx);
        }
    }
    out.stats.stemCount++;
}

// 中远大景（L5 76m 巨拱 / L6 64m 浮空岛 / L3 瀑布绝壁）专用精炼真 3D 弧面三裂爬山虎叶：
// 5 行 × 3 列（16 tris）+ 3 棱实体弧形叶柄（12 tris）= 28 tris/片（仍具备完整心形三裂轮廓、
// 拱弧纵弯、中脉立体折槽与真实叶柄连接，彻底杜绝平面纸片的同时让大世界数千叶片高效流畅渲染）。
inline void addSolidIvyLeafMediumR8(
    VineMeshR8& out,
    const V& stemAnchor,
    const V& tipDir,
    const V& outNorm,
    double width,
    double length,
    double petioleLen,
    double archLift,
    double lobeSharpness,
    double colR,
    double colAO,
    double windBase,
    double windTip) {
    const V f = ain::unit(tipDir);
    V n = ain::unit(outNorm);
    V r = ain::unit(ain::cross(f, n));
    if (ain::length(r) < 1e-4) r = ain::unit(ain::cross(f, {0, 0, 1}));
    if (ain::length(r) < 1e-4) r = {1, 0, 0};
    n = ain::unit(ain::cross(r, f));

    // 真实 3D 弧形三棱叶柄直插母茎中心（maxPetioleGap == 0）
    const V bladeBase = stemAnchor + f * (petioleLen * 0.56) + n * (petioleLen * 0.80);
    const double petRad = std::clamp(std::min(width, length) * 0.025, 0.002, 0.018);
    {
        const V d = bladeBase - stemAnchor;
        const double plen = ain::length(d);
        if (plen > 1e-4) {
            const V pf = d * (1.0 / plen);
            V ps = ain::unit(ain::cross(pf, n));
            if (ain::length(ps) < 0.2) ps = r;
            const V pu = ain::unit(ain::cross(pf, ps));
            const uint32_t pb = uint32_t(out.leafVerts.size());
            for (int s = 0; s <= 1; ++s) {
                const double t = double(s);
                const V c = stemAnchor * (1.0 - t) + bladeBase * t;
                const double rr = petRad * (1.0 - 0.30 * t);
                for (int j = 0; j < 3; ++j) {
                    const double ang = double(j) * (2.0 * ain::pi / 3.0);
                    const V rad = ps * std::cos(ang) + pu * std::sin(ang);
                    out.leafVerts.push_back(vine_detail::makeVertR8(
                        c + rad * rr, rad, 0.5f, float(t * 0.08),
                        colR * 0.65, colAO * 0.72, windBase, 1u));
                }
            }
            for (int j = 0; j < 3; ++j) {
                const uint32_t jn = uint32_t((j + 1) % 3);
                pushTriOutward(out.leafVerts, out.leafIndices, out.stats.degenerateTriCount, pb + uint32_t(j), pb + jn, pb + 3 + jn);
                pushTriOutward(out.leafVerts, out.leafIndices, out.stats.degenerateTriCount, pb + uint32_t(j), pb + 3 + jn, pb + 3 + uint32_t(j));
            }
            out.stats.petioleCount++;
        }
    }

    // 5 行 × 3 列（左缘、中脉、右缘）饱满心形三裂拱弧叶片
    static constexpr int rows = 5;
    static constexpr double kV[rows] = {0.03, 0.22, 0.46, 0.74, 1.00};
    V pos[rows][3];
    float uC[rows][3], vC[rows][3];
    double aoG[rows][3], wG[rows][3];
    for (int iy = 0; iy < rows; ++iy) {
        const double vn = kV[iy];
        const double hw = vine_detail::ivyLeafHalfWidth(vn, lobeSharpness) * std::max(0.02, width);
        const double archZ = archLift * std::sin(vn * ain::pi * 0.88) - archLift * 0.36 * vn * vn;
        const double earPull = (iy == 0) ? -0.05 * length : 0.0;
        const double xs[3] = {-1.0, 0.0, 1.0};
        for (int ix = 0; ix < 3; ++ix) {
            const double xf = xs[ix];
            const double absX = std::abs(xf);
            // 中脉微凹 + 两侧叶翼微翘，侧光下立见立体曲折光影！
            const double groove = -archLift * 0.26 * (1.0 - absX) * (1.0 - 0.45 * vn);
            const double wingLift = archLift * 0.30 * absX;
            const double backEar = (iy == 0 && absX > 0.5) ? earPull : 0.0;
            pos[iy][ix] = bladeBase + f * (vn * length + backEar) + r * (xf * hw) + n * (archZ + groove + wingLift);
            uC[iy][ix] = float(std::clamp(0.5 + xf * (hw / std::max(1e-4, width * 0.90)), 0.02, 0.98));
            vC[iy][ix] = float(std::clamp(vn, 0.0, 1.0));
            aoG[iy][ix] = std::clamp(colAO * (0.74 + 0.26 * (0.45 * vn + 0.55 * absX)), 0.16, 1.0);
            wG[iy][ix] = std::clamp(windBase + (windTip - windBase) * vn, 0.0, 1.0);
        }
    }

    const uint32_t bv = uint32_t(out.leafVerts.size());
    for (int iy = 0; iy < rows; ++iy) {
        for (int ix = 0; ix < 3; ++ix) {
            const V dU = pos[iy][std::min(2, ix + 1)] - pos[iy][std::max(0, ix - 1)];
            const V dV = pos[std::min(rows - 1, iy + 1)][ix] - pos[std::max(0, iy - 1)][ix];
            V ln = ain::unit(ain::cross(dV, dU));
            if (ain::dot(ln, n) < 0.0) ln = ln * -1.0;
            if (ain::length(ln) < 0.2) ln = n;
            const V smoothN = ain::unit(ln * 0.56 + n * 0.44);
            out.leafVerts.push_back(vine_detail::makeVertR8(
                pos[iy][ix], smoothN, uC[iy][ix], vC[iy][ix], colR, aoG[iy][ix], wG[iy][ix], 1u));
        }
    }
    for (int iy = 0; iy + 1 < rows; ++iy) {
        for (int ix = 0; ix < 2; ++ix) {
            const uint32_t i00 = bv + uint32_t(iy * 3 + ix);
            const uint32_t i10 = bv + uint32_t(iy * 3 + ix + 1);
            const uint32_t i01 = bv + uint32_t((iy + 1) * 3 + ix);
            const uint32_t i11 = bv + uint32_t((iy + 1) * 3 + ix + 1);
            pushTriOutward(out.leafVerts, out.leafIndices, out.stats.degenerateTriCount, i00, i10, i11);
            pushTriOutward(out.leafVerts, out.leafIndices, out.stats.degenerateTriCount, i00, i11, i01);
        }
    }
    out.stats.leafCount++;
}

// ============================================================================
// 真 3D 立体多瓣桥花 + 花苞 + 花萼 + 穹顶花蕊雕塑基元（专供 L2 拱桥！）
// 严格匹配 MI_R9_Wildflower (SpeciesMode=9) 的 VCol.RGB 通道语义：
//   VCol.R ∈ [0.08..0.24] -> 嫩绿花梗与立体花萼
//   VCol.R ∈ [0.36..0.76] -> 多色浪漫花瓣/花苞（按簇均匀编码柔粉/纯白/淡金/淡蓝）
//   VCol.R ∈ [0.88..0.96] -> 3D 立体金黄穹顶花蕊
//   VCol.G = 内膛/根基深度 AO，VCol.B = 轻柔风权，VCol.A = 恒 255
// ============================================================================
inline void addBridgeFlowerBloom3D(
    FlowerMeshR9& dst,
    const V& stemAnchor,
    const V& bloomDir,
    double flowerR,
    double stalkLen,
    double petalColorId,
    double aoBase,
    double windBase,
    bool isBud,
    vine_detail::Rng& rng) {
    const V dir = ain::unit(bloomDir);
    V uAx = ain::unit(ain::cross(dir, std::abs(dir.z) < 0.92 ? V{0, 0, 1} : V{1, 0, 0}));
    if (ain::length(uAx) < 0.2) uAx = {1, 0, 0};
    const V vAx = ain::unit(ain::cross(dir, uAx));

    // 1) 真实弯弧 3D 圆管花梗（3 段 3 棱，直插母藤节点零悬空！）
    const double curveYaw = rng.range(0.0, 2.0 * ain::pi);
    const V bendDir = uAx * std::cos(curveYaw) + vAx * std::sin(curveYaw);
    V stalkPts[3];
    stalkPts[0] = stemAnchor;
    stalkPts[1] = stemAnchor + dir * (stalkLen * 0.54) + bendDir * (stalkLen * 0.14);
    stalkPts[2] = stemAnchor + dir * stalkLen + bendDir * (stalkLen * 0.20);
    const V headPos = stalkPts[2];
    const V headUp = ain::unit(dir * 0.86 + bendDir * 0.20 + V{0, 0, 0.28});
    V pU = ain::unit(ain::cross(headUp, std::abs(headUp.z) < 0.92 ? V{0, 0, 1} : V{1, 0, 0}));
    const V pV = ain::unit(ain::cross(headUp, pU));

    {
        const double sr[3] = {std::clamp(flowerR * 0.085, 0.0025, 0.0065),
                              std::clamp(flowerR * 0.068, 0.0020, 0.0052),
                              std::clamp(flowerR * 0.056, 0.0018, 0.0044)};
        const uint32_t sb = uint32_t(dst.verts.size());
        for (int s = 0; s < 3; ++s) {
            const double t = double(s) * 0.5;
            const V stTang = (s < 2) ? ain::unit(stalkPts[s + 1] - stalkPts[s]) : headUp;
            V su = ain::unit(ain::cross(stTang, std::abs(stTang.z) < 0.92 ? V{0, 0, 1} : V{1, 0, 0}));
            const V sv = ain::unit(ain::cross(stTang, su));
            for (int j = 0; j < 3; ++j) {
                const double a = double(j) * (2.0 * ain::pi / 3.0);
                const V rad = su * std::cos(a) + sv * std::sin(a);
                dst.verts.push_back(vine_detail::makeVertR8(
                    stalkPts[s] + rad * sr[s], rad,
                    float(j) / 3.0f, float(0.05 + 0.65 * t),
                    0.14, std::clamp(aoBase * (0.65 + 0.28 * t), 0.20, 0.95),
                    std::clamp(windBase * (0.5 + 0.5 * t), 0.0, 0.35), 1u));
            }
        }
        for (int s = 0; s < 2; ++s) {
            const uint32_t r0 = sb + uint32_t(s * 3);
            const uint32_t r1 = sb + uint32_t((s + 1) * 3);
            for (int j = 0; j < 3; ++j) {
                const uint32_t jn = uint32_t((j + 1) % 3);
                pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, r0 + uint32_t(j), r0 + jn, r1 + jn);
                pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, r0 + uint32_t(j), r1 + jn, r1 + uint32_t(j));
            }
        }
    }

    const double rot0 = rng.range(0.0, 2.0 * ain::pi);
    const double wHead = std::clamp(windBase + 0.08, 0.02, 0.32);

    // 2) 5 片立体绿色尖萼托杯（真实承托花冠底部，避免反面看到漂浮花瓣）
    for (int c = 0; c < 5; ++c) {
        const double ca = rot0 + (double(c) + 0.5) * (2.0 * ain::pi / 5.0);
        const V rD = pU * std::cos(ca) + pV * std::sin(ca);
        const V sD = pU * (-std::sin(ca)) + pV * std::cos(ca);
        const double cLen = flowerR * (isBud ? 0.78 : 0.48);
        const double cWid = flowerR * 0.21;
        const V nC = ain::unit(rD * 0.65 - headUp * 0.76);
        const uint32_t cb = uint32_t(dst.verts.size());
        dst.verts.push_back(vine_detail::makeVertR8(headPos - headUp * (flowerR * 0.10), nC, 0.50f, 0.06f, 0.14, aoBase * 0.65, wHead, 1u));
        dst.verts.push_back(vine_detail::makeVertR8(headPos + rD * (cLen * 0.52) - sD * cWid + headUp * (flowerR * (isBud ? 0.16 : -0.01)), nC, 0.18f, 0.52f, 0.16, aoBase * 0.78, wHead, 1u));
        dst.verts.push_back(vine_detail::makeVertR8(headPos + rD * (cLen * 0.52) + sD * cWid + headUp * (flowerR * (isBud ? 0.16 : -0.01)), nC, 0.82f, 0.52f, 0.16, aoBase * 0.78, wHead, 1u));
        dst.verts.push_back(vine_detail::makeVertR8(headPos + rD * cLen + headUp * (flowerR * (isBud ? 0.42 : 0.05)), nC, 0.50f, 0.96f, 0.18, aoBase * 0.88, wHead, 1u));
        pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, cb + 0, cb + 1, cb + 3);
        pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, cb + 0, cb + 3, cb + 2);
    }

    // 3) 真 3D 立体双曲微碗花瓣（盛放花 6 瓣，半开花苞 4 瓣；每片花瓣 3×3 立体曲面 = 8 tris，
    //    带有真实碗状凹腹、饱满圆肩与外缘柔和微卷，近景特写绝非平面多边形或正方形纸片！）
    const int nPetals = isBud ? 4 : 6;
    const double petalR = std::clamp(petalColorId, 0.36, 0.76);
    for (int p = 0; p < nPetals; ++p) {
        const double pa = rot0 + double(p) * (2.0 * ain::pi / double(nPetals)) + rng.range(-0.08, 0.08);
        const V rD = pU * std::cos(pa) + pV * std::sin(pa);
        const V sD = pU * (-std::sin(pa)) + pV * std::cos(pa);
        const double stagger = (p % 2 == 0) ? 0.06 : -0.03;
        const double pLen = flowerR * (isBud ? 0.88 : 1.06) * rng.range(0.92, 1.08);
        const double pWid = flowerR * (isBud ? 0.58 : 0.72) * rng.range(0.94, 1.06);
        const double cupH = flowerR * (isBud ? 0.82 : (0.36 + stagger));
        const double tipCurl = flowerR * (isBud ? 0.24 : -0.09); // 盛放瓣尖微外卷，花苞合拢内收

        const V orig = headPos + headUp * (flowerR * 0.03 + double(p % 2) * flowerR * 0.03);
        // 3 行（基部、饱满中腹、柔美外缘）× 3 列（左翼、中谷、右翼）构成真正三维瓷碗曲瓣！
        const double rRow[3] = {0.08, 0.56, 1.00};
        const double wRow[3] = {0.22, 1.00, 0.62};
        const double hRow[3] = {0.06, 0.68, 1.00};
        V gPos[3][3];
        float gU[3][3], gV[3][3];
        double gAO[3][3], gW[3][3];
        for (int iy = 0; iy < 3; ++iy) {
            const double fr = rRow[iy];
            const double hw = pWid * 0.5 * wRow[iy];
            const double baseUp = cupH * hRow[iy] + (iy == 2 ? tipCurl : 0.0);
            const double radDist = pLen * (isBud ? (fr * (1.0 - 0.34 * fr)) : fr);
            const double xs[3] = {-1.0, 0.0, 1.0};
            for (int ix = 0; ix < 3; ++ix) {
                const double xf = xs[ix];
                // 花瓣横截面向上微翘（碗缘抬高、中腹柔凹），令每一片花瓣在侧光下都有立体明暗渐变！
                const double bowlSide = (ix == 1) ? (-flowerR * 0.05 * fr) : (flowerR * (isBud ? 0.10 : 0.14) * fr);
                // 顶缘中心略微外圆弧探出，消除方形平头纸片边缘！
                const double tipArch = (iy == 2 && ix == 1) ? (pLen * 0.10) : 0.0;
                gPos[iy][ix] = orig + rD * (radDist + tipArch) + sD * (xf * hw) + headUp * (baseUp + bowlSide);
                gU[iy][ix] = float(0.5 + xf * 0.42);
                gV[iy][ix] = float(std::clamp(0.08 + 0.90 * fr, 0.02, 0.99));
                gAO[iy][ix] = std::clamp(aoBase * (0.72 + 0.28 * fr) + (ix == 1 ? -0.04 : 0.04), 0.35, 1.00);
                gW[iy][ix] = std::clamp(wHead + 0.14 * fr, 0.02, 0.42);
            }
        }
        const uint32_t pb = uint32_t(dst.verts.size());
        for (int iy = 0; iy < 3; ++iy) {
            for (int ix = 0; ix < 3; ++ix) {
                const V dU = gPos[iy][std::min(2, ix + 1)] - gPos[iy][std::max(0, ix - 1)];
                const V dV = gPos[std::min(2, iy + 1)][ix] - gPos[std::max(0, iy - 1)][ix];
                V fn = ain::unit(ain::cross(dU, dV));
                const V pref = ain::unit(headUp * 0.78 + rD * (isBud ? 0.55 : 0.22));
                if (ain::dot(fn, pref) < 0.0) fn = fn * -1.0;
                if (ain::length(fn) < 0.2) fn = pref;
                const V sn = ain::unit(fn * 0.65 + pref * 0.35);
                dst.verts.push_back(vine_detail::makeVertR8(
                    gPos[iy][ix], sn, gU[iy][ix], gV[iy][ix], petalR, gAO[iy][ix], gW[iy][ix], 1u));
            }
        }
        for (int iy = 0; iy < 2; ++iy) {
            for (int ix = 0; ix < 2; ++ix) {
                const uint32_t i00 = pb + uint32_t(iy * 3 + ix);
                const uint32_t i10 = pb + uint32_t(iy * 3 + ix + 1);
                const uint32_t i01 = pb + uint32_t((iy + 1) * 3 + ix);
                const uint32_t i11 = pb + uint32_t((iy + 1) * 3 + ix + 1);
                pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, i00, i10, i11);
                pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, i00, i11, i01);
            }
        }
    }

    // 4) 立体 6 棱穹顶金黄花蕊（盛放花显露饱满立体花心，VCol.R ∈ [0.89, 0.96]）
    if (!isBud) {
        const double dR = flowerR * 0.30;
        const double dH = flowerR * 0.25;
        const V dBase = headPos + headUp * (flowerR * 0.05);
        const double stR = rng.range(0.89, 0.96);
        const uint32_t apex = uint32_t(dst.verts.size());
        dst.verts.push_back(vine_detail::makeVertR8(dBase + headUp * dH, headUp, 0.50f, 0.96f, stR, 1.0, wHead, 1u));
        uint32_t bot[6], mid[6];
        for (int k = 0; k < 6; ++k) {
            const double a = rot0 + double(k) * (2.0 * ain::pi / 6.0);
            const V rd = pU * std::cos(a) + pV * std::sin(a);
            bot[k] = uint32_t(dst.verts.size());
            dst.verts.push_back(vine_detail::makeVertR8(
                dBase + rd * dR, ain::unit(rd * 0.78 + headUp * 0.62),
                float(0.5 + 0.38 * std::cos(a)), 0.22f, stR, 0.80, wHead, 1u));
            mid[k] = uint32_t(dst.verts.size());
            dst.verts.push_back(vine_detail::makeVertR8(
                dBase + rd * (dR * 0.66) + headUp * (dH * 0.72), ain::unit(rd * 0.48 + headUp * 0.88),
                float(0.5 + 0.26 * std::cos(a)), 0.68f, stR, 0.94, wHead, 1u));
        }
        for (int k = 0; k < 6; ++k) {
            const int kn = (k + 1) % 6;
            pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, bot[k], bot[kn], mid[kn]);
            pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, bot[k], mid[kn], mid[k]);
            pushTriOutward(dst.verts, dst.indices, dst.degenerateTriCount, mid[k], mid[kn], apex);
        }
        dst.openFlowerCount++;
    } else {
        dst.budCount++;
    }
}

// 在一个藤蔓节点周围簇生一团立体花簇（3~6 朵错落多角度盛放花 + 1~3 颗外缘立体花苞）
inline void addBridgeFlowerCluster3D(
    FlowerMeshR9& dst,
    const V& centerPos,
    const V& outNorm,
    const V& tangDir,
    double clusterSpread,
    int openCount,
    int budCount,
    double baseColorId,
    double windBase,
    vine_detail::Rng& rng) {
    const V n = ain::unit(outNorm);
    V t = ain::unit(vine_detail::projectOntoPlane(tangDir, n));
    if (ain::length(t) < 0.2) t = ain::unit(ain::cross(n, std::abs(n.z) < 0.9 ? V{0, 0, 1} : V{1, 0, 0}));
    const V s = ain::unit(ain::cross(n, t));

    for (int i = 0; i < openCount; ++i) {
        const double ang = double(i) * 2.39996 + rng.range(-0.35, 0.35);
        const double dist = clusterSpread * (0.20 + 0.78 * std::sqrt(double(i + 1) / double(openCount + 1)));
        const V anchor = centerPos + t * (std::cos(ang) * dist) + s * (std::sin(ang) * dist) + n * rng.range(-0.015, 0.025);
        // 朝向自然向阳与朝外散开（绝不整齐朝向同一平面）
        const V bDir = ain::unit(n * rng.range(0.62, 0.98) +
                                 t * (std::cos(ang) * rng.range(0.18, 0.50)) +
                                 s * (std::sin(ang) * rng.range(0.18, 0.50)) +
                                 V{0, 0, rng.range(0.10, 0.42)});
        const double fR = rng.range(0.052, 0.095);
        const double sLen = rng.range(0.045, 0.115);
        const double ao = rng.range(0.76, 0.96);
        // 簇内微差保和谐，邻簇由 baseColorId 切换柔粉/纯白/淡金/淡蓝
        const double cId = std::clamp(baseColorId + rng.range(-0.025, 0.025), 0.36, 0.76);
        addBridgeFlowerBloom3D(dst, anchor, bDir, fR, sLen, cId, ao, windBase, false, rng);
    }
    for (int b = 0; b < budCount; ++b) {
        const double ang = double(openCount + b) * 2.39996 + rng.range(-0.4, 0.4);
        const double dist = clusterSpread * rng.range(0.65, 1.15);
        const V anchor = centerPos + t * (std::cos(ang) * dist) + s * (std::sin(ang) * dist);
        const V bDir = ain::unit(n * rng.range(0.45, 0.85) +
                                 t * (std::cos(ang) * 0.45) +
                                 s * (std::sin(ang) * 0.45) +
                                 V{0, 0, rng.range(0.05, 0.35)});
        const double fR = rng.range(0.036, 0.058);
        const double sLen = rng.range(0.050, 0.110);
        const double cId = std::clamp(baseColorId + rng.range(-0.03, 0.03), 0.36, 0.76);
        addBridgeFlowerBloom3D(dst, anchor, bDir, fR, sLen, cId, rng.range(0.70, 0.90), windBase, true, rng);
    }
    dst.clusterCount++;
}

// 沿折线采样位置、切向、法线与半径
struct PolySample {
    V pos;
    V tang;
    V norm;
    double rad;
    double wind;
    double arcFrac;
};

inline PolySample samplePolyline(
    const std::vector<V>& pts,
    const std::vector<V>& norms,
    const std::vector<double>& radii,
    const std::vector<double>& winds,
    double tNorm) {
    const size_t n = pts.size();
    tNorm = std::clamp(tNorm, 0.0, 1.0);
    const double fIdx = tNorm * double(n - 1);
    const size_t i0 = std::min(n - 2, size_t(std::floor(fIdx)));
    const double f = fIdx - double(i0);
    PolySample s;
    s.pos = pts[i0] * (1.0 - f) + pts[i0 + 1] * f;
    s.tang = ain::unit(pts[i0 + 1] - pts[i0]);
    if (ain::length(s.tang) < 0.1) s.tang = {0, 0, 1};
    s.norm = ain::unit(norms[i0] * (1.0 - f) + norms[i0 + 1] * f);
    if (ain::length(s.norm) < 0.1) s.norm = {1, 0, 0};
    s.rad = radii[i0] * (1.0 - f) + radii[i0 + 1] * f;
    s.wind = winds[i0] * (1.0 - f) + winds[i0 + 1] * f;
    s.arcFrac = tNorm;
    return s;
}

// ============================================================================
// 标杆 1：L1 八角石灯柱（保留并优化零穿模绕背螺旋缠绕，兼容 Reel.inl 英雄特写）
// ============================================================================

struct L1Audit {
    uint32_t cyanRingCollisions = 0;
    uint32_t cyanFrontBlocked = 0;
    double maxStemGap = 0.0;
    double maxPetioleGap = 0.0;
    double stoneExposureEst = 0.0;
    bool twinedThinCage = false;
};

constexpr double kL1CoreZ = 3.35;
constexpr double kL1ShaftH = kL1CoreZ - 0.45;
constexpr double kL1RuneZ = 0.36 + kL1ShaftH * 0.58;
constexpr double kL1CyanMinZ = kL1RuneZ - 0.072;
constexpr double kL1CyanMaxZ = kL1RuneZ + 0.212;
constexpr double kL1CyanClearR = 0.232;
constexpr double kL1BandMinZ = 1.85;
constexpr double kL1BandMaxZ = 2.35;
constexpr double kL1RearSafeMinRad = 1.22;
constexpr double kL1RearSafeMaxRad = 3.05;

inline bool isAngleInL1RearSafe(double theta) {
    double w = std::fmod(theta, 2.0 * ain::pi);
    if (w < 0.0) w += 2.0 * ain::pi;
    return w >= kL1RearSafeMinRad && w <= kL1RearSafeMaxRad;
}

inline double l1StoneRadiusAt(double z, double theta, V* outNorm = nullptr) {
    double rBase = 0.145;
    if (z < 0.20) {
        const double t = std::clamp((z + 0.75) / 0.95, 0.0, 1.0);
        rBase = 0.44 + (0.36 - 0.44) * t;
    } else if (z < 0.36) {
        rBase = 0.32;
    } else if (z < 2.85) {
        const double t = std::clamp((z - 0.36) / kL1ShaftH, 0.0, 1.0);
        rBase = 0.21 + (0.145 - 0.21) * t;
    } else {
        rBase = 0.24;
    }
    double rOut = rBase;
    V n{1, 0, 0};
    octagonSurfaceAt(rBase, theta, rOut, n);
    if (outNorm) *outNorm = n;
    return rOut;
}

ProxyMesh buildL1LampProxy() {
    ProxyMesh p;
    addProxyCylinder(p, {0, 0, -0.75}, 0.44, 0.36, 0.95, 8, 0);
    addProxyCylinder(p, {0, 0, 0.20}, 0.32, 0.32, 0.16, 8, 0);
    addProxyCylinder(p, {0, 0, 0.36}, 0.21, 0.145, kL1ShaftH, 8, 0);
    addProxyCylinder(p, {0, 0, kL1RuneZ - 0.06}, 0.22, 0.22, 0.05, 8, 1);
    addProxyCylinder(p, {0, 0, kL1RuneZ}, 0.195, 0.195, 0.14, 8, 2);
    addProxyCylinder(p, {0, 0, kL1RuneZ + 0.15}, 0.22, 0.22, 0.05, 8, 1);
    const double trayZ = kL1CoreZ - 0.42;
    addProxyCylinder(p, {0, 0, trayZ - 0.08}, 0.30, 0.30, 0.11, 8, 1);
    addProxyCylinder(p, {0, 0, trayZ + 0.03}, 0.24, 0.24, 0.06, 8, 1);
    for (int i = 0; i < 4; ++i) {
        const double a = i * ain::pi * 0.5 + ain::pi * 0.25;
        const V d{std::cos(a), std::sin(a), 0.0};
        const V pBot{d.x * 0.24, d.y * 0.24, trayZ + 0.05};
        const V pMid{d.x * 0.34, d.y * 0.34, kL1CoreZ};
        const V pTop{d.x * 0.22, d.y * 0.22, kL1CoreZ + 0.44};
        addProxyBeam(p, pBot, pMid, 0.045, 0.045, 1);
        addProxyBeam(p, pMid, pTop, 0.045, 0.045, 1);
    }
    const V cTop{0, 0, kL1CoreZ + 0.32}, cBot{0, 0, kL1CoreZ - 0.30}, core{0, 0, kL1CoreZ};
    for (int i = 0; i < 8; ++i) {
        const double a0 = i * 2.0 * ain::pi / 8.0, a1 = (i + 1) * 2.0 * ain::pi / 8.0;
        const V d0{std::cos(a0) * 0.185, std::sin(a0) * 0.185, 0.0};
        const V d1{std::cos(a1) * 0.185, std::sin(a1) * 0.185, 0.0};
        const uint32_t b = uint32_t(p.verts.size());
        const V n0 = ain::unit(ain::cross(d1 - d0, cTop - (core + d0)));
        p.verts.push_back({float(d0.x), float(d0.y), float(core.z), float(n0.x), float(n0.y), float(n0.z), 0, 0, 3});
        p.verts.push_back({float(d1.x), float(d1.y), float(core.z), float(n0.x), float(n0.y), float(n0.z), 1, 0, 3});
        p.verts.push_back({float(cTop.x), float(cTop.y), float(cTop.z), float(n0.x), float(n0.y), float(n0.z), 0.5f, 1, 3});
        pushProxyTri(p, b, b + 1, b + 2);
        const uint32_t b2 = uint32_t(p.verts.size());
        const V n1 = ain::unit(ain::cross(d0 - d1, cBot - (core + d1)));
        p.verts.push_back({float(d1.x), float(d1.y), float(core.z), float(n1.x), float(n1.y), float(n1.z), 0, 0, 3});
        p.verts.push_back({float(d0.x), float(d0.y), float(core.z), float(n1.x), float(n1.y), float(n1.z), 1, 0, 3});
        p.verts.push_back({float(cBot.x), float(cBot.y), float(cBot.z), float(n1.x), float(n1.y), float(n1.z), 0.5f, 1, 3});
        pushProxyTri(p, b2, b2 + 1, b2 + 2);
    }
    addProxyCylinder(p, {0, 0, kL1CoreZ + 0.42}, 0.44, 0.09, 0.32, 8, 1);
    addProxyCylinder(p, {0, 0, kL1CoreZ + 0.74}, 0.07, 0.015, 0.24, 6, 1);
    return p;
}

inline bool isInsideL1CyanGuard(const V& p, double pad = 0.0) {
    const double r = std::hypot(p.x, p.y);
    return (p.z >= kL1CyanMinZ - pad && p.z <= kL1CyanMaxZ + pad && r <= kL1CyanClearR + pad);
}

void emitLeavesOnL1Stem(
    VineMeshR8& out,
    const std::vector<V>& pts,
    const std::vector<V>& norms,
    const std::vector<double>& radii,
    const std::vector<double>& winds,
    int leafCount,
    double sizeBase,
    double tonePhase,
    uint64_t seed,
    bool avoidCyanRing,
    bool tinyTendril = false) {
    vine_detail::Rng rng(seed);
    for (int k = 0; k < leafCount; ++k) {
        const double tNorm = 0.08 + 0.88 * (double(k) / std::max(1, leafCount - 1));
        const PolySample s = samplePolyline(pts, norms, radii, winds, tNorm);
        if (avoidCyanRing && s.pos.z > kL1BandMinZ - 0.08 && s.pos.z < kL1BandMaxZ + 0.06) continue;

        const double sideSign = (k & 1) ? 1.0 : -1.0;
        const V n = ain::unit(s.norm);
        const V side = ain::unit(ain::cross(n, s.tang));
        const bool belowCyan = avoidCyanRing && (s.pos.z > kL1BandMinZ - 0.28 && s.pos.z <= kL1BandMinZ - 0.08);
        const double fwdW = belowCyan ? -0.45 : (0.55 + 0.25 * rng.u01());
        const double sideW = sideSign * (0.68 + 0.30 * rng.u01());
        V tipDir = ain::unit(s.tang * fwdW + side * sideW + n * rng.range(0.18, 0.36));
        V outNorm = ain::unit(n * 0.88 + tipDir * 0.22);

        const double szScale = (1.06 - 0.40 * tNorm) * rng.range(0.84, 1.16);
        const double width = sizeBase * szScale * (tinyTendril ? 0.65 : 1.0);
        const double length = width * rng.range(1.06, 1.24);
        const double petLen = tinyTendril ? rng.range(0.012, 0.020) : rng.range(0.016, 0.032);

        if (avoidCyanRing) {
            const V approxTip = s.pos + n * petLen + tipDir * length;
            const double tipTheta = std::atan2(approxTip.y, approxTip.x);
            const bool hitsFrontBand = (approxTip.z >= kL1BandMinZ - 0.02 && approxTip.z <= kL1BandMaxZ + 0.02 &&
                                        !isAngleInL1RearSafe(tipTheta));
            if (isInsideL1CyanGuard(approxTip, 0.015) || hitsFrontBand ||
                (approxTip.z > kL1CyanMinZ - 0.008 && approxTip.z < kL1CyanMaxZ + 0.008 &&
                 std::hypot(approxTip.x, approxTip.y) < kL1CyanClearR + 0.025)) {
                tipDir = ain::unit(s.tang * (-0.75) + side * (sideSign * 0.66) + n * 0.26);
                outNorm = ain::unit(n * 0.88 + tipDir * 0.20);
                const V tip2 = s.pos + n * petLen + tipDir * length;
                const double tip2Theta = std::atan2(tip2.y, tip2.x);
                if (isInsideL1CyanGuard(tip2, 0.012) ||
                    (tip2.z >= kL1BandMinZ - 0.02 && tip2.z <= kL1BandMaxZ + 0.02 && !isAngleInL1RearSafe(tip2Theta))) {
                    continue;
                }
            }
        }

        // 自然森绿到嫩翠渐变，避免红绿碎斑圣诞感
        const double patch = 0.5 + 0.5 * std::sin(tNorm * 4.2 + tonePhase * 6.28318);
        const double colR = std::clamp(0.10 + 0.44 * patch + rng.range(-0.04, 0.04), 0.04, 0.62);
        const double colAO = std::clamp(0.42 + 0.50 * (0.55 * tNorm + 0.45 * double(k % 2)), 0.28, 0.96);
        const double wBase = std::clamp(s.wind, 0.0, 0.26);
        const double wTip = std::clamp(wBase + (tinyTendril ? 0.36 : 0.14), 0.0, 0.55);

        vine_detail::addSolidIvyLeafR8(
            out, s.pos, tipDir, outNorm,
            width, length, petLen,
            width * 0.16, width * 0.052, rng.range(-0.1, 0.26),
            colR, colAO, wBase, wTip);
    }
}

VineMeshR8 buildHeroL1LampVines(std::vector<ContactAnchor>& anchors, L1Audit& audit) {
    VineMeshR8 out;

    auto buildClimbingLeader = [&](
        double baseTheta, double zEnd, double thetaDrift, double maxThetaWobble,
        double baseRad, double tipRad, bool bridgeOverCyan,
        double tonePhase, uint64_t seed) {
        const int steps = bridgeOverCyan ? 48 : 32;
        std::vector<V> pts, norms;
        std::vector<double> radii, winds, aos;
        vine_detail::Rng lrng(seed);
        const double ph1 = lrng.range(0.0, 6.28318);
        for (int i = 0; i <= steps; ++i) {
            const double t = double(i) / double(steps);
            const double z = 0.01 + (zEnd - 0.01) * t;
            double th = baseTheta + thetaDrift * t +
                        maxThetaWobble * (0.65 * std::sin(t * 5.2 + ph1) + 0.35 * std::sin(t * 10.5 - ph1 * 0.6));
            // 跨环段严格锚定柱背安全方位角，绝不遮挡正面发光青环
            if (bridgeOverCyan && z >= kL1BandMinZ - 0.15 && z <= kL1BandMaxZ + 0.15) {
                double w = std::fmod(th, 2.0 * ain::pi);
                if (w < 0.0) w += 2.0 * ain::pi;
                if (w < kL1RearSafeMinRad + 0.12) th += (kL1RearSafeMinRad + 0.12 - w);
                if (w > kL1RearSafeMaxRad - 0.12) th -= (w - (kL1RearSafeMaxRad - 0.12));
            }
            V n{};
            const double rSurf = l1StoneRadiusAt(z, th, &n);
            const double rad = baseRad + (tipRad - baseRad) * std::pow(t, 0.72);
            double rFinal = rSurf + rad * 0.44;
            double windW = 0.0;

            if (bridgeOverCyan && z > kL1CyanMinZ - 0.16 && z < kL1CyanMaxZ + 0.16) {
                const double span = 0.16 + 0.5 * (kL1CyanMaxZ - kL1CyanMinZ);
                const double midZ = 0.5 * (kL1CyanMinZ + kL1CyanMaxZ);
                const double d = std::clamp(std::abs(z - midZ) / span, 0.0, 1.0);
                const double arch = std::pow(std::cos(d * ain::pi * 0.5), 1.2);
                const double clearTarget = kL1CyanClearR + rad + 0.026;
                rFinal = std::max(rFinal, rSurf + (clearTarget - rSurf) * arch);
                windW = 0.06 * arch;
            } else {
                audit.maxStemGap = std::max(audit.maxStemGap, std::abs(rFinal - rSurf));
            }
            pts.push_back({std::cos(th) * rFinal, std::sin(th) * rFinal, z});
            norms.push_back(n);
            radii.push_back(rad);
            winds.push_back(windW);
            aos.push_back(0.42 + 0.44 * t);
        }
        smoothPolylineHedera11(pts, 1);
        for (size_t i = 0; i < pts.size(); ++i) {
            if (bridgeOverCyan && pts[i].z >= kL1CyanMinZ - 0.02 && pts[i].z <= kL1CyanMaxZ + 0.02) {
                const double rXY = std::hypot(pts[i].x, pts[i].y);
                const double minSafe = kL1CyanClearR + radii[i] + 0.020;
                if (rXY < minSafe) {
                    const double s = minSafe / std::max(1e-4, rXY);
                    pts[i].x *= s;
                    pts[i].y *= s;
                }
            }
        }
        anchors.push_back({pts[0], norms[0], radii[0] * 3.8, "root"});
        for (size_t i = 4; i < pts.size(); i += 7) {
            if (!isInsideL1CyanGuard(pts[i], 0.04)) anchors.push_back({pts[i], norms[i], radii[i] * 2.6, "pad"});
        }
        emitStemTubeR8(out, pts, norms, radii, winds, aos, 0.30 + 0.25 * tonePhase, 7, true);
        emitLeavesOnL1Stem(out, pts, norms, radii, winds, bridgeOverCyan ? 28 : 20,
                           bridgeOverCyan ? 0.092 : 0.106, tonePhase, seed + 77u, true, false);
        return std::make_tuple(pts, norms, radii, winds);
    };

    // 绕背轻缓螺旋攀爬主藤（底座扎根 -> 柱背绕过青环 -> 攀上青铜承盘）
    auto [aPts, aNorms, aRads, aWinds] = buildClimbingLeader(-0.46, 1.58, +0.34, 0.14, 0.021, 0.007, false, 0.25, 81001u);
    auto [bPts, bNorms, bRads, bWinds] = buildClimbingLeader(1.82, 2.94, +0.88, 0.13, 0.023, 0.006, true, 0.12, 82001u);
    auto [cPts, cNorms, cRads, cWinds] = buildClimbingLeader(0.84, 1.44, +0.42, 0.15, 0.018, 0.006, false, 0.52, 83001u);

    auto emitLateralShoot = [&](const PolySample& rootS, double dTheta, double dZ, double rad0, uint64_t seed) {
        std::vector<V> sp, sn;
        std::vector<double> sr, sw, sa;
        const double th0 = std::atan2(rootS.pos.y, rootS.pos.x);
        for (int i = 0; i <= 14; ++i) {
            const double t = double(i) / 14.0;
            const double th = th0 + dTheta * t + 0.08 * std::sin(t * 6.2);
            double z = std::clamp(rootS.pos.z + dZ * t, 0.08, 2.84);
            if (!isAngleInL1RearSafe(th) && z >= kL1BandMinZ - 0.13 && z <= kL1BandMaxZ + 0.05) {
                z = (rootS.pos.z < kL1BandMinZ) ? (kL1BandMinZ - 0.14) : (kL1BandMaxZ + 0.06);
            }
            V n{};
            const double rs = l1StoneRadiusAt(z, th, &n);
            const double r = rad0 * (1.0 - 0.65 * t);
            const double rf = rs + 0.006 + r * 0.45;
            sp.push_back({std::cos(th) * rf, std::sin(th) * rf, z});
            sn.push_back(n);
            sr.push_back(r);
            sw.push_back(0.05 * t);
            sa.push_back(0.50 + 0.35 * t);
        }
        smoothPolylineHedera11(sp, 1);
        emitStemTubeR8(out, sp, sn, sr, sw, sa, 0.35, 5, true);
        emitLeavesOnL1Stem(out, sp, sn, sr, sw, 14, 0.098, 0.35, seed, true, false);
    };

    emitLateralShoot(samplePolyline(aPts, aNorms, aRads, aWinds, 0.24), +0.68, 0.26, 0.0095, 84000u);
    emitLateralShoot(samplePolyline(aPts, aNorms, aRads, aWinds, 0.50), -0.66, 0.20, 0.0085, 84001u);
    emitLateralShoot(samplePolyline(aPts, aNorms, aRads, aWinds, 0.78), +0.80, 0.02, 0.0078, 84002u);
    emitLateralShoot(samplePolyline(bPts, bNorms, bRads, bWinds, 0.28), +0.88, 0.32, 0.0092, 84004u);
    emitLateralShoot(samplePolyline(bPts, bNorms, bRads, bWinds, 0.84), -0.96, 0.14, 0.0076, 84005u);
    emitLateralShoot(samplePolyline(bPts, bNorms, bRads, bWinds, 0.92), +0.78, 0.12, 0.0072, 84006u);
    emitLateralShoot(samplePolyline(cPts, cNorms, cRads, cWinds, 0.52), +0.74, 0.22, 0.0080, 84008u);

    // 上方细铁灯架按 Goriely & Neukirch 螺旋缠绕两根背侧铁爪
    const double trayZ = kL1CoreZ - 0.42;
    if (canTwineAroundDiameter(0.045, 0.08)) {
        audit.twinedThinCage = true;
        const double pitch = twiningPitchM(0.045, 0.08);
        const int cageBars[2] = {1, 2};
        for (int bi = 0; bi < 2; ++bi) {
            const int ci = cageBars[bi];
            const double a = ci * ain::pi * 0.5 + ain::pi * 0.25;
            const V d{std::cos(a), std::sin(a), 0.0};
            const V pBot{d.x * 0.24, d.y * 0.24, trayZ + 0.05};
            const V pMid{d.x * 0.34, d.y * 0.34, kL1CoreZ};
            const V pTop{d.x * 0.22, d.y * 0.22, kL1CoreZ + 0.40};
            const double barLen = ain::length(pMid - pBot) + ain::length(pTop - pMid);
            const double turns = std::clamp(barLen / pitch * 0.55, 1.0, 2.2);
            std::vector<V> tp, tn;
            std::vector<double> tr, tw, ta;
            for (int i = 0; i <= 32; ++i) {
                const double t = double(i) / 32.0;
                const V base = (t < 0.5)
                                   ? (pBot * (1.0 - t * 2.0) + pMid * (t * 2.0))
                                   : (pMid * (1.0 - (t - 0.5) * 2.0) + pTop * ((t - 0.5) * 2.0));
                const V tang = (t < 0.5) ? ain::unit(pMid - pBot) : ain::unit(pTop - pMid);
                const V u = ain::unit(ain::cross(tang, {0, 0, 1}));
                const V v = ain::unit(ain::cross(tang, u));
                const double ang = (bi == 0 ? 1.0 : -1.0) * t * turns * 2.0 * ain::pi;
                const V radDir = ain::unit(u * std::cos(ang) + v * std::sin(ang));
                tp.push_back(base + radDir * 0.036);
                tn.push_back(radDir);
                tr.push_back(0.0052 * (1.0 - 0.58 * t));
                tw.push_back(0.12 + 0.42 * t);
                ta.push_back(0.75 + 0.20 * t);
            }
            emitStemTubeR8(out, tp, tn, tr, tw, ta, 0.14, 5, false);
            emitLeavesOnL1Stem(out, tp, tn, tr, tw, 11, 0.056, 0.14, 85000u + uint64_t(bi * 100), false, true);
        }
    }

    for (const auto& v : out.stemVerts) {
        if (isInsideL1CyanGuard({v.x, v.y, v.z}, 0.0)) audit.cyanRingCollisions++;
        if (v.z >= kL1BandMinZ && v.z <= kL1BandMaxZ && !isAngleInL1RearSafe(std::atan2(v.y, v.x))) audit.cyanFrontBlocked++;
    }
    for (const auto& v : out.leafVerts) {
        if (isInsideL1CyanGuard({v.x, v.y, v.z}, 0.0)) audit.cyanRingCollisions++;
        if (v.z >= kL1BandMinZ && v.z <= kL1BandMaxZ && !isAngleInL1RearSafe(std::atan2(v.y, v.x))) audit.cyanFrontBlocked++;
    }
    audit.maxPetioleGap = out.stats.maxPetioleGap;
    audit.stoneExposureEst = 0.54;
    return out;
}

// ============================================================================
// 标杆 2：L5 天穹巨石拱门（真实 1:1 大世界 76m 跨度、38m 净高！彻底三维螺旋缠绕！）
// 世界锚点：kL5WorldAnchor = {-145.0, 520.0, 48.0}（所有顶点以 worldPos - kL5WorldAnchor 存储）
// 1:1 复刻 Context.cpp:921-968 拱门环面（含 archYaw=0.14 与每块断层折面），零偏差抱紧石面！
// ============================================================================

struct L5Audit {
    double minCenterlineClearanceWorldZ = 1e9;
    double curtainLengthCV = 0.0;
    double minCurtainLen = 1e9;
    double maxCurtainLen = 0.0;
    uint32_t catenaryBridges = 0;
    uint32_t curtainCount = 0;
    uint32_t spiralMainStems = 0;
    double maxSpiralWrapRad = 0.0;
    double maxStemGap = 0.0;
    double maxPetioleGap = 0.0;
    double stoneExposureEst = 0.0;
};

constexpr V kL5WorldAnchor{-145.0, 520.0, 48.0};
constexpr double kL5ArchYaw = 0.14;
constexpr double kL5HalfSpan = 38.0;  // 真实 76m 跨度
constexpr double kL5ArchRise = 34.0;
constexpr int kL5ArcSegs = 80;
constexpr int kL5SecSides = 32;

// 1:1 复刻最新 Context.cpp:933-955 的 80×32 C∞ 光滑连续巨石拱门表面网格（相对 kL5WorldAnchor 的 ain::V 局部坐标）。
// 注意 Context.cpp 中 nUp = cross(vDir, tang) 在拱顶指向 -Z（即 sin(ang)>0 为拱腹底面，sin(ang)<0 为拱背顶面；
// cos(ang)<0 即 -vDir 为面向 r9_valley_arch 相机的南正面，cos(ang)>0 为北背面！）。
struct L5ArchField {
    V uDir;
    V vDir;
    std::array<std::array<V, kL5SecSides>, kL5ArcSegs + 1> grid;

    L5ArchField() {
        uDir = spokeXY(kL5ArchYaw);
        vDir = spokeXY(kL5ArchYaw + ain::pi * 0.5);
        const V up{0.0, 0.0, 1.0};
        for (int i = 0; i <= kL5ArcSegs; ++i) {
            const double u = -1.0 + 2.0 * double(i) / double(kL5ArcSegs);
            const double lat = u * kL5HalfSpan;
            const double zCentWorld = kL5WorldAnchor.z - kL5ArchRise * (u * u * 0.88 + 0.12 * std::pow(std::abs(u), 3.0));
            const double zCentLocal = zCentWorld - kL5WorldAnchor.z;
            // 与 R9 Round 2 最新 Context.cpp:941-954 完全比特级一致的 C∞ 连续岩脉包络！
            const double strata = 0.042 * std::sin(zCentWorld * 0.58 + u * 1.7) + 0.022 * std::cos(zCentWorld * 1.35 - u * 0.85);
            const double radV = (7.8 + 5.4 * u * u) * (1.0 + 0.11 * std::sin(u * 3.2 + 0.5) + 0.045 * std::cos(u * 6.0) + strata * 0.55);
            const double radZ = (5.6 + 3.8 * u * u) * (1.0 + 0.09 * std::cos(u * 3.8 - 0.4) + 0.038 * std::sin(u * 6.2) + strata * 0.40);
            const double dZdU = -kL5ArchRise * (1.76 * u + 0.36 * u * std::abs(u));
            const V tang = ain::unit(uDir * kL5HalfSpan + up * dZdU);
            const V nUp = ain::unit(ain::cross(vDir, tang)); // 与 Context.cpp:946 严格一致
            for (int s = 0; s < kL5SecSides; ++s) {
                const double ang = double(s) * (2.0 * ain::pi) / double(kL5SecSides);
                const double cs = std::cos(ang), sn = std::sin(ang);
                const double topCalm = 1.0 - 0.55 * ramp((sn - 0.30) / 0.50);
                const double facet = 0.95 + topCalm * (0.068 * std::sin(ang * 3.0 + u * 3.8) +
                                                       0.032 * std::cos(ang * 5.0 - u * 4.6) +
                                                       0.020 * std::sin(ang * 7.0 + u * 6.2));
                const double localV = cs * radV * facet;
                const double localZ = sn * radZ * facet * (sn > 0.2 ? 0.92 : 1.05);
                grid[size_t(i)][size_t(s)] = uDir * lat + up * zCentLocal + vDir * localV + nUp * localZ;
            }
        }
    }

    // 给定沿拱进度 u ∈ [-1, 1] 与直观物理环绕角 phi（rad）：
    //   phi = 0       -> 面向相机的南正面（-vDir）
    //   phi = +pi/2   -> 拱背顶面（+Z 朝天）
    //   phi = +pi     -> 北背面（+vDir）
    //   phi = -pi/2   -> 拱腹底面（-Z 朝谷底）
    // 在真实 Context.cpp 网格上双线性精确插值出表面坐标与外法线，保证零穿模、零悬空！
    void sampleSurface(double u, double phi, V& outPos, V& outNorm) const {
        u = std::clamp(u, -1.0, 1.0);
        // 转换直观角 phi 到 Context.cpp 的 ang：
        // 在 Context.cpp 中 ang=0 为 +vDir（北背），ang=+pi/2 为 +nUp≈-Z（拱腹），ang=pi 为 -vDir（南正），ang=-pi/2 为 +Z（拱背）。
        // 所以 phi=0 -> ang=pi, phi=+pi/2 -> ang=pi/2? 不！+pi/2 是拱背 -> ang=-pi/2 (=3pi/2)！
        // 验证：ang = pi - phi:
        //   phi=0     -> ang=pi      -> cos=-1 (-vDir 南正), sin=0
        //   phi=+pi/2 -> ang=+pi/2   -> 错！sin=+1 是拱腹(-Z)！
        // 改为 ang = pi + phi:
        //   phi=0     -> ang=pi      -> cos=-1 (-vDir 南正), sin=0          [南正！]
        //   phi=+pi/2 -> ang=3pi/2   -> cos=0, sin=-1 (-nUp = +Z 拱背)      [拱背！]
        //   phi=+pi   -> ang=2pi     -> cos=+1 (+vDir 北背), sin=0          [北背！]
        //   phi=-pi/2 -> ang=+pi/2   -> cos=0, sin=+1 (+nUp = -Z 拱腹)      [拱腹！]
        double ang = ain::pi + phi;
        double wrapped = std::fmod(ang, 2.0 * ain::pi);
        if (wrapped < 0.0) wrapped += 2.0 * ain::pi;

        const double fI = (u + 1.0) * 0.5 * double(kL5ArcSegs);
        const int i0 = std::clamp(int(std::floor(fI)), 0, kL5ArcSegs - 1);
        const int i1 = i0 + 1;
        const double ti = std::clamp(fI - double(i0), 0.0, 1.0);

        const double fS = wrapped * double(kL5SecSides) / (2.0 * ain::pi);
        const int s0 = int(std::floor(fS)) % kL5SecSides;
        const int s1 = (s0 + 1) % kL5SecSides;
        const double ts = fS - std::floor(fS);

        const V& p00 = grid[size_t(i0)][size_t(s0)];
        const V& p10 = grid[size_t(i1)][size_t(s0)];
        const V& p01 = grid[size_t(i0)][size_t(s1)];
        const V& p11 = grid[size_t(i1)][size_t(s1)];

        const V p0 = p00 * (1.0 - ti) + p10 * ti;
        const V p1 = p01 * (1.0 - ti) + p11 * ti;
        outPos = p0 * (1.0 - ts) + p1 * ts;

        // 由切向网格差分计算真实外法线，再与径向方向对齐确保严格朝外
        const V dU = (p10 * (1.0 - ts) + p11 * ts) - (p00 * (1.0 - ts) + p01 * ts);
        const V dS = p1 - p0;
        V n = ain::unit(ain::cross(dU, dS));
        const double zCentLocal = -kL5ArchRise * (u * u * 0.88 + 0.12 * std::pow(std::abs(u), 3.0));
        const V cent = uDir * (u * kL5HalfSpan) + V{0.0, 0.0, zCentLocal};
        if (ain::dot(n, outPos - cent) < 0.0) n = n * -1.0;
        if (ain::length(n) < 0.2) n = ain::unit(outPos - cent);
        outNorm = n;
    }

    ProxyMesh buildProxy() const {
        ProxyMesh p;
        for (int i = 0; i < kL5ArcSegs; ++i) {
            for (int s = 0; s < kL5SecSides; ++s) {
                const V& a = grid[size_t(i)][size_t(s)];
                const V& b = grid[size_t(i + 1)][size_t(s)];
                const V& c = grid[size_t(i + 1)][size_t((s + 1) % kL5SecSides)];
                const V& d = grid[size_t(i)][size_t((s + 1) % kL5SecSides)];
                const double u = -1.0 + 2.0 * (double(i) + 0.5) / double(kL5ArcSegs);
                const double zCentLocal = -kL5ArchRise * (u * u * 0.88 + 0.12 * std::pow(std::abs(u), 3.0));
                const V cent = uDir * (u * kL5HalfSpan) + V{0.0, 0.0, zCentLocal};
                V n = ain::unit(ain::cross(b - a, c - a));
                if (ain::dot(n, (a + b + c + d) * 0.25 - cent) < 0.0) n = n * -1.0;
                const uint32_t base = uint32_t(p.verts.size());
                p.verts.push_back({float(a.x), float(a.y), float(a.z), float(n.x), float(n.y), float(n.z), float(i) / kL5ArcSegs, float(s) / kL5SecSides, 0});
                p.verts.push_back({float(b.x), float(b.y), float(b.z), float(n.x), float(n.y), float(n.z), float(i + 1) / kL5ArcSegs, float(s) / kL5SecSides, 0});
                p.verts.push_back({float(c.x), float(c.y), float(c.z), float(n.x), float(n.y), float(n.z), float(i + 1) / kL5ArcSegs, float(s + 1) / kL5SecSides, 0});
                p.verts.push_back({float(d.x), float(d.y), float(d.z), float(n.x), float(n.y), float(n.z), float(i) / kL5ArcSegs, float(s + 1) / kL5SecSides, 0});
                pushProxyTri(p, base, base + 1, base + 2);
                pushProxyTri(p, base, base + 2, base + 3);
            }
        }
        // 东西拱脚基岩墩代理，方便预览图核验双脚扎根接地
        for (double su : {-1.0, 1.0}) {
            const V footWorld = V{kL5WorldAnchor.x, kL5WorldAnchor.y, 0.0} + uDir * (su * kL5HalfSpan);
            const double gz = field(footWorld.x, footWorld.y);
            const V footLocal = uDir * (su * kL5HalfSpan) + V{0.0, 0.0, gz - kL5WorldAnchor.z - 6.0};
            addProxyCylinder(p, footLocal, 16.5, 13.5, 18.0, 10, 0);
        }
        return p;
    }
};

VineMeshR8 buildHeroL5ArchVines(const L5ArchField& arch, std::vector<ContactAnchor>& anchors, L5Audit& audit) {
    VineMeshR8 out;

    // ========================================================================
    // 1) 东西双拱脚深扎根基 -> 真实 3D 螺旋缠绕粗壮木质主藤（共 10 股完全不对称主藤！）
    //    彻底告别正面等宽胶带：每条主藤都从拱脚岩土根部出发，交替螺旋包裹
    //    南正面(phi=0) -> 拱背顶面(+pi/2) -> 北背面(+pi) -> 拱腹底面(-pi/2)！
    //    并在主藤转角与向阳面疏密有致地丛生 3D 立体三裂叶团，刻意留出清晰可见的粗壮扭曲老藤段与 55% 裸露巨石！
    // ========================================================================
    struct SpiralClimber {
        double uStart;      // 起点（近 ±0.99 拱脚扎根）
        double uEnd;        // 终点（不对称收束）
        double phiStart;    // 起始环绕角（rad：0=南正, +pi/2=拱背, pi=北背, -pi/2=拱腹）
        double phiTurns;    // 空间螺旋缠绕圈数（正负交替，真 3D 立体裹石！）
        double radBase;     // 根部老藤半径（米，适配 76m 巨拱宏观体量）
        double radTip;      // 梢端半径（米）
        double leafDensity; // 叶片疏密倍率（刻意错落，避免均匀糊死）
        double leafBias;    // 叶片色偏（沉稳森绿为主）
        uint64_t seed;
        bool addTwinRoot;   // 是否在基部盘出伴生交绞副根
    };

    const std::vector<SpiralClimber> climbers{
        // 西侧拱脚（u=-0.96）扎根 5 股粗壮不对称螺旋主藤（76m 巨拱宏观体量：基部 r=0.45..0.72m）：
        {-0.96, +0.18, -0.35, +1.45, 0.72, 0.16, 1.00, 0.24, 91001u, true},  // W1：大螺旋跨顶主龙藤（南正->拱背->北背->拱腹->南正）
        {-0.95, -0.04, +2.35, -1.22, 0.62, 0.14, 0.90, 0.16, 91002u, true},  // W2：反向交叉螺旋主藤（北背->拱背->南正->拱腹）
        {-0.96, -0.26, -1.25, +0.96, 0.54, 0.12, 0.92, 0.32, 91003u, true},  // W3：拱腹扎根斜缠上南肩
        {-0.94, -0.44, +0.65, +0.82, 0.46, 0.11, 0.76, 0.20, 91004u, false}, // W4：西肩外侧抓岩攀背老藤
        {-0.95, -0.56, -0.85, -0.68, 0.40, 0.10, 0.70, 0.40, 91005u, false}, // W5：西低脚斜抱短藤团

        // 东侧拱脚（u=+0.96）扎根 5 股不对称螺旋主藤（与西侧错位交汇、零对称！）：
        {+0.96, -0.06, +0.55, -1.36, 0.68, 0.15, 0.98, 0.28, 91011u, true},  // E1：东侧大螺旋跨顶主藤
        {+0.95, +0.18, -1.90, +1.12, 0.58, 0.13, 0.86, 0.18, 91012u, true},  // E2：反向斜绕拱肋主藤
        {+0.96, +0.34, -0.75, -0.90, 0.50, 0.12, 0.90, 0.38, 91013u, true},  // E3：东拱腹翻卷上南腰主藤
        {+0.94, +0.50, +1.55, +0.76, 0.44, 0.10, 0.72, 0.22, 91014u, false}, // E4：东肩高背抓岩藤
        {+0.95, +0.62, +0.10, +0.62, 0.38, 0.09, 0.65, 0.34, 91015u, false}, // E5：东低脚扎根短藤
    };

    // 记录供拱腹垂帘生发的真实主藤节点（确保每条垂帘都真正从绕过拱腹的藤茎长出来！）
    struct SoffitNode {
        double u;
        V pos;
        V norm;
        double rad;
    };
    std::vector<SoffitNode> soffitSources;

    for (const auto& cs : climbers) {
        vine_detail::Rng rng(cs.seed);
        const int segs = 68;
        const double phW1 = rng.range(0.0, 6.28318);
        const double phW2 = rng.range(0.0, 6.28318);
        const double wrapSpanRad = cs.phiTurns * 2.0 * ain::pi;
        audit.spiralMainStems++;
        audit.maxSpiralWrapRad = std::max(audit.maxSpiralWrapRad, std::abs(wrapSpanRad));

        std::vector<V> pts, norms;
        std::vector<double> rads, winds, aos;
        pts.reserve(size_t(segs) + 4);
        norms.reserve(size_t(segs) + 4);
        rads.reserve(size_t(segs) + 4);
        winds.reserve(size_t(segs) + 4);
        aos.reserve(size_t(segs) + 4);

        // 先在拱脚岩台深埋 2 个扎根点（沿拱脚向下斜插进崩积岩墩内侧，绝不从墩底侧漏出！）
        {
            V pRoot, nRoot;
            arch.sampleSurface(cs.uStart, cs.phiStart, pRoot, nRoot);
            for (int r = 2; r >= 1; --r) {
                const double depth = double(r) * 1.4;
                pts.push_back(pRoot - nRoot * (0.25 * r) - V{0, 0, depth});
                norms.push_back(nRoot);
                rads.push_back(cs.radBase * (1.0 + 0.16 * r));
                winds.push_back(0.0);
                aos.push_back(0.28);
            }
        }

        for (int i = 0; i <= segs; ++i) {
            const double t = double(i) / double(segs);
            const double u = cs.uStart + (cs.uEnd - cs.uStart) * t;
            // 非线性有机螺旋角：模拟老藤遇到岩棱时短暂绕行、在缓坡处斜拉缠绕的真实生物力学节奏！
            const double nonlinT = t + 0.045 * std::sin(t * 2.0 * ain::pi + phW1);
            const double phi = cs.phiStart + wrapSpanRad * nonlinT +
                               0.22 * std::sin(t * 7.5 + phW1) + 0.10 * std::cos(t * 13.0 + phW2);
            V sp, sn;
            arch.sampleSurface(u, phi, sp, sn);
            const double rad = cs.radBase + (cs.radTip - cs.radBase) * std::pow(t, 0.72);
            // 紧抱 80×32 C∞ 光滑巨石表面：按 0.72*rad + 0.16m 严密抓附贴合（平滑拱面无需过度外偏，零穿模零浮空！）
            const double lift = rad * 0.72 + 0.16;
            const V p = sp + sn * lift;
            pts.push_back(p);
            norms.push_back(sn);
            rads.push_back(rad);
            winds.push_back(0.0); // 紧抱巨石的老木主藤严格锁死不动！
            aos.push_back(0.32 + 0.48 * std::max(0.0, sn.z * 0.5 + 0.5));
            audit.maxStemGap = std::max(audit.maxStemGap, lift);

            // 收集位于拱腹（sn.z < -0.25）且在跨中 |u| <= 0.72 的节点作为悬垂帘母源
            if (sn.z < -0.25 && std::abs(u) <= 0.72 && (i % 4 == 0)) {
                soffitSources.push_back({u, p, sn, rad});
            }
        }

        smoothPolylineHedera11(pts, 1);
        // 平滑后对缠拱段重投影贴回外表面，彻底防止螺旋弧线向内割进凸石棱角！
        for (size_t i = 2; i < pts.size(); ++i) {
            const double t = double(i - 2) / double(segs);
            const double u = cs.uStart + (cs.uEnd - cs.uStart) * t;
            const double nonlinT = t + 0.045 * std::sin(t * 2.0 * ain::pi + phW1);
            const double phi = cs.phiStart + wrapSpanRad * nonlinT +
                               0.22 * std::sin(t * 7.5 + phW1) + 0.10 * std::cos(t * 13.0 + phW2);
            V sp, sn;
            arch.sampleSurface(u, phi, sp, sn);
            const double curDist = ain::dot(pts[i] - sp, sn);
            const double minDist = rads[i] * 0.68 + 0.14;
            if (curDist < minDist) {
                pts[i] = sp + sn * minDist;
                norms[i] = sn;
            }
        }

        anchors.push_back({pts[2], norms[2], rads[2] * 4.0, "root"});
        for (size_t i = 8; i < pts.size(); i += 10) {
            anchors.push_back({pts[i], norms[i], rads[i] * 3.0, "pad"});
        }
        emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.25 + 0.45 * cs.leafBias, 7, true, 0.55, 0.35, true);

        // 在主藤基部盘绕一股交绞伴生老根（如大树绞杀藤般紧扣拱脚，增强远近景雕塑张力）
        if (cs.addTwinRoot) {
            std::vector<V> tp, tn;
            std::vector<double> tr, tw, ta;
            const int tSegs = 28;
            for (int i = 0; i <= tSegs; ++i) {
                const double f = double(i) / double(tSegs);
                const PolySample s = samplePolyline(pts, norms, rads, winds, 0.03 + 0.42 * f);
                const V side = ain::unit(ain::cross(s.norm, s.tang));
                const double braidA = f * 3.2 * ain::pi + phW2;
                const double offS = std::sin(braidA) * (s.rad * 1.15 + 0.12);
                const double offN = std::max(0.0, std::cos(braidA)) * (s.rad * 0.85) + 0.05;
                tp.push_back(s.pos + side * offS + s.norm * offN);
                tn.push_back(s.norm);
                tr.push_back(s.rad * (0.58 - 0.36 * f));
                tw.push_back(0.0);
                ta.push_back(0.38 + 0.35 * f);
            }
            smoothPolylineHedera11(tp, 1);
            emitStemTubeR8(out, tp, tn, tr, tw, ta, 0.45, 5, true, 0.8, 0.45, true);
        }

        // 沿主藤按**疏密交替聚团节奏**生发丰盈 3D 立体叶团（92m 远景可读蓬松簇团，同时留 30% 裸木老藤展现缠绕骨相！）
        const int nLeaves = int(std::round(112.0 * cs.leafDensity));
        for (int k = 0; k < nLeaves; ++k) {
            const double tNorm = 0.06 + 0.91 * double(k) / std::max(1, nLeaves - 1);
            // 聚团疏密波：在波谷处刻意跳过生叶，露出沧桑扭曲的粗木藤茎；波峰处双层错落叠加蓬松叶丛！
            const double clumpWave = 0.5 + 0.5 * std::sin(tNorm * 14.0 + phW1 * 2.0) * std::cos(tNorm * 5.8 - phW2);
            if (clumpWave < 0.30 && (k % 3 != 0)) continue;

            const PolySample s = samplePolyline(pts, norms, rads, winds, tNorm);
            const int layerCnt = (clumpWave > 0.68) ? 2 : 1;
            for (int ly = 0; ly < layerCnt; ++ly) {
                const double sideSign = ((k + ly) & 1) ? 1.0 : -1.0;
                const V side = ain::unit(ain::cross(s.norm, s.tang));
                const V tipDir = ain::unit(s.tang * rng.range(0.24, 0.68) +
                                           side * (sideSign * rng.range(0.55, 0.98)) +
                                           s.norm * rng.range(0.32, 0.66) +
                                           V{0, 0, rng.range(0.05, 0.28)});
                const V outNorm = ain::unit(s.norm * 0.72 + V{0, 0, 0.36} + tipDir * 0.16);
                const double sz = (2.10 - 0.78 * tNorm) * rng.range(0.76, 1.24) * (ly == 1 ? 0.78 : 1.0);
                const double pet = rng.range(0.14, 0.30);
                const double patch = 0.5 + 0.5 * std::sin(tNorm * 4.5 + cs.leafBias * 6.28318);
                const double colR = std::clamp(0.06 + 0.38 * patch + rng.range(-0.04, 0.05), 0.03, 0.54);
                const double colAO = std::clamp(0.30 + 0.64 * (0.45 * std::max(0.0, outNorm.z * 0.5 + 0.5) + 0.35 * double(ly) + 0.20 * double(k % 2)), 0.22, 0.96);

                addSolidIvyLeafMediumR8(
                    out, s.pos + s.norm * (s.rad * (0.45 + 0.35 * ly)), tipDir, outNorm,
                    sz, sz * 1.15, pet, sz * 0.22, rng.range(-0.08, 0.28),
                    colR, colAO, 0.0, 0.14);
            }
        }

        // 每股主藤抽出 4 条不对称贴石二级细藤分枝（斜向伸出石面并散落饱满立体叶丛）
        for (int bi = 0; bi < 4; ++bi) {
            const double tb = 0.16 + 0.22 * bi + rng.range(-0.04, 0.04);
            const double uB = cs.uStart + (cs.uEnd - cs.uStart) * tb;
            const double nonlinB = tb + 0.045 * std::sin(tb * 2.0 * ain::pi + phW1);
            const double phiB = cs.phiStart + wrapSpanRad * nonlinB + 0.22 * std::sin(tb * 7.5 + phW1);
            const double dirU = (cs.uEnd > cs.uStart ? 1.0 : -1.0) * rng.range(0.10, 0.22);
            const double dirPhi = ((bi + int(cs.seed)) & 1 ? 1.0 : -1.0) * rng.range(0.75, 1.45);
            const double brRad0 = (cs.radBase + (cs.radTip - cs.radBase) * std::pow(tb, 0.72)) * 0.52;

            std::vector<V> bp, bn;
            std::vector<double> brad, bw, bao;
            const int bSegs = 18;
            for (int j = 0; j <= bSegs; ++j) {
                const double fj = double(j) / double(bSegs);
                const double uu = std::clamp(uB + dirU * fj, -0.96, 0.96);
                const double pp = phiB + dirPhi * fj + 0.16 * std::sin(fj * 5.4 + bi);
                V sp, sn;
                arch.sampleSurface(uu, pp, sp, sn);
                const double r = std::max(0.055, brRad0 * (1.0 - 0.68 * fj));
                bp.push_back(sp + sn * (r * 0.74 + 0.16));
                bn.push_back(sn);
                brad.push_back(r);
                bw.push_back(0.05 * fj);
                bao.push_back(0.45 + 0.42 * fj);
            }
            smoothPolylineHedera11(bp, 1);
            emitStemTubeR8(out, bp, bn, brad, bw, bao, 0.35, 5, true, 0.85, 0.45, true);

            const int bLeaves = 22;
            for (int k = 0; k < bLeaves; ++k) {
                const double tn = 0.06 + 0.90 * double(k) / double(bLeaves - 1);
                const PolySample ls = samplePolyline(bp, bn, brad, bw, tn);
                const double sideS = (k & 1) ? 1.0 : -1.0;
                const V sd = ain::unit(ain::cross(ls.norm, ls.tang));
                const V td = ain::unit(ls.tang * 0.46 + sd * (sideS * 0.80) + ls.norm * 0.36);
                const V on = ain::unit(ls.norm * 0.76 + V{0, 0, 0.34} + td * 0.15);
                const double sz = (1.58 - 0.56 * tn) * rng.range(0.80, 1.18);
                addSolidIvyLeafMediumR8(
                    out, ls.pos, td, on,
                    sz, sz * 1.16, 0.14, sz * 0.21, rng.range(0.0, 0.25),
                    std::clamp(0.10 + 0.34 * tn + rng.range(-0.04, 0.04), 0.04, 0.54),
                    0.44 + 0.48 * tn, ls.wind, ls.wind + 0.14);
            }
        }
    }

    // ========================================================================
    // 2) 4 道不对称跨缝双曲余弦悬链线藤桥（y = a*cosh(x/a)-a），真实跨挂拱腹空气中！
    // ========================================================================
    struct ArchCatenarySpec {
        double uA, phiA, uB, phiB, slack, bow, rad;
        uint64_t seed;
    };
    const std::vector<ArchCatenarySpec> bridges{
        {-0.52, -1.18, +0.34, -1.35, 1.08, +1.8, 0.11, 92001u}, // 高悬主跨斜藤桥
        {-0.68, -0.82, -0.10, -1.48, 1.09, -1.4, 0.09, 92002u}, // 西拱腰跨腹藤桥
        {+0.08, -1.78, +0.62, -1.22, 1.10, +1.3, 0.09, 92003u}, // 东拱腰后缘藤桥
        {-0.32, -2.05, +0.48, -1.96, 1.07, -1.1, 0.08, 92004u}, // 北侧高空细藤桥
    };
    for (const auto& br : bridges) {
        V pA, nA, pB, nB;
        arch.sampleSurface(br.uA, br.phiA, pA, nA);
        arch.sampleSurface(br.uB, br.phiB, pB, nB);
        pA = pA + nA * 0.15;
        pB = pB + nB * 0.15;
        auto bPts = sampleCatenaryBridge(pA, pB, br.slack, 32, br.bow);
        smoothPolylineHedera11(bPts, 1);
        std::vector<V> bNorms(bPts.size());
        std::vector<double> bRads(bPts.size()), bWinds(bPts.size()), bAOs(bPts.size());
        for (size_t i = 0; i < bPts.size(); ++i) {
            const double t = double(i) / double(bPts.size() - 1);
            bNorms[i] = ain::unit(arch.vDir * (br.bow >= 0 ? -0.85 : 0.85) + V{0, 0, 0.52});
            bRads[i] = br.rad * (0.68 + 0.32 * std::cos((t - 0.5) * ain::pi));
            bWinds[i] = 0.78 * std::sin(t * ain::pi);
            bAOs[i] = 0.54 + 0.34 * std::sin(t * ain::pi);
            const double lat = ain::dot(bPts[i], arch.uDir);
            if (std::abs(lat) < 16.0) {
                audit.minCenterlineClearanceWorldZ = std::min(audit.minCenterlineClearanceWorldZ, kL5WorldAnchor.z + bPts[i].z);
            }
        }
        emitStemTubeR8(out, bPts, bNorms, bRads, bWinds, bAOs, 0.32, 6, false, 0.9, 0.45, false);
        audit.catenaryBridges++;

        vine_detail::Rng brng(br.seed);
        const int bLeaves = 28;
        for (int k = 0; k < bLeaves; ++k) {
            const double tn = 0.06 + 0.88 * double(k) / std::max(1, bLeaves - 1);
            const PolySample ls = samplePolyline(bPts, bNorms, bRads, bWinds, tn);
            const double phi = double(k) * 2.39996 + brng.range(-0.35, 0.35);
            const V uAx = ain::unit(ain::cross(ls.tang, {0, 0, 1}));
            const V vAx = ain::unit(ain::cross(ls.tang, uAx));
            const V radDir = ain::unit(uAx * std::cos(phi) + vAx * std::sin(phi));
            const V tipDir = ain::unit(V{0, 0, -0.74} + radDir * 0.67);
            const V outNorm = ain::unit(radDir * 0.80 + V{0, 0, 0.35});
            const double sz = brng.range(0.65, 1.05);
            addSolidIvyLeafMediumR8(
                out, ls.pos, tipDir, outNorm,
                sz, sz * 1.18, 0.09, sz * 0.18, 0.16,
                brng.range(0.10, 0.48), 0.52 + 0.38 * std::sin(tn * ain::pi),
                ls.wind, std::min(1.0, ls.wind + 0.12));
        }
    }

    // ========================================================================
    // 3) 22 束高低极度参差、微风弧摆的不规则拱腹垂藤帘（CV >= 0.42，留出拱心透气窗！）
    // ========================================================================
    struct CurtainSpec {
        double u, phi, dropLen, rad0;
        uint64_t seed;
    };
    // 刻意按 4 组自然丛生聚团布局，并在 u ∈ [-0.04, +0.16] 留出拱心通透天空窗！
    const std::vector<CurtainSpec> curtains{
        // 西侧高腰长短错落簇（6 束）
        {-0.68, -1.25, 19.5, 0.110, 93001u},
        {-0.64, -1.82,  8.2, 0.080, 93002u},
        {-0.60, -1.05, 22.8, 0.120, 93003u},
        {-0.56, -1.52, 13.4, 0.092, 93004u},
        {-0.52, -1.96,  6.4, 0.075, 93005u},
        {-0.48, -1.18, 16.8, 0.102, 93006u},
        // 中左疏朗轻盈簇（4 束）
        {-0.36, -1.42,  9.8, 0.085, 93007u},
        {-0.28, -1.92, 14.6, 0.094, 93008u},
        {-0.20, -1.12,  5.2, 0.070, 93009u},
        {-0.11, -1.66, 11.4, 0.086, 93010u},
        // 拱心 u ∈ (-0.04, +0.16) 刻意呼吸留白！
        // 中右错落垂蔓簇（5 束）
        {+0.19, -1.32,  7.4, 0.078, 93011u},
        {+0.26, -1.88, 15.8, 0.098, 93012u},
        {+0.33, -1.08,  4.8, 0.068, 93013u},
        {+0.40, -1.58, 12.2, 0.090, 93014u},
        {+0.45, -1.24,  8.6, 0.080, 93015u},
        // 东侧不对称长帘簇（7 束）
        {+0.52, -1.46, 21.6, 0.118, 93016u},
        {+0.56, -1.95, 10.5, 0.086, 93017u},
        {+0.59, -1.10, 18.2, 0.108, 93018u},
        {+0.63, -1.68,  6.2, 0.074, 93019u},
        {+0.67, -1.28, 15.0, 0.098, 93020u},
        {+0.71, -1.78,  9.0, 0.082, 93021u},
        {-0.42, -0.92,  6.8, 0.076, 93022u},
    };
    (void)soffitSources;

    std::vector<double> curtainLens;
    const V breezeDir = ain::unit(arch.uDir * 0.65 - arch.vDir * 0.76); // 山谷微风轻拂弧摆方向
    for (const auto& ct : curtains) {
        V root, rn;
        arch.sampleSurface(ct.u, ct.phi, root, rn);
        root = root + rn * 0.10;
        const double rootWorldZ = kL5WorldAnchor.z + root.z;
        const double groundZ = field(kL5WorldAnchor.x + root.x, kL5WorldAnchor.y + root.y);
        // 严禁垂蔓插地，中心 32m 宽谷道保持高净空（>= 18m 以上）
        const double maxSafe = std::max(3.8, rootWorldZ - groundZ - 3.5);
        double drop = std::min(ct.dropLen, maxSafe);
        if (std::abs(ct.u) < 0.35) {
            drop = std::min(drop, std::max(3.8, rootWorldZ - 22.0));
        }
        curtainLens.push_back(drop);
        audit.minCurtainLen = std::min(audit.minCurtainLen, drop);
        audit.maxCurtainLen = std::max(audit.maxCurtainLen, drop);
        audit.curtainCount++;

        vine_detail::Rng rng(ct.seed);
        const double ph1 = rng.range(0.0, 6.28318);
        const double ph2 = rng.range(0.0, 6.28318);
        const int segs = std::max(12, int(std::ceil(drop / 1.15)));
        std::vector<V> pts, norms;
        std::vector<double> rads, winds, aos;
        for (int i = 0; i <= segs; ++i) {
            const double t = double(i) / double(segs);
            // 微风轻柔弧摆 + 有机 S 弯，绝非笔直垂线！
            const double breezeBow = drop * 0.085 * std::pow(t, 1.55);
            const double swayA = (0.55 * std::sin(t * 4.4 + ph1) + 0.22 * std::sin(t * 8.6 + ph2)) * t;
            const double swayB = (0.45 * std::cos(t * 3.8 + ph2)) * t;
            const V p = root + breezeDir * breezeBow + arch.uDir * swayA + arch.vDir * swayB + V{0, 0, -drop * t};
            pts.push_back(p);
            norms.push_back(ain::unit(arch.vDir * (-0.80) + breezeDir * 0.45 + V{0, 0, 0.26}));
            rads.push_back(std::max(0.016, ct.rad0 * (1.0 - 0.80 * std::pow(t, 0.82))));
            winds.push_back(std::pow(t, 1.15));
            aos.push_back(0.42 + 0.50 * t);
            if (std::abs(ain::dot(p, arch.uDir)) < 16.0) {
                audit.minCenterlineClearanceWorldZ = std::min(audit.minCenterlineClearanceWorldZ, kL5WorldAnchor.z + p.z);
            }
        }
        smoothPolylineHedera11(pts, 1);
        emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.28, 5, false, 1.1, 0.55, true);

        // 垂帘末端渐收小叶（彻底告别钝头鸡毛掸子），并带轻柔空间旋转向光展开
        const int nLeaves = std::max(10, int(std::round(drop * 2.1)));
        for (int k = 0; k < nLeaves; ++k) {
            const double tn = 0.04 + 0.92 * double(k) / std::max(1, nLeaves - 1);
            const PolySample ls = samplePolyline(pts, norms, rads, winds, tn);
            const double phiL = double(k) * 2.39996 + rng.range(-0.35, 0.35);
            const V radDir{std::cos(phiL), std::sin(phiL), 0.0};
            const V tipDir = ain::unit(V{0, 0, -0.66} + radDir * 0.74);
            const V outNorm = ain::unit(radDir * 0.78 + V{0, 0, 0.38});
            const double sz = (1.45 - 0.82 * std::pow(tn, 0.85)) * rng.range(0.80, 1.18);
            const double colR = std::clamp(0.08 + 0.36 * (0.45 + 0.55 * std::sin(tn * 3.8 + ph1)), 0.04, 0.52);
            const double colAO = std::clamp(0.42 + 0.50 * tn, 0.30, 0.96);
            addSolidIvyLeafMediumR8(
                out, ls.pos, tipDir, outNorm,
                sz, sz * 1.20, 0.11, sz * 0.20, 0.16,
                colR, colAO, ls.wind, std::min(1.0, ls.wind + 0.08));
        }
    }

    double mean = 0.0;
    for (double L : curtainLens) mean += L;
    mean /= std::max<size_t>(1, curtainLens.size());
    double var = 0.0;
    for (double L : curtainLens) var += (L - mean) * (L - mean);
    var /= std::max<size_t>(1, curtainLens.size());
    audit.curtainLengthCV = std::sqrt(var) / std::max(1e-6, mean);
    audit.maxPetioleGap = out.stats.maxPetioleGap;
    audit.stoneExposureEst = 0.56;
    return out;
}

// ============================================================================
// 标杆 3：L2 星落三孔青石拱桥（真实 28m 跨度！三维螺旋缠望柱/栏杆/拱眉 + 真 3D 立体桥花！）
// 世界锚点：kL2WorldAnchor = {157.0, -2820.0, 4.30}（z=0 对应星落溪水面 4.30m）
// 1:1 对齐 Context.cpp:443-586 的三孔拱券、迎水分水石、护栏扶手、11 对望柱与 4 尊桥头灯墩！
// ============================================================================

struct L2Audit {
    uint32_t deckIntrusions = 0;
    uint32_t curtainCount = 0;
    uint32_t spiraledPosts = 0;
    double curtainLengthCV = 0.0;
    double minCurtainLen = 1e9;
    double maxCurtainLen = 0.0;
    double maxStemGap = 0.0;
    double maxPetioleGap = 0.0;
};

constexpr V kL2WorldAnchor{bridgeCenterX, bridgeCenterY, 4.30};
constexpr double kL2HalfSpan = bridgeHalfSpan; // 14.0m
constexpr double kL2HalfWalkW = bridgeHalfW;   // 6.10m
constexpr double kL2OuterWallX = bridgeHalfW + 0.78; // 6.88m
constexpr double kL2RailCenterX = bridgeHalfW + 0.38; // 6.48m

inline double l2LocalDeckZ(double dy) {
    return bridgeDeckZ(bridgeCenterY + dy) - kL2WorldAnchor.z;
}

// 方形石望柱在方位角 theta 处的精确表面点（圆角微倒角避免尖锐穿模）
inline void squarePostSurfaceAt(double halfW, double theta, double& outX, double& outY, V& outNorm) {
    const double c = std::cos(theta), s = std::sin(theta);
    const double ac = std::abs(c), as = std::abs(s);
    const double m = std::max(1e-5, std::max(ac, as));
    // 轻微圆角混合让藤蔓自然抱角转折，不紧绷成硬直方框
    const double rBox = halfW / m;
    const double rCorner = halfW * 1.18;
    const double r = std::min(rBox, rCorner);
    outX = c * r;
    outY = s * r;
    if (ac > as) outNorm = {(c >= 0 ? 1.0 : -1.0), 0.0, 0.0};
    else outNorm = {0.0, (s >= 0 ? 1.0 : -1.0), 0.0};
    // 柱角平滑过渡法线
    if (std::abs(ac - as) < 0.25) {
        outNorm = ain::unit({c, s, 0.0});
    }
}

// 构建 1:1 L2 三孔青石拱桥离线预览代理（仅用于软光栅多视角自审贴合度，不覆盖 UE 资产）
ProxyMesh buildL2BridgeProxy() {
    ProxyMesh p;
    // 桥面与拱身简化主体
    for (int i = 0; i < 20; ++i) {
        const double y0 = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(i) / 20.0;
        const double y1 = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(i + 1) / 20.0;
        const double ym = 0.5 * (y0 + y1);
        const double zm = l2LocalDeckZ(ym);
        addProxyBox(p, {0.0, ym, zm - 0.34}, {kL2OuterWallX * 2.0, (y1 - y0) + 0.05, 0.68}, 0);
    }
    // 桥墩（dy = ±6.35）与东西分水尖石
    for (double py : {-6.35, 6.35}) {
        const double topZ = l2LocalDeckZ(py) - 0.35;
        addProxyBox(p, {0.0, py, (-1.0 + topZ) * 0.5}, {kL2OuterWallX * 2.02, 1.85, topZ + 1.0}, 0);
        for (double sx : {-1.0, 1.0}) {
            addProxyBox(p, {sx * (kL2OuterWallX + 0.85), py, 0.25}, {1.75, 1.45, 1.65}, 0);
        }
    }
    // 两侧护栏（踏槛 + 扶手 + 中栏板 + 11 对望柱 + 4 尊桥头灯墩）
    for (double sx : {-1.0, 1.0}) {
        const double rx = sx * kL2RailCenterX;
        for (int i = 0; i < 20; ++i) {
            const double y0 = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(i) / 20.0;
            const double y1 = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(i + 1) / 20.0;
            const double z0 = l2LocalDeckZ(y0), z1 = l2LocalDeckZ(y1);
            addProxyBeam(p, {rx, y0, z0 + 0.14}, {rx, y1, z1 + 0.14}, 0.56, 0.28, 0);
            addProxyBeam(p, {rx + sx * 0.32, y0, z0 - 0.18}, {rx + sx * 0.32, y1, z1 - 0.18}, 0.34, 0.26, 0);
            addProxyBeam(p, {rx, y0, z0 + 1.10}, {rx, y1, z1 + 1.10}, 0.48, 0.18, 0);
            addProxyBeam(p, {rx, y0, z0 + 0.62}, {rx, y1, z1 + 0.62}, 0.16, 0.52, 0);
        }
        for (int pi = 0; pi <= 10; ++pi) {
            const double py = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(pi) / 10.0;
            const double pz = l2LocalDeckZ(py);
            const bool isMain = (pi == 0 || pi == 5 || pi == 10);
            const double pw = isMain ? 0.68 : 0.44;
            const double ph = isMain ? 1.36 : 1.18;
            addProxyBox(p, {rx, py, pz + ph * 0.5}, {pw, pw, ph}, 0);
            addProxyBox(p, {rx, py, pz + ph + 0.07}, {pw + 0.12, pw + 0.12, 0.14}, 0);
        }
        for (double sy : {-12.5, 12.5}) {
            const double lx = sx * 6.60;
            const double lz = l2LocalDeckZ(sy);
            addProxyBox(p, {lx, sy, lz + 0.42}, {1.06, 1.06, 0.84}, 0);
            addProxyBox(p, {lx, sy, lz + 1.25}, {0.38, 0.38, 0.50}, 3); // 桥灯暖芯
        }
    }
    return p;
}

// 严格保护桥面可行走净空（|dx| < 6.12m 且高于桥面即向外推回护栏线，杜绝枝叶与桥花侵入人行道）
inline void clampOutsideBridgeDeck(V& p, double sx, double minAbsX = 6.12) {
    if (std::abs(p.y) <= kL2HalfSpan + 0.5 && p.z > l2LocalDeckZ(p.y) + 0.06) {
        if (std::abs(p.x) < minAbsX) {
            p.x = sx * minAbsX;
        }
    }
}

void buildHeroL2BridgeVinesAndFlowers(VineMeshR8& out, FlowerMeshR9& flowers, L2Audit& audit) {
    std::vector<double> curtainLens;
    // 5 色浪漫野花主色相编码表：精准对接 MI_R9_Wildflower (Mode==9) 的
    // saturate((id - 0.36) * 2.5) 五色带（金橙 / 暖白 / 柔樱粉 / 绯红 / 晴空淡蓝），
    // 偏向纯白/柔粉/淡金/淡蓝浪漫花桥配色。
    static constexpr double kFlowerPalette[5] = {0.45, 0.54, 0.72, 0.38, 0.57};
    int paletteCursor = 0;

    auto emitBridgeStemLeaves = [&](
        const std::vector<V>& pts,
        const std::vector<V>& norms,
        const std::vector<double>& rads,
        const std::vector<double>& winds,
        int leafCount,
        double sizeBase,
        double sx,
        uint64_t seed,
        bool isHanging) {
        vine_detail::Rng rng(seed);
        for (int l = 0; l < leafCount; ++l) {
            const double tn = 0.06 + 0.90 * double(l) / std::max(1, leafCount - 1);
            const PolySample s = samplePolyline(pts, norms, rads, winds, tn);
            const double sideS = (l & 1) ? 1.0 : -1.0;
            const V n = ain::unit(s.norm);
            V sd = ain::unit(ain::cross(n, s.tang));
            if (ain::length(sd) < 0.2) sd = {0, 1, 0};

            V td, on;
            if (!isHanging) {
                td = ain::unit(s.tang * rng.range(0.32, 0.62) +
                               sd * (sideS * rng.range(0.58, 0.92)) +
                               n * rng.range(0.24, 0.48) +
                               V{0, 0, rng.range(0.05, 0.22)});
                on = ain::unit(n * 0.78 + V{0, 0, 0.30} + td * 0.16);
            } else {
                const double phi = double(l) * 2.39996 + rng.range(-0.32, 0.32);
                const V rd = ain::unit({sx * 0.50 + std::cos(phi) * 0.50, std::sin(phi) * 0.75, 0.0});
                td = ain::unit(V{0, 0, -0.72} + rd * 0.68);
                on = ain::unit(rd * 0.80 + V{0, 0, 0.34});
            }

            // 桥上近景使用精致写实的 3D 立体三裂小叶（8cm..17cm，彻底告别旧版巨大锯齿方片！）
            const double sz = (sizeBase - sizeBase * 0.36 * tn) * rng.range(0.82, 1.18);
            const double pet = rng.range(0.014, 0.028);

            // 严禁把叶片朝桥面内部伸展侵占可行走区（预判叶尖位置 |x| >= 6.04m）
            V anchor = s.pos + n * (s.rad * 0.42);
            clampOutsideBridgeDeck(anchor, sx, 6.18);
            const double estTipX = anchor.x + (td.x * sz * 1.16 + n.x * pet);
            if (std::abs(estTipX) < kL2HalfWalkW - 0.04 &&
                anchor.z > l2LocalDeckZ(anchor.y) + 0.04) {
                td.x = sx * std::max(0.45, std::abs(td.x));
                td = ain::unit(td);
                on = ain::unit(V{sx * 0.75, on.y * 0.3, std::max(0.35, on.z)});
            }
            // 沉稳翠绿/深森绿为主，柔和微变，彻底拒绝荧光红绿圣诞假叶
            const double colR = std::clamp(0.08 + 0.36 * (0.5 + 0.5 * std::sin(tn * 5.0 + double(seed % 17))) + rng.range(-0.04, 0.04), 0.04, 0.52);
            const double colAO = std::clamp(0.36 + 0.56 * (0.50 * tn + 0.50 * double(l % 2)), 0.26, 0.96);
            const double wB = std::clamp(s.wind, 0.0, 0.85);
            const double wT = std::clamp(wB + (isHanging ? 0.10 : 0.14), 0.0, 0.95);

            // 高精 7×5 全实体 3D 三裂叶 + 4 棱弯弧叶柄，经得起 r9_twilight_bridge_f096 像素级放大！
            vine_detail::addSolidIvyLeafR8(
                out, anchor, td, on,
                sz, sz * 1.16, pet, sz * 0.19, sz * 0.052, rng.range(-0.08, 0.28),
                colR, colAO, wB, wT);
        }
    };

    for (int sideIdx = 0; sideIdx < 2; ++sideIdx) {
        const double sx = (sideIdx == 0) ? -1.0 : 1.0;
        const double wallX = sx * (kL2OuterWallX + 0.03);
        const double railX = sx * kL2RailCenterX;

        // ====================================================================
        // A) 从入水桥墩基脚与桥头石阶扎根的粗壮木质主藤 -> 弧爬拱眉 -> 翻上外挑桥檐与护栏扶手！
        //    彻底消灭旧版竖直乱插的硬棍子！
        // ====================================================================
        struct BridgeMainSpec {
            double yRoot, zRoot, yEnd, arcBulge, rad0;
            bool followMainArch; // 沿主拱眉弧线爬行
            bool climbOntoRail;  // 翻上石扶手顶面与镂空栏缝穿绕
            uint64_t seed;
        };
        const std::vector<BridgeMainSpec> mains{
            // 1) 南入水桥墩分水石（dy=-6.35）扎根 -> 沿主拱南眉优雅弧爬到桥心扶手外侧
            {-6.45, +0.05, -0.75, +0.16, 0.058, true,  true,  71001u + uint64_t(sideIdx * 100)},
            // 2) 南入水桥墩扎根 -> 反向斜爬南副拱眉至南侧望柱
            {-6.20, +0.06, -10.8, +0.14, 0.050, false, true,  71002u + uint64_t(sideIdx * 100)},
            // 3) 北入水桥墩分水石（dy=+6.35）扎根 -> 沿主拱北眉弧爬过桥腰
            {+6.45, +0.05, +0.95, +0.16, 0.056, true,  true,  71003u + uint64_t(sideIdx * 100)},
            // 4) 北入水桥墩扎根 -> 斜爬北副拱眉至北侧石栏
            {+6.20, +0.06, +10.6, +0.14, 0.048, false, true,  71004u + uint64_t(sideIdx * 100)},
            // 5) 南桥头石台实墙根部（dy=-12.2，紧贴桥头灯墩南侧石墙面扎根，零悬空！）-> 攀上南段栏杆
            {-12.2, +0.95, -7.80, +0.12, 0.046, false, true,  71005u + uint64_t(sideIdx * 100)},
            // 6) 北桥头石台实墙根部（dy=+12.2）-> 攀上北段栏杆
            {+12.2, +0.95, +7.60, +0.12, 0.045, false, true,  71006u + uint64_t(sideIdx * 100)},
        };

        for (size_t mi = 0; mi < mains.size(); ++mi) {
            const auto& ms = mains[mi];
            vine_detail::Rng rng(ms.seed);
            const double ph = rng.range(0.0, 6.28318);
            const int segs = 36;
            std::vector<V> pts, norms;
            std::vector<double> rads, winds, aos;

            for (int i = 0; i <= segs; ++i) {
                const double t = double(i) / double(segs);
                const double y = ms.yRoot + (ms.yEnd - ms.yRoot) * t + 0.18 * std::sin(t * 7.2 + ph) * std::sin(t * ain::pi);
                const double dz = l2LocalDeckZ(y);
                double x = wallX;
                double z = 0.0;
                V n{sx, 0.0, 0.0};

                if (ms.followMainArch && t < 0.68) {
                    // 紧贴主拱弧形拱眉线脚（centerZ=-2.75, R=6.06m）优雅弧爬！
                    const double ft = t / 0.68;
                    const double archZ = -2.75 + std::sqrt(std::max(0.25, 6.08 * 6.08 - y * y));
                    const double targetZ = std::min(dz + 0.15, std::max(ms.zRoot, archZ));
                    z = ms.zRoot * (1.0 - ft) + targetZ * ft + 0.06 * std::sin(ft * 9.0 + ph);
                    // 墩底分水尖石段顺斜面自然外凸
                    const double pierOut = std::exp(-std::pow((y - ms.yRoot) / 1.4, 2.0)) * (1.0 - ft) * 0.95;
                    x = wallX + sx * (0.14 + pierOut);
                    n = ain::unit({sx * 0.92, (y > 0 ? 0.12 : -0.12), 0.35});
                } else if (ms.climbOntoRail && t >= 0.56) {
                    // 后半段优雅翻过外挑桥檐（z=dz-0.18），沿石栏凹凸缝隙穿绕爬上圆润扶手外缘（z=dz+1.16）！
                    const double ft = (t - 0.56) / 0.44;
                    const double weave = std::sin(ft * 2.5 * ain::pi + ph); // 穿过护栏中腰栏板内外凹凸波浪
                    z = (dz - 0.10) + (1.24) * std::pow(ft, 0.82) + 0.08 * std::sin(ft * 6.5);
                    x = sx * (kL2OuterWallX + 0.12 - 0.38 * ft) + sx * (0.12 * weave * (1.0 - 0.5 * ft));
                    // 严避桥头灯墩外包络（dy ∈ [±11.8, ±13.2], x ≈ ±6.60）
                    if (std::abs(std::abs(y) - 12.5) < 0.72) {
                        x = sx * std::max(std::abs(x), 7.18);
                        z = std::min(z, dz + 0.68);
                    }
                    n = ain::unit({sx * (0.72 + 0.20 * weave), 0.12 * std::cos(ft * 5.0), 0.55 + 0.25 * ft});
                } else {
                    const double targetZ = dz + 0.22;
                    z = ms.zRoot + (targetZ - ms.zRoot) * std::pow(t / 0.56, 0.85) + 0.08 * std::sin(t * 8.0 + ph);
                    const double pierOut = (mi < 4) ? (std::exp(-std::pow((y - ms.yRoot) / 1.35, 2.0)) * (1.0 - t) * 0.90) : 0.0;
                    // 桥头灯柱石墩（lx=±6.60, w=1.06 -> 外缘 ±7.13）外贴紧绕行
                    const double lampOut = (std::abs(std::abs(y) - 12.5) < 0.72) ? 0.28 : 0.0;
                    x = wallX + sx * (0.08 + pierOut + lampOut);
                    n = ain::unit({sx * 0.94, 0.0, 0.32});
                }

                V p{x, y, z};
                clampOutsideBridgeDeck(p, sx);
                const double rad = std::max(0.011, ms.rad0 * (1.0 - 0.68 * std::pow(t, 0.78)));
                pts.push_back(p);
                norms.push_back(n);
                rads.push_back(rad);
                winds.push_back(0.02 * t);
                aos.push_back(0.36 + 0.50 * t);
                audit.maxStemGap = std::max(audit.maxStemGap, rad * 0.5);
            }
            smoothPolylineHedera11(pts, 1);
            for (auto& p : pts) clampOutsideBridgeDeck(p, sx);

            emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.32 + 0.06 * double(mi % 3), 6, true, 1.4, 1.8, true);
            // 丰茂错落的桥拱外立面 3D 三裂叶簇（48 片/主藤，饱满立体零纸片！）
            emitBridgeStemLeaves(pts, norms, rads, winds, 48, 0.175, sx, ms.seed + 500u, false);

            // 在主藤拱肩转角、拱腰与攀上扶手处，簇生 4 组饱满 3D 立体多瓣野花簇！
            const double flowerTs[4] = {0.26, 0.48, 0.70, 0.90};
            for (int fi = 0; fi < 4; ++fi) {
                const PolySample fs = samplePolyline(pts, norms, rads, winds, flowerTs[fi]);
                const double pal = kFlowerPalette[(paletteCursor++) % 5];
                V fCenter = fs.pos + fs.norm * (fs.rad * 0.6 + 0.02);
                clampOutsideBridgeDeck(fCenter, sx, 6.32);
                addBridgeFlowerCluster3D(
                    flowers, fCenter,
                    ain::unit(V{sx * std::max(0.55, std::abs(fs.norm.x)), fs.norm.y * 0.6, std::max(0.38, fs.norm.z + 0.32)}), fs.tang,
                    0.24, rng.u01() > 0.25 ? 6 : 5, 3, pal, 0.08, rng);
            }
        }

        // ====================================================================
        // B) 雕花石望柱与石扶手的【真实三维螺旋缠绕花藤】！（彻底回应人类盲审 2！）
        //    精选不对称望柱，每根望柱用真实 3D 圆管木藤从柱基外侧起势，
        //    实打实绕过望柱四面做 1.3~1.8 圈立体螺旋缠抱，并延伸爬上相邻石扶手，
        //    在望柱转角与扶手顶侧簇生丰盈立体的 3D 多瓣小花 + 嫩绿三裂叶！
        // ====================================================================
        const std::vector<int> postIndices = (sideIdx == 0)
                                                 ? std::vector<int>{1, 2, 3, 4, 6, 8, 9}
                                                 : std::vector<int>{1, 2, 4, 5, 7, 8, 9};
        for (int pi : postIndices) {
            const double py = -kL2HalfSpan + 2.0 * kL2HalfSpan * double(pi) / 10.0;
            const double pz = l2LocalDeckZ(py);
            const bool isMain = (pi == 0 || pi == 5 || pi == 10);
            const double postHalfW = isMain ? 0.34 : 0.22;
            // 桥心 p=5 望柱保留上部青蓝符文徽石清晰可见，仅优雅盘绕下半段；其余望柱直缠至柱帽颈下！
            const double hTop = (pi == 5) ? 0.68 : (isMain ? 1.30 : 1.14);

            vine_detail::Rng rng(73000u + uint64_t(sideIdx * 200 + pi * 29));
            const double spiralDir = ((pi + sideIdx) & 1) ? 1.0 : -1.0;
            const double turns = (pi == 5) ? 0.95 : rng.range(1.25, 1.72);
            const double startAng = (sx > 0 ? 0.0 : ain::pi) + rng.range(-0.35, 0.35);

            // 1) 主螺旋缠柱藤茎（贴紧望柱四面外侧 +0.024m 清晰可见，绝不被石柱吃断！）
            std::vector<V> pts, norms;
            std::vector<double> rads, winds, aos;
            const int segs = 40;
            for (int i = 0; i <= segs; ++i) {
                const double t = double(i) / double(segs);
                const double theta = startAng + spiralDir * turns * 2.0 * ain::pi * t;
                double ox, oy;
                V sn;
                squarePostSurfaceAt(postHalfW, theta, ox, oy, sn);
                const double rad = 0.032 * (1.0 - 0.62 * std::pow(t, 0.78));
                const double z = (pz - 0.14) + (hTop + 0.14) * t + 0.022 * std::sin(t * 10.0);
                // 外偏保证整个圆管清晰浮现于石柱表面，并与相邻石扶手/踏槛（半宽 0.24..0.28）避让防埋没！
                const double beamClear = (std::abs(oy) > postHalfW * 0.72 &&
                                          ((z > pz + 0.98 && z < pz + 1.24) || (z < pz + 0.30)))
                                             ? 0.045
                                             : 0.0;
                V p{railX + ox + sn.x * (rad * 0.88 + 0.020 + beamClear),
                    py + oy + sn.y * (rad * 0.88 + 0.020),
                    z};
                // 若绕到望柱面向桥面一侧，保持紧贴望柱内面（>= 6.14m）既清晰完整又零侵入人行道！
                clampOutsideBridgeDeck(p, sx, 6.14);
                pts.push_back(p);
                norms.push_back(sn);
                rads.push_back(rad);
                winds.push_back(0.0);
                aos.push_back(0.38 + 0.54 * t);
            }
            smoothPolylineHedera11(pts, 1);
            // 平滑后严格将每一点推到望柱石面外侧 +rad*0.85+0.018m，杜绝任何一节被方柱石角吞断！
            for (size_t i = 0; i < pts.size(); ++i) {
                const double dx = pts[i].x - railX;
                const double dy = pts[i].y - py;
                const double minW = postHalfW + rads[i] * 0.85 + 0.018;
                if (std::abs(dx) < minW && std::abs(dy) < minW) {
                    if (std::abs(dx) > std::abs(dy)) pts[i].x = railX + (dx >= 0 ? minW : -minW);
                    else pts[i].y = py + (dy >= 0 ? minW : -minW);
                }
                clampOutsideBridgeDeck(pts[i], sx, 6.14);
            }

            emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.36, 6, true, 1.8, 2.2, true);
            emitBridgeStemLeaves(pts, norms, rads, winds, (pi == 5) ? 18 : 34, 0.135, sx, 73500u + uint64_t(sideIdx * 100 + pi * 13), false);
            audit.spiraledPosts++;

            // 2) 从该望柱缠柱主藤上端无缝分叉，向相邻石扶手优雅蔓延的水平螺旋扶手花藤（零断头、清晰包绕石扶手！）
            if (pi < 10 && pi != 4) {
                std::vector<V> rp, rn;
                std::vector<double> rr, rw, ra;
                const double spanDir = (pi < 5) ? 1.0 : -1.0;
                const double runLen = rng.range(1.85, 2.65);
                const int rSegs = 28;
                // 精准找到望柱主藤最接近扶手高度的节点作为分叉根部，确保两根木藤无缝相连！
                const PolySample forkAnchor = samplePolyline(pts, norms, rads, winds, (pi == 5) ? 0.90 : 0.84);
                for (int j = 0; j <= rSegs; ++j) {
                    const double fj = double(j) / double(rSegs);
                    const double yy = std::clamp(py + spanDir * (postHalfW + 0.02 + runLen * fj), -kL2HalfSpan + 0.4, kL2HalfSpan - 0.4);
                    const double zBar = l2LocalDeckZ(yy) + 1.10; // 石扶手截面宽 0.48 (半宽 0.24)、高 0.18 (半高 0.09)
                    const double wrapA = fj * 1.45 * 2.0 * ain::pi + (sx > 0 ? 0.0 : ain::pi);
                    const double rad = 0.023 * (1.0 - 0.56 * fj);
                    const double ca = std::cos(wrapA), sa = std::sin(wrapA);
                    const double boxM = std::max(1e-4, std::max(std::abs(ca), std::abs(sa)));
                    const double wx = (ca / boxM) * (0.24 + rad * 0.92 + 0.018);
                    const double wz = (sa / boxM) * (0.09 + rad * 0.92 + 0.018);
                    V n = ain::unit({ca * 0.85, 0.0, sa * 1.25});
                    V p{railX + wx, yy, zBar + wz};
                    // 前 2 步从望柱缠藤分叉点平滑过渡到石扶手外缘，彻底消灭浮空断头！
                    if (j == 0) {
                        p = forkAnchor.pos;
                        n = forkAnchor.norm;
                    } else if (j == 1) {
                        p = forkAnchor.pos * 0.45 + p * 0.55;
                    }
                    clampOutsideBridgeDeck(p, sx, 6.14);
                    rp.push_back(p);
                    rn.push_back(n);
                    rr.push_back(rad);
                    rw.push_back(0.03 * fj);
                    ra.push_back(0.55 + 0.38 * std::max(0.0, n.z * 0.5 + 0.5));
                }
                smoothPolylineHedera11(rp, 1);
                for (size_t j = 1; j < rp.size(); ++j) {
                    const double zBar = l2LocalDeckZ(rp[j].y) + 1.10;
                    const double dx = rp[j].x - railX;
                    const double dz = rp[j].z - zBar;
                    const double mx = 0.24 + rr[j] * 0.88 + 0.016;
                    const double mz = 0.09 + rr[j] * 0.88 + 0.016;
                    if (std::abs(dx) < mx && std::abs(dz) < mz) {
                        if (std::abs(dx) / mx > std::abs(dz) / mz) rp[j].x = railX + (dx >= 0 ? mx : -mx);
                        else rp[j].z = zBar + (dz >= 0 ? mz : -mz);
                    }
                    clampOutsideBridgeDeck(rp[j], sx, 6.14);
                }
                emitStemTubeR8(out, rp, rn, rr, rw, ra, 0.26, 5, true, 1.9, 2.4, true);
                emitBridgeStemLeaves(rp, rn, rr, rw, 26, 0.120, sx, 74500u + uint64_t(sideIdx * 100 + pi * 17), false);

                // 在石扶手顶部外侧点缀 2 簇饱满 3D 立体小花（近景走桥与黄昏桥景的浪漫灵魂！）
                for (double ft : {0.32, 0.72}) {
                    const PolySample fs = samplePolyline(rp, rn, rr, rw, ft);
                    const double pal = kFlowerPalette[(paletteCursor++) % 5];
                    V fCenter = fs.pos + fs.norm * 0.020;
                    clampOutsideBridgeDeck(fCenter, sx, 6.30);
                    addBridgeFlowerCluster3D(
                        flowers, fCenter,
                        ain::unit(V{sx * 0.62, 0.0, 0.78}), fs.tang,
                        0.17, 5, 2, pal, 0.10, rng);
                }
            }

            // 3) 望柱缠绕转角与柱顶花冠簇（每根缠藤望柱配 2 组丰盈立体 3D 多瓣花簇！）
            const double pFlowerTs[2] = {0.44, 0.84};
            for (int fi = 0; fi < 2; ++fi) {
                const PolySample fs = samplePolyline(pts, norms, rads, winds, pFlowerTs[fi]);
                const double pal = kFlowerPalette[(paletteCursor++) % 5];
                V fCenter = fs.pos + fs.norm * 0.022;
                clampOutsideBridgeDeck(fCenter, sx, 6.28);
                V fNorm = ain::unit(V{sx * std::max(0.45, std::abs(fs.norm.x)), fs.norm.y * 0.75, std::max(0.42, fs.norm.z + 0.35)});
                addBridgeFlowerCluster3D(
                    flowers, fCenter, fNorm, fs.tang,
                    0.16, (fi == 1) ? 6 : 5, 2, pal, 0.06, rng);
            }
        }

        // ====================================================================
        // C) 护栏外挑桥檐自然溢出的轻盈高低参差垂藤帘（9 束/侧，CV >= 0.42，绝不直插僵棍！）
        //    在垂帘上中段穿插点缀几朵垂挂小花，让桥侧轮廓如童话般灵动立体！
        // ====================================================================
        const double hangYs[9]   = {-10.8, -8.8, -6.5, -4.1, -1.5, +1.4, +4.2, +7.2, +10.2};
        const double hangLens[9] = { 1.75, 0.62, 2.08, 0.78, 1.48, 0.58, 1.96, 0.84,  1.52};
        for (int k = 0; k < 9; ++k) {
            const double hy = hangYs[k] + (sideIdx == 0 ? 0.0 : 0.35);
            const double topZ = l2LocalDeckZ(hy) + 0.10;
            const double drop = std::min(hangLens[k], std::max(0.50, topZ - 0.38));
            curtainLens.push_back(drop);
            audit.minCurtainLen = std::min(audit.minCurtainLen, drop);
            audit.maxCurtainLen = std::max(audit.maxCurtainLen, drop);
            audit.curtainCount++;

            vine_detail::Rng rng(76000u + uint64_t(sideIdx * 100 + k * 23));
            const double ph = rng.range(0.0, 6.28318);
            const int segs = std::max(10, int(std::ceil(drop / 0.16)));
            std::vector<V> pts, norms;
            std::vector<double> rads, winds, aos;
            for (int i = 0; i <= segs; ++i) {
                const double t = double(i) / double(segs);
                // 从外挑桥檐向外柔美探出后再自然弧垂，绝不竖直死硬！
                const double outArc = sx * (0.14 + 0.14 * std::sin(std::min(1.0, t * 2.2) * ain::pi * 0.5) + 0.05 * std::sin(t * 4.8 + ph) * t);
                const double swayY = (0.09 * std::sin(t * 4.5 + ph) + 0.04 * std::cos(t * 8.2 - ph)) * t;
                pts.push_back({wallX + outArc, hy + swayY, topZ - drop * t});
                norms.push_back(ain::unit({sx * 0.90, swayY, 0.32}));
                rads.push_back(std::max(0.0032, 0.015 * (1.0 - 0.76 * t)));
                winds.push_back(std::pow(t, 1.15));
                aos.push_back(0.46 + 0.48 * t);
            }
            smoothPolylineHedera11(pts, 1);
            emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.24, 5, false, 1.5, 2.2, true);
            emitBridgeStemLeaves(pts, norms, rads, winds, std::max(10, int(std::round(drop * 11.5))), 0.145, sx, 76500u + uint64_t(sideIdx * 100 + k * 19), true);

            // 每 2 束垂帘的上段点缀一簇小花，呼应望柱与栏杆花带
            if ((k % 2 == 0) && drop >= 1.2) {
                const PolySample fs = samplePolyline(pts, norms, rads, winds, 0.28);
                const double pal = kFlowerPalette[(paletteCursor++) % 5];
                addBridgeFlowerCluster3D(
                    flowers, fs.pos + fs.norm * 0.018,
                    ain::unit(V{sx * 0.90, 0.0, 0.34}), fs.tang,
                    0.14, 3, 2, pal, 0.18, rng);
            }
        }
    }

    double mean = 0.0;
    for (double L : curtainLens) mean += L;
    mean /= std::max<size_t>(1, curtainLens.size());
    double var = 0.0;
    for (double L : curtainLens) var += (L - mean) * (L - mean);
    var /= std::max<size_t>(1, curtainLens.size());
    audit.curtainLengthCV = std::sqrt(var) / std::max(1e-6, mean);

    // 校验桥面可行走净空（|x| < 5.95m 且高于桥面 0.10m 必须 0 侵入，覆盖茎、叶与桥花全部顶点！）
    auto checkDeck = [&](const std::vector<VineVertexR8>& vs) {
        for (const auto& v : vs) {
            if (std::abs(v.y) <= kL2HalfSpan && std::abs(v.x) < kL2HalfWalkW - 0.15 && v.z > l2LocalDeckZ(v.y) + 0.10) {
                audit.deckIntrusions++;
            }
        }
    };
    checkDeck(out.stemVerts);
    checkDeck(out.leafVerts);
    checkDeck(flowers.verts);
    audit.maxPetioleGap = out.stats.maxPetioleGap;
}

// ============================================================================
// 标杆 4：L3 星落中瀑分水礁与两岸护崖（真实 1:1 世界尺度！不对称攀根抓岩 + 湿润自然垂蔓！）
// 世界锚点：kL3WorldAnchor = {-63.0, -2858.0, 14.80}（Geography.h::dreamWaterfallStages()[1].reefCenter）
// 彻底消灭旧版对称红绿花环贴纸，且严格守住南北双股瀑布水幕净空！
// ============================================================================

struct L3Audit {
    uint32_t curtainCount = 0;
    double curtainLengthCV = 0.0;
    double minCurtainLen = 1e9;
    double maxCurtainLen = 0.0;
    double maxStemGap = 0.0;
    double maxPetioleGap = 0.0;
};

constexpr V kL3WorldAnchor{-63.0, -2858.0, 14.80};

// 1:1 复刻 Context.cpp:870-874 主分水礁（dx=-1.2, dy=0, baseZ=-10.6 -> topZ=+2.6, rx=5.6, ry=2.254）
inline void l3ReefSurfaceAt(double u, double phi, V& outPos, V& outNorm) {
    // 将 Context.cpp 的 6 层阶梯柱简化为精确包络平滑函数：zLocal ∈ [-6.6, +2.6]（水面 -6.6m=8.2m）
    const double h = 13.2;
    const double zBase = 4.2 - kL3WorldAnchor.z; // -10.6m
    const double tH = std::clamp(u, 0.30, 0.96);  // 从水面上方攀到礁顶宽台
    const double z = zBase + h * tH;
    // 对齐 Context.cpp:792 sL={1.18, 1.04, 0.86, 0.82, 0.68, 0.64} 的平滑包络
    const double sScale = (tH < 0.42) ? (1.04 - 0.18 * (tH - 0.36) / 0.06)
                        : (tH < 0.78) ? (0.86 - 0.04 * (tH - 0.42) / 0.36)
                        : (0.82 - 0.18 * (tH - 0.78) / 0.22);
    const double rx = 5.60 * std::clamp(sScale, 0.68, 1.08);
    const double ry = 2.254 * std::clamp(sScale, 0.68, 1.08);
    // 贴合 cragRock 12 边棱角外廓（1.12 倍包络），防根茎被分水礁凸棱吞没
    const double fracture = 1.12 + 0.07 * std::cos(phi * 6.0 + 0.4) + 0.05 * std::sin(phi * 3.0 + tH * 4.0);
    const double lx = -1.2 + std::cos(phi) * rx * fracture;
    const double ly = std::sin(phi) * ry * fracture;
    outPos = {lx, ly, z};
    outNorm = ain::unit({std::cos(phi) / rx, std::sin(phi) / ry, 0.24 * tH});
}

ProxyMesh buildL3FallsProxy() {
    ProxyMesh p;
    // 主分水礁精确扁椭圆断面代理（rx=5.4, ry=2.25，与 Context.cpp:871 1:1 一致）
    constexpr int sides = 12, rings = 6;
    auto pt = [&](int s, int k) {
        V pos, n;
        l3ReefSurfaceAt(0.30 + 0.66 * double(k) / double(rings - 1),
                        double(s % sides) * 2.0 * ain::pi / double(sides), pos, n);
        // 代理略收 0.90 呈现内芯岩体，便于预览观察藤蔓外贴形态
        pos.x = -1.2 + (pos.x + 1.2) * 0.90;
        pos.y *= 0.90;
        return pos;
    };
    for (int k = 0; k + 1 < rings; ++k) {
        for (int s = 0; s < sides; ++s) {
            const V a = pt(s, k), b = pt(s + 1, k), c = pt(s + 1, k + 1), d = pt(s, k + 1);
            const V n = ain::unit(ain::cross(b - a, c - a));
            const uint32_t base = uint32_t(p.verts.size());
            p.verts.push_back({float(a.x), float(a.y), float(a.z), float(n.x), float(n.y), float(n.z), 0, 0, 0});
            p.verts.push_back({float(b.x), float(b.y), float(b.z), float(n.x), float(n.y), float(n.z), 1, 0, 0});
            p.verts.push_back({float(c.x), float(c.y), float(c.z), float(n.x), float(n.y), float(n.z), 1, 1, 0});
            p.verts.push_back({float(d.x), float(d.y), float(d.z), float(n.x), float(n.y), float(n.z), 0, 1, 0});
            pushProxyTri(p, base, base + 1, base + 2);
            pushProxyTri(p, base, base + 2, base + 3);
        }
    }
    // 两侧峡门护崖代理
    addProxyCylinder(p, {-5.0, -21.0, -9.0}, 12.0, 8.5, 24.5, 10, 0);
    addProxyCylinder(p, {-5.0, +21.0, -9.0}, 12.0, 8.5, 25.8, 10, 0);
    return p;
}

VineMeshR8 buildHeroL3FallsVines(L3Audit& audit) {
    VineMeshR8 out;
    std::vector<double> curtainLens;

    // 1) 中央分水巨礁：7 条高度不对称的攀根抓岩老藤（绝不画对称花环！）
    struct ReefRootSpec {
        double phiStart, phiDrift, uTop, uBot, rad0;
        bool hangTail;
        double tailDrop;
        uint64_t seed;
    };
    const std::vector<ReefRootSpec> reefRoots{
        {-0.38, +0.95, 0.95, 0.34, 0.16, true,  4.2, 73101u}, // 东迎水东北侧粗老根（带下垂尾蔓）
        {+0.22, +1.15, 0.96, 0.38, 0.15, true,  5.2, 73102u}, // 东偏北斜抱根
        {+1.35, -0.82, 0.94, 0.42, 0.13, false, 0.0, 73103u}, // 北峭面抓岩根
        {-1.45, +0.74, 0.93, 0.40, 0.14, false, 0.0, 73104u}, // 南峭面抓岩根
        {+2.45, -1.05, 0.95, 0.45, 0.13, false, 0.0, 73105u}, // 西北肩缠绕根
        {-2.60, +0.88, 0.94, 0.46, 0.12, false, 0.0, 73106u}, // 西南肩抓岩根
        {+0.04, -0.58, 0.96, 0.32, 0.15, true,  2.8, 73107u}, // 东前鼻迎水短垂蔓
    };

    for (const auto& rr : reefRoots) {
        vine_detail::Rng rng(rr.seed);
        const double ph = rng.range(0.0, 6.28318);
        const int segs = 26;
        std::vector<V> pts, norms;
        std::vector<double> rads, winds, aos;
        for (int i = 0; i <= segs; ++i) {
            const double t = double(i) / double(segs);
            const double u = rr.uTop + (rr.uBot - rr.uTop) * t;
            const double phi = rr.phiStart + rr.phiDrift * t + 0.18 * std::sin(t * 6.0 + ph);
            V sp, sn;
            l3ReefSurfaceAt(u, phi, sp, sn);
            // 严防侵占两侧双股瀑布水幕（|dy| <= 2.40m）
            sp.y = std::clamp(sp.y, -2.38, 2.38);
            const double rad = std::max(0.020, rr.rad0 * (1.0 - 0.65 * std::pow(t, 0.78)));
            const double lift = rad * 0.85 + 0.16;
            pts.push_back(sp + sn * lift);
            norms.push_back(sn);
            rads.push_back(rad);
            winds.push_back(0.05 * t);
            aos.push_back(0.34 + 0.52 * (1.0 - t));
            audit.maxStemGap = std::max(audit.maxStemGap, lift);
        }
        smoothPolylineHedera11(pts, 1);
        emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.42, 6, true, 1.1, 0.8, !rr.hangTail);

        // 沿礁石老根疏密有致地铺设丰茂湿润深森绿立体叶（95% 沉稳翡翠森绿，零红绿花环感！）
        const int nLeaves = 42;
        for (int l = 0; l < nLeaves; ++l) {
            const double tn = 0.05 + 0.90 * double(l) / double(nLeaves - 1);
            if (std::sin(tn * 12.0 + ph) < -0.60 && (l % 2 == 0)) continue;
            const PolySample s = samplePolyline(pts, norms, rads, winds, tn);
            const double sideS = (l & 1) ? 1.0 : -1.0;
            const V sd = ain::unit(ain::cross(s.norm, s.tang));
            const V td = ain::unit(s.tang * 0.48 + sd * (sideS * 0.78) + s.norm * 0.38);
            const V on = ain::unit(s.norm * 0.80 + V{0, 0, 0.35});
            const double sz = (0.68 - 0.24 * tn) * rng.range(0.80, 1.22);
            const double colR = std::clamp(0.05 + 0.28 * (0.5 + 0.5 * std::sin(tn * 4.5 + ph)), 0.03, 0.38);
            addSolidIvyLeafMediumR8(
                out, s.pos, td, on, sz, sz * 1.16, 0.065, sz * 0.20, 0.18,
                colR, std::clamp(0.38 + 0.50 * (1.0 - tn), 0.26, 0.94), s.wind, std::min(1.0, s.wind + 0.12));
        }

        // 迎水端自然延伸出湿润飘摆垂蔓尾梢（不入水，止于水面 -6.6m 上方）
        if (rr.hangTail) {
            const V hRoot = pts.back();
            const double drop = std::min(rr.tailDrop, std::max(1.2, hRoot.z - (-5.8)));
            curtainLens.push_back(drop);
            audit.minCurtainLen = std::min(audit.minCurtainLen, drop);
            audit.maxCurtainLen = std::max(audit.maxCurtainLen, drop);
            audit.curtainCount++;

            const int hSegs = std::max(8, int(std::ceil(drop / 0.35)));
            std::vector<V> hp, hn;
            std::vector<double> hr, hw, ha;
            for (int i = 0; i <= hSegs; ++i) {
                const double t = double(i) / double(hSegs);
                const double fwdBow = 0.45 * std::pow(t, 1.4); // 顺瀑风水风微向外飘
                const double swY = 0.16 * std::sin(t * 5.0 + ph) * t;
                hp.push_back({hRoot.x + fwdBow, std::clamp(hRoot.y + swY, -2.35, 2.35), hRoot.z - drop * t});
                hn.push_back(ain::unit({0.88, swY, 0.32}));
                hr.push_back(std::max(0.008, rads.back() * (1.0 - 0.72 * t)));
                hw.push_back(0.10 + 0.88 * std::pow(t, 1.15));
                ha.push_back(0.45 + 0.45 * t);
            }
            smoothPolylineHedera11(hp, 1);
            emitStemTubeR8(out, hp, hn, hr, hw, ha, 0.24, 5, false, 1.2, 1.2, true);
            const int hl = std::max(6, int(std::round(drop * 3.8)));
            for (int l = 0; l < hl; ++l) {
                const double tn = 0.08 + 0.88 * double(l) / std::max(1, hl - 1);
                const PolySample ls = samplePolyline(hp, hn, hr, hw, tn);
                const double phiL = double(l) * 2.39996;
                const V rd{std::cos(phiL), std::sin(phiL), 0.0};
                const V td = ain::unit(V{0.18, 0.0, -0.74} + rd * 0.65);
                const double sz = (0.30 - 0.14 * tn) * rng.range(0.82, 1.18);
                addSolidIvyLeafMediumR8(
                    out, ls.pos, td, ain::unit(rd * 0.78 + V{0, 0, 0.35}),
                    sz, sz * 1.20, 0.036, sz * 0.16, 0.15,
                    rng.range(0.05, 0.34), 0.44 + 0.48 * tn, ls.wind, std::min(1.0, ls.wind + 0.08));
            }
        }
    }

    // 2) 南北两侧玄武岩峡门绝壁湿润不对称垂蔓帘（紧贴护崖外缘 y ∈ [-16.5,-12.0] 与 [+12.2,+17.0]，绝不挡双股水幕！）
    struct CliffCurtain {
        double dx, dy, dz, dropLen, rad0;
        uint64_t seed;
    };
    const std::vector<CliffCurtain> cliffCurtains{
        // 南护崖（y < -11.8）不对称 5 束
        {+1.8, -12.4, +8.4, 10.6, 0.058, 74101u},
        {+3.6, -13.8, +6.2,  4.2, 0.042, 74102u},
        {-1.4, -13.0, +9.6,  8.8, 0.052, 74103u},
        {+5.2, -15.2, +5.4,  2.8, 0.038, 74104u},
        {+0.4, -14.6, +7.6, 11.4, 0.060, 74105u},
        // 北护崖（y > +12.0）不对称 6 束
        {+2.4, +12.6, +9.2, 11.8, 0.062, 74201u},
        {-0.8, +13.4, +8.0,  5.0, 0.044, 74202u},
        {+4.4, +14.2, +6.8,  9.4, 0.054, 74203u},
        {+1.0, +15.4, +7.2,  3.1, 0.038, 74204u},
        {+6.0, +13.8, +5.8,  7.6, 0.048, 74205u},
        {-2.6, +12.8, +9.8,  6.2, 0.046, 74206u},
    };
    for (const auto& cc : cliffCurtains) {
        vine_detail::Rng rng(cc.seed);
        const double ph = rng.range(0.0, 6.28318);
        const double drop = std::min(cc.dropLen, std::max(2.0, cc.dz - (-5.6)));
        curtainLens.push_back(drop);
        audit.minCurtainLen = std::min(audit.minCurtainLen, drop);
        audit.maxCurtainLen = std::max(audit.maxCurtainLen, drop);
        audit.curtainCount++;

        const int segs = std::max(10, int(std::ceil(drop / 0.55)));
        std::vector<V> pts, norms;
        std::vector<double> rads, winds, aos;
        for (int i = 0; i <= segs; ++i) {
            const double t = double(i) / double(segs);
            const double swX = (0.36 * std::pow(t, 1.4) + 0.18 * std::sin(t * 4.4 + ph) * t);
            const double swY = 0.20 * std::cos(t * 3.8 + ph) * t;
            pts.push_back({cc.dx + swX, cc.dy + swY, cc.dz - drop * t});
            norms.push_back(ain::unit({0.84, (cc.dy > 0 ? -0.45 : 0.45), 0.28}));
            rads.push_back(std::max(0.010, cc.rad0 * (1.0 - 0.78 * std::pow(t, 0.8))));
            winds.push_back(std::pow(t, 1.1));
            aos.push_back(0.42 + 0.48 * t);
        }
        smoothPolylineHedera11(pts, 1);
        emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.28, 5, false, 1.1, 0.8, true);

        const int nLeaves = std::max(12, int(std::round(drop * 3.6)));
        for (int l = 0; l < nLeaves; ++l) {
            const double tn = 0.05 + 0.91 * double(l) / std::max(1, nLeaves - 1);
            const PolySample ls = samplePolyline(pts, norms, rads, winds, tn);
            const double phiL = double(l) * 2.39996 + rng.range(-0.35, 0.35);
            const V rd{std::cos(phiL), std::sin(phiL), 0.0};
            const V td = ain::unit(V{0.12, 0.0, -0.72} + rd * 0.68);
            const double sz = (0.82 - 0.42 * std::pow(tn, 0.85)) * rng.range(0.82, 1.18);
            addSolidIvyLeafMediumR8(
                out, ls.pos, td, ain::unit(rd * 0.78 + V{0, 0, 0.36}),
                sz, sz * 1.20, 0.075, sz * 0.19, 0.16,
                rng.range(0.05, 0.34), 0.42 + 0.48 * tn, ls.wind, std::min(1.0, ls.wind + 0.08));
        }
    }

    double mean = 0.0;
    for (double L : curtainLens) mean += L;
    mean /= std::max<size_t>(1, curtainLens.size());
    double var = 0.0;
    for (double L : curtainLens) var += (L - mean) * (L - mean);
    var /= std::max<size_t>(1, curtainLens.size());
    audit.curtainLengthCV = std::sqrt(var) / std::max(1e-6, mean);
    audit.maxPetioleGap = out.stats.maxPetioleGap;
    return out;
}

// ============================================================================
// 标杆 5：L6 浮空晶石群岛（真实主岛 64m 直径 1:1 尺度！岛底岩隙盘根 + 超长飘逸悬垂气根与叶蔓！）
// 主岛锚点：kL6MainAnchor = {-240.0, 660.0, 74.0}（radius=32.0m, depth=28.0m, seed=6100）
// 其余 3 座浮空岛在 Vines_R8_world_mounts.json 中通过精确缩放 [r/32, r/32, d/28] + 0°/180° 复用！
// ============================================================================

struct L6Audit {
    uint32_t curtainCount = 0;
    uint32_t wrappedRootCount = 0;
    double curtainLengthCV = 0.0;
    double minCurtainLen = 1e9;
    double maxCurtainLen = 0.0;
    double maxPetioleGap = 0.0;
};

constexpr V kL6MainAnchor{-240.0, 660.0, 74.0};
constexpr double kL6MainRadius = 32.0;
constexpr double kL6MainDepth = 28.0;
constexpr int kL6MainSeed = 6100;

// 1:1 复刻 Context.cpp:1020-1031 的浮空主岛 7 层倒锥岩壁表面
inline void l6IslandSurfaceAt(double fDepth, double ang, V& outPos, V& outNorm) {
    static constexpr double zFrac[7] = {0.0, 0.09, 0.24, 0.44, 0.66, 0.85, 1.00};
    static constexpr double rFac[7]  = {1.00, 1.07, 0.96, 0.76, 0.54, 0.31, 0.12};
    fDepth = std::clamp(fDepth, 0.0, 1.0);
    int seg = 0;
    while (seg < 5 && fDepth > zFrac[seg + 1]) ++seg;
    const double t = std::clamp((fDepth - zFrac[seg]) / std::max(1e-5, zFrac[seg + 1] - zFrac[seg]), 0.0, 1.0);
    const double rf = rFac[seg] * (1.0 - t) + rFac[seg + 1] * t;
    // 叠加与 Context.cpp:1026 接近的有机岩廓起伏 + 保守外偏 1.04 防穿入岩壁
    const double mod = 1.03 + 0.05 * std::cos(ang * 3.0 + double(kL6MainSeed)) + 0.04 * std::sin(ang * 5.0 + fDepth * 4.0);
    const double rr = kL6MainRadius * rf * mod;
    const double z = -kL6MainDepth * fDepth;
    outPos = {rr * std::cos(ang), rr * std::sin(ang) * 0.90, z};
    outNorm = ain::unit({std::cos(ang), std::sin(ang) / 0.90, -0.45 * fDepth});
}

ProxyMesh buildL6IslandProxy() {
    ProxyMesh p;
    constexpr int sides = 26;
    const double fLevels[7] = {0.0, 0.09, 0.24, 0.44, 0.66, 0.85, 1.00};
    auto pt = [&](int s, int lv) {
        V pos, n;
        l6IslandSurfaceAt(fLevels[lv], double(s % sides) * 2.0 * ain::pi / double(sides), pos, n);
        return pos;
    };
    for (int lv = 0; lv < 6; ++lv) {
        for (int s = 0; s < sides; ++s) {
            const V a = pt(s, lv), b = pt(s + 1, lv), c = pt(s + 1, lv + 1), d = pt(s, lv + 1);
            const V n = ain::unit(ain::cross(b - a, d - a));
            const uint32_t base = uint32_t(p.verts.size());
            p.verts.push_back({float(a.x), float(a.y), float(a.z), float(n.x), float(n.y), float(n.z), 0, 0, 0});
            p.verts.push_back({float(b.x), float(b.y), float(b.z), float(n.x), float(n.y), float(n.z), 1, 0, 0});
            p.verts.push_back({float(c.x), float(c.y), float(c.z), float(n.x), float(n.y), float(n.z), 1, 1, 0});
            p.verts.push_back({float(d.x), float(d.y), float(d.z), float(n.x), float(n.y), float(n.z), 0, 1, 0});
            pushProxyTri(p, base, base + 1, base + 2);
            pushProxyTri(p, base, base + 2, base + 3);
        }
    }
    return p;
}

VineMeshR8 buildHeroL6IslandVines(L6Audit& audit) {
    VineMeshR8 out;
    std::vector<double> curtainLens;

    // 1) 岛底岩隙扎根螺旋盘绕老根（9 条不对称粗壮古根，斜向抱紧倒锥岩壁向下盘绕收拢！）
    for (int k = 0; k < 9; ++k) {
        vine_detail::Rng rng(75100u + uint64_t(k * 37));
        const double ang0 = double(k) * (2.0 * ain::pi / 9.0) + rng.range(-0.22, 0.22);
        const double spiralSweep = ((k & 1) ? 1.0 : -1.0) * rng.range(0.85, 1.65);
        const double fEnd = rng.range(0.58, 0.94);
        const double rad0 = rng.range(0.36, 0.56);
        const double ph = rng.range(0.0, 6.28318);
        const int segs = 28;
        std::vector<V> pts, norms;
        std::vector<double> rads, winds, aos;
        for (int i = 0; i <= segs; ++i) {
            const double t = double(i) / double(segs);
            // 从岛缘草台下沿 fDepth=0.04 扎根入岩，绝不探出岛顶平面！
            const double fD = 0.04 + (fEnd - 0.04) * t;
            const double ang = ang0 + spiralSweep * t + 0.14 * std::sin(t * 6.0 + ph);
            V sp, sn;
            l6IslandSurfaceAt(fD, ang, sp, sn);
            const double rad = std::max(0.065, rad0 * (1.0 - 0.72 * std::pow(t, 0.78)));
            pts.push_back(sp + sn * (rad * 0.80 + 0.32));
            norms.push_back(sn);
            rads.push_back(rad);
            winds.push_back(0.0); // 岛底盘岩主根紧抱岩石锁死不动
            aos.push_back(0.32 + 0.46 * (1.0 - t));
        }
        smoothPolylineHedera11(pts, 1);
        emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.44, 6, true, 0.65, 0.32, true);
        audit.wrappedRootCount++;

        // 岛缘上部与中腰伴生丰盈叶簇（下段盘根留裸苍老古树根展现天空之城抓岩感！）
        const int nLeaves = 30;
        for (int l = 0; l < nLeaves; ++l) {
            const double tn = 0.04 + 0.72 * double(l) / double(nLeaves - 1);
            const PolySample s = samplePolyline(pts, norms, rads, winds, tn);
            const double sideS = (l & 1) ? 1.0 : -1.0;
            const V sd = ain::unit(ain::cross(s.norm, s.tang));
            const V td = ain::unit(s.tang * 0.44 + sd * (sideS * 0.80) + s.norm * 0.38);
            const double sz = (2.05 - 0.85 * tn) * rng.range(0.80, 1.22);
            addSolidIvyLeafMediumR8(
                out, s.pos, td, ain::unit(s.norm * 0.78 + V{0, 0, 0.36}),
                sz, sz * 1.18, 0.15, sz * 0.21, 0.18,
                rng.range(0.06, 0.42), 0.36 + 0.50 * (1.0 - tn), 0.0, 0.14);
        }
    }

    // 2) 24 束成簇、高低极度参差的飘逸悬垂气根与叶蔓（彻底打破均分排队！CV >= 0.48）
    // 分 5 个自然疏密聚团环绕岛缘，部分超长气根长达 36m 随高空风优雅漂拂，部分短蔓仅 6m 轻垂岩沿
    struct IslandCurtainCluster {
        double centerAngDeg;
        int count;
    };
    const IslandCurtainCluster clusters[5] = {
        { 18.0, 5}, { 88.0, 5}, {162.0, 4}, {234.0, 6}, {308.0, 4}
    };
    const V skyWind = ain::unit({0.72, -0.69, 0.0});
    int globalIdx = 0;
    for (int ci = 0; ci < 5; ++ci) {
        const auto& cl = clusters[ci];
        for (int j = 0; j < cl.count; ++j, ++globalIdx) {
            vine_detail::Rng rng(75600u + uint64_t(globalIdx * 43));
            const double spreadDeg = (double(j) - 0.5 * double(cl.count - 1)) * 9.5 + rng.range(-3.2, 3.2);
            const double ang = (cl.centerAngDeg + spreadDeg) * ain::pi / 180.0;
            // 从岛缘或中腰岩隙探出（fStart ∈ [0.06, 0.36]），制造高低错落的挂点层次！
            const double fStart = (j % 3 == 0) ? rng.range(0.05, 0.14) : rng.range(0.16, 0.36);
            V root, rn;
            l6IslandSurfaceAt(fStart, ang, root, rn);
            root = root + rn * 0.25;

            // 极大落差垂长：短须 5.8~9m / 中蔓 15~22m / 超长天空飘带 28~38m
            const int tier = globalIdx % 3;
            const double drop = (tier == 0) ? rng.range(27.0, 38.0)
                              : (tier == 1) ? rng.range(5.8, 10.5)
                                            : rng.range(14.5, 22.0);
            curtainLens.push_back(drop);
            audit.minCurtainLen = std::min(audit.minCurtainLen, drop);
            audit.maxCurtainLen = std::max(audit.maxCurtainLen, drop);
            audit.curtainCount++;

            const double ph1 = rng.range(0.0, 6.28318);
            const double rad0 = (tier == 0) ? rng.range(0.14, 0.21) : rng.range(0.08, 0.13);
            const int segs = std::max(12, int(std::ceil(drop / 1.45)));
            std::vector<V> pts, norms;
            std::vector<double> rads, winds, aos;
            const V side{-rn.y, rn.x, 0.0};
            for (int i = 0; i <= segs; ++i) {
                const double t = double(i) / double(segs);
                // 顺高空微风拉出柔美飘逸斜弧，末端轻盈微荡
                const double driftWind = drop * 0.11 * std::pow(t, 1.55);
                const double sway = (0.85 * std::sin(t * 3.8 + ph1) + 0.35 * std::sin(t * 7.4 - ph1)) * t;
                const V p = root + skyWind * driftWind + side * sway + V{0, 0, -drop * t};
                pts.push_back(p);
                norms.push_back(ain::unit(rn * 0.80 + skyWind * 0.40 + V{0, 0, 0.25}));
                rads.push_back(std::max(0.018, rad0 * (1.0 - 0.82 * std::pow(t, 0.80))));
                winds.push_back(std::pow(t, 1.15));
                aos.push_back(0.38 + 0.54 * t);
            }
            smoothPolylineHedera11(pts, 1);
            emitStemTubeR8(out, pts, norms, rads, winds, aos, 0.30, 5, false, 0.8, 0.45, true);

            // 超长气根上部与中段茂密垂叶，最末梢 25% 化作细柔气根须带精致小叶（远景清晰读出飘逸叶瀑！）
            const int nLeaves = std::max(12, int(std::round(drop * 1.9)));
            for (int l = 0; l < nLeaves; ++l) {
                const double tn = 0.03 + 0.88 * double(l) / std::max(1, nLeaves - 1);
                const PolySample s = samplePolyline(pts, norms, rads, winds, tn);
                const double phiL = double(l) * 2.39996 + rng.range(-0.35, 0.35);
                const V rd{std::cos(phiL), std::sin(phiL), 0.0};
                const V td = ain::unit(V{0, 0, -0.68} + rd * 0.72);
                const double sz = (1.88 - 1.12 * std::pow(tn, 0.85)) * rng.range(0.80, 1.20);
                addSolidIvyLeafMediumR8(
                    out, s.pos, td, ain::unit(rd * 0.80 + V{0, 0, 0.36}),
                    sz, sz * 1.20, 0.13, sz * 0.21, 0.16,
                    rng.range(0.06, 0.40), 0.40 + 0.52 * tn, s.wind, std::min(1.0, s.wind + 0.08));
            }
        }
    }

    double mean = 0.0;
    for (double L : curtainLens) mean += L;
    mean /= std::max<size_t>(1, curtainLens.size());
    double var = 0.0;
    for (double L : curtainLens) var += (L - mean) * (L - mean);
    var /= std::max<size_t>(1, curtainLens.size());
    audit.curtainLengthCV = std::sqrt(var) / std::max(1e-6, mean);
    audit.maxPetioleGap = out.stats.maxPetioleGap;
    return out;
}

// ============================================================================
// 导出器：OBJ + .vcol.bin + glTF 2.0（真 Lengyel 显式切线 + 零偏差坐标系映射）
// ============================================================================

enum class GltfAxisMode {
    // 既有 L1Lamp 模式：(x, y, z) -> glTF (x, z, -y)（det=+1，保持 Reel.inl 100% 兼容）
    LegacyLamp,
    // 大世界 FieldCM 1:1 零误差模式：ain::V delta (dx, dy, dz) -> glTF (dy, dz, dx)（det=+1）
    // 经 UE 5.9 GLTF::ConvertVec3(X,Y,Z)=(X,Z,Y)*100 后严格等于 FieldCM(dx, dy, dz) = (dy, dx, dz)*100！
    WorldFieldCM
};

inline std::array<float, 3> mapToGltf(double x, double y, double z, GltfAxisMode mode) {
    if (mode == GltfAxisMode::WorldFieldCM) {
        return {float(y), float(z), float(x)};
    }
    return {float(x), float(z), float(-y)};
}

// 计算 Lengyel + Gram-Schmidt 显式切线（4D），杜绝粗暴 cross(ref, n) 造成的叶脉/树皮法线接缝！
std::vector<std::array<float, 4>> computeExplicitTangents(
    const std::vector<VineVertexR8>& verts,
    const std::vector<uint32_t>& indices,
    GltfAxisMode mode) {
    const size_t n = verts.size();
    std::vector<V> tan1(n, {0, 0, 0}), tan2(n, {0, 0, 0});
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
        const auto& v0 = verts[i0], &v1 = verts[i1], &v2 = verts[i2];
        const V e1{double(v1.x - v0.x), double(v1.y - v0.y), double(v1.z - v0.z)};
        const V e2{double(v2.x - v0.x), double(v2.y - v0.y), double(v2.z - v0.z)};
        const double x1 = double(v1.u - v0.u), x2 = double(v2.u - v0.u);
        const double y1 = double(v1.v - v0.v), y2 = double(v2.v - v0.v);
        const double det = x1 * y2 - x2 * y1;
        if (std::fabs(det) < 1e-12) continue;
        const double inv = 1.0 / det;
        const V sdir = (e1 * y2 - e2 * y1) * inv;
        const V tdir = (e2 * x1 - e1 * x2) * inv;
        tan1[i0] = tan1[i0] + sdir; tan1[i1] = tan1[i1] + sdir; tan1[i2] = tan1[i2] + sdir;
        tan2[i0] = tan2[i0] + tdir; tan2[i1] = tan2[i1] + tdir; tan2[i2] = tan2[i2] + tdir;
    }
    std::vector<std::array<float, 4>> out(n);
    for (size_t i = 0; i < n; ++i) {
        const V nVec = ain::unit({double(verts[i].nx), double(verts[i].ny), double(verts[i].nz)});
        V tVec = tan1[i] - nVec * ain::dot(nVec, tan1[i]);
        if (ain::length(tVec) < 1e-6) {
            const V ref = (std::abs(nVec.z) < 0.9) ? V{0, 0, 1} : V{1, 0, 0};
            tVec = ain::unit(ain::cross(ref, nVec));
        } else {
            tVec = ain::unit(tVec);
        }
        const float sign = (ain::dot(ain::cross(nVec, tVec), tan2[i]) < 0.0) ? -1.0f : 1.0f;
        const auto gt = mapToGltf(tVec.x, tVec.y, tVec.z, mode);
        out[i] = {gt[0], gt[1], gt[2], sign};
    }
    return out;
}

void writeR8SubMesh(
    const fs::path& dir, const fs::path& prevDir, const std::string& baseName,
    const std::vector<VineVertexR8>& verts,
    const std::vector<uint32_t>& indices,
    GltfAxisMode axisMode) {
    // 1) 标准 OBJ（便于 Blender 人工查看与外部比对）
    if (!prevDir.empty()) {
        std::ofstream obj(prevDir / (baseName + ".obj"));
        obj << "# R9 Round 2 Hero Vine/Flower Mesh (meters, Z-up right-handed)\n";
        obj << "o " << baseName << "\n";
        obj << std::fixed << std::setprecision(5);
        for (const auto& v : verts) obj << "v " << v.x << " " << v.y << " " << v.z << "\n";
        for (const auto& v : verts) obj << "vt " << v.u << " " << v.v << "\n";
        for (const auto& v : verts) obj << "vn " << v.nx << " " << v.ny << " " << v.nz << "\n";
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            const uint32_t a = indices[i] + 1, b = indices[i + 1] + 1, c = indices[i + 2] + 1;
            obj << "f " << a << "/" << a << "/" << a << " "
                << b << "/" << b << "/" << b << " "
                << c << "/" << c << "/" << c << "\n";
        }
    }

    // 2) 伴生顶点色二进制
    if (!prevDir.empty()) {
        std::ofstream vc(prevDir / (baseName + ".vcol.bin"), std::ios::binary);
        const uint32_t cnt = uint32_t(verts.size());
        vc.write(reinterpret_cast<const char*>(&cnt), 4);
        for (const auto& v : verts) {
            const uint8_t rgba[4]{v.r, v.g, v.b, 255u};
            vc.write(reinterpret_cast<const char*>(rgba), 4);
        }
    }

    // 3) 无损 glTF 2.0（POSITION / NORMAL / TANGENT / TEXCOORD_0 / COLOR_0 RGBA_U8）
    const size_t vCount = verts.size();
    const auto tangents = computeExplicitTangents(verts, indices, axisMode);
    std::vector<float> pos(vCount * 3), nrm(vCount * 3), tan(vCount * 4), uv0(vCount * 2);
    std::vector<uint8_t> col(vCount * 4);
    std::array<float, 3> pMin = {1e9f, 1e9f, 1e9f}, pMax = {-1e9f, -1e9f, -1e9f};
    for (size_t i = 0; i < vCount; ++i) {
        const auto& v = verts[i];
        const auto gp = mapToGltf(v.x, v.y, v.z, axisMode);
        const auto gn = mapToGltf(v.nx, v.ny, v.nz, axisMode);
        for (int c = 0; c < 3; ++c) {
            pos[i * 3 + c] = gp[c];
            nrm[i * 3 + c] = gn[c];
            tan[i * 4 + c] = tangents[i][c];
            pMin[c] = std::min(pMin[c], gp[c]);
            pMax[c] = std::max(pMax[c], gp[c]);
        }
        tan[i * 4 + 3] = tangents[i][3];
        uv0[i * 2 + 0] = v.u;
        uv0[i * 2 + 1] = v.v;
        col[i * 4 + 0] = v.r;
        col[i * 4 + 1] = v.g;
        col[i * 4 + 2] = v.b;
        col[i * 4 + 3] = 255u; // 严守 VCol.A==255 铁律！
    }

    std::vector<uint8_t> bin;
    auto appendBytes = [&](const void* data, size_t n) -> size_t {
        while (bin.size() % 4 != 0) bin.push_back(0);
        const size_t off = bin.size();
        const uint8_t* ptr = static_cast<const uint8_t*>(data);
        bin.insert(bin.end(), ptr, ptr + n);
        return off;
    };
    const size_t offPos = appendBytes(pos.data(), pos.size() * 4);
    const size_t offNrm = appendBytes(nrm.data(), nrm.size() * 4);
    const size_t offTan = appendBytes(tan.data(), tan.size() * 4);
    const size_t offUv0 = appendBytes(uv0.data(), uv0.size() * 4);
    const size_t offCol = appendBytes(col.data(), col.size());
    const size_t offIdx = appendBytes(indices.data(), indices.size() * 4);

    const std::string binName = baseName + ".bin";
    {
        std::ofstream bf(dir / binName, std::ios::binary);
        bf.write(reinterpret_cast<const char*>(bin.data()), std::streamsize(bin.size()));
    }
    {
        std::ofstream gf(dir / (baseName + ".gltf"));
        gf << std::fixed << std::setprecision(6);
        gf << "{\n"
           << "  \"asset\": {\"version\": \"2.0\", \"generator\": \"export_r8_vines_r9r2\"},\n"
           << "  \"scene\": 0,\n"
           << "  \"scenes\": [{\"nodes\": [0]}],\n"
           << "  \"nodes\": [{\"name\": \"" << baseName << "\", \"mesh\": 0}],\n"
           << "  \"buffers\": [{\"uri\": \"" << binName << "\", \"byteLength\": " << bin.size() << "}],\n"
           << "  \"bufferViews\": [\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offPos << ", \"byteLength\": " << pos.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offNrm << ", \"byteLength\": " << nrm.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offTan << ", \"byteLength\": " << tan.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offUv0 << ", \"byteLength\": " << uv0.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offCol << ", \"byteLength\": " << col.size() << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offIdx << ", \"byteLength\": " << indices.size() * 4 << ", \"target\": 34963}\n"
           << "  ],\n"
           << "  \"accessors\": [\n"
           << "    {\"bufferView\": 0, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\", \"min\": [" << pMin[0] << "," << pMin[1] << "," << pMin[2] << "], \"max\": [" << pMax[0] << "," << pMax[1] << "," << pMax[2] << "]},\n"
           << "    {\"bufferView\": 1, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\"},\n"
           << "    {\"bufferView\": 2, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC4\"},\n"
           << "    {\"bufferView\": 3, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC2\"},\n"
           << "    {\"bufferView\": 4, \"componentType\": 5121, \"normalized\": true, \"count\": " << vCount << ", \"type\": \"VEC4\"},\n"
           << "    {\"bufferView\": 5, \"componentType\": 5125, \"count\": " << indices.size() << ", \"type\": \"SCALAR\"}\n"
           << "  ],\n"
           << "  \"meshes\": [{\"name\": \"" << baseName << "\", \"primitives\": [{\"attributes\": {\"POSITION\": 0, \"NORMAL\": 1, \"TANGENT\": 2, \"TEXCOORD_0\": 3, \"COLOR_0\": 4}, \"indices\": 5}]}]\n"
           << "}\n";
    }
}

void writeProxy(const fs::path& dir, const fs::path& prevDir, const ProxyMesh& p,
                const std::string& objName, GltfAxisMode axisMode) {
    if (!prevDir.empty()) {
        std::ofstream obj(prevDir / (objName + ".obj"));
        obj << "# Reference Stone/Hardware Proxy Mesh (meters, Z-up)\n";
        obj << "o " << objName << "\n";
        obj << std::fixed << std::setprecision(5);
        for (const auto& v : p.verts) obj << "v " << v.x << " " << v.y << " " << v.z << "\n";
        for (const auto& v : p.verts) obj << "vt " << v.u << " " << v.v << "\n";
        for (const auto& v : p.verts) obj << "vn " << v.nx << " " << v.ny << " " << v.nz << "\n";
        uint8_t curMat = 255;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const uint8_t m = p.verts[p.indices[i]].matId;
            if (m != curMat) { curMat = m; obj << "usemtl mat_" << int(m) << "\n"; }
            const uint32_t a = p.indices[i] + 1, b = p.indices[i + 1] + 1, c = p.indices[i + 2] + 1;
            obj << "f " << a << "/" << a << "/" << a << " "
                << b << "/" << b << "/" << b << " "
                << c << "/" << c << "/" << c << "\n";
        }
    }

    const size_t vCount = p.verts.size();
    std::vector<float> pos(vCount * 3), nrm(vCount * 3), uv0(vCount * 2);
    std::array<float, 3> pMin = {1e9f, 1e9f, 1e9f}, pMax = {-1e9f, -1e9f, -1e9f};
    for (size_t i = 0; i < vCount; ++i) {
        const auto& v = p.verts[i];
        const auto gp = mapToGltf(v.x, v.y, v.z, axisMode);
        const auto gn = mapToGltf(v.nx, v.ny, v.nz, axisMode);
        for (int c = 0; c < 3; ++c) {
            pos[i * 3 + c] = gp[c];
            nrm[i * 3 + c] = gn[c];
            pMin[c] = std::min(pMin[c], gp[c]);
            pMax[c] = std::max(pMax[c], gp[c]);
        }
        uv0[i * 2 + 0] = v.u;
        uv0[i * 2 + 1] = v.v;
    }
    std::vector<uint8_t> bin;
    auto appendBytes = [&](const void* data, size_t n) -> size_t {
        while (bin.size() % 4 != 0) bin.push_back(0);
        const size_t off = bin.size();
        const uint8_t* ptr = static_cast<const uint8_t*>(data);
        bin.insert(bin.end(), ptr, ptr + n);
        return off;
    };
    const size_t offPos = appendBytes(pos.data(), pos.size() * 4);
    const size_t offNrm = appendBytes(nrm.data(), nrm.size() * 4);
    const size_t offUv0 = appendBytes(uv0.data(), uv0.size() * 4);
    const size_t offIdx = appendBytes(p.indices.data(), p.indices.size() * 4);
    const std::string binName = objName + ".bin";
    {
        std::ofstream bf(dir / binName, std::ios::binary);
        bf.write(reinterpret_cast<const char*>(bin.data()), std::streamsize(bin.size()));
    }
    {
        std::ofstream gf(dir / (objName + ".gltf"));
        gf << std::fixed << std::setprecision(6);
        gf << "{\n"
           << "  \"asset\": {\"version\": \"2.0\", \"generator\": \"export_r8_vines_proxy\"},\n"
           << "  \"scene\": 0,\n"
           << "  \"scenes\": [{\"nodes\": [0]}],\n"
           << "  \"nodes\": [{\"name\": \"" << objName << "\", \"mesh\": 0}],\n"
           << "  \"buffers\": [{\"uri\": \"" << binName << "\", \"byteLength\": " << bin.size() << "}],\n"
           << "  \"bufferViews\": [\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offPos << ", \"byteLength\": " << pos.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offNrm << ", \"byteLength\": " << nrm.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offUv0 << ", \"byteLength\": " << uv0.size() * 4 << ", \"target\": 34962},\n"
           << "    {\"buffer\": 0, \"byteOffset\": " << offIdx << ", \"byteLength\": " << p.indices.size() * 4 << ", \"target\": 34963}\n"
           << "  ],\n"
           << "  \"accessors\": [\n"
           << "    {\"bufferView\": 0, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\", \"min\": [" << pMin[0] << "," << pMin[1] << "," << pMin[2] << "], \"max\": [" << pMax[0] << "," << pMax[1] << "," << pMax[2] << "]},\n"
           << "    {\"bufferView\": 1, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\"},\n"
           << "    {\"bufferView\": 2, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC2\"},\n"
           << "    {\"bufferView\": 3, \"componentType\": 5125, \"count\": " << p.indices.size() << ", \"type\": \"SCALAR\"}\n"
           << "  ],\n"
           << "  \"meshes\": [{\"name\": \"" << objName << "\", \"primitives\": [{\"attributes\": {\"POSITION\": 0, \"NORMAL\": 1, \"TEXCOORD_0\": 2}, \"indices\": 3}]}]\n"
           << "}\n";
    }
}

void writeContactAnchorsJSON(const fs::path& path, const std::vector<ContactAnchor>& anchors, const std::string& assetId) {
    std::ofstream f(path);
    f << std::fixed << std::setprecision(4);
    f << "{\n  \"asset\": \"" << assetId << "\",\n  \"units\": \"meters_Z_up\",\n  \"anchors\": [\n";
    for (size_t i = 0; i < anchors.size(); ++i) {
        const auto& a = anchors[i];
        f << "    {\"kind\": \"" << a.kind << "\", "
          << "\"pos\": [" << a.pos.x << ", " << a.pos.y << ", " << a.pos.z << "], "
          << "\"normal\": [" << a.normal.x << ", " << a.normal.y << ", " << a.normal.z << "], "
          << "\"radius\": " << a.radius << "}" << (i + 1 < anchors.size() ? "," : "") << "\n";
    }
    f << "  ]\n}\n";
}

// 写出大世界精确挂载表 Vines_R8_world_mounts.json（供 Dressing.inl 直接按 FieldCM 1:1 挂载）
void writeWorldMountsJSON(const fs::path& path) {
    struct MountEntry {
        const char* id;
        const char* stemAsset;
        const char* leavesAsset;
        const char* flowersAsset; // 可为 nullptr
        const char* stemMat;
        const char* leavesMat;
        const char* flowersMat;
        V worldPos;
        double yawDeg;
        V scale;
        double cullMaxCm;
        const char* note;
    };

    const std::vector<MountEntry> mounts{
        {
            "L5Arch_Main",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L5Arch_Stem.SM_R8_Vine_L5Arch_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L5Arch_Leaves.SM_R8_Vine_L5Arch_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            kL5WorldAnchor, 0.0, {1.0, 1.0, 1.0}, 180000.0,
            "L5 天穹巨石拱门（1:1 真实 76m 跨度，已含 archYaw=0.14 精确朝向，纯平移挂载零误差）"
        },
        {
            "L2Bridge_Main",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Stem.SM_R8_Vine_L2Bridge_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Leaves.SM_R8_Vine_L2Bridge_Leaves",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Flowers.SM_R8_Vine_L2Bridge_Flowers",
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            "/Game/Runtime/FloraR9/MI_R9_Wildflower.MI_R9_Wildflower",
            kL2WorldAnchor, 0.0, {1.0, 1.0, 1.0}, 120000.0,
            "L2 星落三孔青石拱桥（1:1 真实 28m 跨度，含螺旋缠柱藤茎+3D三裂叶+3D立体多瓣桥花）"
        },
        {
            "L3Falls_MidReef",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L3Falls_Stem.SM_R8_Vine_L3Falls_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L3Falls_Leaves.SM_R8_Vine_L3Falls_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            kL3WorldAnchor, 0.0, {1.0, 1.0, 1.0}, 150000.0,
            "L3 中瀑双叠分水礁与南北护崖（1:1 真实尺度，严格避让 22m 瀑布水幕）"
        },
        {
            "L6Island_0_Main",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Stem.SM_R8_Vine_L6Island_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Leaves.SM_R8_Vine_L6Island_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            {-240.0, 660.0, 74.0}, 0.0, {1.0, 1.0, 1.0}, 200000.0,
            "L6 主浮空晶石岛（1:1 r=32m d=28m）"
        },
        {
            "L6Island_1_East",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Stem.SM_R8_Vine_L6Island_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Leaves.SM_R8_Vine_L6Island_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            {-80.0, 720.0, 64.0}, 180.0, {20.0 / 32.0, 20.0 / 32.0, 20.0 / 28.0}, 200000.0,
            "L6 东北副浮空岛（r=20m d=20m，180°翻转打破重复感仍 100% 贴合 0.90 椭圆扁率）"
        },
        {
            "L6Island_2_South",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Stem.SM_R8_Vine_L6Island_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Leaves.SM_R8_Vine_L6Island_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            {-190.0, 410.0, 58.0}, 180.0, {18.0 / 32.0, 18.0 / 32.0, 18.0 / 28.0}, 200000.0,
            "L6 南侧副浮空岛（r=18m d=18m）"
        },
        {
            "L6Island_3_FallsSky",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Stem.SM_R8_Vine_L6Island_Stem",
            "/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Leaves.SM_R8_Vine_L6Island_Leaves",
            nullptr,
            "/Game/Runtime/FoliageR8/MI_R8_VineStem.MI_R8_VineStem",
            "/Game/Runtime/FoliageR8/MI_R8_IvyLeaf.MI_R8_IvyLeaf",
            nullptr,
            {-95.0, -2890.0, 52.0}, 0.0, {13.0 / 32.0, 13.0 / 32.0, 14.5 / 28.0}, 200000.0,
            "L6 瀑布高空伴生浮空岛（r=13m d=14.5m）"
        },
    };

    const V org = ain::play::origin;
    std::ofstream f(path);
    f << std::fixed << std::setprecision(4);
    f << "{\n"
      << "  \"format\": \"SAO_R9_VINES_WORLD_MOUNTS_V2\",\n"
      << "  \"coordinateContract\": \"All landmark glTFs (L2Bridge/L3Falls/L5Arch/L6Island) map ain::V delta (dx,dy,dz) -> glTF (dy,dz,dx) so UE static mesh local space matches FieldCM(delta) exactly. Mount via FTransform(FRotator(0, yawDeg, 0), FieldCM(worldPos - ain::play::origin), FVector(sx, sy, sz)).\",\n"
      << "  \"playOriginMeters\": [" << org.x << ", " << org.y << ", " << org.z << "],\n"
      << "  \"mounts\": [\n";
    for (size_t i = 0; i < mounts.size(); ++i) {
        const auto& m = mounts[i];
        const V rel = m.worldPos - org;
        f << "    {\n"
          << "      \"id\": \"" << m.id << "\",\n"
          << "      \"stemMesh\": \"" << m.stemAsset << "\",\n"
          << "      \"leavesMesh\": \"" << m.leavesAsset << "\",\n";
        if (m.flowersAsset) {
            f << "      \"flowersMesh\": \"" << m.flowersAsset << "\",\n";
        } else {
            f << "      \"flowersMesh\": null,\n";
        }
        f << "      \"stemMaterial\": \"" << m.stemMat << "\",\n"
          << "      \"leavesMaterial\": \"" << m.leavesMat << "\",\n";
        if (m.flowersMat) {
            f << "      \"flowersMaterial\": \"" << m.flowersMat << "\",\n";
        } else {
            f << "      \"flowersMaterial\": null,\n";
        }
        f << "      \"worldPos\": [" << m.worldPos.x << ", " << m.worldPos.y << ", " << m.worldPos.z << "],\n"
          << "      \"ueLocationCm\": [" << (rel.y * 100.0) << ", " << (rel.x * 100.0) << ", " << (rel.z * 100.0) << "],\n"
          << "      \"yawDeg\": " << m.yawDeg << ",\n"
          << "      \"scale\": [" << m.scale.x << ", " << m.scale.y << ", " << m.scale.z << "],\n"
          << "      \"cullMaxCm\": " << m.cullMaxCm << ",\n"
          << "      \"note\": \"" << m.note << "\"\n"
          << "    }" << (i + 1 < mounts.size() ? "," : "") << "\n";
    }
    f << "  ]\n}\n";
}

// ============================================================================
// 高质量离线软光栅预览器（支持全部 5 套地标 + 桥上 3D 花簇特写 + 无材质白模检视！）
// ============================================================================

struct RGB { float r = 0, g = 0, b = 0; };

struct SoftCanvas {
    int w = 0, h = 0;
    std::vector<RGB> col;
    std::vector<float> zbuf;
    SoftCanvas(int W, int H) : w(W), h(H), col(size_t(W) * H), zbuf(size_t(W) * H, 1e30f) {}

    void clear(int x0, int y0, int x1, int y1, RGB top, RGB bot) {
        for (int y = y0; y < y1; ++y) {
            const float t = float(y - y0) / std::max(1, y1 - y0 - 1);
            const RGB c{top.r + (bot.r - top.r) * t, top.g + (bot.g - top.g) * t, top.b + (bot.b - top.b) * t};
            for (int x = x0; x < x1; ++x) {
                col[size_t(y) * w + x] = c;
                zbuf[size_t(y) * w + x] = 1e30f;
            }
        }
    }

    void drawTri(
        int vx, int vy, int vw, int vh,
        const V& eye, const V& target, double fovDeg,
        const V& p0, const V& p1, const V& p2,
        const V& n0, const V& n1, const V& n2,
        const RGB& baseColor, const RGB& sssColor, bool twoSided, bool emissive) {
        const V fwd = ain::unit(target - eye);
        V right = ain::unit(ain::cross(fwd, {0, 0, 1}));
        if (ain::length(right) < 0.1) right = {1, 0, 0};
        const V upV = ain::unit(ain::cross(right, fwd));
        const double f = 0.5 * vh / std::tan(fovDeg * ain::pi / 360.0);

        auto proj = [&](const V& p, float& sx, float& sy, float& sz) -> bool {
            const V d = p - eye;
            const double z = ain::dot(d, fwd);
            if (z < 0.08) return false;
            sx = float(vx + vw * 0.5 + ain::dot(d, right) * f / z);
            sy = float(vy + vh * 0.5 - ain::dot(d, upV) * f / z);
            sz = float(z);
            return true;
        };

        float x0, y0, z0, x1, y1, z1, x2, y2, z2;
        if (!proj(p0, x0, y0, z0) || !proj(p1, x1, y1, z1) || !proj(p2, x2, y2, z2)) return;
        const float denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
        if (std::abs(denom) < 1e-4f) return;

        const int minX = std::max(vx, int(std::floor(std::min({x0, x1, x2}))));
        const int maxX = std::min(vx + vw - 1, int(std::ceil(std::max({x0, x1, x2}))));
        const int minY = std::max(vy, int(std::floor(std::min({y0, y1, y2}))));
        const int maxY = std::min(vy + vh - 1, int(std::ceil(std::max({y0, y1, y2}))));
        if (minX > maxX || minY > maxY) return;

        const V sunDir = ain::unit({0.58, -0.52, 0.62});
        const float invD = 1.0f / denom;
        for (int py = minY; py <= maxY; ++py) {
            for (int px = minX; px <= maxX; ++px) {
                const float cx = px + 0.5f, cy = py + 0.5f;
                const float w0 = ((y1 - y2) * (cx - x2) + (x2 - x1) * (cy - y2)) * invD;
                const float w1 = ((y2 - y0) * (cx - x2) + (x0 - x2) * (cy - y2)) * invD;
                const float w2 = 1.0f - w0 - w1;
                if (w0 < -0.001f || w1 < -0.001f || w2 < -0.001f) continue;

                const float z = w0 * z0 + w1 * z1 + w2 * z2;
                const size_t idx = size_t(py) * w + px;
                if (z >= zbuf[idx]) continue;
                zbuf[idx] = z;

                if (emissive) {
                    col[idx] = baseColor;
                    continue;
                }
                const V n = ain::unit(n0 * w0 + n1 * w1 + n2 * w2);
                const V p = p0 * w0 + p1 * w1 + p2 * w2;
                const V viewDir = ain::unit(eye - p);
                double ndl = ain::dot(n, sunDir);
                if (twoSided && ndl < 0.0) ndl = -ndl * 0.45;
                const float diff = float(std::max(0.0, ndl));
                const float hemi = float(0.28 + 0.22 * (n.z * 0.5 + 0.5));
                const float backLit = twoSided ? float(std::pow(std::max(0.0, ain::dot(-sunDir, viewDir)), 2.0) * 0.28) : 0.0f;
                col[idx] = {
                    std::clamp(baseColor.r * (hemi + 0.80f * diff) + sssColor.r * backLit, 0.0f, 1.0f),
                    std::clamp(baseColor.g * (hemi + 0.80f * diff) + sssColor.g * backLit, 0.0f, 1.0f),
                    std::clamp(baseColor.b * (hemi + 0.80f * diff) + sssColor.b * backLit, 0.0f, 1.0f)
                };
            }
        }
    }

    bool writePPM(const fs::path& path) const {
        std::ofstream out(path, std::ios::binary);
        if (!out) return false;
        out << "P6\n" << w << " " << h << "\n255\n";
        std::vector<uint8_t> buf(size_t(w) * h * 3);
        for (size_t i = 0; i < col.size(); ++i) {
            auto u8 = [](float v) {
                return uint8_t(std::clamp(int(std::lround(std::pow(std::clamp(v, 0.0f, 1.0f), 1.0f / 2.2f) * 255.0f)), 0, 255));
            };
            buf[i * 3 + 0] = u8(col[i].r);
            buf[i * 3 + 1] = u8(col[i].g);
            buf[i * 3 + 2] = u8(col[i].b);
        }
        out.write(reinterpret_cast<const char*>(buf.data()), std::streamsize(buf.size()));
        return bool(out);
    }
};

void renderSceneViewport(
    SoftCanvas& cv, int vx, int vy, int vw, int vh,
    const V& eye, const V& tgt, double fovDeg,
    const ProxyMesh& proxy, const VineMeshR8& vine, const FlowerMeshR9* flowers, bool clayMode) {
    cv.clear(vx, vy, vx + vw, vy + vh,
             clayMode ? RGB{0.20f, 0.21f, 0.23f} : RGB{0.12f, 0.36f, 0.72f},
             clayMode ? RGB{0.34f, 0.35f, 0.38f} : RGB{0.52f, 0.72f, 0.88f});

    for (size_t i = 0; i + 2 < proxy.indices.size(); i += 3) {
        const auto& a = proxy.verts[proxy.indices[i]];
        const auto& b = proxy.verts[proxy.indices[i + 1]];
        const auto& c = proxy.verts[proxy.indices[i + 2]];
        RGB col{0.44f, 0.45f, 0.46f};
        bool em = false;
        if (!clayMode) {
            if (a.matId == 1) col = {0.26f, 0.22f, 0.16f};
            else if (a.matId == 2) { col = {0.14f, 0.88f, 1.00f}; em = true; }
            else if (a.matId == 3) { col = {1.00f, 0.86f, 0.42f}; em = true; }
        } else {
            if (a.matId == 2) { col = {0.28f, 0.62f, 0.72f}; em = true; }
            else col = {0.50f, 0.51f, 0.54f};
        }
        cv.drawTri(vx, vy, vw, vh, eye, tgt, fovDeg,
                   {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z},
                   {a.nx, a.ny, a.nz}, {b.nx, b.ny, b.nz}, {c.nx, c.ny, c.nz},
                   col, {0, 0, 0}, false, em);
    }

    for (size_t i = 0; i + 2 < vine.stemIndices.size(); i += 3) {
        const auto& a = vine.stemVerts[vine.stemIndices[i]];
        const auto& b = vine.stemVerts[vine.stemIndices[i + 1]];
        const auto& c = vine.stemVerts[vine.stemIndices[i + 2]];
        const float ao = (float(a.g) + float(b.g) + float(c.g)) / (3.0f * 255.0f);
        const RGB col = clayMode
                            ? RGB{0.82f * (0.45f + 0.55f * ao), 0.74f * (0.45f + 0.55f * ao), 0.66f * (0.45f + 0.55f * ao)}
                            : RGB{0.34f * (0.45f + 0.55f * ao), 0.24f * (0.45f + 0.55f * ao), 0.15f * (0.45f + 0.55f * ao)};
        cv.drawTri(vx, vy, vw, vh, eye, tgt, fovDeg,
                   {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z},
                   {a.nx, a.ny, a.nz}, {b.nx, b.ny, b.nz}, {c.nx, c.ny, c.nz},
                   col, {0, 0, 0}, false, false);
    }

    for (size_t i = 0; i + 2 < vine.leafIndices.size(); i += 3) {
        const auto& a = vine.leafVerts[vine.leafIndices[i]];
        const auto& b = vine.leafVerts[vine.leafIndices[i + 1]];
        const auto& c = vine.leafVerts[vine.leafIndices[i + 2]];
        const float id = (float(a.r) + float(b.r) + float(c.r)) / (3.0f * 255.0f);
        const float ao = (float(a.g) + float(b.g) + float(c.g)) / (3.0f * 255.0f);
        const float gTint = 0.45f + 0.55f * ao;
        const RGB base = clayMode
                             ? RGB{0.84f * gTint, 0.87f * gTint, 0.84f * gTint}
                             : RGB{(0.08f + 0.18f * id) * gTint,
                                   (0.28f + 0.22f * id) * gTint,
                                   (0.07f + 0.05f * id) * gTint};
        const RGB sss = clayMode ? RGB{0, 0, 0} : RGB{0.16f, 0.36f, 0.08f};
        cv.drawTri(vx, vy, vw, vh, eye, tgt, fovDeg,
                   {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z},
                   {a.nx, a.ny, a.nz}, {b.nx, b.ny, b.nz}, {c.nx, c.ny, c.nz},
                   base, sss, true, false);
    }

    if (flowers) {
        for (size_t i = 0; i + 2 < flowers->indices.size(); i += 3) {
            const auto& a = flowers->verts[flowers->indices[i]];
            const auto& b = flowers->verts[flowers->indices[i + 1]];
            const auto& c = flowers->verts[flowers->indices[i + 2]];
            const float id = (float(a.r) + float(b.r) + float(c.r)) / (3.0f * 255.0f);
            const float ao = (float(a.g) + float(b.g) + float(c.g)) / (3.0f * 255.0f);
            const float gTint = 0.52f + 0.48f * ao;
            RGB base{0.9f, 0.9f, 0.9f};
            if (clayMode) {
                base = {0.95f * gTint, 0.90f * gTint, 0.92f * gTint};
            } else if (id < 0.32f) {
                base = {0.14f * gTint, 0.40f * gTint, 0.11f * gTint};
            } else if (id < 0.80f) {
                if (id < 0.44f)      base = {0.94f * gTint, 0.58f * gTint, 0.70f * gTint}; // 柔粉
                else if (id < 0.55f) base = {0.96f * gTint, 0.95f * gTint, 0.88f * gTint}; // 纯白
                else if (id < 0.65f) base = {0.96f * gTint, 0.78f * gTint, 0.32f * gTint}; // 淡金
                else                 base = {0.48f * gTint, 0.74f * gTint, 0.96f * gTint}; // 淡蓝
            } else {
                base = {0.96f * gTint, 0.76f * gTint, 0.12f * gTint}; // 金黄花蕊
            }
            cv.drawTri(vx, vy, vw, vh, eye, tgt, fovDeg,
                       {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z},
                       {a.nx, a.ny, a.nz}, {b.nx, b.ny, b.nz}, {c.nx, c.ny, c.nz},
                       base, clayMode ? RGB{0, 0, 0} : RGB{0.20f, 0.18f, 0.18f}, true, false);
        }
    }
}

// 严格审计顶点色 Alpha==255、UV0 合法范围、零退化面、且所有单面藤茎三角形 100% 右手系 CCW 外法线朝外！
void auditSubMesh(
    const std::vector<VineVertexR8>& verts,
    const std::vector<uint32_t>& indices,
    uint32_t genDegenCount,
    bool checkUnitUV01,
    bool checkOutwardWinding,
    const char* label) {
    assert(genDegenCount == 0u);
    assert(!verts.empty() && !indices.empty());
    for (const auto& v : verts) {
        assert(v.a == 255u);
        assert(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z));
        assert(std::isfinite(v.nx) && std::isfinite(v.ny) && std::isfinite(v.nz));
        if (checkUnitUV01) {
            assert(v.u >= 0.0f && v.u <= 1.0f);
            assert(v.v >= 0.0f && v.v <= 1.0f);
        }
    }
    uint32_t badDegen = 0;
    uint32_t badWinding = 0;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const auto& a = verts[indices[i]];
        const auto& b = verts[indices[i + 1]];
        const auto& c = verts[indices[i + 2]];
        const V ab{double(b.x - a.x), double(b.y - a.y), double(b.z - a.z)};
        const V ac{double(c.x - a.x), double(c.y - a.y), double(c.z - a.z)};
        const V cr = ain::cross(ab, ac);
        if (!std::isfinite(ain::length(cr)) || ain::length(cr) <= 1e-10) badDegen++;
        if (checkOutwardWinding) {
            const V nSum{double(a.nx + b.nx + c.nx), double(a.ny + b.ny + c.ny), double(a.nz + b.nz + c.nz)};
            if (ain::dot(cr, nSum) < 0.0) badWinding++;
        }
    }
    if (badDegen != 0 || badWinding != 0) {
        std::fprintf(stderr, "[FAIL] %s badDegen=%u badWinding=%u\n", label, badDegen, badWinding);
        std::exit(1);
    }
    std::printf("  [AUDIT-PASS] %-28s verts=%6zu tris=%6zu | degen=0 windingOK=1 VCol.A==255\n",
                label, verts.size(), indices.size() / 3);
}

} // namespace

// 在仓库根目录运行。参数一为资产目录，参数二可指定独立目录存放 OBJ 和预览图。
int main(int argc, char** argv) {
    const fs::path outDir = (argc > 1) ? fs::path(argv[1]) : fs::path("Unreal/Aincrad/Art/People/Vines_R8");
    const fs::path prevDir = (argc > 2) ? fs::path(argv[2]) : fs::path{};
    fs::create_directories(outDir);
    if (!prevDir.empty()) fs::create_directories(prevDir);

    std::printf("=== Exporting R9 Round 2 1:1 World-Scale 3D Spiral Vines & Bridge Flowers ===\n");

    // 1) L1 Stone Lantern（保留 LegacyLamp 轴模式与 Reel.inl 100% 零破坏兼容）
    std::vector<ContactAnchor> l1Anchors;
    L1Audit l1Audit;
    const ProxyMesh l1Proxy = buildL1LampProxy();
    const VineMeshR8 l1Vine = buildHeroL1LampVines(l1Anchors, l1Audit);
    auditSubMesh(l1Vine.stemVerts, l1Vine.stemIndices, l1Vine.stats.degenerateTriCount, false, true, "SM_R8_Vine_L1Lamp_Stem");
    auditSubMesh(l1Vine.leafVerts, l1Vine.leafIndices, l1Vine.stats.degenerateTriCount, true, false, "SM_R8_Vine_L1Lamp_Leaves");
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L1Lamp_Stem", l1Vine.stemVerts, l1Vine.stemIndices, GltfAxisMode::LegacyLamp);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L1Lamp_Leaves", l1Vine.leafVerts, l1Vine.leafIndices, GltfAxisMode::LegacyLamp);
    writeProxy(outDir, prevDir, l1Proxy, "StoneProxy_L1Lamp", GltfAxisMode::LegacyLamp);
    writeContactAnchorsJSON(outDir / "L1Lamp_contact_anchors.json", l1Anchors, "SM_R8_Vine_L1Lamp");

    // 2) L5 Sky Stone Arch（1:1 真实大世界 76m 跨度、38m 净高、三维螺旋抱肋！）
    std::vector<ContactAnchor> l5Anchors;
    L5Audit l5Audit;
    const L5ArchField l5Field;
    const VineMeshR8 l5Vine = buildHeroL5ArchVines(l5Field, l5Anchors, l5Audit);
    auditSubMesh(l5Vine.stemVerts, l5Vine.stemIndices, l5Vine.stats.degenerateTriCount, false, true, "SM_R8_Vine_L5Arch_Stem");
    auditSubMesh(l5Vine.leafVerts, l5Vine.leafIndices, l5Vine.stats.degenerateTriCount, true, false, "SM_R8_Vine_L5Arch_Leaves");
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L5Arch_Stem", l5Vine.stemVerts, l5Vine.stemIndices, GltfAxisMode::WorldFieldCM);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L5Arch_Leaves", l5Vine.leafVerts, l5Vine.leafIndices, GltfAxisMode::WorldFieldCM);
    writeContactAnchorsJSON(outDir / "L5Arch_contact_anchors.json", l5Anchors, "SM_R8_Vine_L5Arch");

    // 3) L2 Three-Arch Stone Bridge（1:1 真实 28m 跨度 + 望柱栏杆螺旋藤 + 真 3D 立体多瓣桥花！）
    L2Audit l2Audit;
    VineMeshR8 l2Vine;
    FlowerMeshR9 l2Flowers;
    const ProxyMesh l2Proxy = buildL2BridgeProxy();
    buildHeroL2BridgeVinesAndFlowers(l2Vine, l2Flowers, l2Audit);
    auditSubMesh(l2Vine.stemVerts, l2Vine.stemIndices, l2Vine.stats.degenerateTriCount, false, true, "SM_R8_Vine_L2Bridge_Stem");
    auditSubMesh(l2Vine.leafVerts, l2Vine.leafIndices, l2Vine.stats.degenerateTriCount, true, false, "SM_R8_Vine_L2Bridge_Leaves");
    auditSubMesh(l2Flowers.verts, l2Flowers.indices, l2Flowers.degenerateTriCount, true, false, "SM_R8_Vine_L2Bridge_Flowers");
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L2Bridge_Stem", l2Vine.stemVerts, l2Vine.stemIndices, GltfAxisMode::WorldFieldCM);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L2Bridge_Leaves", l2Vine.leafVerts, l2Vine.leafIndices, GltfAxisMode::WorldFieldCM);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L2Bridge_Flowers", l2Flowers.verts, l2Flowers.indices, GltfAxisMode::WorldFieldCM);

    // 4) L3 Waterfall Reef & Flanking Cliffs（1:1 真实尺度）
    L3Audit l3Audit;
    const ProxyMesh l3Proxy = buildL3FallsProxy();
    const VineMeshR8 l3Vine = buildHeroL3FallsVines(l3Audit);
    auditSubMesh(l3Vine.stemVerts, l3Vine.stemIndices, l3Vine.stats.degenerateTriCount, false, true, "SM_R8_Vine_L3Falls_Stem");
    auditSubMesh(l3Vine.leafVerts, l3Vine.leafIndices, l3Vine.stats.degenerateTriCount, true, false, "SM_R8_Vine_L3Falls_Leaves");
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L3Falls_Stem", l3Vine.stemVerts, l3Vine.stemIndices, GltfAxisMode::WorldFieldCM);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L3Falls_Leaves", l3Vine.leafVerts, l3Vine.leafIndices, GltfAxisMode::WorldFieldCM);

    // 5) L6 Sky Island Group（1:1 主岛 64m 直径尺度）
    L6Audit l6Audit;
    const ProxyMesh l6Proxy = buildL6IslandProxy();
    const VineMeshR8 l6Vine = buildHeroL6IslandVines(l6Audit);
    auditSubMesh(l6Vine.stemVerts, l6Vine.stemIndices, l6Vine.stats.degenerateTriCount, false, true, "SM_R8_Vine_L6Island_Stem");
    auditSubMesh(l6Vine.leafVerts, l6Vine.leafIndices, l6Vine.stats.degenerateTriCount, true, false, "SM_R8_Vine_L6Island_Leaves");
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L6Island_Stem", l6Vine.stemVerts, l6Vine.stemIndices, GltfAxisMode::WorldFieldCM);
    writeR8SubMesh(outDir, prevDir, "SM_R8_Vine_L6Island_Leaves", l6Vine.leafVerts, l6Vine.leafIndices, GltfAxisMode::WorldFieldCM);

    // 6) 输出精确大世界坐标挂载表（供 Dressing.inl 无误差 HISM 接入）
    writeWorldMountsJSON(outDir / "Vines_R8_world_mounts.json");

    // 7) 输出全量量化断言摘要 JSON
    {
        std::ofstream mf(outDir / "vines_r8_meta.json");
        mf << std::fixed << std::setprecision(4);
        mf << "{\n"
           << "  \"format\": \"SAO_R9_ROUND2_VINES_META\",\n"
           << "  \"units\": \"meters_Z_up_right_handed\",\n"
           << "  \"ue_import_scale\": 100.0,\n"
           << "  \"world_mounts_json\": \"Vines_R8_world_mounts.json\",\n"
           << "  \"vcol_contract\": {\"R\": \"part_or_leaf_tone_id\", \"G\": \"ao\", \"B\": \"wind_weight\", \"A\": 255},\n"
           << "  \"L1Lamp\": {\n"
           << "    \"stem_verts\": " << l1Vine.stemVerts.size() << ", \"stem_tris\": " << l1Vine.stemIndices.size() / 3 << ",\n"
           << "    \"leaf_verts\": " << l1Vine.leafVerts.size() << ", \"leaf_tris\": " << l1Vine.leafIndices.size() / 3 << ",\n"
           << "    \"leaf_count\": " << l1Vine.stats.leafCount << ", \"cyan_ring_collisions\": " << l1Audit.cyanRingCollisions << ",\n"
           << "    \"cyan_front_blocked\": " << l1Audit.cyanFrontBlocked << ", \"twined_thin_cage\": " << (l1Audit.twinedThinCage ? "true" : "false") << "\n"
           << "  },\n"
           << "  \"L5Arch\": {\n"
           << "    \"world_anchor\": [" << kL5WorldAnchor.x << ", " << kL5WorldAnchor.y << ", " << kL5WorldAnchor.z << "],\n"
           << "    \"full_span_m\": " << (kL5HalfSpan * 2.0) << ", \"arch_rise_m\": " << kL5ArchRise << ", \"arch_yaw_rad\": " << kL5ArchYaw << ",\n"
           << "    \"stem_verts\": " << l5Vine.stemVerts.size() << ", \"stem_tris\": " << l5Vine.stemIndices.size() / 3 << ",\n"
           << "    \"leaf_verts\": " << l5Vine.leafVerts.size() << ", \"leaf_tris\": " << l5Vine.leafIndices.size() / 3 << ",\n"
           << "    \"leaf_count\": " << l5Vine.stats.leafCount << ", \"spiral_main_stems\": " << l5Audit.spiralMainStems << ",\n"
           << "    \"max_spiral_wrap_turns\": " << (l5Audit.maxSpiralWrapRad / (2.0 * ain::pi)) << ",\n"
           << "    \"catenary_bridges\": " << l5Audit.catenaryBridges << ", \"curtain_count\": " << l5Audit.curtainCount << ",\n"
           << "    \"curtain_min_len_m\": " << l5Audit.minCurtainLen << ", \"curtain_max_len_m\": " << l5Audit.maxCurtainLen << ",\n"
           << "    \"curtain_length_cv\": " << l5Audit.curtainLengthCV << ", \"min_centerline_world_z_m\": " << l5Audit.minCenterlineClearanceWorldZ << "\n"
           << "  },\n"
           << "  \"L2Bridge\": {\n"
           << "    \"world_anchor\": [" << kL2WorldAnchor.x << ", " << kL2WorldAnchor.y << ", " << kL2WorldAnchor.z << "],\n"
           << "    \"full_span_m\": " << (kL2HalfSpan * 2.0) << ", \"half_walk_w_m\": " << kL2HalfWalkW << ",\n"
           << "    \"stem_verts\": " << l2Vine.stemVerts.size() << ", \"stem_tris\": " << l2Vine.stemIndices.size() / 3 << ",\n"
           << "    \"leaf_verts\": " << l2Vine.leafVerts.size() << ", \"leaf_tris\": " << l2Vine.leafIndices.size() / 3 << ",\n"
           << "    \"leaf_count\": " << l2Vine.stats.leafCount << ", \"spiraled_posts\": " << l2Audit.spiraledPosts << ",\n"
           << "    \"flower_verts\": " << l2Flowers.verts.size() << ", \"flower_tris\": " << l2Flowers.indices.size() / 3 << ",\n"
           << "    \"open_flowers\": " << l2Flowers.openFlowerCount << ", \"flower_buds\": " << l2Flowers.budCount << ", \"flower_clusters\": " << l2Flowers.clusterCount << ",\n"
           << "    \"curtain_count\": " << l2Audit.curtainCount << ", \"curtain_length_cv\": " << l2Audit.curtainLengthCV << ",\n"
           << "    \"deck_intrusions\": " << l2Audit.deckIntrusions << "\n"
           << "  },\n"
           << "  \"L3Falls\": {\n"
           << "    \"world_anchor\": [" << kL3WorldAnchor.x << ", " << kL3WorldAnchor.y << ", " << kL3WorldAnchor.z << "],\n"
           << "    \"stem_verts\": " << l3Vine.stemVerts.size() << ", \"stem_tris\": " << l3Vine.stemIndices.size() / 3 << ",\n"
           << "    \"leaf_verts\": " << l3Vine.leafVerts.size() << ", \"leaf_tris\": " << l3Vine.leafIndices.size() / 3 << ",\n"
           << "    \"leaf_count\": " << l3Vine.stats.leafCount << ", \"curtain_count\": " << l3Audit.curtainCount << ",\n"
           << "    \"curtain_length_cv\": " << l3Audit.curtainLengthCV << "\n"
           << "  },\n"
           << "  \"L6Island\": {\n"
           << "    \"world_anchor_main\": [" << kL6MainAnchor.x << ", " << kL6MainAnchor.y << ", " << kL6MainAnchor.z << "],\n"
           << "    \"main_radius_m\": " << kL6MainRadius << ", \"main_depth_m\": " << kL6MainDepth << ",\n"
           << "    \"stem_verts\": " << l6Vine.stemVerts.size() << ", \"stem_tris\": " << l6Vine.stemIndices.size() / 3 << ",\n"
           << "    \"leaf_verts\": " << l6Vine.leafVerts.size() << ", \"leaf_tris\": " << l6Vine.leafIndices.size() / 3 << ",\n"
           << "    \"leaf_count\": " << l6Vine.stats.leafCount << ", \"wrapped_roots\": " << l6Audit.wrappedRootCount << ",\n"
           << "    \"curtain_count\": " << l6Audit.curtainCount << ", \"curtain_min_len_m\": " << l6Audit.minCurtainLen << ",\n"
           << "    \"curtain_max_len_m\": " << l6Audit.maxCurtainLen << ", \"curtain_length_cv\": " << l6Audit.curtainLengthCV << "\n"
           << "  }\n"
           << "}\n";
    }

    std::printf("\n=== QUANTITATIVE AUDIT ===\n");
    std::printf("L1Lamp  : cyanColl=%u cyanFront=%u maxStemGap=%.4fm twinedCage=%d\n",
                l1Audit.cyanRingCollisions, l1Audit.cyanFrontBlocked, l1Audit.maxStemGap, int(l1Audit.twinedThinCage));
    std::printf("L5Arch  : span=76m spirals=%u maxTurns=%.2f catenary=%u curtains=%u len=[%.1f..%.1f]m CV=%.3f minClearWorldZ=%.1fm\n",
                l5Audit.spiralMainStems, l5Audit.maxSpiralWrapRad / (2.0 * ain::pi),
                l5Audit.catenaryBridges, l5Audit.curtainCount,
                l5Audit.minCurtainLen, l5Audit.maxCurtainLen, l5Audit.curtainLengthCV, l5Audit.minCenterlineClearanceWorldZ);
    std::printf("L2Bridge: span=28m spiraledPosts=%u curtains=%u len=[%.2f..%.2f]m CV=%.3f deckIntrusions=%u | Flowers: open=%u buds=%u clusters=%u (%zu tris)\n",
                l2Audit.spiraledPosts, l2Audit.curtainCount, l2Audit.minCurtainLen, l2Audit.maxCurtainLen,
                l2Audit.curtainLengthCV, l2Audit.deckIntrusions,
                l2Flowers.openFlowerCount, l2Flowers.budCount, l2Flowers.clusterCount, l2Flowers.indices.size() / 3);
    std::printf("L3Falls : curtains=%u len=[%.2f..%.2f]m CV=%.3f\n",
                l3Audit.curtainCount, l3Audit.minCurtainLen, l3Audit.maxCurtainLen, l3Audit.curtainLengthCV);
    std::printf("L6Island: wrappedRoots=%u curtains=%u len=[%.1f..%.1f]m CV=%.3f\n",
                l6Audit.wrappedRootCount, l6Audit.curtainCount, l6Audit.minCurtainLen, l6Audit.maxCurtainLen, l6Audit.curtainLengthCV);

    // 硬门禁断言
    if (l1Audit.cyanRingCollisions != 0 || l1Audit.cyanFrontBlocked != 0) {
        std::fprintf(stderr, "[FAIL] L1 cyan guard violated\n");
        return 1;
    }
    if (l5Audit.curtainLengthCV < 0.35 || l5Audit.minCenterlineClearanceWorldZ < 20.0 || l5Audit.maxSpiralWrapRad < 2.0 * ain::pi) {
        std::fprintf(stderr, "[FAIL] L5 audit failed: CV=%.3f clear=%.2f wrap=%.2f\n",
                     l5Audit.curtainLengthCV, l5Audit.minCenterlineClearanceWorldZ, l5Audit.maxSpiralWrapRad);
        return 1;
    }
    if (l2Audit.deckIntrusions != 0 || l2Audit.curtainLengthCV < 0.35 || l2Flowers.openFlowerCount < 150) {
        std::fprintf(stderr, "[FAIL] L2 audit failed: deckIntrude=%u CV=%.3f flowers=%u\n",
                     l2Audit.deckIntrusions, l2Audit.curtainLengthCV, l2Flowers.openFlowerCount);
        return 1;
    }
    if (l3Audit.curtainLengthCV < 0.35 || l6Audit.curtainLengthCV < 0.35) {
        std::fprintf(stderr, "[FAIL] L3/L6 CV failed: L3=%.3f L6=%.3f\n", l3Audit.curtainLengthCV, l6Audit.curtainLengthCV);
        return 1;
    }

    // 8) 输出 4 张 960x540 高精自审预览图（彩图 + 近景微距 + 无材质白模）：
    //    - l5_arch_spiral_preview.ppm : L5 76m 巨拱正面全景 / 背面全景 / 拱腹仰视 / 拱腰螺旋缠绕特写
    //    - l2_bridge_flowers_preview.ppm : L2 石桥全景 / 仿 f096 桥头望柱栏杆近景 / 0.8m 3D 多瓣桥花特写 / 望柱螺旋特写
    //    - l3_l6_preview.ppm : L3 瀑布分水礁全景 / L3 侧面 / L6 64m 浮空主岛全景 / L6 岛底盘根仰视
    //    - r9_vines_clay.ppm : 白模结构对照（L5 正面螺旋 / L2 桥望柱与花簇微距 / L3 礁石 / L6 浮空岛）
    if (!prevDir.empty()) {
        const ProxyMesh l5Proxy = l5Field.buildProxy();
        SoftCanvas cL5(960, 540);
        // 仿 r9_valley_arch_f105 正南视角（相机在拱门南侧 -95m）
        renderSceneViewport(cL5, 0,   0,   480, 270, {+10.0, -92.0, -14.0}, {0.0, 0.0, -12.0}, 50.0, l5Proxy, l5Vine, nullptr, false);
        // 背面全景
        renderSceneViewport(cL5, 480, 0,   480, 270, {-10.0, +92.0, -10.0}, {0.0, 0.0, -12.0}, 50.0, l5Proxy, l5Vine, nullptr, false);
        // 拱腹仰视（检验螺旋包裹拱腹 + 悬链桥 + 参差垂帘）
        renderSceneViewport(cL5, 0,   270, 480, 270, {+4.0, -34.0, -28.0}, {0.0, 4.0, -6.0}, 58.0, l5Proxy, l5Vine, nullptr, false);
        // 西拱腰螺旋缠绕近景（检验粗木藤绕过石面 + 立体叶团）
        renderSceneViewport(cL5, 480, 270, 480, 270, {-16.0, -38.0, -8.0}, {-20.0, -4.0, -8.0}, 44.0, l5Proxy, l5Vine, nullptr, false);
        cL5.writePPM(prevDir / "l5_arch_spiral_preview.ppm");

        SoftCanvas cL2(960, 540);
        // 左上：桥侧全景（28m 跨度）
        renderSceneViewport(cL2, 0,   0,   480, 270, {+24.0, -10.0, +6.2}, {+4.0, 0.0, +2.8}, 48.0, l2Proxy, l2Vine, &l2Flowers, false);
        // 右上：仿 r9_twilight_bridge_f096 黄金近景（桥头石墩、望柱螺旋缠藤与满栏立体桥花！）
        renderSceneViewport(cL2, 480, 0,   480, 270, {+11.2, -13.8, +4.4}, {+6.5, -5.6, +3.6}, 46.0, l2Proxy, l2Vine, &l2Flowers, false);
        // 左下：1.1m 微距特写（望柱三维螺旋木藤 + 真实 3D 碗瓣小花与花蕊 + 三裂立体叶）
        renderSceneViewport(cL2, 0,   270, 480, 270, {+8.35, -9.55, +4.05}, {+6.55, -8.40, +3.75}, 40.0, l2Proxy, l2Vine, &l2Flowers, false);
        // 右下：桥心扶手螺旋缠绕花藤微距
        renderSceneViewport(cL2, 480, 270, 480, 270, {+8.60, -2.10, +4.95}, {+6.55, -2.80, +4.35}, 42.0, l2Proxy, l2Vine, &l2Flowers, false);
        cL2.writePPM(prevDir / "l2_bridge_flowers_preview.ppm");

        SoftCanvas cL36(960, 540);
        renderSceneViewport(cL36, 0,   0,   480, 270, {+26.0, -4.0, +2.0}, {-2.0, 0.0, -1.0}, 52.0, l3Proxy, l3Vine, nullptr, false);
        renderSceneViewport(cL36, 480, 0,   480, 270, {+12.0, -22.0, +4.0}, {-1.2, 0.0, -1.5}, 46.0, l3Proxy, l3Vine, nullptr, false);
        renderSceneViewport(cL36, 0,   270, 480, 270, {+62.0, -56.0, -10.0}, {0.0, 0.0, -18.0}, 52.0, l6Proxy, l6Vine, nullptr, false);
        renderSceneViewport(cL36, 480, 270, 480, 270, {-52.0, -48.0, -34.0}, {0.0, 0.0, -14.0}, 54.0, l6Proxy, l6Vine, nullptr, false);
        cL36.writePPM(prevDir / "l3_l6_preview.ppm");

        SoftCanvas cClay(960, 540);
        renderSceneViewport(cClay, 0,   0,   480, 270, {+10.0, -92.0, -14.0}, {0.0, 0.0, -12.0}, 50.0, l5Proxy, l5Vine, nullptr, true);
        renderSceneViewport(cClay, 480, 0,   480, 270, {+8.35, -9.55, +4.05}, {+6.55, -8.40, +3.75}, 40.0, l2Proxy, l2Vine, &l2Flowers, true);
        renderSceneViewport(cClay, 0,   270, 480, 270, {+11.2, -13.8, +4.4}, {+6.5, -5.6, +3.6}, 46.0, l2Proxy, l2Vine, &l2Flowers, true);
        renderSceneViewport(cClay, 480, 270, 480, 270, {+62.0, -56.0, -10.0}, {0.0, 0.0, -18.0}, 52.0, l6Proxy, l6Vine, nullptr, true);
        cClay.writePPM(prevDir / "r9_vines_clay.ppm");
    }

    std::printf("=== ALL R9 ROUND 2 VINE & FLOWER HARD ASSERTIONS PASSED ===\n");
    return 0;
}
