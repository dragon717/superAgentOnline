#include "Space.h"
#include "Climate.h"
#include "../Play/Plants.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ain {
namespace {

using namespace ain::land;
using namespace ain::plants;

// 确定性二维空间哈希（保证 Mac/VisionOS 离线烘焙字节级一致，绝不依赖平台 rand()）
inline uint32_t hashU32(int32_t x, int32_t y, uint32_t salt) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline double hash01(int32_t x, int32_t y, uint32_t salt) {
    return double(hashU32(x, y, salt) & 0xFFFFFFu) / double(0x1000000u);
}

// 低频二维平滑值噪声，用于塑造自然林窗、四色梦幻花海带与奇幻树种斑块
inline double smoothNoise(double x, double y, double freq, uint32_t salt) {
    const double fx = x * freq, fy = y * freq;
    const int32_t ix = int32_t(std::floor(fx)), iy = int32_t(std::floor(fy));
    const double tx = fx - ix, ty = fy - iy;
    const double u = tx * tx * (3.0 - 2.0 * tx);
    const double v = ty * ty * (3.0 - 2.0 * ty);
    const double a = hash01(ix, iy, salt);
    const double b = hash01(ix + 1, iy, salt);
    const double c = hash01(ix, iy + 1, salt);
    const double d = hash01(ix + 1, iy + 1, salt);
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v;
}

struct FloraItem {
    V pos;
    double height;
    double yaw;
    int32_t species;
    uint32_t meta;
};

// 按空间流畅色带分配四色梦幻花海色相（0=薰衣草紫, 1=樱粉波斯菊, 2=金盏黄, 3=星辰蓝），
// 让花海呈现印象派/吉卜力般的成片丝带织锦，而非杂乱噪点。
inline uint32_t flowerBandHue(double x, double y, double jitter) {
    const double band = smoothNoise(x, y, 0.018, 7001u) * 0.72
                      + smoothNoise(x + 41.0, y - 27.0, 0.042, 7009u) * 0.28;
    const double v = std::clamp(band + (jitter - 0.5) * 0.08, 0.0, 0.999);
    if (v < 0.27) return 0u; // 薰衣草紫
    if (v < 0.54) return 1u; // 樱粉
    if (v < 0.77) return 2u; // 金盏黄
    return 3u;               // 星辰蓝
}

inline uint32_t computeHue(const Habitat& h, int32_t species, double x, double y, double jitter) {
    if (species == Wildflower) return flowerBandHue(x, y, jitter);
    if (species == SakuraTree || species == GoldenTree ||
        species == GinkgoTree || species == MapleTree) {
        return uint32_t(std::clamp(int(std::floor(jitter * 4.0)), 0, 3));
    }
    if (species == WetlandReed || species == WaterLily) {
        return uint32_t(std::clamp(int(std::floor(jitter * 4.0)), 0, 3));
    }
    if (species == GlowFlora) {
        // 0..2 为幽蓝/翡翠/暖金荧光蕈，8..10 为发光水晶草
        const uint32_t palette = uint32_t(std::clamp(int(std::floor(jitter * 3.0)), 0, 2));
        const bool crystal = smoothNoise(x, y, 0.06, 7711u) > 0.62;
        return crystal ? (8u + palette) : palette;
    }
    if (species == Conifer) {
        if (h.moisture01 < 0.42 && h.altitude01 < 0.65) {
            return uint32_t(8 + int(jitter * 3.0));
        }
        return uint32_t(12 + int(std::clamp((h.altitude01 * 0.7 + jitter * 0.3) * 3.99, 0.0, 3.99)));
    }
    if (species == UnderstoryShrub && jitter > 0.78) {
        // 林缘约 22% 灌丛缀有樱粉/淡金花簇，提升梦幻层次
        return uint32_t(12 + int((jitter - 0.78) * 16.0)) & 15u;
    }
    if (h.moisture01 > 0.60) return uint32_t(std::clamp(int(jitter * 3.99), 0, 3));
    if (h.moisture01 < 0.38 || (h.sunlight01 > 0.72 && h.altitude01 > 0.45)) {
        return uint32_t(8 + std::clamp(int(jitter * 3.99), 0, 3));
    }
    return uint32_t(4 + std::clamp(int(jitter * 3.99), 0, 3));
}

inline uint32_t computeWindExposure(const Habitat& h, bool understory) {
    if (understory) return uint32_t(h.altitude01 > 0.55 ? 2 : 1);
    const double raw = 3.0 + h.altitude01 * 2.8 + (h.lakeDist < 40.0 ? 1.0 : 0.0) + h.slope * 1.2;
    return uint32_t(std::clamp(int(std::lround(raw)), 2, 7));
}

// 严格守住测试保护红线（主城、北塔广场、木栈桥、外环护栏），杜绝任何穿模与越界
inline bool isForbiddenZone(double x, double y, double extraMargin) {
    if (std::hypot(x, y) > 4810.0 - extraMargin) return true;
    if (y < -4460.0 + extraMargin || y > 4570.0 - extraMargin) return true;
    if (std::abs(x) < 355.0 + extraMargin && y > 4165.0 - extraMargin) return true;
    if (std::abs(x) < 735.0 + extraMargin && y > 4415.0 - extraMargin) return true;
    if (std::abs(y + 2510.0) < 5.0 + extraMargin && x > 234.0 - extraMargin && x < 376.0 + extraMargin) return true;
    return false;
}

// 按单一 Part 写入合法轻量占位三角形与 PlantRange（RegionsTool 烘焙自动跳过，同时 100% 通过 Spatial.cpp 检验）
void emitFloraPart(World& w, const char* name, const std::vector<FloraItem>& items) {
    w.begin(name, 1);
    auto& part = w.parts.back();
    part.tris.reserve(items.size());
    part.plants.reserve(items.size());
    for (const auto& item : items) {
        const size_t first = part.tris.size();
        const double r = std::clamp(item.height * 0.08, 0.06, 0.65);
        const V u{std::cos(item.yaw) * r, std::sin(item.yaw) * r, 0.0};
        const V tip{0.0, 0.0, std::max(0.12, item.height * 0.45)};
        const double tone = (item.species == ForestRock) ? 0.72
                          : (item.species == Wildflower || item.species == GlowFlora) ? 0.62 : 0.44;
        w.tri(item.pos - u, item.pos + u, item.pos + tip, tone);
        if (part.tris.size() > first) {
            part.plant(first, item.pos, item.height, item.yaw, item.species, item.meta);
        }
    }
    if (part.tris.empty()) {
        V base{axis(-3300.0) + 18.0, -3300.0, field(axis(-3300.0) + 18.0, -3300.0)};
        w.tri(base, base + V{0.2, 0.0, 0.0}, base + V{0.0, 0.0, 0.2}, 0.45);
    }
}

} // namespace

void buildFlora(World& w) {
    std::vector<FloraItem> canopy;
    std::vector<FloraItem> understory;
    std::vector<FloraItem> wetland;
    std::vector<FloraItem> meadow;
    std::vector<FloraItem> dreamSpecial;
    canopy.reserve(28000);
    understory.reserve(46000);
    wetland.reserve(28000);
    meadow.reserve(240000);
    dreamSpecial.reserve(22000);

    // 预取所有 L1/L2 符文水晶灯柱与 3 段瀑布真值表，保证乔木远离灯柱/水幕且峡谷红枫冷杉精准咬合
    const std::vector<V> lanterns = dreamLanternAnchors();
    const auto& wfStages = dreamWaterfallStages();
    // 保护新英雄观景草坪 (265,-2700) 半径 14m 内开阔无高大乔木（留 0.5m 安全余量），
    // 让 R8/R9 英雄红枫、银杏、绕背藤灯与跨湖平视镜头彻底告别随机树遮挡！
    auto inHeroLawnNoTree = [](double x, double y) {
        return std::hypot(x - 265.0, y + 2700.0) < 14.5;
    };
    // 紧贴母石/溪石脚下生成环抱草丛与微光菌（拒绝孤石裸插在平滑草皮上！）
    auto spawnRockSkirt = [&](double rx, double ry, double rockH, int32_t seedX, int32_t seedY, uint32_t salt, bool allowGlow) {
        const int skirtN = (rockH > 0.55) ? 3 : 2;
        for (int s = 0; s < skirtN; ++s) {
            const double ang = hash01(seedX + s * 17, seedY, salt + 1u) * 2.0 * pi;
            const double dist = std::clamp(rockH * 0.72, 0.24, 0.85) + 0.35 * hash01(seedX, seedY + s * 19, salt + 2u);
            const double gx = rx + std::cos(ang) * dist;
            const double gy = ry + std::sin(ang) * dist;
            if (isForbiddenZone(gx, gy, 0.5)) continue;
            const Habitat gh = sampleHabitat(gx, gy);
            if (gh.lakeDist < 0.15 || gh.riverDist < 0.25 || gh.buildingClear < 1.0) continue;
            if (gh.road.dist < gh.road.halfWidth + 0.45 || gh.slopeDeg > 36.0) continue;
            const double tuftH = 0.26 + 0.30 * hash01(seedX + s, seedY - s, salt + 3u);
            meadow.push_back({{gx, gy, gh.height - 0.025}, tuftH, ang + 1.1, MeadowGrass,
                              packMeta(gh.groundRGB, computeHue(gh, MeadowGrass, gx, gy, hash01(seedX, seedY + s, salt + 4u)),
                                       computeWindExposure(gh, true), true)});
            if (allowGlow && s == 0 && gh.moisture01 > 0.46 && hash01(seedX + 5, seedY, salt + 5u) < 0.45) {
                dreamSpecial.push_back({{gx + 0.14 * std::cos(ang + 1.4), gy + 0.14 * std::sin(ang + 1.4), gh.height - 0.02},
                                        0.24 + 0.24 * hash01(seedX, seedY + 7, salt + 6u), ang, GlowFlora,
                                        packMeta(gh.groundRGB, computeHue(gh, GlowFlora, gx, gy, hash01(seedX, seedY, salt + 7u)), 1u, true)});
            }
        }
    };
    auto nearLantern = [&](double x, double y, double minDist) {
        for (const V& lp : lanterns) {
            if (std::abs(y - lp.y) > minDist + 1.0) continue;
            if (std::hypot(x - lp.x, y - lp.y) < minDist) return true;
        }
        return false;
    };
    auto minDistToWaterfall = [&](double x, double y) {
        double best = 1e9;
        for (const auto& st : wfStages) {
            const V mid = (st.topCenter + st.botCenter) * 0.5;
            best = std::min(best, std::hypot(x - mid.x, y - mid.y));
        }
        return best;
    };

    // ------------------------------------------------------------------
    // 1. 全岛林冠乔木母树（苍翠古树 / 高山松柏 / 樱粉花瀑树 / 鎏金圣树）+ 同心圆生态聚团衍生
    //    严守河道（riverDist >= 3.8m）、湖岸、青石古道、拱桥与 (265,-2700) 英雄草坪零穿模！
    // ------------------------------------------------------------------
    auto trySpawnTree = [&](double x, double y, int32_t gx, int32_t gy, uint32_t salt, bool doRecurse) {
        if (isForbiddenZone(x, y, 4.0)) return;
        if (inHeroLawnNoTree(x, y)) return; // 守护 (265,-2700) 半径 14m 英雄草坪开阔无高树
        if (nearLantern(x, y, 3.4)) return;
        const Habitat h = sampleHabitat(x, y);
        if (h.lakeDist < 15.0) return;
        if (h.riverDist < 3.8) return; // 严禁乔木长入星落溪流与翡翠碧潭
        if (h.buildingClear < 3.6) return;
        if (h.road.dist < h.road.halfWidth + h.road.shoulderW + 2.4) return;
        if (h.slopeDeg > 27.5) return;
        // 保护东岸木栈桥观湖视廊与上/中瀑正前方的震撼跌水视线走廊
        if (x > axis(y) + 6.0 && x < 430.0 && y > -2548.0 && y < -2468.0) return;
        if (x > -68.0 && x < 24.0 && y > -2882.0 && y < -2838.0) return;
        if (x > -136.0 && x < -95.0 && y > -2896.0 && y < -2856.0) return;
        // 保护 3 段瀑布水幕落点与分水礁不被巨树捅穿
        for (const auto& st : wfStages) {
            const V mid = (st.topCenter + st.botCenter) * 0.5;
            if (std::hypot(x - mid.x, y - mid.y) < st.halfWidth + 5.0) return;
        }

        const double groveNoise = smoothNoise(x, y, 0.0085, 101u);
        const double ecotone = (smoothNoise(x, y, 0.0042, 211u) - 0.5) * 0.20;
        const double fantasyPatch = smoothNoise(x, y, 0.0065, 317u);
        const double r0 = hash01(gx, gy, salt + 1u);
        const double r1 = hash01(gx, gy, salt + 2u);
        const double r2 = hash01(gx, gy, salt + 3u);

        // R9v2 打破 L5 拱门山谷（y∈[140, 980]）冷杉等距单调插秧：
        // 仅在高频林团斑块（valleyCluster > 0.49）内密集簇生混交林，斑块外彻底留白给阳光花草坡！
        if (y > 140.0 && y < 980.0) {
            const double valleyCluster = smoothNoise(x, y, 0.022, 3311u) * 0.72
                                       + smoothNoise(x + 37.0, y - 29.0, 0.048, 3317u) * 0.28;
            if (valleyCluster < 0.49) return;
        }

        const double densityThreshold = 0.16 + 0.18 * (1.0 - h.moisture01) + (h.altitude01 > 0.76 ? 0.22 : 0.0);
        if (groveNoise < densityThreshold && r0 > 0.14) return;

        const bool preferBroadleaf =
            (h.temperature01 + ecotone > 0.46) &&
            (h.moisture01 + ecotone > 0.40) &&
            (h.altitude01 < 0.66);
        int32_t species = preferBroadleaf ? Broadleaf : Conifer;
        if (preferBroadleaf && h.moisture01 < 0.50 && r1 < 0.16) species = Conifer;
        if (!preferBroadleaf && h.temperature01 > 0.48 && h.moisture01 > 0.44 && r1 < 0.24) species = Broadleaf;

        // 重磅彩林布局：在峡谷、古道山谷、湖湾与中部奇观山坡有机混植银杏、红枫、樱花与鎏金圣树；
        // L3 三段瀑布峡谷带突出绯红/橙红枫叶林 + 高山冷杉强烈冷暖撞色，湖湾沿线突出纯金银杏倒影林，
        // L5 拱门山谷（y∈[140, 980]）打破单一薄荷冷杉海，穿插成片红枫、银杏、樱花与阔叶聚团！
        const bool waterfallCanyon = (minDistToWaterfall(x, y) < 88.0) || (x < 95.0 && y > -3080.0 && y < -2640.0);
        const bool lakeRimZone = (h.lakeDist >= 15.0 && h.lakeDist < 120.0);
        const bool l5ValleyZone = (y > 140.0 && y < 980.0);
        const bool scenicValley = (y > -3480.0 && y < -2440.0) || l5ValleyZone;
        if (waterfallCanyon) {
            if (fantasyPatch > 0.44 && r1 < 0.68) species = MapleTree;
            else if (h.slopeDeg > 16.0 || h.altitude01 > 0.34) species = Conifer;
            else if (r1 < 0.40) species = GinkgoTree;
            else if (r1 < 0.62) species = SakuraTree;
        } else if (l5ValleyZone) {
            // L5 拱门峡谷混交生态：阳坡与谷底成团红枫/金银杏/阔叶/樱花与高海拔深森冷杉交错
            if (h.altitude01 < 0.56 && fantasyPatch < 0.36 && r1 < 0.62) species = MapleTree;
            else if (h.altitude01 < 0.54 && fantasyPatch > 0.64 && r1 < 0.54) species = GinkgoTree;
            else if (h.altitude01 < 0.48 && r1 < 0.36) species = Broadleaf;
            else if (h.altitude01 < 0.44 && r0 < 0.24) species = SakuraTree;
            else species = Conifer;
        } else if (lakeRimZone) {
            if (fantasyPatch < 0.44 && r1 < 0.62) species = GinkgoTree;
            else if (fantasyPatch > 0.62 && r1 < 0.55) species = SakuraTree;
            else if (r1 < 0.35) species = MapleTree;
        } else if (species == Broadleaf) {
            if (scenicValley) {
                if (fantasyPatch > 0.66 && r1 < 0.58) species = SakuraTree;
                else if (fantasyPatch < 0.32 && r1 < 0.58) species = MapleTree;
                else if (fantasyPatch >= 0.32 && fantasyPatch < 0.52 && r1 < 0.52) species = GinkgoTree;
                else if (r1 < 0.16) species = (r0 > 0.66 ? GinkgoTree : (r0 > 0.33 ? MapleTree : GoldenTree));
            } else if (fantasyPatch > 0.72 && r1 < 0.40) {
                species = SakuraTree;
            } else if (fantasyPatch < 0.24 && r1 < 0.42) {
                species = MapleTree;
            } else if (fantasyPatch >= 0.24 && fantasyPatch < 0.38 && r1 < 0.34) {
                species = GinkgoTree;
            } else if (r0 < 0.08) {
                species = GoldenTree;
            }
        } else if (species == Conifer && h.altitude01 < 0.62 && fantasyPatch < 0.30 && r1 < 0.34) {
            // 在高山冷杉林中穿插成片红枫，拉满强烈冷暖撞色层次
            species = MapleTree;
        }

        const double alpineShrink = 1.0 - 0.34 * std::clamp((h.altitude01 - 0.58) / 0.42, 0.0, 1.0);
        const double fertBoost = 0.88 + 0.28 * h.moisture01;
        const double baseH = (species == Conifer) ? (10.8 + 11.8 * r2)
                           : (species == GinkgoTree) ? (10.2 + 9.6 * r2)
                           : (species == MapleTree) ? (8.6 + 8.0 * r2)
                           : (9.4 + 9.2 * r2);
        const double treeH = std::clamp(baseH * alpineShrink * fertBoost, 6.2, 23.5);
        const double yaw = hash01(gx, gy, salt + 4u) * 2.0 * pi;
        const uint32_t hue = computeHue(h, species, x, y, hash01(gx, gy, salt + 5u));
        const uint32_t windExp = computeWindExposure(h, false);
        const uint32_t meta = packMeta(h.groundRGB, hue, windExp, false);

        canopy.push_back({{x, y, h.height - 0.30}, treeH, yaw, species, meta});

        if (!doRecurse) return;

        const double crownR = std::clamp(treeH * 0.24, 2.2, 5.2);
        const bool richZone = (h.road.dist < 185.0) || (h.lakeDist < 175.0) || (h.riverDist < 105.0);

        // =====================================================================
        // R9 同心圆林下生态聚团（以母树为圆心，拒绝均匀随机撒芝麻！）：
        //   内圈 [0.22..0.56 crownR]：深荫蕨草 + 抱树根荧光伞菌簇 + 伴生苔藓林石组；
        //   中圈 [0.52..0.92 crownR]：偏心成群耐阴/开花灌丛；
        //   外圈 [0.92..1.55 crownR]：树冠滴水线外围阳光成簇野花团（每簇 3~4 朵）+ 嫩绿草丛！
        // =====================================================================

        // (a) 中圈偏心灌丛聚群（集中长在母树某一侧而非均匀绕圈，视觉节奏更自然）
        const double shrubSector = yaw + (hash01(gx + 5, gy, salt + 10u) - 0.5) * 2.4;
        const int shrubCount = richZone ? (1 + int(hash01(gx, gy, salt + 11u) * 2.5)) : (r0 > 0.46 ? 1 : 0);
        for (int k = 0; k < shrubCount; ++k) {
            const double ang = shrubSector + (k - 0.5 * (shrubCount - 1)) * 0.72 + (hash01(gx + k * 13, gy, salt + 12u) - 0.5) * 0.45;
            const double rad = crownR * (0.50 + 0.44 * hash01(gx, gy + k * 17, salt + 13u));
            const double sx = x + std::cos(ang) * rad;
            const double sy = y + std::sin(ang) * rad;
            if (isForbiddenZone(sx, sy, 1.5)) continue;
            if (std::hypot(sx - 265.0, sy + 2700.0) < 7.5) continue; // 留给英雄红枫 360 环绕净空
            const Habitat sh = sampleHabitat(sx, sy);
            if (sh.lakeDist < 0.9 || sh.riverDist < 1.2 || sh.buildingClear < 1.8) continue;
            if (sh.road.dist < sh.road.halfWidth + sh.road.shoulderW + 0.85) continue;
            if (sh.slopeDeg > 33.0) continue;
            const double shH = (1.05 + 1.35 * hash01(gx + k, gy - k, salt + 14u)) * (0.76 + 0.30 * sh.moisture01);
            const uint32_t sHue = computeHue(sh, UnderstoryShrub, sx, sy, hash01(gx + k, gy, salt + 15u));
            const uint32_t sMeta = packMeta(sh.groundRGB, sHue, computeWindExposure(sh, true), true);
            understory.push_back({{sx, sy, sh.height - 0.14}, shH, ang + 0.8, UnderstoryShrub, sMeta});
        }

        // (b) 内圈母树伴生苔藓石簇（主石 + 1~2 伴生小石 + 环石草菌聚团）
        if (richZone && hash01(gx, gy, salt + 20u) < 0.36) {
            const double ang = yaw + 1.1 + hash01(gx + 7, gy, salt + 22u) * 1.4;
            const double rad = crownR * (0.34 + 0.42 * hash01(gx, gy + 11, salt + 23u));
            const double rx = x + std::cos(ang) * rad;
            const double ry = y + std::sin(ang) * rad;
            if (!isForbiddenZone(rx, ry, 1.0)) {
                const Habitat rh = sampleHabitat(rx, ry);
                if (rh.lakeDist > 0.5 && rh.riverDist > 0.8 && rh.buildingClear > 1.5 &&
                    rh.road.dist > rh.road.halfWidth + rh.road.shoulderW + 0.55) {
                    const double rockH = 0.28 + 0.54 * std::pow(hash01(gx + 3, gy, salt + 24u), 1.35);
                    understory.push_back({{rx, ry, rh.height - 0.14}, rockH, ang * 1.7, ForestRock,
                                          packMeta(rh.groundRGB, 12u, 0u, true)});
                    spawnRockSkirt(rx, ry, rockH, gx, gy, salt + 26u, true);
                    // 伴生小石块贴靠主石脚
                    if (hash01(gx + 9, gy, salt + 28u) < 0.65) {
                        const double subAng = ang + 1.6 + hash01(gx, gy + 9, salt + 29u) * 1.2;
                        const double sx = rx + std::cos(subAng) * (0.48 + rockH * 0.72);
                        const double sy = ry + std::sin(subAng) * (0.48 + rockH * 0.72);
                        const Habitat srh = sampleHabitat(sx, sy);
                        if (!isForbiddenZone(sx, sy, 0.8) && srh.lakeDist > 0.4 && srh.riverDist > 0.6 &&
                            srh.buildingClear > 1.3 && srh.road.dist > srh.road.halfWidth + srh.road.shoulderW + 0.55) {
                            understory.push_back({{sx, sy, srh.height - 0.11}, rockH * 0.54, subAng, ForestRock,
                                                  packMeta(srh.groundRGB, 12u, 0u, true)});
                        }
                    }
                }
            }
        }

        if (!richZone) return;

        // (c) 内圈深荫树脚：浓密紧凑蕨草簇（R9v2 加密至 6 簇彻底掩盖林下露泥！）+ 2~3 株抱树根微光荧光伞菌小群！
        const int innerGrass = (h.road.dist < 95.0 || h.lakeDist < 130.0 || h.riverDist < 75.0) ? 6 : 3;
        for (int k = 0; k < innerGrass; ++k) {
            const double ang = yaw + k * 1.05 + hash01(gx + k * 19, gy, salt + 31u) * 0.65;
            const double rad = crownR * (0.20 + 0.42 * hash01(gx, gy + k * 23, salt + 32u));
            const double fx = x + std::cos(ang) * rad;
            const double fy = y + std::sin(ang) * rad;
            if (isForbiddenZone(fx, fy, 0.8)) continue;
            const Habitat fh = sampleHabitat(fx, fy);
            if (fh.lakeDist < 0.4 || fh.riverDist < 0.5 || fh.buildingClear < 1.2) continue;
            if (fh.road.dist < fh.road.halfWidth + 0.55 || fh.slopeDeg > 33.5) continue;
            const double gh = 0.32 + 0.36 * hash01(gx + k, gy + k, salt + 33u);
            const uint32_t gHue = computeHue(fh, MeadowGrass, fx, fy, hash01(gx, gy + k, salt + 34u));
            meadow.push_back({{fx, fy, fh.height - 0.03}, gh, ang * 2.3, MeadowGrass,
                              packMeta(fh.groundRGB, gHue, 1u, true)});
        }
        // 抱树根荧光伞菌同心聚团（每次成簇 2~3 株紧邻依偎树脚，告别孤零单菌！）
        if (h.moisture01 > 0.42 && hash01(gx, gy, salt + 39u) > 0.50) {
            const double clAng = yaw + 2.2 + hash01(gx + 13, gy, salt + 40u) * 2.4;
            const double clRad = crownR * (0.24 + 0.24 * hash01(gx, gy + 13, salt + 41u));
            const double cx = x + std::cos(clAng) * clRad;
            const double cy = y + std::sin(clAng) * clRad;
            const uint32_t glHue = computeHue(h, GlowFlora, cx, cy, hash01(gx, gy, salt + 42u));
            const int gCount = 2 + int(hash01(gx + 3, gy - 3, salt + 43u) * 1.9);
            for (int g = 0; g < gCount; ++g) {
                const double subA = clAng + g * 2.1 + hash01(gx + g, gy, salt + 44u) * 0.8;
                const double subR = (g == 0) ? 0.0 : (0.26 + 0.42 * hash01(gx, gy + g, salt + 45u));
                const double px = cx + std::cos(subA) * subR;
                const double py = cy + std::sin(subA) * subR;
                if (isForbiddenZone(px, py, 0.7)) continue;
                const Habitat gh = sampleHabitat(px, py);
                if (gh.lakeDist < 0.4 || gh.riverDist < 0.5 || gh.buildingClear < 1.2) continue;
                if (gh.road.dist < gh.road.halfWidth + 0.65 || gh.slopeDeg > 33.5) continue;
                const double glH = (g == 0 ? 0.34 : 0.22) + 0.26 * hash01(gx + g * 7, gy, salt + 46u);
                dreamSpecial.push_back({{px, py, gh.height - 0.02}, glH, subA, GlowFlora,
                                        packMeta(gh.groundRGB, glHue, 1u, true)});
            }
        }

        // (d) 外圈树冠滴水线阳光带：成簇同色系野花团（每簇 3 朵紧拥）+ 阳光嫩绿草丛！
        const int dripClusters = (h.road.dist < 90.0 || h.lakeDist < 120.0 || h.riverDist < 70.0) ? 2 : 1;
        for (int dc = 0; dc < dripClusters; ++dc) {
            if (hash01(gx + dc * 17, gy, salt + 50u) < 0.30) continue;
            const double dAng = yaw + dc * 2.85 + hash01(gx, gy + dc * 11, salt + 51u) * 1.6;
            const double dRad = crownR * (0.94 + 0.56 * hash01(gx + dc, gy, salt + 52u));
            const double cx = x + std::cos(dAng) * dRad;
            const double cy = y + std::sin(dAng) * dRad;
            if (isForbiddenZone(cx, cy, 0.8)) continue;
            const Habitat ch = sampleHabitat(cx, cy);
            if (ch.lakeDist < 0.45 || ch.riverDist < 0.60 || ch.buildingClear < 1.2) continue;
            if (ch.road.dist < ch.road.halfWidth + 0.55 || ch.slopeDeg > 31.0) continue;
            const uint32_t flHue = flowerBandHue(cx, cy, hash01(gx + dc, gy, salt + 53u));
            const int flN = 2 + int(hash01(gx, gy + dc * 7, salt + 54u) * 2.2); // 每滴水线花簇 2~4 朵
            for (int f = 0; f < flN; ++f) {
                const double fa = dAng + f * 1.75 + hash01(gx + f * 5, gy, salt + 55u) * 0.7;
                const double fr = (f == 0) ? 0.0 : (0.30 + 0.62 * hash01(gx, gy + f * 9, salt + 56u));
                const double px = cx + std::cos(fa) * fr;
                const double py = cy + std::sin(fa) * fr;
                const Habitat fh = (f == 0) ? ch : sampleHabitat(px, py);
                if (fh.lakeDist < 0.4 || fh.riverDist < 0.55 || fh.buildingClear < 1.2) continue;
                if (fh.road.dist < fh.road.halfWidth + 0.50 || fh.slopeDeg > 31.5) continue;
                const double flH = 0.30 + 0.30 * hash01(gx + f, gy - f, salt + 57u);
                meadow.push_back({{px, py, fh.height - 0.02}, flH, fa, Wildflower,
                                  packMeta(fh.groundRGB, flHue, computeWindExposure(fh, false), false)});
                if (f < 2) {
                    const double gx2 = px + 0.28 * std::cos(fa + 1.2);
                    const double gy2 = py + 0.28 * std::sin(fa + 1.2);
                    const Habitat gh2 = sampleHabitat(gx2, gy2);
                    if (gh2.road.dist >= gh2.road.halfWidth + 0.50 && gh2.riverDist >= 0.50 && gh2.lakeDist >= 0.40) {
                        meadow.push_back({{gx2, gy2, gh2.height - 0.025}, 0.38 + 0.36 * hash01(gx + f, gy, salt + 58u),
                                          fa + 0.9, MeadowGrass,
                                          packMeta(gh2.groundRGB, computeHue(gh2, MeadowGrass, gx2, gy2, hash01(gx, gy + f, salt + 59u)),
                                                   computeWindExposure(gh2, false), false)});
                    }
                }
            }
        }
    };

    // 1A. 道路与山谷主视野廊道林木（步长加密至 18.5m，让谷地与山坡更加丰茂）
    {
        constexpr double step = 18.5;
        for (int32_t gy = -238; gy <= 240; ++gy) {
            const double cy = gy * step;
            const double roadX = axis(cy);
            for (int32_t gx = -24; gx <= 24; ++gx) {
                const double jx = (hash01(gx, gy, 1001u) - 0.5) * step * 0.78;
                const double jy = (hash01(gx, gy, 1002u) - 0.5) * step * 0.78;
                const double x = roadX + gx * step + jx;
                const double y = cy + jy;
                const bool nearFocus = (std::abs(gx) <= 9) ||
                                       (y > -3460.0 && y < -2420.0) ||
                                       (y > 180.0 && y < 920.0);
                trySpawnTree(x, y, gx, gy, 1100u, nearFocus);
            }
        }
    }

    // 1B. 全岛极远郊宏观林海（步长 76m；避开环湖视域交由下方 1D 密集成片聚团林海覆绿，彻底消灭 76m 孤立图钉树！）
    {
        constexpr double step = 76.0;
        for (int32_t gy = -60; gy <= 60; ++gy) {
            for (int32_t gx = -62; gx <= 62; ++gx) {
                const double x = gx * step + (hash01(gx, gy, 2001u) - 0.5) * step * 0.80;
                const double y = gy * step + (hash01(gx, gy, 2002u) - 0.5) * step * 0.80;
                if (std::abs(x - axis(y)) < 455.0) continue;
                // 环湖远山视域（y∈[-3400,-1200], x∈[150,2600]）交由 1D 聚团森林覆绿，严禁稀疏单棵图钉点！
                if (x > 150.0 && x < 2600.0 && y > -3400.0 && y < -1200.0) continue;
                trySpawnTree(x, y, gx, gy, 2100u, false);
            }
        }
    }

    // 1C. 湖湾南/西林缘、瀑布溪谷与 L5 拱门山谷重点加密
    {
        auto fillRichForest = [&](double yMin, double yMax, double dxMin, double dxMax, double step, uint32_t salt, double keepProb) {
            const int32_t ny = int32_t((yMax - yMin) / step);
            const int32_t nx = int32_t((dxMax - dxMin) / step);
            for (int32_t iy = 0; iy <= ny; ++iy) {
                const double cy = yMin + iy * step;
                const double rx = axis(cy);
                for (int32_t ix = 0; ix <= nx; ++ix) {
                    const double x = rx + dxMin + ix * step + (hash01(ix, iy, salt) - 0.5) * step * 0.72;
                    const double y = cy + (hash01(ix, iy, salt + 1u) - 0.5) * step * 0.72;
                    if (hash01(ix, iy, salt + 2u) > keepProb) continue;
                    trySpawnTree(x, y, ix, iy, salt + 10u, true);
                }
            }
        };
        fillRichForest(-2960.0, -2480.0, -290.0, 240.0, 13.5, 3100u, 0.50);
        fillRichForest(-3460.0, -2960.0, -180.0, 180.0, 14.5, 3200u, 0.50);
        // L5/L6 山谷悬崖台地聚团彩林（配合 trySpawnTree 的 valleyCluster 门控，簇内更浓密、簇外留阳光花海！）
        fillRichForest(200.0, 920.0, -340.0, 280.0, 13.5, 3300u, 0.68);
    }

    // 1D. R9v2 环湖远山成片茂密林海带（覆盖 bird_to_eye 湖东/湖对岸全部远山视域）：
    //     彻底消灭 r9_bird_to_eye_f024/f120 湖对岸暗坡上“光土坡粘迷你孤树”，
    //     步长收紧至 19m + 大片连贯森林聚团（cluster >= 0.41）打造蔚为壮观的环湖层林与向阳花坡交替！
    {
        constexpr double step = 19.0;
        const int32_t ny = int32_t(( -1250.0 - (-3380.0) ) / step);
        const int32_t nx = int32_t(( 2560.0 - 220.0 ) / step);
        for (int32_t iy = 0; iy <= ny; ++iy) {
            const double cy = -3380.0 + iy * step;
            for (int32_t ix = 0; ix <= nx; ++ix) {
                const double x = 220.0 + ix * step + (hash01(ix, iy, 3601u) - 0.5) * step * 0.78;
                const double y = cy + (hash01(ix, iy, 3602u) - 0.5) * step * 0.78;
                if (std::abs(x - axis(y)) < 250.0) continue; // 近主路区已由 1A/1C 覆满
                if (lakeShape(x, y) < 1.035) continue;
                const double cluster = smoothNoise(x, y, 0.0075, 3605u) * 0.70
                                     + smoothNoise(x - 53.0, y + 41.0, 0.018, 3609u) * 0.30;
                if (cluster < 0.41) continue; // 丰茂成片林海团块，斑块外让给明亮花海草坡！
                trySpawnTree(x, y, ix, iy, 3620u, false);
            }
        }
    }

    // ------------------------------------------------------------------
    // 2. L1 樱/银杏/红枫林冠青石古道拱廊 & L2 星落青石拱桥守护树
    //    对称错落于青石古道两侧（offset 9.9..12.3m >= 7.8m 安全退让，配合抬高樱花底枝杜绝擦镜），
    //    树冠优雅弯向路心在 10~18m 高空相拥成三色彩林穹顶，严守路面/灯柱/拱桥/溪流零穿模！
    // ------------------------------------------------------------------
    {
        int idx = 0;
        for (double y = -3425.0; y <= -2650.0; y += 13.8, ++idx) {
            // 严避 L2 星落青石拱桥跨河段（y ∈ [-2842, -2798]）
            if (y > -2842.0 && y < -2798.0) continue;
            for (int side : {-1, 1}) {
                const double jitterY = (hash01(idx, side + 3, 8101u) - 0.5) * 4.0;
                const double py = y + jitterY;
                const double off = 9.9 + hash01(idx, side + 7, 8102u) * 2.4;
                const double px = axis(py) + side * off;
                if (isForbiddenZone(px, py, 3.0) || inHeroLawnNoTree(px, py) || nearLantern(px, py, 3.3)) continue;
                const Habitat h = sampleHabitat(px, py);
                if (h.riverDist < 4.5 || h.lakeDist < 12.0 || h.buildingClear < 2.6) continue;
                if (h.road.dist < h.road.halfWidth + h.road.shoulderW + 0.9 || h.slopeDeg > 29.0) continue;

                // 浪漫交错吉野樱（42%）+ 纯金银杏（30%）+ 绯红鸡爪槭（24%）+ 鎏金圣树（4%）
                const double pick = hash01(idx * 3 + side, int32_t(py), 8105u);
                const int32_t sp = (pick < 0.42) ? SakuraTree
                                 : (pick < 0.72) ? GinkgoTree
                                 : (pick < 0.96) ? MapleTree : GoldenTree;
                // yaw 指向道路中线，结合 flagBit=true（拱廊模式）让树冠自然拱向路心
                const double leanYaw = (side > 0 ? pi : 0.0) + (hash01(idx, side + 11, 8106u) - 0.5) * 0.34;
                const double treeH = (sp == MapleTree ? 12.2 : 13.8) + 4.8 * hash01(idx, side + 13, 8107u);
                const uint32_t hue = uint32_t(idx & 3);
                const uint32_t meta = packMeta(h.groundRGB, hue, computeWindExposure(h, false), true);
                canopy.push_back({{px, py, h.height - 0.32}, treeH, leanYaw, sp, meta});

                // 拱廊树脚点缀林荫荧光蕈（黄昏秘境 L1/L7 暖冷交辉）
                if (py > -3140.0 && py < -2835.0) {
                    for (int g = 0; g < 2; ++g) {
                        const double gx = px - side * (1.2 + 0.9 * g) + (hash01(idx, g + 21, 8111u) - 0.5) * 1.4;
                        const double gy = py + (hash01(idx, g + 25, 8112u) - 0.5) * 2.2;
                        const Habitat gh = sampleHabitat(gx, gy);
                        if (gh.road.dist > gh.road.halfWidth + 0.9 && gh.riverDist > 1.2 && gh.buildingClear > 1.5) {
                            const double glH = 0.28 + 0.34 * hash01(idx + g, side, 8113u);
                            const uint32_t glMeta = packMeta(gh.groundRGB, computeHue(gh, GlowFlora, gx, gy, hash01(idx, g, 8114u)), 1u, true);
                            dreamSpecial.push_back({{gx, gy, gh.height - 0.02}, glH, leanYaw + g * 1.7, GlowFlora, glMeta});
                        }
                    }
                }
            }
        }
        // L2 星落青石拱桥南北桥头 4 棵标志性樱/银杏/红枫迎客巨木（位于桥外侧，优雅框住拱桥剪影）
        struct BridgeGuard { double x, y, yaw; int32_t sp; };
        const BridgeGuard guards[] = {
            {157.0 - 13.8, -2846.5, 0.35, SakuraTree},
            {157.0 + 13.8, -2846.5, pi - 0.35, GinkgoTree},
            {157.0 - 13.8, -2793.5, -0.35, MapleTree},
            {157.0 + 13.8, -2793.5, pi + 0.35, SakuraTree},
        };
        for (int i = 0; i < 4; ++i) {
            const auto& g = guards[i];
            const Habitat h = sampleHabitat(g.x, g.y);
            if (h.riverDist > 3.5 && h.road.dist > h.road.halfWidth + 2.0) {
                const uint32_t meta = packMeta(h.groundRGB, uint32_t(i), 4u, true);
                canopy.push_back({{g.x, g.y, h.height - 0.34}, 15.8 + (i % 2) * 1.6, g.yaw, g.sp, meta});
            }
        }
    }

    // ------------------------------------------------------------------
    // 3. L3 星落大瀑布 & 星落溪流双岸水生生态 + L4 翡翠花海湖湾（芦苇/荷莲/四色花海）
    // ------------------------------------------------------------------
    {
        // 3A. 蜿蜒星落溪流、3 段梯级瀑布与河岸侵蚀生态（convex 白沙浅滩 / concave 陡坎湿岩根）
        constexpr double rStep = 2.0;
        int ryIdx = 0;
        for (double y = -2945.0; y <= -2748.0; y += rStep, ++ryIdx) {
            int rxIdx = 0;
            for (double x = -185.0; x <= 340.0; x += rStep, ++rxIdx) {
                const int32_t ix = int32_t(std::lround(x)), iy = int32_t(std::lround(y));
                const double px = x + (hash01(ix, iy, 8201u) - 0.5) * rStep * 0.84;
                const double py = y + (hash01(ix, iy, 8202u) - 0.5) * rStep * 0.84;
                if (isForbiddenZone(px, py, 0.5)) continue;

                const RiverQuery rq = riverQuery(px, py);
                const double rDist = rq.dist - rq.halfWidth;
                if (rq.isWaterfall || rq.stage > 0 || rDist > 22.0) continue;

                const double r0 = hash01(ix, iy, 8203u);
                const double r1 = hash01(ix, iy, 8204u);
                const double yaw = hash01(ix, iy, 8205u) * 2.0 * pi;
                const bool isConvexSand = (rq.erosion < -0.18);   // 凸岸白沙卵石浅滩
                const bool isConcaveBank = (rq.erosion > 0.18);   // 凹岸陡坎侵蚀处

                // 静水碧潭边缘、高山悬潭边缘与低湍急凸岸浅滩：成簇 3D 浮水睡莲群（每簇 3~5 朵紧拥错落，精确贴合 rq.waterZ！）
                const double poolRad = std::hypot(px + 38.0, py + 2860.0);
                const double upPoolRad = std::hypot(px + 103.0, py + 2865.0);
                const bool calmPoolRim = (poolRad > 11.2 && poolRad < 21.8 && rDist < -0.9);
                const bool calmUpPool = (upPoolRad > 6.5 && upPoolRad < 13.0 && px > -106.0 && rDist < -0.9);
                const bool calmLowerBay = (px > 188.0 && px < 320.0 && rDist < -1.0 && rDist > -7.2);
                const bool convexShallow = isConvexSand && rq.rapids < 0.58 && rDist < -0.9 && rDist > -6.2;
                const double lilyClusterMask = smoothNoise(px, py, 0.13, 8217u);
                if ((calmPoolRim || calmUpPool || calmLowerBay || convexShallow) && lilyClusterMask > 0.36 && r0 < 0.24) {
                    const int clN = 3 + int(r1 * 2.5); // 3~5 朵睡莲组成自然浮水莲蓬簇
                    for (int li = 0; li < clN; ++li) {
                        const double la = yaw + li * 1.48 + hash01(ix + li * 7, iy, 8218u) * 0.8;
                        const double lr = (li == 0) ? 0.0 : (0.55 + 1.05 * hash01(ix, iy + li * 11, 8219u));
                        const double lx = px + std::cos(la) * lr;
                        const double ly = py + std::sin(la) * lr;
                        const RiverQuery lrq = riverQuery(lx, ly);
                        if (lrq.isWaterfall || lrq.stage > 0 || (lrq.dist - lrq.halfWidth) > -0.75) continue;
                        const double lilyS = (li == 0 ? 0.68 : 0.44) + 0.36 * hash01(ix + li, iy, 8220u);
                        const uint32_t lMeta = packMeta(0x3a7a42u, uint32_t(hash01(ix, iy + li, 8221u) * 4.0), 2u, false);
                        wetland.push_back({{lx, ly, lrq.waterZ}, lilyS, la, WaterLily, lMeta});
                    }
                    continue;
                }

                if (rDist < -0.65) continue;
                const Habitat h = sampleHabitat(px, py);
                if (h.buildingClear < 1.0 || h.road.dist < h.road.halfWidth + 0.5) continue;
                const bool clearShoulder = (h.road.dist >= h.road.halfWidth + h.road.shoulderW + 0.6);
                // 凹岸陡坎侵蚀处放宽坡度限制以允许扎根灌木与苔藓溪石群锚定陡坡
                const double maxSlope = isConcaveBank ? 41.0 : 33.0;
                if (h.slopeDeg > maxSlope) continue;

                // R9 水岸缝合核心带（rDist ∈ [-0.65, 5.8m]）：
                // 显著强化【溪岸苔藓溪石群（ForestRock）+ 弯弧芦苇带（WetlandReed）】自然密布缝合水陆岸线！
                if (rDist < 5.8) {
                    const double rockPatch = smoothNoise(px, py, 0.14, 8251u);
                    const double reedPatch = smoothNoise(px, py, 0.11, 8261u);

                    // 1) 水陆边缘苔藓溪石群（rDist ∈ [-0.35, 3.6m]，每处 1 主石 + 2~3 伴生溪石卵石簇）
                    if (clearShoulder && rDist > -0.35 && rDist < 3.6 && rockPatch > 0.36 &&
                        hash01(ix, iy, 8252u) < (isConcaveBank ? 0.38 : 0.30)) {
                        const double mainH = isConcaveBank ? (0.48 + 0.78 * r1) : (0.28 + 0.50 * r1);
                        const double baseZ = std::max(h.height, rq.waterZ - 0.28) - 0.16;
                        understory.push_back({{px, py, baseZ}, mainH, yaw, ForestRock,
                                              packMeta(h.groundRGB, 12u, 0u, true)});
                        const int subRocks = 2 + int(hash01(ix + 5, iy, 8253u) * 1.9);
                        for (int sr = 0; sr < subRocks; ++sr) {
                            const double sa = yaw + sr * 2.1 + hash01(ix + sr * 9, iy, 8254u) * 1.0;
                            const double sd = 0.42 + mainH * 0.78 + 0.55 * hash01(ix, iy + sr * 13, 8255u);
                            const double sx = px + std::cos(sa) * sd;
                            const double sy = py + std::sin(sa) * sd;
                            if (isForbiddenZone(sx, sy, 0.5)) continue;
                            const Habitat sh = sampleHabitat(sx, sy);
                            if (sh.buildingClear < 1.0 || sh.road.dist < sh.road.halfWidth + sh.road.shoulderW + 0.55) continue;
                            if (sh.riverDist < -0.55 || sh.riverDist > 4.4 || sh.slopeDeg > 42.0) continue;
                            const double subH = mainH * (0.42 + 0.34 * hash01(ix + sr, iy, 8256u));
                            understory.push_back({{sx, sy, sh.height - 0.13}, subH, sa * 1.3, ForestRock,
                                                  packMeta(sh.groundRGB, 12u, 0u, true)});
                        }
                        spawnRockSkirt(px, py, mainH, ix, iy, 8257u, true);
                    }

                    // 2) 沿岸弧带弯弧芦苇聚团（rDist ∈ [-0.45, 4.6m]，带状聚落 2~4 丛高低错落相依，彻底缝合岸线！）
                    const bool wantReed = (rDist < 4.6) && (reedPatch > (isConvexSand ? 0.24 : 0.32)) &&
                                          (r0 < (isConvexSand ? 0.76 : (isConcaveBank ? 0.38 : 0.62)));
                    if (wantReed) {
                        const int reedN = (reedPatch > 0.58) ? 3 : 2;
                        for (int rd = 0; rd < reedN; ++rd) {
                            const double ra = yaw + rd * 2.05 + hash01(ix + rd * 7, iy, 8262u) * 0.85;
                            const double rr = (rd == 0) ? 0.0 : (0.36 + 0.72 * hash01(ix, iy + rd * 11, 8263u));
                            const double rx = px + std::cos(ra) * rr;
                            const double ry = py + std::sin(ra) * rr;
                            const Habitat rh = (rd == 0) ? h : sampleHabitat(rx, ry);
                            if (rh.buildingClear < 1.0 || rh.road.dist < rh.road.halfWidth + 0.55) continue;
                            if (rh.riverDist < -0.55 || rh.riverDist > 5.2 || rh.slopeDeg > 35.0) continue;
                            const double reedH = (rd == 0 ? 1.35 : 1.05) + 1.10 * hash01(ix + rd, iy - rd, 8264u);
                            const double baseZ = std::max(rh.height, rq.waterZ - 0.35) - 0.15;
                            wetland.push_back({{rx, ry, baseZ}, reedH, ra, WetlandReed,
                                               packMeta(rh.groundRGB, computeHue(rh, WetlandReed, rx, ry, r0),
                                                        computeWindExposure(rh, false), false)});
                        }
                    } else if (isConcaveBank && clearShoulder && rDist > 1.2 && r0 < 0.30) {
                        // 凹岸陡坎扎根灌丛
                        understory.push_back({{px, py, h.height - 0.16}, 1.05 + 1.15 * r1, yaw, UnderstoryShrub,
                                              packMeta(h.groundRGB, r1 > 0.78 ? 12u : 2u, 2u, true)});
                    } else if (r0 < 0.64 && rDist > 0.7) {
                        // 水岸石缝/湿苔微光荧光菌小簇（2 株结伴）
                        const uint32_t glHue = computeHue(h, GlowFlora, px, py, r1);
                        dreamSpecial.push_back({{px, py, h.height - 0.02}, 0.28 + 0.32 * r1, yaw, GlowFlora,
                                                packMeta(h.groundRGB, glHue, 1u, true)});
                        if (r1 > 0.45) {
                            const double gx2 = px + 0.32 * std::cos(yaw + 1.1);
                            const double gy2 = py + 0.32 * std::sin(yaw + 1.1);
                            const Habitat gh2 = sampleHabitat(gx2, gy2);
                            if (gh2.road.dist >= gh2.road.halfWidth + 0.60 && gh2.riverDist >= 0.45) {
                                dreamSpecial.push_back({{gx2, gy2, gh2.height - 0.02}, 0.22 + 0.24 * r0, yaw + 1.7, GlowFlora,
                                                        packMeta(gh2.groundRGB, glHue, 1u, true)});
                            }
                        }
                    }
                    // 3) 水岸草甸强密度自然溢出缝合（ref_01/05 标杆：每格连片 2~3 簇嫩绿长草 + 亮色野花一直漫到水际线，
                    //    彻底掩埋 r9_river_falls_f108/f186 与 r9_twilight_bridge_f162 任何笔直水陆硬线！）
                    if (rDist > -0.15 && rDist < 5.5 && h.slopeDeg < 36.0) {
                        const uint32_t gMeta = packMeta(h.groundRGB, computeHue(h, MeadowGrass, px, py, r1),
                                                        computeWindExposure(h, false), false);
                        const double gz0 = std::max(h.height, rq.waterZ - 0.04) - 0.03;
                        meadow.push_back({{px, py, gz0}, 0.40 + 0.40 * r1, yaw + 0.7, MeadowGrass, gMeta});
                        // 紧贴第二簇交叠消除林下/水岸缝隙露地
                        const double gx2 = px + 0.52 * std::cos(yaw + 1.2), gy2 = py + 0.52 * std::sin(yaw + 1.2);
                        const Habitat gh2 = sampleHabitat(gx2, gy2);
                        if (gh2.road.dist >= gh2.road.halfWidth + 0.45 && gh2.riverDist >= -0.25) {
                            meadow.push_back({{gx2, gy2, std::max(gh2.height, rq.waterZ - 0.04) - 0.03},
                                              0.34 + 0.34 * r0, yaw + 2.1, MeadowGrass, gMeta});
                        }
                        if (rDist > 0.45 && smoothNoise(px, py, 0.14, 8269u) > 0.44 && r0 < 0.56) {
                            meadow.push_back({{px + 0.24 * std::cos(yaw), py + 0.24 * std::sin(yaw), h.height - 0.02},
                                              0.34 + 0.30 * r0, yaw + 1.8, Wildflower,
                                              packMeta(h.groundRGB, flowerBandHue(px, py, r1), computeWindExposure(h, false), false)});
                        }
                    }
                } else if (rDist < 17.5) {
                    // 溪谷草甸与斑块聚团四色花带（告别均匀单点小黄花）
                    const uint32_t gMeta = packMeta(h.groundRGB, computeHue(h, MeadowGrass, px, py, r0),
                                                    computeWindExposure(h, false), false);
                    meadow.push_back({{px, py, h.height - 0.025}, 0.44 + 0.42 * r1, yaw, MeadowGrass, gMeta});
                    meadow.push_back({{px + 0.48 * std::cos(yaw), py + 0.48 * std::sin(yaw),
                                       ain::land::field(px + 0.48 * std::cos(yaw), py + 0.48 * std::sin(yaw)) - 0.025},
                                      0.38 + 0.34 * r0, yaw + 1.9, MeadowGrass, gMeta});
                    const double flPatch = smoothNoise(px, py, 0.12, 8271u);
                    if (flPatch > 0.48 && r1 > 0.30) {
                        const uint32_t flHue = flowerBandHue(px, py, r0);
                        const uint32_t flMeta = packMeta(h.groundRGB, flHue, computeWindExposure(h, false), false);
                        meadow.push_back({{px + 0.22, py - 0.16, h.height - 0.02}, 0.40 + 0.34 * r0, yaw + 1.1, Wildflower, flMeta});
                        if (flPatch > 0.62) {
                            const double fx2 = px - 0.30 * std::sin(yaw), fy2 = py + 0.30 * std::cos(yaw);
                            const Habitat fh2 = sampleHabitat(fx2, fy2);
                            if (fh2.road.dist >= fh2.road.halfWidth + 0.50 && fh2.riverDist >= 0.60) {
                                meadow.push_back({{fx2, fy2, fh2.height - 0.02}, 0.32 + 0.28 * r1, yaw + 2.3, Wildflower, flMeta});
                            }
                        }
                    }
                    if (clearShoulder && rDist > 6.0 && r0 > 0.88) {
                        understory.push_back({{px, py, h.height - 0.14}, 1.25 + 1.15 * r1, yaw, UnderstoryShrub,
                                              packMeta(h.groundRGB, r1 > 0.94 ? 13u : 3u, 2u, false)});
                    }

                    // 河岸特色倒影林/斜倚护岸树（严格保持 riverDist >= 5.2m、lakeDist >= 11.0m 且地势高于湖面 Z>=3.4m，
                    // 彻底杜绝入湖三角洲处倒影树泡入湖水，并避开主路/灯柱/瀑布正前视廊/英雄草坪）：
                    if (rDist >= 5.2 && rDist <= 13.5 && (rxIdx % 6 == 0) && (ryIdx % 6 == 0) &&
                        !inHeroLawnNoTree(px, py) && !nearLantern(px, py, 3.6) &&
                        h.lakeDist >= 11.0 && h.height >= 3.40 &&
                        h.road.dist >= h.road.halfWidth + h.road.shoulderW + 2.4 &&
                        h.buildingClear >= 3.2 && minDistToWaterfall(px, py) > 16.0 &&
                        !(px > -68.0 && px < 24.0 && py > -2882.0 && py < -2838.0)) {
                        if (isConvexSand && r0 < 0.72) {
                            const uint32_t gkMeta = packMeta(h.groundRGB, uint32_t(r1 * 4.0), computeWindExposure(h, false), false);
                            canopy.push_back({{px, py, h.height - 0.32}, 10.5 + 5.8 * r1, yaw, GinkgoTree, gkMeta});
                        } else if (isConcaveBank && r0 < 0.76) {
                            // 计算朝向河心的微倾方向（使用数值梯度估算向河心方向）
                            const double dW = riverQuery(px - 1.5, py).dist, dE = riverQuery(px + 1.5, py).dist;
                            const double dS = riverQuery(px, py - 1.5).dist, dN = riverQuery(px, py + 1.5).dist;
                            const double toRiverYaw = std::atan2(dS - dN, dW - dE);
                            const int32_t bankSp = (r1 < 0.62) ? MapleTree : Broadleaf;
                            // flagBit=true 启用微倾 0.14 探身亲水
                            const uint32_t mpMeta = packMeta(h.groundRGB, uint32_t(r0 * 4.0), computeWindExposure(h, false), true);
                            canopy.push_back({{px, py, h.height - 0.32}, 9.2 + 4.8 * r1, toRiverYaw, bankSp, mpMeta});
                        }
                    }
                }
            }
        }

        // 3B. 翡翠大湖环岸湿地（含 L4 翡翠花海湖湾浅滩荷莲与芦苇）
        auto scanWetland = [&](double xMin, double xMax, double yMin, double yMax, double step, uint32_t salt, bool lotusBay) {
            const int32_t nx = int32_t((xMax - xMin) / step);
            const int32_t ny = int32_t((yMax - yMin) / step);
            for (int32_t iy = 0; iy <= ny; ++iy) {
                for (int32_t ix = 0; ix <= nx; ++ix) {
                    const double x = xMin + ix * step + (hash01(ix, iy, salt) - 0.5) * step * 0.85;
                    const double y = yMin + iy * step + (hash01(ix, iy, salt + 1u) - 0.5) * step * 0.85;
                    if (isForbiddenZone(x, y, 0.6)) continue;
                    const double ls = lakeShape(x, y);
                    if (ls < 0.83 || ls > 1.18) continue;
                    const Habitat h = sampleHabitat(x, y);
                    if (h.buildingClear < 1.0 || h.road.dist < h.road.halfWidth + 0.7) continue;

                    const double r0 = hash01(ix, iy, salt + 2u);
                    const double r1 = hash01(ix, iy, salt + 3u);
                    const double yaw = hash01(ix, iy, salt + 4u) * 2.0 * pi;
                    const double clumpMask = smoothNoise(x, y, 0.085, salt + 5u);

                    // L4 湖湾浅水区（lakeDist ∈ [-17.5, -1.4], 避开木栈桥）成簇铺设 3D 浮水睡莲群（每簇 3~5 朵！）
                    if (lotusBay && h.lakeDist < -1.4 && h.lakeDist > -17.5 && y < -2555.0) {
                        if (clumpMask > 0.40 && r0 < 0.24) {
                            const int lN = 3 + int(r1 * 2.5);
                            for (int li = 0; li < lN; ++li) {
                                const double la = yaw + li * 1.45 + hash01(ix + li * 7, iy, salt + 16u) * 0.75;
                                const double lr = (li == 0) ? 0.0 : (0.55 + 1.15 * hash01(ix, iy + li * 11, salt + 17u));
                                const double lx = x + std::cos(la) * lr;
                                const double ly = y + std::sin(la) * lr;
                                if (signedLakeDistance(lx, ly) > -1.0) continue;
                                const double lilyS = (li == 0 ? 0.68 : 0.46) + 0.40 * hash01(ix + li, iy, salt + 18u);
                                const uint32_t lMeta = packMeta(0x3a7a42u, uint32_t(hash01(ix, iy + li, salt + 19u) * 4.0), 2u, false);
                                wetland.push_back({{lx, ly, 3.0}, lilyS, la, WaterLily, lMeta});
                            }
                        }
                        continue;
                    }

                    if (h.lakeDist < -1.8 || h.lakeDist > 26.0 || h.height > 8.6 || h.slopeDeg > 29.0) continue;

                    // 湖岸水际苔藓溪石群（lakeDist ∈ [-0.5, 4.5m]，自然缝合翡翠湖岸线，英雄草坪旁用低矮雅石不挡塔影）
                    if (h.lakeDist > -0.5 && h.lakeDist < 4.5 && h.height < 4.6 &&
                        h.road.dist > h.road.halfWidth + h.road.shoulderW + 0.65 &&
                        smoothNoise(x, y, 0.12, salt + 21u) > 0.44 && hash01(ix, iy, salt + 22u) < (lotusBay ? 0.24 : 0.34)) {
                        const bool nearHero = (std::hypot(x - 265.0, y + 2700.0) < 24.0);
                        const double rockH = nearHero ? (0.20 + 0.28 * r1) : (0.30 + 0.58 * r1);
                        const double rBaseZ = std::max(h.height, 2.80) - 0.14;
                        understory.push_back({{x, y, rBaseZ}, rockH, yaw, ForestRock,
                                              packMeta(h.groundRGB, 12u, 0u, true)});
                        const int sN = nearHero ? 1 : 2;
                        for (int sr = 0; sr < sN; ++sr) {
                            const double sa = yaw + 1.8 + sr * 2.1;
                            const double sd = 0.45 + rockH * 0.85;
                            const double sx = x + std::cos(sa) * sd, sy = y + std::sin(sa) * sd;
                            const Habitat srh = sampleHabitat(sx, sy);
                            if (!isForbiddenZone(sx, sy, 0.6) && srh.lakeDist > -0.6 && srh.lakeDist < 5.0 &&
                                srh.road.dist > srh.road.halfWidth + srh.road.shoulderW + 0.65) {
                                understory.push_back({{sx, sy, std::max(srh.height, 2.80) - 0.12}, rockH * 0.56, sa, ForestRock,
                                                      packMeta(srh.groundRGB, 12u, 0u, true)});
                            }
                        }
                    }

                    if (h.lakeDist < 9.5 && h.height < 5.1) {
                        // R9v2 取消旧版把 (274,-2694) 半径 8.5m 剃秃导致 f222 露出笔直光秃土黄岸堤的硬洞！
                        // 改为全水岸密铺溢出草花吻水 + 错落弯弧芦苇与低矮雅石（仅在英雄红枫前最窄中心压低芦苇不挡湖心塔）！
                        const bool heroWindow = (std::hypot(x - 274.0, y + 2694.0) < 9.0);
                        // 1) 湖岸水际溢出鲜亮草海 + 星点野花（彻底掩埋 f222 右半水岸直边！）
                        if (h.lakeDist > -0.35 && h.lakeDist < 5.8 && h.height < 4.8) {
                            const double gz = std::max(h.height, 2.96) - 0.03;
                            const uint32_t gm = packMeta(h.groundRGB, computeHue(h, MeadowGrass, x, y, r1),
                                                         computeWindExposure(h, false), false);
                            meadow.push_back({{x, y, gz}, 0.38 + 0.36 * r1, yaw, MeadowGrass, gm});
                            meadow.push_back({{x + 0.46 * std::cos(yaw + 1.4), y + 0.46 * std::sin(yaw + 1.4), gz},
                                              0.32 + 0.30 * r0, yaw + 2.0, MeadowGrass, gm});
                            if (h.lakeDist > 0.35 && clumpMask > 0.38 && r0 < 0.55) {
                                meadow.push_back({{x + 0.20, y - 0.16, gz + 0.01}, 0.32 + 0.28 * r1, yaw + 0.9, Wildflower,
                                                  packMeta(h.groundRGB, flowerBandHue(x, y, r0), computeWindExposure(h, false), false)});
                            }
                        }
                        // 2) 弯弧芦苇带（英雄观塔正中仅降矮为柔和低簇，两侧丰茂摇曳）
                        if ((clumpMask >= 0.22 || r0 <= 0.34) && (!heroWindow || r0 < 0.32)) {
                            const double reedH = heroWindow ? (0.75 + 0.55 * r1) : (1.28 + 1.25 * r1);
                            const uint32_t meta = packMeta(h.groundRGB, computeHue(h, WetlandReed, x, y, r0),
                                                           computeWindExposure(h, false), false);
                            const double baseZ = std::max(h.height, 2.75) - 0.14;
                            wetland.push_back({{x, y, baseZ}, reedH, yaw, WetlandReed, meta});
                            if (h.lakeDist < 5.4 && r0 > 0.26 && !heroWindow) {
                                const int extra = (clumpMask > 0.56) ? 2 : 1;
                                for (int er = 0; er < extra; ++er) {
                                    const double ang2 = yaw + 1.85 + er * 2.1;
                                    const double dist2 = 0.42 + 0.58 * hash01(ix + er, iy, salt + 26u);
                                    wetland.push_back({{x + std::cos(ang2) * dist2, y + std::sin(ang2) * dist2, baseZ},
                                                       reedH * (0.72 + 0.24 * hash01(ix, iy + er, salt + 27u)), ang2, WetlandReed, meta});
                                }
                            }
                        }
                    } else if (h.lakeDist < 23.0) {
                        const uint32_t wHue = computeHue(h, MeadowGrass, x, y, r0);
                        const uint32_t meta = packMeta(h.groundRGB, wHue, computeWindExposure(h, false), false);
                        if (r0 < 0.14 && h.road.dist > h.road.halfWidth + h.road.shoulderW + 1.0 &&
                            std::hypot(x - 265.0, y + 2700.0) > 10.0) {
                            wetland.push_back({{x, y, h.height - 0.12}, 1.05 + 1.20 * r1, yaw, UnderstoryShrub, meta});
                        } else {
                            meadow.push_back({{x, y, h.height - 0.025}, 0.46 + 0.48 * r1, yaw, MeadowGrass, meta});
                            if (clumpMask > 0.48 && r1 > 0.36) {
                                const uint32_t flMeta = packMeta(h.groundRGB, flowerBandHue(x, y, r0),
                                                                 computeWindExposure(h, false), false);
                                meadow.push_back({{x + 0.22, y + 0.18, h.height - 0.02}, 0.38 + 0.34 * r0, yaw + 1.1, Wildflower, flMeta});
                            }
                        }
                    }
                }
            }
        };
        scanWetland(150.0, 1960.0, -3100.0, -1860.0, 4.5, 4100u, false);
        scanWetland(195.0, 480.0, -2840.0, -2520.0, 1.85, 4200u, true);
    }

    // ------------------------------------------------------------------
    // 4. L4 翡翠花海湖湾大片织锦花海（{210..440, -2820..-2570}）
    //    打造漫山遍野的薰衣草紫 / 樱粉 / 金盏黄 / 星辰蓝四色丝带花海与丝绒草浪！
    // ------------------------------------------------------------------
    {
        constexpr double step = 1.85;
        for (double y = -2820.0; y <= -2570.0; y += step) {
            for (double x = 200.0; x <= 445.0; x += step) {
                const int32_t ix = int32_t(std::lround(x)), iy = int32_t(std::lround(y));
                const double px = x + (hash01(ix, iy, 8401u) - 0.5) * step * 0.82;
                const double py = y + (hash01(ix, iy, 8402u) - 0.5) * step * 0.82;
                if (isForbiddenZone(px, py, 0.6)) continue;
                const Habitat h = sampleHabitat(px, py);
                if (h.lakeDist < 1.2 || h.riverDist < 0.8 || h.buildingClear < 1.2) continue;
                if (h.road.dist < h.road.halfWidth + 0.45 || h.slopeDeg > 29.0) continue;

                const double r0 = hash01(ix, iy, 8403u);
                const double r1 = hash01(ix, iy, 8404u);
                const double yaw = hash01(ix, iy, 8405u) * 2.0 * pi;
                const double carpet = smoothNoise(px, py, 0.045, 8406u);

                // 饱满丝绒草海托底
                const uint32_t gMeta = packMeta(h.groundRGB, computeHue(h, MeadowGrass, px, py, r0),
                                                computeWindExposure(h, false), false);
                meadow.push_back({{px, py, h.height - 0.025}, 0.42 + 0.36 * r0, yaw, MeadowGrass, gMeta});

                // R9 改“均匀撒芝麻”为浓密织锦花簇斑块（留出纯净绿草呼吸留白，花簇区内 2 朵同色紧拥！）
                const double flowerPatch = smoothNoise(px, py, 0.088, 8407u);
                if (carpet > 0.26 && flowerPatch > 0.42) {
                    const uint32_t flHue = flowerBandHue(px, py, r1);
                    const uint32_t flMeta = packMeta(h.groundRGB, flHue, computeWindExposure(h, false), false);
                    const double flH = 0.38 + 0.36 * r1;
                    meadow.push_back({{px + 0.24, py - 0.18, h.height - 0.02}, flH, yaw + 0.9, Wildflower, flMeta});
                    if (flowerPatch > 0.62) {
                        const double fx2 = px - 0.32 * std::sin(yaw), fy2 = py + 0.32 * std::cos(yaw);
                        const Habitat fh2 = sampleHabitat(fx2, fy2);
                        if (fh2.lakeDist >= 1.0 && fh2.riverDist >= 0.7 && fh2.road.dist >= fh2.road.halfWidth + 0.45) {
                            meadow.push_back({{fx2, fy2, fh2.height - 0.02}, flH * (0.76 + 0.22 * r0), yaw + 2.2, Wildflower, flMeta});
                        }
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // 5. L6 浮空晶石群岛顶面奇幻圣树、环缘柔化灌丛与浓密花甸（精确贴合 Context.cpp 岛顶草坡，零浮空！）
    //    R2 精修：针对 R1 瀑上浮空岛顶部偏平光秃、边角尖锐的问题，在全部 4 座岛边缘铺设一圈
    //    茂密开花灌丛与垂缘草花，并加密丝绒草海至 3.2x，让每座浮空岛呈现浑然天成的空中花园剪影。
    // ------------------------------------------------------------------
    {
        struct SkyIslandFlora { V topCenter; double radius; int32_t mainSp, subSp; };
        const SkyIslandFlora islands[] = {
            {{-240.0,   660.0, 74.0}, 32.0, GinkgoTree, MapleTree},  // 主浮空岛：纯金银杏 + 绯红枫林
            {{ -80.0,   720.0, 64.0}, 20.0, SakuraTree, GinkgoTree}, // 东北副岛
            {{-190.0,   410.0, 58.0}, 18.0, MapleTree,  SakuraTree}, // 南侧副岛
            {{ -95.0, -2890.0, 52.0}, 13.0, SakuraTree, MapleTree},  // 星落瀑上浮石
        };
        for (int i = 0; i < 4; ++i) {
            const auto& isl = islands[i];
            const double crownZ = std::min(83.5, isl.topCenter.z + isl.radius * 0.16);
            auto islandZ = [&](double dx, double dy) {
                const double frac = std::clamp(std::hypot(dx, dy) / (isl.radius * 0.85), 0.0, 1.0);
                return crownZ * (1.0 - frac * 0.82) + isl.topCenter.z * (frac * 0.82);
            };
            const uint32_t islandRGB = 0x467630u;
            // 放大浮空岛主圣树体量（严守树冠顶部 < 98m < 二层底板 100m），展现《天空之城》雄奇树冠比例
            const double mainH = (isl.radius >= 28.0) ? 18.2
                               : (isl.radius >= 18.0) ? 15.2
                               : 12.2;
            dreamSpecial.push_back({
                {isl.topCenter.x, isl.topCenter.y, crownZ - 0.42},
                mainH, double(i) * 1.4, isl.mainSp,
                packMeta(islandRGB, uint32_t(i & 3), 6u, false)
            });
            // 加密伴生银杏/红枫/樱花/冷杉/苍翠圣树，形成层林尽染的丰茂空中森林冠层
            const int subs = (isl.radius >= 28.0) ? 8 : (isl.radius >= 18.0 ? 6 : 4);
            const int32_t mixPool[5] = {isl.subSp, isl.mainSp, SakuraTree, Conifer, MapleTree};
            for (int k = 0; k < subs; ++k) {
                const double ang = k * (2.0 * pi / subs) + i * 0.9 + 0.35;
                const double dist = isl.radius * (0.36 + 0.16 * hash01(i, k, 8509u));
                const double sx = isl.topCenter.x + std::cos(ang) * dist;
                const double sy = isl.topCenter.y + std::sin(ang) * dist * 0.86;
                const double sz = islandZ(sx - isl.topCenter.x, sy - isl.topCenter.y);
                const int32_t spPick = mixPool[(k + i) % 5];
                dreamSpecial.push_back({
                    {sx, sy, sz - 0.38},
                    (isl.radius >= 28.0 ? 12.0 : (isl.radius >= 18.0 ? 10.2 : 8.0)) + 2.8 * hash01(i * 11 + k, 66, 8501u),
                    ang, spPick,
                    packMeta(islandRGB, uint32_t((i + k) & 3), 6u, false)
                });
            }
            // 加大加厚环岛边缘开花灌丛（微探出岛缘，彻底柔化悬崖顶棱角）
            const int rimShrubs = (isl.radius >= 28.0) ? 32 : (isl.radius >= 18.0 ? 22 : 16);
            for (int r = 0; r < rimShrubs; ++r) {
                const double ang = r * (2.0 * pi / rimShrubs) + (hash01(i, r, 8511u) - 0.5) * 0.25;
                const double dist = isl.radius * (0.70 + 0.16 * hash01(i + 3, r, 8512u));
                const double rx = isl.topCenter.x + std::cos(ang) * dist;
                const double ry = isl.topCenter.y + std::sin(ang) * dist * 0.84;
                const double rz = islandZ(rx - isl.topCenter.x, ry - isl.topCenter.y);
                const uint32_t shHue = (r % 3 == 0) ? 13u : ((r % 3 == 1) ? 12u : uint32_t(r & 3));
                dreamSpecial.push_back({
                    {rx, ry, rz - 0.48},
                    2.45 + 1.55 * hash01(i, r, 8513u),
                    ang + 0.7, UnderstoryShrub,
                    packMeta(islandRGB, shHue, 5u, false)
                });
            }
            // 岛顶高密环状丝绒草海、四色花海与发光水晶草（彻底覆盖光秃平台）
            const int tuftN = int(isl.radius * 3.4);
            for (int t = 0; t < tuftN; ++t) {
                const double ang = t * 2.39996 + i * 0.7;
                const double rr = isl.radius * 0.78 * std::sqrt(double(t + 1) / double(tuftN + 1));
                const double tx = isl.topCenter.x + std::cos(ang) * rr;
                const double ty = isl.topCenter.y + std::sin(ang) * rr * 0.84;
                const double tz = islandZ(tx - isl.topCenter.x, ty - isl.topCenter.y);
                dreamSpecial.push_back({
                    {tx, ty, tz - 0.04}, 0.52 + 0.38 * hash01(i, t, 8502u), ang, MeadowGrass,
                    packMeta(islandRGB, 5u, 6u, false)
                });
                if (t % 2 == 0) {
                    dreamSpecial.push_back({
                        {tx + 0.25, ty - 0.20, tz - 0.04}, 0.44 + 0.32 * hash01(i, t, 8503u), ang + 1.0, Wildflower,
                        packMeta(islandRGB, uint32_t((t + i) & 3), 6u, false)
                    });
                }
                if (t % 6 == 0) {
                    dreamSpecial.push_back({
                        {tx - 0.25, ty + 0.22, tz - 0.04}, 0.34 + 0.28 * hash01(i, t, 8504u), ang + 2.0, GlowFlora,
                        packMeta(islandRGB, 8u + uint32_t(t % 3), 4u, false)
                    });
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // 6. L7 星辉萤火林下秘境密集荧光蕈与水晶草（{115..205, -3100..-2790}）
    // ------------------------------------------------------------------
    {
        constexpr double gStep = 3.2;
        for (double y = -3100.0; y <= -2790.0; y += gStep) {
            for (double x = 115.0; x <= 205.0; x += gStep) {
                const int32_t ix = int32_t(std::lround(x)), iy = int32_t(std::lround(y));
                const double px = x + (hash01(ix, iy, 8601u) - 0.5) * gStep * 0.85;
                const double py = y + (hash01(ix, iy, 8602u) - 0.5) * gStep * 0.85;
                if (isForbiddenZone(px, py, 0.5)) continue;
                const double patch = smoothNoise(px, py, 0.07, 8603u);
                if (patch < 0.42) continue;
                const Habitat h = sampleHabitat(px, py);
                if (h.lakeDist < 0.6 || h.riverDist < 0.9 || h.buildingClear < 1.2) continue;
                if (h.road.dist < h.road.halfWidth + 0.85 || h.slopeDeg > 31.0) continue;

                const double r0 = hash01(ix, iy, 8604u);
                if (r0 > 0.52) continue;
                const double glH = 0.28 + 0.38 * hash01(ix, iy, 8605u);
                const uint32_t glHue = computeHue(h, GlowFlora, px, py, hash01(ix, iy, 8606u));
                const uint32_t glMeta = packMeta(h.groundRGB, glHue, 1u, true);
                dreamSpecial.push_back({{px, py, h.height - 0.025}, glH,
                                        hash01(ix, iy, 8607u) * 2.0 * pi, GlowFlora, glMeta});
            }
        }
    }

    // ------------------------------------------------------------------
    // 7. 全长青石古道路缘丝绒草海与四色野花过渡带 + 重点山谷草坡
    // ------------------------------------------------------------------
    auto spawnMeadowClump = [&](double cx, double cy, int32_t ix, int32_t iy, uint32_t salt, int blades, bool allowFlower) {
        if (isForbiddenZone(cx, cy, 0.5)) return;
        const Habitat ch = sampleHabitat(cx, cy);
        if (ch.lakeDist < 0.35 || ch.riverDist < 0.55 || ch.buildingClear < 1.0) return;
        if (ch.road.dist < ch.road.halfWidth + 0.28) return;
        if (ch.slopeDeg > 33.5) return;

        const double edgeT = std::clamp((ch.road.dist - ch.road.halfWidth - 0.28) / (ch.road.shoulderW + 1.8), 0.0, 1.0);
        const double edgeScale = 0.40 + 0.60 * edgeT;
        const double clumpR = 0.38 + 0.58 * edgeT;

        for (int b = 0; b < blades; ++b) {
            const double ang = hash01(ix + b * 17, iy, salt + 1u) * 2.0 * pi;
            const double rr = (b == 0) ? 0.0 : clumpR * std::sqrt(hash01(ix, iy + b * 23, salt + 2u));
            const double gx = cx + std::cos(ang) * rr;
            const double gy = cy + std::sin(ang) * rr;
            const Habitat h = (b == 0) ? ch : sampleHabitat(gx, gy);
            if (h.lakeDist < 0.30 || h.riverDist < 0.45 || h.road.dist < h.road.halfWidth + 0.24 || h.slopeDeg > 34.0) continue;

            const double rH = hash01(ix + b * 5, iy - b * 7, salt + 3u);
            const double rHue = hash01(ix + b, iy, salt + 4u);
            const double gh = (0.36 + 0.38 * rH) * edgeScale * (0.86 + 0.26 * h.moisture01);
            const uint32_t meta = packMeta(h.groundRGB, computeHue(h, MeadowGrass, gx, gy, rHue),
                                           computeWindExposure(h, false), false);
            meadow.push_back({{gx, gy, h.height - 0.025}, gh, ang, MeadowGrass, meta});
        }

        if (allowFlower && edgeT > 0.28 && ch.slopeDeg < 26.0) {
            // R9 收紧聚团噪声，形成成簇花团 + 绿草留白的自然节奏，避免等距均匀撒小黄花
            const double flowerBand = smoothNoise(cx, cy, 0.095, salt + 9u);
            if (flowerBand > 0.54) {
                const uint32_t flHue = flowerBandHue(cx, cy, hash01(ix, iy, salt + 12u));
                const uint32_t fMeta = packMeta(ch.groundRGB, flHue, computeWindExposure(ch, false), false);
                const double flH = (0.32 + 0.30 * hash01(ix, iy, salt + 10u)) * (0.76 + 0.24 * edgeT);
                const double fa = hash01(ix, iy, salt + 11u) * 2.0 * pi;
                meadow.push_back({{cx + 0.18, cy - 0.14, ch.height - 0.02}, flH, fa, Wildflower, fMeta});
                if (flowerBand > 0.68) {
                    const double fx2 = cx + 0.38 * std::cos(fa + 1.8), fy2 = cy + 0.38 * std::sin(fa + 1.8);
                    const Habitat fh2 = sampleHabitat(fx2, fy2);
                    if (fh2.lakeDist >= 0.35 && fh2.riverDist >= 0.55 && fh2.road.dist >= fh2.road.halfWidth + 0.35) {
                        meadow.push_back({{fx2, fy2, fh2.height - 0.02}, flH * 0.82, fa + 1.5, Wildflower, fMeta});
                    }
                }
            }
        }
    };

    // 7A. 全长主干道双侧路缘草花带
    {
        constexpr double yStep = 2.6;
        for (int32_t iy = 0; iy <= int32_t(8840.0 / yStep); ++iy) {
            const double y = -4420.0 + iy * yStep;
            const double rx = axis(y);
            for (int side : {-1, 1}) {
                for (int band = 0; band < 2; ++band) {
                    const double baseOff = band == 0 ? 6.25 : 9.40;
                    const double spanOff = band == 0 ? 2.60 : 5.40;
                    const double d = baseOff + hash01(iy, side * 11 + band, 5101u) * spanOff;
                    const double x = rx + side * d;
                    const double py = y + (hash01(iy, side * 13 + band, 5102u) - 0.5) * yStep;
                    const int blades = (band == 0) ? 2 : 3;
                    spawnMeadowClump(x, py, iy, side * 7 + band, 5200u + uint32_t(band * 31), blades, band == 1);
                }
                if (hash01(iy, side * 29, 5190u) < 0.05) {
                    const double d = 9.15 + hash01(iy, side * 31, 5191u) * 3.2;
                    const double x = rx + side * d;
                    const Habitat h = sampleHabitat(x, y);
                    if (h.lakeDist > 0.8 && h.riverDist > 1.2 && h.buildingClear > 1.5 &&
                        h.road.dist > h.road.halfWidth + h.road.shoulderW + 0.45) {
                        const double rkH = 0.20 + 0.30 * hash01(iy, side * 37, 5192u);
                        understory.push_back({{x, y, h.height - 0.12}, rkH,
                                              hash01(iy, side, 5193u) * 6.28, ForestRock,
                                              packMeta(h.groundRGB, 12u, 0u, false)});
                    }
                }
            }
        }
    }

    // 7B. 重点电影分镜观赏区精细草海与野花覆盖（L1 古道 / L2 拱桥 / L3 瀑布溪谷 / L5-L6 雄奇山川）
    auto scanFocusMeadow = [&](double yMin, double yMax, double dxMin, double dxMax, double step, uint32_t salt) {
        const int32_t ny = int32_t((yMax - yMin) / step);
        const int32_t nx = int32_t((dxMax - dxMin) / step);
        for (int32_t iy = 0; iy <= ny; ++iy) {
            const double cy = yMin + iy * step;
            const double rx = axis(cy);
            for (int32_t ix = 0; ix <= nx; ++ix) {
                const double x = rx + dxMin + ix * step + (hash01(ix, iy, salt) - 0.5) * step * 0.82;
                const double y = cy + (hash01(ix, iy, salt + 1u) - 0.5) * step * 0.82;
                if (isForbiddenZone(x, y, 0.5)) continue;
                const Habitat h = sampleHabitat(x, y);
                if (h.lakeDist < 0.6 || h.riverDist < 0.6 || h.buildingClear < 1.2) continue;

                if (h.slopeDeg >= 21.0 && h.slopeDeg <= 35.0) {
                    if (h.road.dist > h.road.halfWidth + h.road.shoulderW + 0.55 && hash01(ix, iy, salt + 2u) < 0.09) {
                        const double rkH = 0.28 + 0.62 * std::pow(hash01(ix, iy, salt + 3u), 1.3);
                        understory.push_back({{x, y, h.height - 0.16}, rkH,
                                              hash01(ix, iy, salt + 4u) * 6.28, ForestRock,
                                              packMeta(h.groundRGB, 12u, 0u, false)});
                        spawnRockSkirt(x, y, rkH, ix, iy, salt + 70u, false);
                    }
                    continue;
                }
                if (h.slopeDeg > 35.0) continue;

                const bool nearSpur = h.road.isSpur && h.road.dist >= h.road.halfWidth + 0.28 &&
                                      h.road.dist <= h.road.halfWidth + h.road.shoulderW + 10.0;
                const double clumpField = smoothNoise(x, y, 0.075, salt + 6u);
                if (nearSpur) {
                    spawnMeadowClump(x, y, ix, iy, salt + 20u, 3, true);
                } else if (h.road.dist > h.road.halfWidth + 0.55 && clumpField > 0.22) {
                    const int blades = (clumpField > 0.55) ? 3 : 2;
                    spawnMeadowClump(x, y, ix, iy, salt + 40u, blades, true);
                }
            }
        }
    };

    // 重点 1：L1 樱金古道与 L7 星辉秘境（r9_godrays_avenue / r9_twilight_bridge 大幅加密消除路侧裸地）
    scanFocusMeadow(-3440.0, -2800.0, -85.0, 125.0, 1.85, 6100u);
    // 重点 2：L3 瀑布溪谷两侧与 L4 湖湾外缘草坡（r9_river_falls / r9_bird_to_eye / r9_flora_closeup 浓密丝绒草海！）
    scanFocusMeadow(-2920.0, -2520.0, -250.0, 110.0, 1.75, 6200u);
    // 重点 3：L5 天穹巨石拱门与 L6 浮空岛群下方山谷加密花草灌丛（r9_valley_arch 彻底告别光秃泥坡！）
    scanFocusMeadow(200.0, 900.0, -260.0, 150.0, 2.35, 6300u);

    // ------------------------------------------------------------------
    // 8. “自然侵入人工砖石”砖缝微生态（L1/L2 青石古道两缘、桥头石阶角与符文灯柱基座）
    //    刻意把低矮贴地的嫩青侵入草簇、小三叶草/苔藓花点限定在 dist ∈ [halfWidth-0.65m, halfWidth+1.8m]
    //    与灯柱石脚周围，绝不长在路面中央阻挡行走，让“人为砌砖 × 大自然入侵”质感真实自然！
    // ------------------------------------------------------------------
    {
        auto emitStoneInvasion = [&](double x, double y, int32_t ix, int32_t iy, uint32_t salt, bool allowFlower) {
            if (isForbiddenZone(x, y, 0.4)) return;
            const Habitat h = sampleHabitat(x, y);
            if (h.lakeDist < 0.3 || h.riverDist < 0.4 || h.slopeDeg > 30.0) return;
            const double d = h.road.dist;
            const bool inEdgeBand = (d >= h.road.halfWidth - 0.65 && d <= h.road.halfWidth + 1.80);
            if (!inEdgeBand) return;
            // 桥跨正中（y ∈ [-2833, -2807]）留给 @vine-master 的桥侧爬山虎，避免桥面草簇悬空浮在护栏外
            if (std::abs(x - bridgeCenterX) < 9.5 && std::abs(y - bridgeCenterY) < bridgeHalfSpan - 1.0) return;
            // 越靠砖缝内缘（d < halfWidth）越低矮贴地，外缘过渡自然
            const double inward = std::clamp((h.road.halfWidth + 0.85 - d) / 1.50, 0.0, 1.0);
            const double gh = (0.11 + 0.12 * hash01(ix, iy, salt + 1u)) * (1.0 - 0.25 * inward);
            const uint32_t mossHue = uint32_t(hashU32(ix, iy, salt + 2u) % 4u); // 湿润翡翠嫩绿
            const uint32_t meta = packMeta(h.groundRGB, mossHue, 1u, true);     // understory=true 标记低矮侵入草
            meadow.push_back({{x, y, h.height - 0.025}, gh, hash01(ix, iy, salt + 3u) * 2.0 * pi, MeadowGrass, meta});
            if (allowFlower && hash01(ix, iy, salt + 4u) < 0.16) {
                // 伴生小三叶草/白黄花点需二次校验不越过路面内缘（dist >= halfWidth - 0.65m）
                const double fx = x + 0.09, fy = y - 0.08;
                const auto fRoad = roadQuery(fx, fy);
                if (fRoad.dist >= fRoad.halfWidth - 0.60) {
                    const uint32_t fHue = (hashU32(ix, iy, salt + 5u) & 1u) ? 2u : 3u;
                    const uint32_t fMeta = packMeta(h.groundRGB, fHue, 1u, true);
                    meadow.push_back({{fx, fy, h.height - 0.02}, 0.12 + 0.06 * hash01(ix, iy, salt + 6u),
                                      hash01(ix, iy, salt + 7u) * 2.0 * pi, Wildflower, fMeta});
                }
            }
        };

        // 8A. L1/L2 青石板古道两缘与石阶角（y ∈ [-3520, -2460]，噪波控制稀疏聚落感，绝不排成机械绿化带）
        constexpr double edgeStep = 1.15;
        for (int32_t iy = 0; iy <= int32_t(1060.0 / edgeStep); ++iy) {
            const double y = -3520.0 + iy * edgeStep;
            const double rx = axis(y);
            for (int side : {-1, 1}) {
                const double patchMask = smoothNoise(rx + side * 6.0, y, 0.11, 9301u);
                if (patchMask < 0.36 && hash01(iy, side + 5, 9302u) > 0.35) continue;
                const int tufts = (patchMask > 0.66) ? 3 : 2;
                for (int k = 0; k < tufts; ++k) {
                    const double off = 5.28 + hash01(iy + k * 7, side * 13, 9303u) * 2.28; // ∈ [5.28, 7.56] ⊂ [5.22, 7.67]
                    const double x = rx + side * off;
                    const double py = y + (hash01(iy, side * 19 + k, 9304u) - 0.5) * edgeStep;
                    emitStoneInvasion(x, py, iy, side * 31 + k, 9310u, k == 0);
                }
            }
        }

        // 8B. 符文水晶灯柱基座周边侵入草与苔花点（绕每盏灯柱石脚 0.56..1.25m 自然环绕）
        for (size_t li = 0; li < lanterns.size(); ++li) {
            const V& lp = lanterns[li];
            // 桥头 4 盏灯柱位于桥面石台上方，避免草簇长到桥墩外侧虚空
            if (std::abs(lp.y - bridgeCenterY) < bridgeHalfSpan + 1.0 && std::abs(lp.x - bridgeCenterX) < 10.0) continue;
            const int ringN = 6;
            for (int k = 0; k < ringN; ++k) {
                const double ang = k * (2.0 * pi / ringN) + hash01(int32_t(li), k, 9401u) * 0.7;
                const double rad = 0.58 + 0.64 * hash01(int32_t(li) * 3, k + 7, 9402u);
                const double x = lp.x + std::cos(ang) * rad;
                const double y = lp.y + std::sin(ang) * rad;
                const Habitat h = sampleHabitat(x, y);
                // 即使灯柱基座外圈略超 halfWidth+1.8m，只要不进路面中央依然允许生长贴柱脚侵入草
                if (h.road.dist < h.road.halfWidth - 0.65 || h.lakeDist < 0.3 || h.riverDist < 0.4) continue;
                const double gh = 0.12 + 0.13 * hash01(int32_t(li), k + 11, 9403u);
                const uint32_t mossHue = uint32_t(hashU32(int32_t(li), k, 9404u) % 4u);
                meadow.push_back({{x, y, h.height - 0.025}, gh, ang, MeadowGrass, packMeta(h.groundRGB, mossHue, 1u, true)});
                if (k == 0 || k == 3) {
                    meadow.push_back({{x + std::cos(ang + 0.5) * 0.10, y + std::sin(ang + 0.5) * 0.10, h.height - 0.02},
                                      0.13 + 0.06 * hash01(int32_t(li), k + 19, 9405u), ang + 0.8, Wildflower,
                                      packMeta(h.groundRGB, (k == 0) ? 2u : 3u, 1u, true)});
                }
            }
        }
    }

    // 按固定顺序写出 5 个生态 Part，全部遵守非空与 tone ∈ [0,1] 契约
    emitFloraPart(w, "F01.BiomeCanopy", canopy);
    emitFloraPart(w, "F01.BiomeUnderstory", understory);
    emitFloraPart(w, "F01.BiomeWetland", wetland);
    emitFloraPart(w, "F01.BiomeMeadow", meadow);
    emitFloraPart(w, "F01.BiomeDreamSpecial", dreamSpecial);
}

} // namespace ain
