// R9 次世代 6 套高精全不透明 3D 实体地被资产生成器（零第三方依赖 C++17）
// 彻底淘汰旧版低模三角片草、平贴五边形纸花与方块低模溪石！
// 产出 6 套资产至 Art/People/Flora_R9/（可选 OBJ 对照，glTF 2.0 无损进 UE 5.9 Interchange -> /Game/Runtime/FloraR9/）：
//   1. SM_R9_GrassClump  (~352t): 30 片弧弯 V 槽剑叶簇 + 4 支轻盈点头草穗（深根绿 AO -> 嫩梢金绿）
//   2. SM_R9_Wildflower  (~528t): 5 朵立体微碗多瓣野花 + 2 半开花蕾 + 绿萼 + 穹顶花蕊 + 弯弧管茎 + 基部叶丛
//   3. SM_R9_ReedClump   (~466t): 7 支优雅弧弯水岸芦苇管茎 + 5 支多层立体羽毛苇穗 + 24 片垂弧细长芦叶
//   4. SM_R9_WaterLily   (~346t): 3 片真实 V 形裂口与微翘叶缘浮水睡莲叶 + 多层盛放立体莲花（含嫩黄花蕊）+ 1 花蕾
//   5. SM_R9_GlowFlora   (~434t): 5 株高低错落奇幻微光伞菌（圆润曲面菌盖+褶皱发光菌褶+弯弧菌柄+基部绒苔与幼蕨）
//   6. SM_R9_MossRock    (720t):  6 阶测地线多平面劈裂风化片岩雕塑溪石/峡谷岩块（棱角层理 + 裂隙 AO + 顶面苔阶）
//
// 严格冻结的数据契约（与 M_R8_FoliageOpaque / M_R9_MossRock 完全对齐）：
// - 全不透明实体几何（BLEND_OPAQUE，零 Alpha-Mask，零 PDO），支持 HISM 共享实例化；
// - VertexColor.A 恒固定写 255（绝不占用 Alpha，杜绝 Nanite Voxels 静默覆写隐患）：
//   - R: 部件语义分区 & 个体色偏（同部件内独立顶点绝不跨部件插值，确保花瓣/花蕊/绿萼/菌褶/绒苔边界锐利！）
//   - G: 根部/内膛/岩隙烘焙深度 AO（深暗 40..95 -> 受光外梢 220..255，同时协同驱动 MossRock 顶面青苔）
//   - B: 根部锁死的风场柔性权重（贴地茎根与岩石严格为 0，防微风撕脱或飘移！）
// - UV0 ∈ [0, 1]：v=0.0 根/柄基 -> v=1.0 梢/瓣缘，供比尔-朗伯物理透光与叶脉/条纹法线无缝采样。

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <filesystem>
#include <utility>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kGoldenAngle = 2.39996322972865332;

struct Vec2 {
    double x = 0, y = 0;
};

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

struct Vec4 {
    double x = 0, y = 0, z = 0, w = 1;
};

inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(const Vec3& a, const Vec3& fallback = {0, 0, 1}) {
    double l = length(a);
    return (l > 1e-12) ? (a / l) : fallback;
}
inline double clampd(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
inline double smoothstep(double e0, double e1, double x) {
    double t = clampd((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
inline uint8_t toU8(double v) { return static_cast<uint8_t>(std::lround(clampd(v, 0.0, 1.0) * 255.0)); }

// 确定性 SplitMix64 伪随机，保证跨机器字节级可复现
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed ? seed : 0x9E3779B97F4A7C15ULL) {}
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double u01() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * u01(); }
};

inline void makeBasis(const Vec3& dir, Vec3& right, Vec3& up) {
    Vec3 d = normalize(dir);
    Vec3 ref = (std::fabs(d.z) < 0.92) ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    right = normalize(cross(ref, d));
    up = normalize(cross(d, right));
}

inline void transportBasis(const Vec3& prevT, const Vec3& nextT, Vec3& right, Vec3& up) {
    Vec3 axis = cross(prevT, nextT);
    double s = length(axis);
    double c = clampd(dot(prevT, nextT), -1.0, 1.0);
    if (s > 1e-6) {
        Vec3 k = axis / s;
        auto rot = [&](const Vec3& v) {
            return v * c + cross(k, v) * s + k * (dot(k, v) * (1.0 - c));
        };
        right = normalize(rot(right));
    }
    up = normalize(cross(nextT, right));
    right = normalize(cross(up, nextT));
}

// 3D 值噪声与 FBM（用于雕塑风化岩石棱角起伏与绒苔凹凸，零依赖无规则条纹）
inline double hash3(int x, int y, int z, uint32_t salt) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u
               + uint32_t(z) * 2147483647u + salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return double((h ^ (h >> 16)) & 0xFFFFFFu) / double(0x1000000u);
}

inline double noise3(const Vec3& p, uint32_t salt) {
    int ix = int(std::floor(p.x)), iy = int(std::floor(p.y)), iz = int(std::floor(p.z));
    double fx = p.x - ix, fy = p.y - iy, fz = p.z - iz;
    auto fade = [](double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); };
    double ux = fade(fx), uy = fade(fy), uz = fade(fz);
    double c000 = hash3(ix, iy, iz, salt),     c100 = hash3(ix + 1, iy, iz, salt);
    double c010 = hash3(ix, iy + 1, iz, salt), c110 = hash3(ix + 1, iy + 1, iz, salt);
    double c001 = hash3(ix, iy, iz + 1, salt), c101 = hash3(ix + 1, iy, iz + 1, salt);
    double c011 = hash3(ix, iy + 1, iz + 1, salt), c111 = hash3(ix + 1, iy + 1, iz + 1, salt);
    double x00 = lerpd(c000, c100, ux), x10 = lerpd(c010, c110, ux);
    double x01 = lerpd(c001, c101, ux), x11 = lerpd(c011, c111, ux);
    return lerpd(lerpd(x00, x10, uy), lerpd(x01, x11, uy), uz);
}

inline double fbm3(const Vec3& p, int octaves, uint32_t salt) {
    double sum = 0.0, amp = 0.5, norm = 0.0;
    Vec3 q = p;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise3(q, salt + uint32_t(i) * 37u);
        norm += amp;
        q = q * 2.07 + Vec3{13.1, 7.7, 19.3};
        amp *= 0.5;
    }
    return sum / std::max(norm, 1e-6);
}

struct Vertex {
    Vec3 p;
    Vec3 n = {0, 0, 1};
    Vec4 t = {1, 0, 0, 1};
    Vec2 uv = {0.5, 0.5};
    uint8_t r = 128, g = 255, b = 0, a = 255; // A 恒固定写 255！
};

struct Mesh {
    std::string name;
    std::string materialPath;
    double recommendedScaleDivisorM = 1.0; // 供 Dressing.inl 按 site.height 精确缩放的基准除数
    std::vector<Vertex> verts;
    std::vector<uint32_t> indices;

    uint32_t addVert(const Vertex& v) {
        verts.push_back(v);
        return static_cast<uint32_t>(verts.size() - 1);
    }
    void addTri(uint32_t i0, uint32_t i1, uint32_t i2) {
        indices.push_back(i0);
        indices.push_back(i1);
        indices.push_back(i2);
    }
    uint32_t triCount() const { return static_cast<uint32_t>(indices.size() / 3); }

    // 计算平滑面积加权法线，并可选与柔化目标法线混合（用于草丛/花瓣防背光黑刺）
    void computeSmoothNormals(size_t vStart = 0, double blendUp = 0.0, const Vec3& clumpCenter = {0, 0, 0}, double blendClump = 0.0) {
        size_t n = verts.size();
        if (vStart >= n) return;
        std::vector<Vec3> acc(n - vStart, {0, 0, 0});
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
            if (i0 < vStart || i1 < vStart || i2 < vStart) continue;
            Vec3 fn = cross(verts[i1].p - verts[i0].p, verts[i2].p - verts[i0].p);
            acc[i0 - vStart] += fn;
            acc[i1 - vStart] += fn;
            acc[i2 - vStart] += fn;
        }
        for (size_t i = vStart; i < n; ++i) {
            Vec3 gn = normalize(acc[i - vStart], verts[i].n);
            Vec3 out = gn;
            if (blendClump > 1e-4) {
                Vec3 cn = normalize((verts[i].p - clumpCenter) + Vec3{0, 0, 0.25}, {0, 0, 1});
                if (dot(out, cn) < 0.0) out = -out;
                out = normalize(out * (1.0 - blendClump) + cn * blendClump, cn);
            }
            if (blendUp > 1e-4) {
                if (out.z < 0.0) out = -out;
                out = normalize(out * (1.0 - blendUp) + Vec3{0, 0, 1} * blendUp, {0, 0, 1});
            }
            verts[i].n = out;
        }
    }

    // 按折角阈值自动拆边计算硬棱法线（专为雕塑岩块打造）：
    // 之所以按 36° 折角拆边而非全局平滑：全局平滑会把 720t 岩块的地质断棱全磨成圆润布丁球；
    // 拆边在不增加一个三角形的前提下，让每道劈裂山脊切出犀利明暗刃线，缓面依然保持顺滑过渡！
    void computeCreasedNormals(double creaseAngleDeg) {
        size_t triCnt = indices.size() / 3;
        if (triCnt == 0) return;
        double cosThresh = std::cos(creaseAngleDeg * kPi / 180.0);

        std::vector<Vec3> faceN(triCnt, {0, 0, 1});
        std::vector<Vec3> faceWeighted(triCnt, {0, 0, 0});
        std::vector<std::vector<size_t>> vertTris(verts.size());
        for (size_t t = 0; t < triCnt; ++t) {
            uint32_t i0 = indices[t * 3 + 0], i1 = indices[t * 3 + 1], i2 = indices[t * 3 + 2];
            Vec3 fn = cross(verts[i1].p - verts[i0].p, verts[i2].p - verts[i0].p);
            faceWeighted[t] = fn;
            faceN[t] = normalize(fn, {0, 0, 1});
            vertTris[i0].push_back(t);
            vertTris[i1].push_back(t);
            vertTris[i2].push_back(t);
        }

        std::vector<Vertex> newVerts;
        newVerts.reserve(verts.size() * 2);
        std::vector<uint32_t> newIndices(indices.size(), 0);

        for (size_t vi = 0; vi < verts.size(); ++vi) {
            const auto& adj = vertTris[vi];
            if (adj.empty()) continue;
            // 在每个顶点邻接三角里按法线夹角 <= creaseAngleDeg 聚类（连通分量）
            std::vector<int> group(adj.size(), -1);
            int gCnt = 0;
            for (size_t a = 0; a < adj.size(); ++a) {
                if (group[a] != -1) continue;
                int gid = gCnt++;
                group[a] = gid;
                std::vector<size_t> q = {a};
                for (size_t qi = 0; qi < q.size(); ++qi) {
                    size_t cur = q[qi];
                    for (size_t b = 0; b < adj.size(); ++b) {
                        if (group[b] != -1) continue;
                        if (dot(faceN[adj[cur]], faceN[adj[b]]) >= cosThresh) {
                            group[b] = gid;
                            q.push_back(b);
                        }
                    }
                }
            }
            for (int gid = 0; gid < gCnt; ++gid) {
                Vec3 nAcc = {0, 0, 0};
                for (size_t a = 0; a < adj.size(); ++a) {
                    if (group[a] == gid) nAcc += faceWeighted[adj[a]];
                }
                Vertex nv = verts[vi];
                nv.n = normalize(nAcc, verts[vi].n);
                uint32_t newVi = static_cast<uint32_t>(newVerts.size());
                newVerts.push_back(nv);
                for (size_t a = 0; a < adj.size(); ++a) {
                    if (group[a] != gid) continue;
                    size_t t = adj[a];
                    for (int c = 0; c < 3; ++c) {
                        if (indices[t * 3 + c] == vi) newIndices[t * 3 + c] = newVi;
                    }
                }
            }
        }
        verts = std::move(newVerts);
        indices = std::move(newIndices);
    }

    // 显式切线计算（Lengyel + Gram-Schmidt），保证 UE 5.9 开启 Explicit Tangents 零法线接缝
    void computeExplicitTangents() {
        std::vector<Vec3> tan1(verts.size(), {0, 0, 0});
        std::vector<Vec3> tan2(verts.size(), {0, 0, 0});
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
            const Vec3& p0 = verts[i0].p;
            const Vec3& p1 = verts[i1].p;
            const Vec3& p2 = verts[i2].p;
            const Vec2& w0 = verts[i0].uv;
            const Vec2& w1 = verts[i1].uv;
            const Vec2& w2 = verts[i2].uv;
            Vec3 e1 = p1 - p0, e2 = p2 - p0;
            double x1 = w1.x - w0.x, x2 = w2.x - w0.x;
            double y1 = w1.y - w0.y, y2 = w2.y - w0.y;
            double det = x1 * y2 - x2 * y1;
            if (std::fabs(det) < 1e-12) continue;
            double r = 1.0 / det;
            Vec3 sdir = (e1 * y2 - e2 * y1) * r;
            Vec3 tdir = (e2 * x1 - e1 * x2) * r;
            tan1[i0] += sdir; tan1[i1] += sdir; tan1[i2] += sdir;
            tan2[i0] += tdir; tan2[i1] += tdir; tan2[i2] += tdir;
        }
        for (size_t i = 0; i < verts.size(); ++i) {
            Vec3 n = normalize(verts[i].n);
            Vec3 t = tan1[i] - n * dot(n, tan1[i]);
            if (length(t) < 1e-8) {
                Vec3 dummyU, dummyV;
                makeBasis(n, dummyU, dummyV);
                t = dummyU;
            } else {
                t = normalize(t);
            }
            double sign = (dot(cross(n, t), tan2[i]) < 0.0) ? -1.0 : 1.0;
            verts[i].t = {t.x, t.y, t.z, sign};
        }
    }
};

struct FloraAudit {
    bool vcolAlphaAll255 = true;
    bool uv0InBounds = true;
    uint32_t degenCount = 0;
    uint8_t vcolGMin = 255, vcolGMax = 0;
    uint8_t rootBMax = 0;
    Vec3 bboxMin = {1e9, 1e9, 1e9};
    Vec3 bboxMax = {-1e9, -1e9, -1e9};
};

// 通用圆管曲线茎/柄扫掠（绝不共用跨部件顶点，根部严格锁死风重为 0）
void emitCurvedTube(Mesh& mesh, const std::vector<Vec3>& pts, const std::vector<double>& radii,
                    const std::vector<double>& aoVals, const std::vector<double>& windVals,
                    int sides, uint8_t partR, double vStart, double vEnd, bool capTip = false) {
    if (pts.size() < 2) return;
    Vec3 prevT = normalize(pts[1] - pts[0]);
    Vec3 right, up;
    makeBasis(prevT, right, up);
    std::vector<uint32_t> prevRing;

    for (size_t i = 0; i < pts.size(); ++i) {
        double t = double(i) / double(pts.size() - 1);
        Vec3 curT = (i == 0) ? normalize(pts[1] - pts[0])
                  : (i + 1 == pts.size()) ? normalize(pts[i] - pts[i - 1])
                  : normalize(pts[i + 1] - pts[i - 1]);
        if (i > 0) transportBasis(prevT, curT, right, up);
        prevT = curT;

        std::vector<uint32_t> ring;
        ring.reserve(sides);
        for (int s = 0; s < sides; ++s) {
            double ang = double(s) * (2.0 * kPi / double(sides));
            Vec3 rad = right * std::cos(ang) + up * std::sin(ang);
            Vertex v;
            v.p = pts[i] + rad * radii[i];
            v.n = rad;
            v.uv = {clampd(double(s) / double(sides), 0.02, 0.98), clampd(lerpd(vStart, vEnd, t), 0.0, 1.0)};
            v.r = partR;
            v.g = toU8(aoVals[i]);
            v.b = toU8(windVals[i]);
            v.a = 255;
            ring.push_back(mesh.addVert(v));
        }
        if (i > 0) {
            for (int s = 0; s < sides; ++s) {
                int sn = (s + 1) % sides;
                mesh.addTri(prevRing[s], prevRing[sn], ring[sn]);
                mesh.addTri(prevRing[s], ring[sn], ring[s]);
            }
        }
        prevRing = std::move(ring);
    }
    if (capTip) {
        Vec3 tipDir = normalize(pts.back() - pts[pts.size() - 2]);
        Vertex tip;
        tip.p = pts.back() + tipDir * (radii.back() * 1.1);
        tip.n = tipDir;
        tip.uv = {0.5, clampd(vEnd, 0.0, 1.0)};
        tip.r = partR;
        tip.g = toU8(aoVals.back());
        tip.b = toU8(windVals.back());
        tip.a = 255;
        uint32_t ti = mesh.addVert(tip);
        for (int s = 0; s < sides; ++s) {
            mesh.addTri(prevRing[s], prevRing[(s + 1) % sides], ti);
        }
    }
}

// 通用 3D 弧弯剑叶/带叶（支持下段 V 槽折痕 + 4 段丝滑抛物下垂弧，彻底告别低模尖三角！）
void emitCurvedBlade(Mesh& mesh, const Vec3& basePos, const Vec3& outDir, double heightM, double archOutM,
                     double baseW, double droopTipM, bool vTrough, uint8_t shadeR,
                     double rootAO, double tipAO, double maxWind, double rootLockZ = 0.035) {
    Vec3 dirH = normalize({outDir.x, outDir.y, 0.0}, {1, 0, 0});
    Vec3 side = {-dirH.y, dirH.x, 0.0};
    // 4 段 5 排纵向剖面（基 -> 下腹微满 -> 中段舒展 -> 上弯 -> 柔细梢尖）
    const double tRow[5] = {0.0, 0.25, 0.54, 0.80, 1.0};
    const double wMul[5] = {0.92, 1.04, 0.82, 0.44, 0.0};

    auto posAt = [&](double t) -> Vec3 {
        // 顺滑抛物弓弧：起根挺拔，中上段随重力优雅外弯并轻垂叶梢
        double horiz = archOutM * std::pow(t, 1.48);
        double vert = heightM * (1.26 * t - 0.26 * t * t) - droopTipM * std::pow(t, 3.0);
        return basePos + dirH * horiz + Vec3{0, 0, vert};
    };

    std::array<std::vector<uint32_t>, 5> rows;
    for (int r = 0; r < 5; ++r) {
        double t = tRow[r];
        Vec3 c = posAt(t);
        Vec3 tang = normalize(posAt(std::min(1.0, t + 0.03)) - posAt(std::max(0.0, t - 0.03)), {0, 0, 1});
        Vec3 bUp = normalize(cross(side, tang), {0, 0, 1});
        double hw = baseW * wMul[r];
        double ao = lerpd(rootAO, tipAO, std::pow(t, 0.78));
        // 贴地根部严格锁死风重=0，向上平滑释放，防根部滑移
        double wind = (c.z <= rootLockZ) ? 0.0 : clampd(maxWind * std::pow(t, 1.55), 0.0, 1.0);

        auto addV = [&](const Vec3& p, double u) -> uint32_t {
            Vertex v;
            v.p = p;
            v.n = normalize(bUp * 0.45 + Vec3{0, 0, 0.55}, {0, 0, 1});
            v.uv = {clampd(u, 0.02, 0.98), clampd(t, 0.0, 1.0)};
            v.r = shadeR;
            v.g = toU8(ao);
            v.b = toU8(wind);
            v.a = 255;
            return mesh.addVert(v);
        };

        if (r == 4) {
            rows[r].push_back(addV(c, 0.5));
        } else if (vTrough && r <= 2) {
            // 下中段真实植物 V 形中脉凹槽（左右叶缘微微上翘 18% 宽度），近景高光极具真实草叶立体感
            double troughLift = hw * 0.26 * (1.0 - 0.35 * t);
            rows[r].push_back(addV(c - side * hw + bUp * troughLift, 0.08));
            rows[r].push_back(addV(c - bUp * (troughLift * 0.35), 0.50));
            rows[r].push_back(addV(c + side * hw + bUp * troughLift, 0.92));
        } else {
            rows[r].push_back(addV(c - side * hw, 0.12));
            rows[r].push_back(addV(c + side * hw, 0.88));
        }
    }

    // 缝合相邻横排（支持 3->3, 3->2, 2->2, 2->1 无退化拓扑）
    for (int r = 0; r < 4; ++r) {
        const auto& a = rows[r];
        const auto& b = rows[r + 1];
        if (a.size() == 3 && b.size() == 3) {
            mesh.addTri(a[0], a[1], b[1]); mesh.addTri(a[0], b[1], b[0]);
            mesh.addTri(a[1], a[2], b[2]); mesh.addTri(a[1], b[2], b[1]);
        } else if (a.size() == 3 && b.size() == 2) {
            mesh.addTri(a[0], a[1], b[0]);
            mesh.addTri(a[1], b[1], b[0]);
            mesh.addTri(a[1], a[2], b[1]);
        } else if (a.size() == 2 && b.size() == 2) {
            mesh.addTri(a[0], a[1], b[1]);
            mesh.addTri(a[0], b[1], b[0]);
        } else if (a.size() == 2 && b.size() == 1) {
            mesh.addTri(a[0], a[1], b[0]);
        }
    }
}

// 通用 3D 拱弧微碗花瓣 / 萼片（5 顶点 4 三角：基部收窄 -> 饱满微碗中肩 -> 圆润外缘，绝非硬直平板！）
void emitCuppedPetal(Mesh& mesh, const Vec3& origin, const Vec3& radDir, const Vec3& sideDir, const Vec3& cupUp,
                     double len, double wid, double cupLift, double rimCurve,
                     uint8_t partR, double baseAO, double tipAO, double windBase, double windTip) {
    auto addV = [&](const Vec3& p, double u, double vC, double ao, double w) -> uint32_t {
        Vertex v;
        v.p = p;
        v.n = cupUp;
        v.uv = {clampd(u, 0.02, 0.98), clampd(vC, 0.02, 0.99)};
        v.r = partR;
        v.g = toU8(ao);
        v.b = toU8(w);
        v.a = 255;
        return mesh.addVert(v);
    };
    Vec3 pBase = origin;
    Vec3 pMidL = origin + radDir * (len * 0.54) - sideDir * (wid * 0.52) + cupUp * (cupLift * 0.68);
    Vec3 pMidR = origin + radDir * (len * 0.54) + sideDir * (wid * 0.52) + cupUp * (cupLift * 0.68);
    Vec3 pTipL = origin + radDir * (len * 0.98) - sideDir * (wid * 0.24) + cupUp * (cupLift + rimCurve);
    Vec3 pTipR = origin + radDir * (len * 0.98) + sideDir * (wid * 0.24) + cupUp * (cupLift + rimCurve);

    uint32_t i0 = addV(pBase, 0.50, 0.05, baseAO, windBase);
    uint32_t i1 = addV(pMidL, 0.12, 0.55, lerpd(baseAO, tipAO, 0.55), lerpd(windBase, windTip, 0.55));
    uint32_t i2 = addV(pMidR, 0.88, 0.55, lerpd(baseAO, tipAO, 0.55), lerpd(windBase, windTip, 0.55));
    uint32_t i3 = addV(pTipL, 0.32, 0.96, tipAO, windTip);
    uint32_t i4 = addV(pTipR, 0.68, 0.96, tipAO, windTip);

    mesh.addTri(i0, i1, i3);
    mesh.addTri(i0, i3, i4);
    mesh.addTri(i0, i4, i2);
    // 补上轻微碗底中心折面让微碗饱满圆润
    mesh.addTri(i1, i2, i3);
    // 等等：上面 i0-i1-i3, i0-i3-i4, i0-i4-i2 已经无缝铺满五边形 (i0,i1,i3,i4,i2)，不能重复重叠！改用 4 三角对称中肋拓扑！
    mesh.indices.resize(mesh.indices.size() - 12);
    // 重建无重叠 4 三角中脊拱碗（增加 1 个微凹中脊点 pMidC，令每片花瓣呈现真瓷器微碗凹度！）
    Vec3 pMidC = origin + radDir * (len * 0.52) + cupUp * (cupLift * 0.36);
    uint32_t iC = addV(pMidC, 0.50, 0.52, lerpd(baseAO, tipAO, 0.50), lerpd(windBase, windTip, 0.50));
    mesh.addTri(i0, i1, iC);
    mesh.addTri(i0, iC, i2);
    mesh.addTri(i1, i3, iC);
    mesh.addTri(iC, i3, i4);
    mesh.addTri(iC, i4, i2);
}

// 紧凑 3D 拱弧小叶（6 顶点 4 三角：基点 + 中左/中右 + 尖，用于基部小叶与茎叶）
void emitSmallLeaf(Mesh& mesh, const Vec3& origin, const Vec3& dirInit, double len, double wid,
                   double archDrop, uint8_t partR, double baseAO, double tipAO, double windBase, double windTip) {
    Vec3 fwd = normalize(dirInit);
    Vec3 side = normalize(cross(fwd, {0, 0, 1}), {1, 0, 0});
    Vec3 up = normalize(cross(side, fwd));
    auto addV = [&](const Vec3& p, double u, double vC, double ao, double w) -> uint32_t {
        Vertex v;
        v.p = p;
        v.n = normalize(up * 0.55 + Vec3{0, 0, 0.45}, {0, 0, 1});
        v.uv = {clampd(u, 0.04, 0.96), clampd(vC, 0.04, 0.98)};
        v.r = partR;
        v.g = toU8(ao);
        // 贴近地表 0.03m 内严格锁死风重为 0，杜绝基部小叶尖端微风穿入土表
        v.b = toU8((p.z <= 0.03) ? 0.0 : w);
        v.a = 255;
        return mesh.addVert(v);
    };
    uint32_t b  = addV(origin, 0.50, 0.05, baseAO, windBase);
    uint32_t mL = addV(origin + fwd * (len * 0.45) - side * (wid * 0.50) + up * (wid * 0.14), 0.10, 0.48, lerpd(baseAO, tipAO, 0.5), lerpd(windBase, windTip, 0.45));
    uint32_t mC = addV(origin + fwd * (len * 0.45) - up * (wid * 0.04), 0.50, 0.48, lerpd(baseAO, tipAO, 0.45), lerpd(windBase, windTip, 0.45));
    uint32_t mR = addV(origin + fwd * (len * 0.45) + side * (wid * 0.50) + up * (wid * 0.14), 0.90, 0.48, lerpd(baseAO, tipAO, 0.5), lerpd(windBase, windTip, 0.45));
    uint32_t t  = addV(origin + fwd * len - Vec3{0, 0, archDrop}, 0.50, 0.98, tipAO, windTip);
    mesh.addTri(b, mL, mC);
    mesh.addTri(b, mC, mR);
    mesh.addTri(mL, t, mC);
    mesh.addTri(mC, t, mR);
}

// ============================================================================
// 1. SM_R9_GrassClump（~352t）：弧弯剑叶簇 + 4 支轻盈草穗
// 之所以用 V 槽中脉 + 4 段曲线下垂 + 柔和朝天团块法线：
// 彻底消灭旧版僵硬尖三角刺片，令草海近看叶弧分明、远看成丝绒光浪！
// ============================================================================
Mesh buildGrassClump() {
    Rng rng(2026122501ULL);
    Mesh m;
    m.name = "SM_R9_GrassClump";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_GrassClump";

    // 3 个舒展交织的子草心（0.13m 间距，整体覆盖直径 ~1.12m），密实铺满林间与坡地土缝，避免孤零稀草！
    const Vec3 subCenters[3] = {{0.0, 0.0, -0.04}, {0.13, 0.08, -0.04}, {-0.12, 0.09, -0.04}};

    // 12 片主视觉 V 槽弧弯纤细剑叶（12 tris/片 = 144 tris）
    for (int i = 0; i < 12; ++i) {
        const Vec3& sc = subCenters[i % 3];
        double az = double(i) * kGoldenAngle + rng.range(-0.22, 0.22);
        double rr = rng.range(0.01, 0.16);
        Vec3 base = sc + Vec3{std::cos(az) * rr, std::sin(az) * rr, 0.0};
        Vec3 outDir = {std::cos(az + rng.range(-0.22, 0.22)), std::sin(az + rng.range(-0.22, 0.22)), 0.0};
        double h = rng.range(0.38, 0.56);
        double archOut = h * rng.range(0.52, 0.92);
        double baseW = rng.range(0.013, 0.019); // 纤细柔长草丝，近景绝无粗宽塑料片感
        double droop = h * rng.range(0.16, 0.34);
        uint8_t rCol = toU8(rng.range(0.06, 0.66));
        emitCurvedBlade(m, base, outDir, h, archOut, baseW, droop, true, rCol, 0.20, 0.98, rng.range(0.75, 1.00), 0.04);
    }

    // 28 片茂密交织纤细填充草叶（7 tris/片 = 196 tris，合计 40 片细叶织成绵密阳光绒毯！）
    for (int i = 0; i < 28; ++i) {
        const Vec3& sc = subCenters[(i + 1) % 3];
        double az = double(i) * (2.0 * kPi / 28.0) + rng.range(-0.20, 0.20);
        double rr = rng.range(0.02, 0.28);
        Vec3 base = sc + Vec3{std::cos(az) * rr, std::sin(az) * rr, 0.0};
        Vec3 outDir = {std::cos(az + rng.range(-0.26, 0.26)), std::sin(az + rng.range(-0.26, 0.26)), 0.0};
        double h = rng.range(0.22, 0.44);
        double archOut = h * rng.range(0.68, 1.18);
        double baseW = rng.range(0.011, 0.017);
        double droop = h * rng.range(0.18, 0.38);
        uint8_t rCol = toU8(rng.range(0.04, 0.64));
        emitCurvedBlade(m, base, outDir, h, archOut, baseW, droop, false, rCol, 0.18, 0.94, rng.range(0.60, 0.92), 0.04);
    }

    // 3 支挺出草冠的轻盈点头金草穗（每支 18 tris = 54 tris；总计 144+196+54=394t <= 420t！）
    for (int i = 0; i < 3; ++i) {
        double az = double(i) * (2.0 * kPi / 3.0) + 0.55 + rng.range(-0.30, 0.30);
        Vec3 dirH = {std::cos(az), std::sin(az), 0.0};
        Vec3 side = {-dirH.y, dirH.x, 0.0};
        Vec3 base = Vec3{std::cos(az) * 0.08, std::sin(az) * 0.08, -0.035};
        double culmH = rng.range(0.46, 0.58);
        double lean = culmH * rng.range(0.32, 0.52);

        // 3 段纤细草秆（6 tris）
        Vec3 p0 = base;
        Vec3 p1 = base + dirH * (lean * 0.25) + Vec3{0, 0, culmH * 0.42};
        Vec3 p2 = base + dirH * (lean * 0.66) + Vec3{0, 0, culmH * 0.80};
        Vec3 p3 = base + dirH * lean + Vec3{0, 0, culmH * 0.94};
        Vec3 pts[4] = {p0, p1, p2, p3};
        double ws[4] = {0.0045, 0.0038, 0.0028, 0.0020};
        double aos[4] = {0.22, 0.58, 0.85, 0.96};
        double wds[4] = {0.0, 0.30, 0.72, 0.95};
        uint32_t prevL = 0, prevR = 0;
        for (int s = 0; s < 4; ++s) {
            Vertex vl, vr;
            vl.p = pts[s] - side * ws[s]; vr.p = pts[s] + side * ws[s];
            vl.n = vr.n = {0, 0, 1};
            vl.uv = {0.35, double(s) / 4.0}; vr.uv = {0.65, double(s) / 4.0};
            vl.r = vr.r = toU8(0.42);
            vl.g = vr.g = toU8(aos[s]);
            vl.b = vr.b = toU8(wds[s]);
            vl.a = vr.a = 255;
            uint32_t iL = m.addVert(vl), iR = m.addVert(vr);
            if (s > 0) {
                m.addTri(prevL, prevR, iR);
                m.addTri(prevL, iR, iL);
            }
            prevL = iL; prevR = iR;
        }
        // 点头金草穗（3 节交错立体小穗瓣，每瓣 4 tris = 12 tris；VCol.R ∈ [0.84..0.96] 触发暖金麦穗色！）
        Vec3 headDir = normalize(dirH * 0.86 - Vec3{0, 0, 0.38});
        for (int k = 0; k < 3; ++k) {
            double fk = double(k) / 3.0;
            Vec3 spBase = p3 + headDir * (0.045 * fk);
            double angOff = (k - 1) * 0.65;
            Vec3 sDir = normalize(headDir + side * (angOff * 0.42) + Vec3{0, 0, 0.16 - 0.12 * fk});
            emitSmallLeaf(m, spBase, sDir, rng.range(0.055, 0.078), rng.range(0.018, 0.026),
                          0.014, toU8(rng.range(0.84, 0.96)), 0.86, 1.00, 0.94, 1.00);
        }
    }

    // 柔和朝天团块法线融合，彻底消灭草叶背面黑刺，呈现吉卜力丝绒草浪光泽
    m.computeSmoothNormals(0, 0.56, {0, 0, 0.10}, 0.24);
    m.computeExplicitTangents();
    m.recommendedScaleDivisorM = 0.56;
    return m;
}

// ============================================================================
// 2. SM_R9_Wildflower（~580t）：3D 立体微碗多瓣野花序 + 绿萼 + 花蕊 + 弯弧细茎 + 基叶丛
// 之所以用顶点隔离的 VCol.R 分区（[0.02..0.28] 茎叶绿萼、[0.38..0.72] 碗瓣、[0.84..0.99] 金蕊）：
// 单套 HISM 即可同时呈现鲜绿枝叶、四色梦幻花瓣（借 PerInstanceRandom 在柔粉/天蓝/奶油白/暖金自然变化）与金黄花蕊！
// ============================================================================
Mesh buildWildflower() {
    Rng rng(2026122502ULL);
    Mesh m;
    m.name = "SM_R9_Wildflower";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_Wildflower";

    // (a) 8 片基部舒展卵形绿叶丛（每片 4 tris × 8 = 32 tris + 额外 4 片拱叶 = 48 tris）
    for (int i = 0; i < 10; ++i) {
        double az = double(i) * kGoldenAngle + rng.range(-0.20, 0.20);
        Vec3 root = {std::cos(az) * rng.range(0.01, 0.07), std::sin(az) * rng.range(0.01, 0.07), -0.02};
        Vec3 dir = normalize({std::cos(az) * 0.85, std::sin(az) * 0.85, rng.range(0.32, 0.68)});
        emitSmallLeaf(m, root, dir, rng.range(0.14, 0.24), rng.range(0.055, 0.088),
                      rng.range(0.03, 0.06), toU8(rng.range(0.06, 0.22)), 0.26, 0.84, 0.0, 0.42);
    }

    // (b) 5 朵盛放立体微碗主花 + 2 朵半开优雅副蕾（共 7 支弯弧管茎错落成束）
    struct StemSpec { double azDeg, radOff, height, lean, flowerR; bool isBud; };
    const StemSpec stems[7] = {
        {  18.0, 0.03, 0.48, 0.12, 0.095, false},
        { 132.0, 0.06, 0.43, 0.16, 0.088, false},
        { 246.0, 0.05, 0.39, 0.15, 0.084, false},
        {  76.0, 0.09, 0.34, 0.19, 0.078, false},
        { 312.0, 0.08, 0.32, 0.18, 0.074, false},
        { 188.0, 0.07, 0.28, 0.17, 0.056, true},
        {  42.0, 0.10, 0.25, 0.18, 0.052, true},
    };

    for (int si = 0; si < 7; ++si) {
        const auto& sp = stems[si];
        double az = sp.azDeg * kPi / 180.0 + rng.range(-0.14, 0.14);
        Vec3 dirH = {std::cos(az), std::sin(az), 0.0};
        Vec3 base = dirH * sp.radOff + Vec3{0, 0, -0.03};

        // 4 点 3 段优雅弯弧圆管花茎（18 tris）
        std::vector<Vec3> pts(4);
        std::vector<double> rads(4), aos(4), winds(4);
        for (int k = 0; k < 4; ++k) {
            double t = double(k) / 3.0;
            pts[k] = base + dirH * (sp.lean * std::pow(t, 1.55)) + Vec3{0, 0, sp.height * t};
            rads[k] = lerpd(0.0062, 0.0036, t);
            aos[k] = lerpd(0.24, 0.88, t);
            winds[k] = (pts[k].z <= 0.035) ? 0.0 : clampd(0.85 * std::pow(t, 1.6), 0.0, 1.0);
        }
        emitCurvedTube(m, pts, rads, aos, winds, 3, toU8(rng.range(0.08, 0.20)), 0.0, 0.65, false);

        // 茎腰处点缀 1 片纤小茎叶（4 tris）
        Vec3 midStem = pts[1] * 0.45 + pts[2] * 0.55;
        Vec3 slDir = normalize(dirH * 0.72 + Vec3{-dirH.y * (si % 2 ? 0.5 : -0.5), dirH.x * (si % 2 ? 0.5 : -0.5), 0.48});
        emitSmallLeaf(m, midStem, slDir, rng.range(0.075, 0.115), rng.range(0.028, 0.044),
                      0.018, toU8(rng.range(0.10, 0.24)), 0.55, 0.86, winds[1], winds[2]);

        // 花头坐标系：顺花茎微向外仰面承接阳光
        Vec3 headP = pts.back();
        Vec3 headUp = normalize(Vec3{dirH.x * 0.36, dirH.y * 0.36, 0.93});
        Vec3 pU, pV;
        makeBasis(headUp, pU, pV);
        double rot0 = rng.range(0.0, 2.0 * kPi);
        double wHead = winds.back();

        // 1) 绿色花萼托杯（5 片小尖萼，每片 2 tris = 10 tris；VCol.R=0.14 绿萼区）
        for (int c = 0; c < 5; ++c) {
            double ca = rot0 + (double(c) + 0.5) * (2.0 * kPi / 5.0);
            Vec3 rD = pU * std::cos(ca) + pV * std::sin(ca);
            Vec3 sD = -pU * std::sin(ca) + pV * std::cos(ca);
            double cLen = sp.flowerR * (sp.isBud ? 0.68 : 0.46);
            double cWid = sp.flowerR * 0.22;
            auto addC = [&](const Vec3& p, double u, double vC) {
                Vertex v; v.p = p; v.n = normalize(rD * 0.6 - headUp * 0.8);
                v.uv = {u, vC}; v.r = toU8(0.14); v.g = toU8(0.62); v.b = toU8(wHead); v.a = 255;
                return m.addVert(v);
            };
            uint32_t c0 = addC(headP - headUp * (sp.flowerR * 0.10), 0.5, 0.08);
            uint32_t cL = addC(headP + rD * (cLen * 0.55) - sD * cWid + headUp * (sp.flowerR * 0.02), 0.2, 0.55);
            uint32_t cR = addC(headP + rD * (cLen * 0.55) + sD * cWid + headUp * (sp.flowerR * 0.02), 0.8, 0.55);
            uint32_t cT = addC(headP + rD * cLen + headUp * (sp.flowerR * (sp.isBud ? 0.22 : 0.04)), 0.5, 0.95);
            m.addTri(c0, cL, cT);
            m.addTri(c0, cT, cR);
        }

        // 2) 立体微碗多瓣花冠（主花 6 瓣 / 副蕾 5 瓣，每瓣 5 tris 真实瓷碗弧度！VCol.R ∈ [0.44..0.68] 花瓣区）
        int nPetals = sp.isBud ? 5 : 6;
        uint8_t petalR = toU8(rng.range(0.45, 0.66));
        for (int p = 0; p < nPetals; ++p) {
            double pa = rot0 + double(p) * (2.0 * kPi / double(nPetals));
            Vec3 rD = pU * std::cos(pa) + pV * std::sin(pa);
            Vec3 sD = -pU * std::sin(pa) + pV * std::cos(pa);
            // 奇偶瓣微差抬角，形成天然叠瓦立体层次
            double stagger = (p % 2 == 0) ? 0.05 : -0.02;
            double lift = sp.flowerR * (sp.isBud ? 0.72 : (0.34 + stagger));
            double rimC = sp.flowerR * (sp.isBud ? 0.16 : -0.05); // 盛放花瓣外缘轻柔翻卷
            double pLen = sp.flowerR * (sp.isBud ? 0.86 : 1.02);
            double pWid = sp.flowerR * (sp.isBud ? 0.56 : 0.72); // 丰满圆润波斯菊/虞美人花瓣肩宽，消除星形缺口
            Vec3 pOrigin = headP + headUp * (0.004 + (p % 2) * 0.002);
            emitCuppedPetal(m, pOrigin, rD, sD, headUp, pLen, pWid, lift, rimC,
                            petalR, 0.74, 0.99, wHead, std::min(1.0, wHead + 0.12));
        }

        // 3) 立体穹顶花蕊（6 棱饱满金黄花粉圆丘，12 tris；VCol.R ∈ [0.88..0.96] 花蕊区）
        double domeR = sp.flowerR * (sp.isBud ? 0.22 : 0.30);
        double domeH = sp.flowerR * (sp.isBud ? 0.18 : 0.24);
        Vec3 domeBase = headP + headUp * 0.006;
        uint8_t stamR = toU8(rng.range(0.88, 0.96));
        auto addS = [&](const Vec3& p, const Vec3& n, double u, double vC, double ao) {
            Vertex v; v.p = p; v.n = n; v.uv = {u, vC}; v.r = stamR; v.g = toU8(ao); v.b = toU8(wHead); v.a = 255;
            return m.addVert(v);
        };
        uint32_t apex = addS(domeBase + headUp * domeH, headUp, 0.5, 0.95, 1.0);
        uint32_t ringMid[6], ringBot[6];
        for (int k = 0; k < 6; ++k) {
            double a = rot0 + double(k) * (2.0 * kPi / 6.0);
            Vec3 d = pU * std::cos(a) + pV * std::sin(a);
            ringBot[k] = addS(domeBase + d * domeR, normalize(d * 0.8 + headUp * 0.5), 0.5 + 0.4 * std::cos(a), 0.25, 0.80);
            ringMid[k] = addS(domeBase + d * (domeR * 0.68) + headUp * (domeH * 0.72), normalize(d * 0.5 + headUp * 0.86), 0.5 + 0.3 * std::cos(a), 0.65, 0.94);
        }
        for (int k = 0; k < 6; ++k) {
            int kn = (k + 1) % 6;
            m.addTri(ringBot[k], ringBot[kn], ringMid[kn]);
            m.addTri(ringBot[k], ringMid[kn], ringMid[k]);
            m.addTri(ringMid[k], ringMid[kn], apex);
        }
    }

    m.computeSmoothNormals(0, 0.30, {0, 0, 0.22}, 0.16);
    m.computeExplicitTangents();
    m.recommendedScaleDivisorM = 0.52;
    return m;
}

// ============================================================================
// 3. SM_R9_ReedClump（~466t）：水岸优雅弧弯细长芦苇 + 蓬松立体羽毛苇穗
// 专供缝合河岸与湖滨水陆边界，根部深埋至 -0.16m 杜绝河滩浮根！
// ============================================================================
Mesh buildReedClump() {
    Rng rng(2026122503ULL);
    Mesh m;
    m.name = "SM_R9_ReedClump";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_ReedClump";

    // 7 支高挑优雅弧弯芦苇圆管茎（每支 4 段 3 棱 = 24 tris × 7 = 168 tris）
    const double stalkH[7]    = {1.82, 1.70, 1.60, 1.50, 1.42, 1.32, 1.20};
    const double stalkLean[7] = {0.48, 0.56, 0.44, 0.60, 0.50, 0.54, 0.46};
    std::vector<Vec3> midAnchors;
    std::vector<Vec3> midDirs;

    for (int i = 0; i < 7; ++i) {
        double az = double(i) * kGoldenAngle + rng.range(-0.22, 0.22);
        Vec3 dirH = {std::cos(az), std::sin(az), 0.0};
        double offR = (i == 0) ? 0.02 : rng.range(0.07, 0.22);
        Vec3 base = dirH * offR + Vec3{0, 0, -0.16};

        std::vector<Vec3> pts(5);
        std::vector<double> rads(5), aos(5), winds(5);
        for (int k = 0; k < 5; ++k) {
            double t = double(k) / 4.0;
            // 水岸芦苇优雅顺风弓弧，顶端柔和微垂
            double horiz = stalkLean[i] * std::pow(t, 1.72);
            double vert = (stalkH[i] + 0.16) * (1.05 * t - 0.05 * t * t) - 0.07 * std::pow(t, 3.4);
            pts[k] = base + dirH * horiz + Vec3{0, 0, vert};
            // R9 Round 2：收细芦苇茎径至真实纤细挺拔比例（1.5cm -> 4mm）
            rads[k] = lerpd(0.0072, 0.0019, std::pow(t, 0.8));
            aos[k] = lerpd(0.24, 0.94, t);
            winds[k] = (pts[k].z <= 0.16) ? 0.0 : clampd(std::pow((pts[k].z - 0.16) / stalkH[i], 1.5), 0.0, 1.0);
        }
        emitCurvedTube(m, pts, rads, aos, winds, 3, toU8(rng.range(0.08, 0.34)), 0.0, 0.85, i >= 5);
        midAnchors.push_back(pts[1]); midDirs.push_back(dirH);
        midAnchors.push_back(pts[2]); midDirs.push_back(dirH);

        // R9 Round 3 精细化苇穗：6 层紧密顺轴超纤细丝绒狐尾穗（半宽再缩至 1.0~1.5cm，掠角仅 10°~14°！）
        // 之所以进一步压窄单片羽丝与外张掠角：Round 2 贴脸仰拍（r9_flora_closeup_f022 底沿）仍可见宽锯齿羽片；
        // 新苇穗纤柔顺滑、总面数仅 532t <= 560t，贴脸特写亦无剪纸锯齿感！
        if (i < 5) {
            Vec3 tipP = pts.back();
            Vec3 tipT = normalize(pts[4] - pts[3] + dirH * 0.24 - Vec3{0, 0, 0.12});
            Vec3 pR, pU;
            makeBasis(tipT, pR, pU);
            double plumeLen = rng.range(0.20, 0.27);
            double plumeRad = rng.range(0.010, 0.015); // 整穗直径仅 2.0~3.0cm，细腻纤柔零块感！
            uint8_t plR = toU8(rng.range(0.78, 0.96));

            auto spineAt = [&](double s) -> Vec3 {
                return tipP + tipT * (plumeLen * s) - Vec3{0, 0, plumeLen * 0.12 * s * s};
            };

            for (int tier = 0; tier < 6; ++tier) {
                double ft = double(tier) / 6.0;
                double env = std::sin((0.14 + 0.80 * ft) * kPi) * (1.0 - 0.28 * ft);
                Vec3 tOrig = spineAt(ft * 0.86);
                Vec3 segT = normalize(spineAt(std::min(1.0, ft * 0.86 + 0.14)) - tOrig);
                for (int k = 0; k < 3; ++k) {
                    double ka = double(k) * (2.0 * kPi / 3.0) + double(tier) * 1.05 + rng.range(-0.14, 0.14);
                    Vec3 radial = pR * std::cos(ka) + pU * std::sin(ka);
                    Vec3 side = -pR * std::sin(ka) + pU * std::cos(ka);
                    // 极柔顺贴轴（掠角 10°~14°），彻底消除宽锯齿剪纸感！
                    double fl = plumeLen * rng.range(0.26, 0.34) * (0.64 + 0.42 * env);
                    double fw = plumeRad * rng.range(0.24, 0.36) * (0.50 + 0.55 * env);
                    Vec3 fDir = normalize(segT * 0.97 + radial * 0.22 - Vec3{0, 0, 0.06 * ft});
                    auto addP = [&](const Vec3& p, double u, double vC, double ao) {
                        Vertex v; v.p = p; v.n = normalize(radial * 0.35 + Vec3{0, 0, 0.94});
                        v.uv = {u, vC}; v.r = plR; v.g = toU8(ao); v.b = toU8(clampd(winds.back() + 0.05, 0.0, 1.0)); v.a = 255;
                        return m.addVert(v);
                    };
                    uint32_t b  = addP(tOrig + radial * (plumeRad * 0.08), 0.50, 0.10 + 0.50 * ft, 0.72 + 0.16 * ft);
                    uint32_t mL = addP(tOrig + fDir * (fl * 0.46) - side * fw, 0.22, 0.42 + 0.36 * ft, 0.86 + 0.10 * ft);
                    uint32_t mR = addP(tOrig + fDir * (fl * 0.46) + side * fw, 0.78, 0.42 + 0.36 * ft, 0.86 + 0.10 * ft);
                    uint32_t tp = addP(tOrig + fDir * fl - Vec3{0, 0, fl * 0.10}, 0.50, clampd(0.74 + 0.25 * ft, 0.0, 0.99), 0.99);
                    m.addTri(b, mL, tp);
                    m.addTri(b, tp, mR);
                }
            }
            Vec3 topBase = spineAt(0.80);
            Vec3 topEnd  = spineAt(1.06);
            auto addTop = [&](const Vec3& p, double u, double vC) {
                Vertex v; v.p = p; v.n = {0, 0, 1}; v.uv = {u, vC};
                v.r = plR; v.g = 252; v.b = 255; v.a = 255; return m.addVert(v);
            };
            uint32_t a0 = addTop(topBase - pR * (plumeRad * 0.18), 0.32, 0.78);
            uint32_t a1 = addTop(topBase + pR * (plumeRad * 0.18), 0.68, 0.78);
            uint32_t a2 = addTop(topEnd, 0.50, 0.99);
            uint32_t b0 = addTop(topBase - pU * (plumeRad * 0.18), 0.32, 0.78);
            uint32_t b1 = addTop(topBase + pU * (plumeRad * 0.18), 0.68, 0.78);
            m.addTri(a0, a1, a2);
            m.addTri(b0, b1, a2);
        }
    }

    // 14 片沿茎腰向外潇洒垂弧的纤细长带状芦苇叶（7 tris × 14 = 98 tris；宽度瘦身至 1.4~2.2cm！）
    for (size_t i = 0; i < midAnchors.size(); ++i) {
        double rot = (i % 2 == 0 ? 1.0 : -1.0) * rng.range(0.45, 1.25);
        Vec3 d = midDirs[i];
        Vec3 out = {d.x * std::cos(rot) - d.y * std::sin(rot), d.x * std::sin(rot) + d.y * std::cos(rot), 0.0};
        double h = rng.range(0.52, 0.88);
        double archOut = h * rng.range(0.88, 1.38);
        double droop = h * rng.range(0.48, 0.78); // 柔美垂弧水岸线
        emitCurvedBlade(m, midAnchors[i], out, h, archOut, rng.range(0.014, 0.022), droop,
                        false, toU8(rng.range(0.18, 0.52)), 0.45, 0.96, 0.92, 0.16);
    }

    // 10 片贴近水岸根部的茂密纤细剑形护岸底叶（7 tris × 10 = 70 tris；总面数 = 168+160+98+70 = 496t！）
    for (int i = 0; i < 10; ++i) {
        double az = double(i) * (2.0 * kPi / 10.0) + rng.range(-0.24, 0.24);
        Vec3 dirH = {std::cos(az), std::sin(az), 0.0};
        Vec3 base = dirH * rng.range(0.05, 0.24) + Vec3{0, 0, -0.10};
        double h = rng.range(0.62, 1.05);
        emitCurvedBlade(m, base, dirH, h, h * rng.range(0.72, 1.12), rng.range(0.015, 0.024), h * rng.range(0.32, 0.54),
                        false, toU8(rng.range(0.12, 0.46)), 0.22, 0.92, 0.80, 0.16);
    }

    m.computeSmoothNormals(0, 0.42, {0, 0, 0.65}, 0.20);
    m.computeExplicitTangents();
    m.recommendedScaleDivisorM = 1.95;
    return m;
}

// ============================================================================
// 4. SM_R9_WaterLily（~346t）：3 片真实 V 形裂口微翘叶缘浮水睡莲叶 + 多层盛放立体莲花 + 花蕾
// 浮于 Z ∈ [0.018m, 0.18m] 彻底避免与 SingleLayerWater 水面 Z-Fighting！
// ============================================================================
Mesh buildWaterLily() {
    Rng rng(2026122504ULL);
    Mesh m;
    m.name = "SM_R9_WaterLily";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_WaterLily";

    // 3 片大小错落的 3D 浮水睡莲叶（带经典 ~34° V 形裂口、叶脐微凹、叶面径向微起伏与清晰微翘叶缘！）
    struct PadSpec { double cx, cy, z, rad, cleftYawDeg; int segs; };
    const PadSpec pads[3] = {
        { 0.00,  0.00, 0.024, 0.27,  28.0, 20}, // 主大睡莲叶 (60 tris，圆润外缘零折角)
        {-0.27,  0.19, 0.027, 0.20, 152.0, 16}, // 中睡莲叶 (48 tris)
        { 0.23,  0.22, 0.029, 0.15, 268.0, 14}, // 小嫩睡莲叶 (42 tris)
    };
    for (int pi = 0; pi < 3; ++pi) {
        const auto& ps = pads[pi];
        uint8_t padR = toU8(rng.range(0.06, 0.26)); // 莲叶翠绿分区 [0.04..0.30]
        double cleftHalf = 0.29; // ~33° 经典 V 形缺口
        double yaw0 = ps.cleftYawDeg * kPi / 180.0;

        auto addPadV = [&](double lx, double ly, double lz, double u, double vC, double ao) -> uint32_t {
            Vertex v;
            v.p = {ps.cx + lx, ps.cy + ly, ps.z + lz};
            v.n = {0, 0, 1};
            v.uv = {clampd(u, 0.02, 0.98), clampd(vC, 0.02, 0.99)};
            v.r = padR;
            v.g = toU8(ao);
            v.b = toU8(0.22); // 极柔和浮水微漾，零剧烈晃动
            v.a = 255;
            return m.addVert(v);
        };

        // 叶脐微凹中心点
        uint32_t navel = addPadV(0.0, 0.0, -0.004, 0.50, 0.06, 0.62);
        std::vector<uint32_t> midRing(ps.segs + 1), rimRing(ps.segs + 1);
        for (int s = 0; s <= ps.segs; ++s) {
            double frac = double(s) / double(ps.segs);
            double ang = yaw0 + cleftHalf + (2.0 * kPi - 2.0 * cleftHalf) * frac;
            // 裂口两侧略呈优雅圆润耳瓣收口
            double cleftPinch = 1.0 - 0.10 * std::exp(-std::pow(std::min(frac, 1.0 - frac) / 0.09, 2.0));
            double rOut = ps.rad * cleftPinch * (0.97 + 0.04 * std::sin(ang * 5.0 + double(pi)));
            double rMid = rOut * 0.56;
            double zMid = 0.005 + 0.003 * std::cos(ang * 7.0 + double(pi));
            // 清晰微翘叶缘（1.3~1.8cm 翘边），侧光下呈现高级水生植物剪影与高光！
            double zRim = 0.015 + 0.004 * std::sin(ang * 6.0 + double(pi) * 1.3);
            double uC = 0.50 + 0.45 * std::cos(ang);
            midRing[s] = addPadV(std::cos(ang) * rMid, std::sin(ang) * rMid, zMid, 0.5 + (uC - 0.5) * 0.55, 0.54, 0.86);
            rimRing[s] = addPadV(std::cos(ang) * rOut, std::sin(ang) * rOut, zRim, uC, 0.98, 0.98);
        }
        for (int s = 0; s < ps.segs; ++s) {
            m.addTri(navel, midRing[s], midRing[s + 1]);
            m.addTri(midRing[s], rimRing[s], rimRing[s + 1]);
            m.addTri(midRing[s], rimRing[s + 1], midRing[s + 1]);
        }
    }

    // 盛放多层立体白/淡粉睡莲花（位于主叶偏侧 (0.04, -0.02, 0.036m)，共 4 层花瓣 + 萼片 + 嫩黄花蕊）
    Vec3 fC = {0.04, -0.02, 0.036};
    double fR = 0.125;
    Vec3 fUp = normalize({0.06, -0.04, 1.0});
    Vec3 fU, fV;
    makeBasis(fUp, fU, fV);

    // 1) 外层 5 片青红托萼（20 tris；VCol.R=0.18）
    for (int k = 0; k < 5; ++k) {
        double a = double(k) * (2.0 * kPi / 5.0) + 0.2;
        Vec3 rD = fU * std::cos(a) + fV * std::sin(a);
        Vec3 sD = -fU * std::sin(a) + fV * std::cos(a);
        emitCuppedPetal(m, fC - fUp * 0.004, rD, sD, fUp, fR * 0.92, fR * 0.44, fR * 0.22, fR * 0.04,
                        toU8(0.18), 0.58, 0.88, 0.24, 0.30);
    }
    // 2) 外轮 8 片舒展盛放莲瓣（40 tris；VCol.R=0.48）
    for (int k = 0; k < 8; ++k) {
        double a = double(k) * (2.0 * kPi / 8.0);
        Vec3 rD = fU * std::cos(a) + fV * std::sin(a);
        Vec3 sD = -fU * std::sin(a) + fV * std::cos(a);
        emitCuppedPetal(m, fC, rD, sD, fUp, fR * 1.05, fR * 0.46, fR * 0.48, fR * 0.06,
                        toU8(0.48), 0.72, 0.98, 0.24, 0.32);
    }
    // 3) 中轮 8 片错位微拢莲瓣（40 tris；VCol.R=0.58）
    for (int k = 0; k < 8; ++k) {
        double a = (double(k) + 0.5) * (2.0 * kPi / 8.0);
        Vec3 rD = fU * std::cos(a) + fV * std::sin(a);
        Vec3 sD = -fU * std::sin(a) + fV * std::cos(a);
        emitCuppedPetal(m, fC + fUp * 0.008, rD, sD, fUp, fR * 0.88, fR * 0.42, fR * 0.74, fR * 0.14,
                        toU8(0.58), 0.78, 1.00, 0.25, 0.34);
    }
    // 4) 内轮 6 片含苞抱心嫩瓣（30 tris；VCol.R=0.66）
    for (int k = 0; k < 6; ++k) {
        double a = double(k) * (2.0 * kPi / 6.0) + 0.32;
        Vec3 rD = fU * std::cos(a) + fV * std::sin(a);
        Vec3 sD = -fU * std::sin(a) + fV * std::cos(a);
        emitCuppedPetal(m, fC + fUp * 0.014, rD, sD, fUp, fR * 0.64, fR * 0.36, fR * 0.82, fR * 0.18,
                        toU8(0.66), 0.84, 1.00, 0.25, 0.35);
    }
    // 5) 嫩黄立体莲蕊冠（中心花托圆丘 12 tris + 10 根放射金黄花丝 20 tris = 32 tris；VCol.R=0.92）
    {
        Vec3 stBase = fC + fUp * 0.018;
        uint8_t stamR = toU8(0.92);
        auto addSt = [&](const Vec3& p, const Vec3& n, double u, double vC, double ao) {
            Vertex v; v.p = p; v.n = n; v.uv = {u, vC}; v.r = stamR; v.g = toU8(ao); v.b = toU8(0.28); v.a = 255;
            return m.addVert(v);
        };
        uint32_t apex = addSt(stBase + fUp * 0.030, fUp, 0.5, 0.95, 1.0);
        uint32_t ring[6];
        for (int k = 0; k < 6; ++k) {
            double a = double(k) * (2.0 * kPi / 6.0);
            Vec3 d = fU * std::cos(a) + fV * std::sin(a);
            ring[k] = addSt(stBase + d * 0.022 + fUp * 0.014, normalize(d * 0.5 + fUp * 0.86), 0.5, 0.55, 0.88);
        }
        for (int k = 0; k < 6; ++k) m.addTri(ring[k], ring[(k + 1) % 6], apex);

        // 10 根环绕金黄辐射花丝（每根 2 tris 纤细上扬金芒）
        for (int k = 0; k < 10; ++k) {
            double a = double(k) * (2.0 * kPi / 10.0) + 0.15;
            Vec3 d = fU * std::cos(a) + fV * std::sin(a);
            Vec3 s = -fU * std::sin(a) + fV * std::cos(a);
            Vec3 r0 = stBase + d * 0.016;
            Vec3 tip = stBase + d * 0.044 + fUp * 0.056;
            uint32_t i0 = addSt(r0 - s * 0.004, fUp, 0.35, 0.15, 0.82);
            uint32_t i1 = addSt(r0 + s * 0.004, fUp, 0.65, 0.15, 0.82);
            uint32_t i2 = addSt(tip - s * 0.0025, fUp, 0.40, 0.96, 1.00);
            uint32_t i3 = addSt(tip + s * 0.0025, fUp, 0.60, 0.96, 1.00);
            m.addTri(i0, i1, i3);
            m.addTri(i0, i3, i2);
        }
    }

    // 1 朵亭亭玉立的含苞小莲蕾（置于中/小莲叶之间，25 tris）
    {
        Vec3 bC = {0.01, 0.24, 0.034};
        Vec3 bUp = normalize({-0.08, 0.14, 1.0});
        Vec3 bU, bV;
        makeBasis(bUp, bU, bV);
        for (int k = 0; k < 5; ++k) {
            double a = double(k) * (2.0 * kPi / 5.0);
            Vec3 rD = bU * std::cos(a) + bV * std::sin(a);
            Vec3 sD = -bU * std::sin(a) + bV * std::cos(a);
            emitCuppedPetal(m, bC, rD, sD, bUp, 0.055, 0.036, 0.068, 0.016,
                            toU8(0.56), 0.76, 0.98, 0.24, 0.30);
        }
    }

    m.computeSmoothNormals(0, 0.22, {0, 0, 0.03}, 0.10);
    m.computeExplicitTangents();
    // 注意：BiomeFlora.cpp 中 WaterLily 的 site.height 为 0.52..1.04（代表整簇直径尺度而非垂高 0.17m）！
    m.recommendedScaleDivisorM = 0.78;
    return m;
}

// ============================================================================
// 5. SM_R9_GlowFlora（~434t）：成簇高低错落奇幻林间微光伞菌 + 褶皱发光菌褶 + 基部苔簇
// 顶点隔离 VCol.R 分区：[0.02..0.24] 基部绒苔幼蕨（零发光）、[0.34..0.56] 菌柄、
// [0.64..0.84] 圆润曲面菌盖、[0.88..0.99] 冷青/淡碧自发光菌褶芯！
// ============================================================================
Mesh buildGlowFlora() {
    Rng rng(2026122505ULL);
    Mesh m;
    m.name = "SM_R9_GlowFlora";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_GlowFlora";

    // (a) 基部有机高低起伏绒苔丘（48 tris，VCol.R ∈ [0.06..0.20]，根锁风重=0）
    {
        const int segs = 12;
        uint8_t mossR = toU8(0.12);
        auto addM = [&](const Vec3& p, double u, double vC, double ao) {
            Vertex v; v.p = p; v.n = {0, 0, 1}; v.uv = {u, vC}; v.r = mossR; v.g = toU8(ao); v.b = 0; v.a = 255;
            return m.addVert(v);
        };
        uint32_t center = addM({0.0, 0.0, 0.055}, 0.5, 0.85, 0.72);
        std::vector<uint32_t> r1(segs), r2(segs);
        for (int s = 0; s < segs; ++s) {
            double a = double(s) * (2.0 * kPi / double(segs));
            double bump = 0.90 + 0.22 * std::sin(a * 3.0 + 0.8) + 0.10 * std::cos(a * 5.0);
            double rad1 = 0.105 * bump, rad2 = 0.205 * bump;
            r1[s] = addM({std::cos(a) * rad1, std::sin(a) * rad1, 0.036 + 0.012 * std::cos(a * 4.0)}, 0.5 + 0.25 * std::cos(a), 0.55, 0.56);
            r2[s] = addM({std::cos(a) * rad2, std::sin(a) * rad2, -0.025}, 0.5 + 0.45 * std::cos(a), 0.12, 0.22);
        }
        for (int s = 0; s < segs; ++s) {
            int sn = (s + 1) % segs;
            m.addTri(center, r1[s], r1[sn]);
            m.addTri(r1[s], r2[s], r2[sn]);
            m.addTri(r1[s], r2[sn], r1[sn]);
        }
        // 6 株环绕苔丘的小幼蕨芽（4 tris × 6 = 24 tris）
        for (int k = 0; k < 6; ++k) {
            double a = double(k) * (2.0 * kPi / 6.0) + 0.35;
            Vec3 orig = {std::cos(a) * 0.11, std::sin(a) * 0.11, 0.015};
            Vec3 dir = normalize({std::cos(a) * 0.78, std::sin(a) * 0.78, 0.62});
            emitSmallLeaf(m, orig, dir, rng.range(0.085, 0.135), rng.range(0.034, 0.052),
                          0.025, toU8(rng.range(0.10, 0.22)), 0.38, 0.84, 0.0, 0.24);
        }
    }

    // (b) 5 株高低错落微弯荧光伞菌（升级主/中菌盖为 14/12/10 边光滑圆润曲面，彻底告别八边形棱角！）
    struct ShroomSpec { double ox, oy, height, leanX, leanY, capR, capH; int stemSides, stemSegs, capSides, capRings; };
    const ShroomSpec shrooms[5] = {
        { 0.00,  0.00, 0.40,  0.055,  0.030, 0.145, 0.095, 5, 3, 14, 2}, // 主大荧光伞菌（14 边丝滑圆盖！）
        {-0.06,  0.05, 0.30, -0.095,  0.065, 0.108, 0.072, 5, 3, 12, 2}, // 中左弧菌（12 边圆润菌盖）
        { 0.07, -0.04, 0.25,  0.090, -0.060, 0.092, 0.064, 4, 3, 10, 2}, // 中右弧菌（10 边圆润菌盖）
        {-0.04, -0.08, 0.17, -0.060, -0.075, 0.068, 0.048, 4, 2,  6, 2}, // 小菌 1（控总面数稳落 460t <= 480t）
        { 0.08,  0.06, 0.13,  0.065,  0.055, 0.052, 0.038, 4, 2,  6, 2}, // 小菌 2
    };

    for (int mi = 0; mi < 5; ++mi) {
        const auto& sh = shrooms[mi];
        // 1) 纤细微弯 S 形菌柄（独立顶点，VCol.R ∈ [0.38..0.52] 珍珠微透菌柄区）
        std::vector<Vec3> pts(sh.stemSegs + 1);
        std::vector<double> rads(sh.stemSegs + 1), aos(sh.stemSegs + 1), winds(sh.stemSegs + 1);
        for (int k = 0; k <= sh.stemSegs; ++k) {
            double t = double(k) / double(sh.stemSegs);
            double sCurve = std::sin(t * kPi) * 0.22;
            pts[k] = {
                sh.ox + sh.leanX * (t * t + sCurve * 0.35),
                sh.oy + sh.leanY * (t * t - sCurve * 0.25),
                -0.02 + (sh.height + 0.02) * t
            };
            // 菌柄下微粗（膨大根座）-> 中细纤柔 -> 顶微扩承托菌盖
            double rBase = sh.capR * 0.17;
            rads[k] = rBase * (0.72 + 0.42 * std::pow(1.0 - t, 2.2) + 0.18 * std::pow(t, 3.0));
            aos[k] = lerpd(0.32, 0.94, t);
            winds[k] = (pts[k].z <= 0.04) ? 0.0 : clampd(0.42 * std::pow(t, 1.5), 0.0, 0.55);
        }
        emitCurvedTube(m, pts, rads, aos, winds, sh.stemSides, toU8(rng.range(0.40, 0.52)), 0.0, 0.92, false);

        // 菌盖局部标架（微倾舒展，绝不僵直水平）
        Vec3 neck = pts.back();
        Vec3 capAxis = normalize({sh.leanX * 1.4, sh.leanY * 1.4, sh.height * 0.85});
        Vec3 cU, cV;
        makeBasis(capAxis, cU, cV);
        double wCap = winds.back();
        double waveSeed = rng.range(0.0, 6.28318);

        // 2) 圆润曲面伞盖顶面（多环光滑钟形穹顶 + 轻微波浪缘；VCol.R ∈ [0.68..0.80] 菌盖区）
        uint8_t capRCol = toU8(rng.range(0.68, 0.80));
        auto addCapV = [&](const Vec3& p, const Vec3& n, double u, double vC, double ao) {
            Vertex v; v.p = p; v.n = n; v.uv = {clampd(u, 0.02, 0.98), clampd(vC, 0.02, 0.99)};
            v.r = capRCol; v.g = toU8(ao); v.b = toU8(wCap); v.a = 255; return m.addVert(v);
        };
        uint32_t apex = addCapV(neck + capAxis * sh.capH, capAxis, 0.5, 0.08, 0.92);
        std::vector<std::vector<uint32_t>> rings(sh.capRings, std::vector<uint32_t>(sh.capSides));
        std::vector<Vec3> rimPos(sh.capSides);
        for (int r = 0; r < sh.capRings; ++r) {
            double fr = double(r + 1) / double(sh.capRings); // (0..1]
            // 典雅伞菌曲线：顶部圆润钟顶 -> 边缘微向外舒展微翘
            double radF = std::pow(fr, 0.78);
            double hF = std::cos(fr * kPi * 0.52) * 0.94 + 0.06 * (1.0 - fr);
            for (int s = 0; s < sh.capSides; ++s) {
                double a = double(s) * (2.0 * kPi / double(sh.capSides));
                Vec3 dir = cU * std::cos(a) + cV * std::sin(a);
                double scallop = (r + 1 == sh.capRings) ? (0.045 * std::sin(a * 3.0 + waveSeed)) : 0.0;
                double rad = sh.capR * radF * (1.0 + scallop * 0.6);
                double zOff = sh.capH * hF + sh.capH * scallop * 0.8;
                Vec3 pos = neck + dir * rad + capAxis * zOff;
                if (r + 1 == sh.capRings) rimPos[s] = pos;
                Vec3 n = normalize(dir * (fr * 0.85) + capAxis * (1.0 - fr * 0.55));
                rings[r][s] = addCapV(pos, n, 0.5 + 0.45 * std::cos(a) * fr, 0.12 + 0.86 * fr, lerpd(0.84, 1.00, fr));
            }
        }
        for (int s = 0; s < sh.capSides; ++s) {
            int sn = (s + 1) % sh.capSides;
            m.addTri(apex, rings[0][s], rings[0][sn]);
            for (int r = 0; r + 1 < sh.capRings; ++r) {
                m.addTri(rings[r][s], rings[r + 1][s], rings[r + 1][sn]);
                m.addTri(rings[r][s], rings[r + 1][sn], rings[r][sn]);
            }
        }

        // 3) 立体褶皱发光菌褶底面（独立顶点，VCol.R ∈ [0.90..0.98] 冷青/淡碧自发光芯区！）
        // 交错凹凸菌褶环令近景仰视清晰可见精致放射菌褶！
        uint8_t gillR = toU8(rng.range(0.90, 0.98));
        auto addG = [&](const Vec3& p, const Vec3& n, double u, double vC, double ao) {
            Vertex v; v.p = p; v.n = n; v.uv = {clampd(u, 0.02, 0.98), clampd(vC, 0.02, 0.99)};
            v.r = gillR; v.g = toU8(ao); v.b = toU8(wCap); v.a = 255; return m.addVert(v);
        };
        uint32_t throat = addG(neck + capAxis * (sh.capH * 0.18), -capAxis, 0.5, 0.10, 1.00);
        if (sh.capSides >= 8) {
            std::vector<uint32_t> gMid(sh.capSides), gRim(sh.capSides);
            for (int s = 0; s < sh.capSides; ++s) {
                double pleat = (s % 2 == 0) ? 0.012 : -0.008; // 交错立体褶皱脊谷
                Vec3 midP = neck * 0.45 + rimPos[s] * 0.55 + capAxis * (sh.capH * 0.24 + pleat);
                gMid[s] = addG(midP, normalize(-capAxis * 0.88 + (rimPos[s] - neck) * 0.3), double(s) / sh.capSides, 0.52, (s % 2 == 0) ? 1.00 : 0.78);
                gRim[s] = addG(rimPos[s] - capAxis * 0.003, -capAxis, double(s) / sh.capSides, 0.96, 0.90);
            }
            for (int s = 0; s < sh.capSides; ++s) {
                int sn = (s + 1) % sh.capSides;
                // 底面绕序朝下（与顶面相反，保证双面/单面法线一致朝外）
                m.addTri(throat, gMid[sn], gMid[s]);
                m.addTri(gMid[s], gMid[sn], gRim[sn]);
                m.addTri(gMid[s], gRim[sn], gRim[s]);
            }
        } else {
            std::vector<uint32_t> gRim(sh.capSides);
            for (int s = 0; s < sh.capSides; ++s) {
                gRim[s] = addG(rimPos[s] - capAxis * 0.002, -capAxis, double(s) / sh.capSides, 0.95, 0.92);
            }
            for (int s = 0; s < sh.capSides; ++s) {
                m.addTri(throat, gRim[(s + 1) % sh.capSides], gRim[s]);
            }
        }
    }

    m.computeSmoothNormals(0, 0.0);
    m.computeExplicitTangents();
    m.recommendedScaleDivisorM = 0.45;
    return m;
}

// ============================================================================
// 6. SM_R9_MossRock（精确 720t）：雕塑级自然风化棱角片岩溪石 / 峡谷岩块
// 之所以用 6 阶测地线二十面体（362 顶点 / 720 三角，零极点捏合）+ 18 道地质解理面平滑劈裂 + 倾斜片岩层理阶梯：
// 无论缩放为 0.5m 溪岸鹅卵片岩还是放大 18 倍充当山谷悬崖雕塑巨岩，均呈现锐利棱角、自然层理与深邃岩隙 AO！
// ============================================================================
Mesh buildMossRock() {
    Rng rng(2026122506ULL);
    Mesh m;
    m.name = "SM_R9_MossRock";
    m.materialPath = "/Game/Runtime/FloraR9/MI_R9_MossRock";

    // 1) 构建 6 阶细分正二十面体（20 * 6^2 = 720 等大均匀三角，零极点畸变！）
    const double phi = (1.0 + std::sqrt(5.0)) * 0.5;
    std::vector<Vec3> icoV = {
        normalize({-1,  phi, 0}), normalize({ 1,  phi, 0}), normalize({-1, -phi, 0}), normalize({ 1, -phi, 0}),
        normalize({ 0, -1,  phi}), normalize({ 0,  1,  phi}), normalize({ 0, -1, -phi}), normalize({ 0,  1, -phi}),
        normalize({ phi, 0, -1}), normalize({ phi, 0,  1}), normalize({-phi, 0, -1}), normalize({-phi, 0,  1}),
    };
    const int icoF[20][3] = {
        {0,11,5}, {0,5,1},  {0,1,7},  {0,7,10}, {0,10,11},
        {1,5,9},  {5,11,4}, {11,10,2},{10,7,6}, {7,1,8},
        {3,9,4},  {3,4,2},  {3,2,6},  {3,6,8},  {3,8,9},
        {4,9,5},  {2,4,11}, {6,2,10}, {8,6,7},  {9,8,1},
    };

    const int K = 6;
    std::map<std::array<int, 3>, uint32_t> vertMap;
    std::vector<Vec3> dirs;
    auto getSubVert = [&](const Vec3& p) -> uint32_t {
        Vec3 u = normalize(p);
        std::array<int, 3> key = {
            int(std::lround(u.x * 10000.0)),
            int(std::lround(u.y * 10000.0)),
            int(std::lround(u.z * 10000.0)),
        };
        auto it = vertMap.find(key);
        if (it != vertMap.end()) return it->second;
        uint32_t id = static_cast<uint32_t>(dirs.size());
        dirs.push_back(u);
        vertMap[key] = id;
        return id;
    };

    std::vector<uint32_t> tris;
    tris.reserve(720 * 3);
    for (int f = 0; f < 20; ++f) {
        Vec3 A = icoV[icoF[f][0]], B = icoV[icoF[f][1]], C = icoV[icoF[f][2]];
        std::vector<std::vector<uint32_t>> grid(K + 1);
        for (int i = 0; i <= K; ++i) {
            grid[i].resize(K - i + 1);
            for (int j = 0; j <= K - i; ++j) {
                int k = K - i - j;
                Vec3 p = A * double(i) + B * double(j) + C * double(k);
                grid[i][j] = getSubVert(p);
            }
        }
        for (int i = 0; i < K; ++i) {
            for (int j = 0; j < K - i; ++j) {
                tris.push_back(grid[i][j]);
                tris.push_back(grid[i + 1][j]);
                tris.push_back(grid[i][j + 1]);
                if (j + 1 < K - i) {
                    tris.push_back(grid[i + 1][j]);
                    tris.push_back(grid[i + 1][j + 1]);
                    tris.push_back(grid[i][j + 1]);
                }
            }
        }
    }

    // 2) R9 Round 2 雕塑级不对称断裂片岩：18 道陡峻解理面（斜峰顶脊 + 错层断崖 + 尖锐裂棱）
    // 之所以废除旧版 3 道近水平顶面（z>=0.84）并压低平滑系数至 0.011：
    // 旧版近水平顶面加上平滑法线让岩石在 UE 里像被一刀切平的圆馒头盖抹茶；
    // 新造型由陡斜断层脊交切出冷峻峰棱与错落苔阶，从任何角度看都是刀削斧劈的真实峡谷风化片岩！
    struct Plane { Vec3 n; double d; };
    std::vector<Plane> planes;
    // 顶部用大倾角斜切山脊 + 一高一低不对称错层滚石坡面，彻底打破削角方盒与平顶圆帽！
    planes.push_back({normalize({ 0.70, -0.24,  0.67}), 0.58}); // 主陡东脊
    planes.push_back({normalize({-0.68,  0.38,  0.62}), 0.62}); // 主陡西脊（交切出斜峰棱脊）
    planes.push_back({normalize({ 0.16,  0.76,  0.63}), 0.64}); // 北侧斜坡
    planes.push_back({normalize({-0.30, -0.72,  0.62}), 0.74}); // 南侧低缓入水滚坡
    planes.push_back({normalize({ 0.04, -0.05, -0.99}), 0.54}); // 厚实埋地基座
    // 13 道自然风化侧崖面（非对称径向拉长，像真实溪水冲刷+风化的卧斜岩块而非方块！）
    for (int i = 0; i < 13; ++i) {
        double a = double(i) * kGoldenAngle + rng.range(-0.22, 0.22);
        double z = lerpd(-0.36, 0.42, double(i) / 12.0) + rng.range(-0.12, 0.12);
        double rHor = std::sqrt(std::max(0.14, 1.0 - z * z));
        Vec3 n = normalize({std::cos(a) * rHor, std::sin(a) * rHor, z});
        planes.push_back({n, rng.range(0.56, 0.88)});
    }

    auto smin = [](double a, double b, double k) {
        double h = clampd(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
        return lerpd(b, a, h) - k * h * (1.0 - h);
    };

    const Vec3 bedDir = normalize({0.36, -0.24, 0.90});
    std::vector<Vec3> sculpted(dirs.size());
    std::vector<double> strataGroove(dirs.size(), 0.0);

    for (size_t i = 0; i < dirs.size(); ++i) {
        const Vec3& u = dirs[i];
        // 温和过渡平滑系数 0.036，保留清晰斜脊同时打破生硬削角方盒感！
        double rMax = 1.30;
        for (const auto& pl : planes) {
            double dn = dot(u, pl.n);
            if (dn > 0.10) {
                double dist = pl.d / dn;
                rMax = smin(rMax, dist, 0.036);
            }
        }
        // 自然长卧溪岩比例（一端高耸一端渐低斜切，告别方形馒头盒！）
        Vec3 p = {u.x * rMax * 1.16, u.y * rMax * 0.68, u.z * rMax * 0.70};
        p.z *= (1.0 + 0.24 * clampd(u.x, -1.0, 1.0)); // 东高西低自然斜峰！
        p.x += 0.26 * p.z;
        p.y -= 0.10 * std::fabs(p.x - 0.12);

        // 连续柔和的倾斜片岩层理起伏（用 smoothstep 替代尖锐锯齿跳变，避免在 720t 网格上切出孤立小方坑！）
        double warp = (fbm3(p * 1.7, 3, 901u) - 0.5) * 0.20;
        double bedCoord = (dot(p, bedDir) + warp) * 3.8;
        double fracBed = bedCoord - std::floor(bedCoord);
        double ledge = smoothstep(0.0, 0.36, fracBed) * (1.0 - 0.26 * smoothstep(0.36, 1.0, fracBed));
        double crack = 1.0 - smoothstep(0.0, 0.30, fracBed);
        strataGroove[i] = crack;

        double macroRock = (fbm3(p * 1.6 + Vec3{4.2, -2.7, 1.5}, 4, 919u) - 0.5) * 0.12;
        double microChip = (fbm3(p * 3.8 + Vec3{-1.3, 3.1, 2.8}, 3, 947u) - 0.5) * 0.028;
        double disp = macroRock + microChip + (ledge - 0.5) * 0.052;
        p += u * disp;
        p.z += 0.22;
        sculpted[i] = p;
    }

    // 3) 计算 1-ring 邻接平均曲率凹陷度，结合层理裂隙烘焙高精度 Cavity AO 到 VCol.G！
    std::vector<Vec3> nbrSum(sculpted.size(), {0, 0, 0});
    std::vector<int> nbrCnt(sculpted.size(), 0);
    for (size_t i = 0; i + 2 < tris.size(); i += 3) {
        uint32_t a = tris[i], b = tris[i + 1], c = tris[i + 2];
        nbrSum[a] += sculpted[b] + sculpted[c]; nbrCnt[a] += 2;
        nbrSum[b] += sculpted[a] + sculpted[c]; nbrCnt[b] += 2;
        nbrSum[c] += sculpted[a] + sculpted[b]; nbrCnt[c] += 2;
    }

    m.verts.resize(sculpted.size());
    for (size_t i = 0; i < sculpted.size(); ++i) {
        const Vec3& p = sculpted[i];
        Vec3 avgNbr = (nbrCnt[i] > 0) ? (nbrSum[i] / double(nbrCnt[i])) : p;
        // 顶点相对邻域质心凸出为正（亮脊：裸露石刃），凹陷为负（暗隙：聚湿藏苔）
        double convex = dot(p - avgNbr, normalize(p - Vec3{0, 0, 0.15}));
        double cavAO = clampd(0.64 + convex * 4.8 - strataGroove[i] * 0.38, 0.16, 1.00);
        double heightAO = smoothstep(-0.18, 0.44, p.z);
        double finalAO = clampd(cavAO * (0.46 + 0.54 * heightAO), 0.16, 1.00);

        double mineralR = clampd(fbm3(p * 3.1 + Vec3{9.0, 2.0, -5.0}, 3, 977u), 0.02, 0.98);
        Vec3 u = normalize(dirs[i]);
        double uCoord = clampd(0.5 + std::atan2(u.y, u.x) / (2.0 * kPi), 0.01, 0.99);
        double vCoord = clampd(0.5 + std::asin(clampd(u.z, -1.0, 1.0)) / kPi, 0.01, 0.99);

        Vertex v;
        v.p = p;
        v.n = u;
        v.uv = {uCoord, vCoord};
        v.r = toU8(mineralR);
        v.g = toU8(finalAO); // 岩隙 AO + 顶棱破苔协同权重！
        v.b = 0;             // 岩石刚体风重严格为 0！
        v.a = 255;           // A 恒为 255！
        m.verts[i] = v;
    }
    m.indices = std::move(tris);

    // 关键升级：按 40° 折角拆硬边法线（只切大块地质断裂主棱，不切局部小起伏！），精准 720t 零方坑零布丁！
    m.computeCreasedNormals(40.0);
    m.computeExplicitTangents();
    // ForestRock 在 BiomeFlora 中 site.height 约 0.20..0.86m，参考高度 0.78m 使溪石比例浑然天成
    m.recommendedScaleDivisorM = 0.78;
    return m;
}

// ============================================================================
// 几何校验、OBJ / glTF 2.0 导出与离线软光栅自审渲染器
// ============================================================================
FloraAudit auditMesh(const Mesh& m, double rootCheckZ) {
    FloraAudit a;
    for (const auto& v : m.verts) {
        if (v.a != 255) a.vcolAlphaAll255 = false;
        if (v.uv.x < -1e-5 || v.uv.x > 1.00001 || v.uv.y < -1e-5 || v.uv.y > 1.00001) a.uv0InBounds = false;
        a.vcolGMin = std::min(a.vcolGMin, v.g);
        a.vcolGMax = std::max(a.vcolGMax, v.g);
        if (v.p.z <= rootCheckZ) a.rootBMax = std::max(a.rootBMax, v.b);
        a.bboxMin.x = std::min(a.bboxMin.x, v.p.x);
        a.bboxMin.y = std::min(a.bboxMin.y, v.p.y);
        a.bboxMin.z = std::min(a.bboxMin.z, v.p.z);
        a.bboxMax.x = std::max(a.bboxMax.x, v.p.x);
        a.bboxMax.y = std::max(a.bboxMax.y, v.p.y);
        a.bboxMax.z = std::max(a.bboxMax.z, v.p.z);
    }
    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        const Vec3& p0 = m.verts[m.indices[i]].p;
        const Vec3& p1 = m.verts[m.indices[i + 1]].p;
        const Vec3& p2 = m.verts[m.indices[i + 2]].p;
        if (length(cross(p1 - p0, p2 - p0)) < 1e-9) ++a.degenCount;
    }
    return a;
}

bool writeObj(const Mesh& m, const std::string& path) {
    std::ofstream f(path);
    if (!f) return false;
    f << "# R9 Ground Flora Mesh: " << m.name << " (Z-up meters, VCol RGBA with A=255)\n";
    f << "o " << m.name << "\n";
    f << std::fixed << std::setprecision(6);
    for (const auto& v : m.verts) {
        f << "v " << v.p.x << " " << v.p.y << " " << v.p.z << " "
          << (double(v.r) / 255.0) << " " << (double(v.g) / 255.0) << " " << (double(v.b) / 255.0) << "\n";
    }
    for (const auto& v : m.verts) f << "vt " << v.uv.x << " " << (1.0 - v.uv.y) << "\n";
    for (const auto& v : m.verts) f << "vn " << v.n.x << " " << v.n.y << " " << v.n.z << "\n";
    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        uint32_t a = m.indices[i] + 1, b = m.indices[i + 1] + 1, c = m.indices[i + 2] + 1;
        f << "f " << a << "/" << a << "/" << a << " " << b << "/" << b << "/" << b << " " << c << "/" << c << "/" << c << "\n";
    }
    return bool(f);
}

bool writeGltf(const Mesh& m, const std::string& gltfPath, const std::string& binFileName, const std::string& binPath) {
    auto toGltf = [](const Vec3& v) -> std::array<float, 3> { return {float(v.x), float(v.z), float(-v.y)}; };
    std::vector<uint8_t> bin;
    auto appendBytes = [&](const void* data, size_t n) -> size_t {
        while (bin.size() % 4 != 0) bin.push_back(0);
        size_t off = bin.size();
        const uint8_t* ptr = static_cast<const uint8_t*>(data);
        bin.insert(bin.end(), ptr, ptr + n);
        return off;
    };

    size_t vCount = m.verts.size();
    std::vector<float> pos(vCount * 3), nrm(vCount * 3), tan(vCount * 4), uv0(vCount * 2);
    std::vector<uint8_t> col(vCount * 4);
    std::array<float, 3> pMin = {1e9f, 1e9f, 1e9f}, pMax = {-1e9f, -1e9f, -1e9f};

    for (size_t i = 0; i < vCount; ++i) {
        const auto& v = m.verts[i];
        auto gp = toGltf(v.p);
        auto gn = toGltf(v.n);
        auto gt = toGltf({v.t.x, v.t.y, v.t.z});
        for (int c = 0; c < 3; ++c) {
            pos[i * 3 + c] = gp[c]; nrm[i * 3 + c] = gn[c]; tan[i * 4 + c] = gt[c];
            pMin[c] = std::min(pMin[c], gp[c]); pMax[c] = std::max(pMax[c], gp[c]);
        }
        tan[i * 4 + 3] = float(v.t.w);
        uv0[i * 2 + 0] = float(v.uv.x);
        uv0[i * 2 + 1] = float(v.uv.y);
        col[i * 4 + 0] = v.r; col[i * 4 + 1] = v.g; col[i * 4 + 2] = v.b; col[i * 4 + 3] = v.a;
    }

    size_t offPos = appendBytes(pos.data(), pos.size() * sizeof(float));
    size_t lenPos = pos.size() * sizeof(float);
    size_t offNrm = appendBytes(nrm.data(), nrm.size() * sizeof(float));
    size_t lenNrm = nrm.size() * sizeof(float);
    size_t offTan = appendBytes(tan.data(), tan.size() * sizeof(float));
    size_t lenTan = tan.size() * sizeof(float);
    size_t offUv  = appendBytes(uv0.data(), uv0.size() * sizeof(float));
    size_t lenUv  = uv0.size() * sizeof(float);
    size_t offCol = appendBytes(col.data(), col.size());
    size_t lenCol = col.size();
    size_t offIdx = appendBytes(m.indices.data(), m.indices.size() * sizeof(uint32_t));
    size_t lenIdx = m.indices.size() * sizeof(uint32_t);

    std::ofstream fb(binPath, std::ios::binary);
    if (!fb) return false;
    fb.write(reinterpret_cast<const char*>(bin.data()), static_cast<std::streamsize>(bin.size()));
    fb.close();

    std::ofstream fj(gltfPath);
    if (!fj) return false;
    fj << std::fixed << std::setprecision(6);
    fj << "{\n"
       << "  \"asset\": {\"version\": \"2.0\", \"generator\": \"SAO_R9_GroundFlora\"},\n"
       << "  \"scene\": 0,\n"
       << "  \"scenes\": [{\"nodes\": [0]}],\n"
       << "  \"nodes\": [{\"mesh\": 0, \"name\": \"" << m.name << "\"}],\n"
       << "  \"buffers\": [{\"uri\": \"" << binFileName << "\", \"byteLength\": " << bin.size() << "}],\n"
       << "  \"bufferViews\": [\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offPos << ", \"byteLength\": " << lenPos << ", \"target\": 34962},\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offNrm << ", \"byteLength\": " << lenNrm << ", \"target\": 34962},\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offTan << ", \"byteLength\": " << lenTan << ", \"target\": 34962},\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offUv  << ", \"byteLength\": " << lenUv  << ", \"target\": 34962},\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offCol << ", \"byteLength\": " << lenCol << ", \"target\": 34962},\n"
       << "    {\"buffer\": 0, \"byteOffset\": " << offIdx << ", \"byteLength\": " << lenIdx << ", \"target\": 34963}\n"
       << "  ],\n"
       << "  \"accessors\": [\n"
       << "    {\"bufferView\": 0, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\", \"min\": [" << pMin[0] << ", " << pMin[1] << ", " << pMin[2] << "], \"max\": [" << pMax[0] << ", " << pMax[1] << ", " << pMax[2] << "]},\n"
       << "    {\"bufferView\": 1, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC3\"},\n"
       << "    {\"bufferView\": 2, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC4\"},\n"
       << "    {\"bufferView\": 3, \"componentType\": 5126, \"count\": " << vCount << ", \"type\": \"VEC2\"},\n"
       << "    {\"bufferView\": 4, \"componentType\": 5121, \"normalized\": true, \"count\": " << vCount << ", \"type\": \"VEC4\"},\n"
       << "    {\"bufferView\": 5, \"componentType\": 5125, \"count\": " << m.indices.size() << ", \"type\": \"SCALAR\"}\n"
       << "  ],\n"
       << "  \"meshes\": [{\"name\": \"" << m.name << "\", \"primitives\": [{\"attributes\": {\"POSITION\": 0, \"NORMAL\": 1, \"TANGENT\": 2, \"TEXCOORD_0\": 3, \"COLOR_0\": 4}, \"indices\": 5}]}]\n"
       << "}\n";
    return bool(fj);
}

// 离线软光栅自检器（真实预览 6 套资产的几何轮廓、部件分色、微光菌褶与青苔岩石渐变）
struct SoftImage {
    int w, h;
    std::vector<uint8_t> rgb;
    std::vector<float> zbuf;
    SoftImage(int w_, int h_) : w(w_), h(h_), rgb(size_t(w_) * h_ * 3, 200), zbuf(size_t(w_) * h_, 1e9f) {}
    void clearGradient(Vec3 top, Vec3 bot) {
        for (int y = 0; y < h; ++y) {
            double t = double(y) / double(std::max(1, h - 1));
            Vec3 c = top * (1.0 - t) + bot * t;
            for (int x = 0; x < w; ++x) {
                size_t o = (size_t(y) * w + x) * 3;
                rgb[o + 0] = toU8(c.x); rgb[o + 1] = toU8(c.y); rgb[o + 2] = toU8(c.z);
                zbuf[size_t(y) * w + x] = 1e9f;
            }
        }
    }
    bool savePPM(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        f << "P6\n" << w << " " << h << "\n255\n";
        f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        return bool(f);
    }
};

void renderFloraView(SoftImage& img, const Mesh& m, const Vec3& eye, const Vec3& target, double fovDeg, int kind) {
    Vec3 fwd = normalize(target - eye);
    Vec3 right = normalize(cross(fwd, {0, 0, 1}), {1, 0, 0});
    Vec3 up = normalize(cross(right, fwd));
    double tanHalf = std::tan(fovDeg * 0.5 * kPi / 180.0);
    double aspect = double(img.w) / double(img.h);
    Vec3 sunN = normalize({0.72, 0.52, 0.68});

    auto proj = [&](const Vec3& p, double& sx, double& sy, double& cz) -> bool {
        Vec3 d = p - eye;
        cz = dot(d, fwd);
        if (cz <= 0.02) return false;
        sx = (dot(d, right) / (cz * tanHalf * aspect) * 0.5 + 0.5) * double(img.w);
        sy = (0.5 - dot(d, up) / (cz * tanHalf) * 0.5) * double(img.h);
        return true;
    };

    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        const auto& v0 = m.verts[m.indices[i]];
        const auto& v1 = m.verts[m.indices[i + 1]];
        const auto& v2 = m.verts[m.indices[i + 2]];
        double x0, y0, z0, x1, y1, z1, x2, y2, z2;
        if (!proj(v0.p, x0, y0, z0) || !proj(v1.p, x1, y1, z1) || !proj(v2.p, x2, y2, z2)) continue;
        double area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (std::fabs(area) < 1e-4) continue;
        int minX = std::max(0, int(std::floor(std::min({x0, x1, x2}))));
        int maxX = std::min(img.w - 1, int(std::ceil(std::max({x0, x1, x2}))));
        int minY = std::max(0, int(std::floor(std::min({y0, y1, y2}))));
        int maxY = std::min(img.h - 1, int(std::ceil(std::max({y0, y1, y2}))));
        if (minX > maxX || minY > maxY) continue;
        double invA = 1.0 / area;

        for (int py = minY; py <= maxY; ++py) {
            for (int px = minX; px <= maxX; ++px) {
                double sx = double(px) + 0.5, sy = double(py) + 0.5;
                double w0 = ((x1 - sx) * (y2 - sy) - (y1 - sy) * (x2 - sx)) * invA;
                double w1 = ((x2 - sx) * (y0 - sy) - (y2 - sy) * (x0 - sx)) * invA;
                double w2 = 1.0 - w0 - w1;
                if (w0 < -1e-4 || w1 < -1e-4 || w2 < -1e-4) continue;
                float z = float(w0 * z0 + w1 * z1 + w2 * z2);
                size_t pix = size_t(py) * img.w + px;
                if (z >= img.zbuf[pix]) continue;
                img.zbuf[pix] = z;

                Vec3 pW = v0.p * w0 + v1.p * w1 + v2.p * w2;
                Vec3 nW = normalize(v0.n * w0 + v1.n * w1 + v2.n * w2);
                Vec3 viewD = normalize(eye - pW);
                if (kind != 5 && dot(nW, viewD) < 0.0) nW = -nW;

                double rVal = (v0.r * w0 + v1.r * w1 + v2.r * w2) / 255.0;
                double ao = (v0.g * w0 + v1.g * w1 + v2.g * w2) / 255.0;
                double uvY = v0.uv.y * w0 + v1.uv.y * w1 + v2.uv.y * w2;
                double wrap = clampd((dot(nW, sunN) + 0.35) / 1.35, 0.0, 1.0);
                Vec3 base = {0.5, 0.5, 0.5}, emis = {0, 0, 0};

                if (kind == 0) { // GrassClump
                    if (rVal > 0.78) base = Vec3{0.76, 0.64, 0.24};
                    else base = Vec3{0.08, 0.24, 0.04} * (1.0 - uvY) + Vec3{0.34, 0.58, 0.10} * uvY;
                } else if (kind == 1) { // Wildflower
                    if (rVal < 0.32) base = Vec3{0.10, 0.34, 0.07};
                    else if (rVal < 0.78) base = Vec3{0.72, 0.28, 0.44} * (1.0 - uvY) + Vec3{0.96, 0.64, 0.76} * uvY;
                    else base = Vec3{0.96, 0.72, 0.12};
                } else if (kind == 2) { // ReedClump：暖金麦穗 + 鲜润水岸苇叶
                    if (rVal > 0.68) base = Vec3{0.78, 0.60, 0.24} * (1.0 - uvY * 0.4) + Vec3{0.94, 0.84, 0.52} * (uvY * 0.4);
                    else base = Vec3{0.08, 0.26, 0.04} * (1.0 - uvY) + Vec3{0.28, 0.48, 0.08} * uvY;
                } else if (kind == 3) { // WaterLily
                    if (rVal < 0.34) base = Vec3{0.10, 0.36, 0.14} * (1.0 - uvY * 0.3) + Vec3{0.24, 0.42, 0.16} * (uvY * 0.3);
                    else if (rVal < 0.78) base = Vec3{0.96, 0.78, 0.84} * (1.0 - uvY) + Vec3{0.99, 0.96, 0.97} * uvY;
                    else base = Vec3{0.98, 0.78, 0.14};
                } else if (kind == 4) { // GlowFlora
                    if (rVal < 0.28) base = Vec3{0.08, 0.24, 0.06};
                    else if (rVal < 0.60) { base = Vec3{0.42, 0.78, 0.76}; emis = Vec3{0.06, 0.22, 0.24} * uvY; }
                    else if (rVal < 0.85) { base = Vec3{0.12, 0.56, 0.62} * (1.0 - uvY) + Vec3{0.36, 0.88, 0.86} * uvY; emis = Vec3{0.08, 0.38, 0.42} * uvY; }
                    else { base = Vec3{0.42, 0.96, 0.90}; emis = Vec3{0.28, 0.95, 0.88}; }
                } else { // MossRock：模拟暖灰褐片岩 + 锐利岩脊破苔而出 + 凹阶斑驳青苔
                    double patchN = fbm3(pW * 6.5, 3, 733u);
                    double ridgeBare = smoothstep(0.68, 0.92, ao);
                    double moss = smoothstep(0.52, 0.82, nW.z * 0.82 + (patchN - 0.5) * 0.65 - ridgeBare * 0.45);
                    Vec3 rock = Vec3{0.28, 0.25, 0.21} * (0.78 + 0.42 * rVal);
                    Vec3 mossC = Vec3{0.10, 0.28, 0.03};
                    base = rock * (1.0 - moss) + mossC * moss;
                }

                double light = ((kind == 4) ? (0.18 + 0.52 * wrap) : (0.28 + 0.88 * wrap)) * (0.32 + 0.68 * ao);
                Vec3 col = base * light + emis;
                auto tone = [](double x) {
                    x = std::max(0.0, x);
                    return std::pow(clampd((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0), 1.0 / 2.2);
                };
                size_t o = pix * 3;
                img.rgb[o + 0] = toU8(tone(col.x));
                img.rgb[o + 1] = toU8(tone(col.y));
                img.rgb[o + 2] = toU8(tone(col.z));
            }
        }
    }
}

} // namespace

// 在仓库根目录运行。参数一为资产目录，参数二可指定独立目录存放 OBJ 和预览图。
int main(int argc, char** argv) {
    std::string outDir = (argc > 1) ? argv[1] : "Unreal/Aincrad/Art/People/Flora_R9";
    const std::string prevDir = (argc > 2) ? argv[2] : "";
    std::filesystem::create_directories(outDir);
    if (!prevDir.empty()) std::filesystem::create_directories(prevDir);

    struct Entry {
        const char* key;
        const char* speciesName;
        double rootCheckZ;
        Mesh mesh;
        FloraAudit audit;
    };

    std::vector<Entry> entries;
    entries.push_back({"GrassClump", "MeadowGrass", 0.02, buildGrassClump(), {}});
    entries.push_back({"Wildflower", "Wildflower",  0.02, buildWildflower(), {}});
    entries.push_back({"ReedClump",  "WetlandReed", 0.10, buildReedClump(),  {}});
    entries.push_back({"WaterLily",  "WaterLily",  -1.00, buildWaterLily(),  {}}); // 浮水随波轻漾不锁 0
    entries.push_back({"GlowFlora",  "GlowFlora",   0.02, buildGlowFlora(),  {}});
    entries.push_back({"MossRock",   "ForestRock",  10.0, buildMossRock(),   {}}); // 岩石全顶点风重=0

    bool allOk = true;
    for (size_t i = 0; i < entries.size(); ++i) {
        auto& e = entries[i];
        e.audit = auditMesh(e.mesh, e.rootCheckZ);
        writeGltf(e.mesh, outDir + "/" + e.mesh.name + ".gltf", e.mesh.name + ".bin", outDir + "/" + e.mesh.name + ".bin");

        if (!prevDir.empty()) {
            writeObj(e.mesh, prevDir + "/" + e.mesh.name + ".obj");
            // 渲染 960x540 离线软光栅自检图（3/4 英雄视角）
            SoftImage img(960, 540);
            if (i == 4) img.clearGradient({0.06, 0.08, 0.16}, {0.14, 0.16, 0.26}); // 黄昏林荫衬托荧光伞菌
            else if (i == 3) img.clearGradient({0.09, 0.30, 0.34}, {0.14, 0.44, 0.42}); // 翡翠湖水衬托浮水睡莲
            else img.clearGradient({0.38, 0.58, 0.86}, {0.82, 0.87, 0.92});

            Vec3 ctr = (e.audit.bboxMin + e.audit.bboxMax) * 0.5;
            Vec3 sz = e.audit.bboxMax - e.audit.bboxMin;
            double span = std::max({sz.x, sz.y, sz.z});
            Vec3 eye = (i == 3) ? (ctr + Vec3{span * 0.82, -span * 0.72, span * 0.82})
                     : (i == 4) ? (ctr + Vec3{span * 1.48, -span * 1.15, span * 0.22}) // 全景收全 5 株伞菌+苔丘并显露发光菌褶
                                : (ctr + Vec3{span * 1.25, -span * 0.85, span * 0.58});
            renderFloraView(img, e.mesh, eye, ctr, 36.0, int(i));
            img.savePPM(prevDir + "/" + e.mesh.name + ".ppm");
        }

        double hM = e.audit.bboxMax.z - e.audit.bboxMin.z;
        std::printf("[R9 %s] verts=%zu, tris=%u, heightM=%.4f, recDivM=%.4f, degen=%u, vcolA==255:%s, uv0:%s, rootBMax=%u, G=[%u..%u]\n",
                    e.mesh.name.c_str(), e.mesh.verts.size(), e.mesh.triCount(), hM, e.mesh.recommendedScaleDivisorM,
                    e.audit.degenCount, e.audit.vcolAlphaAll255 ? "PASS" : "FAIL",
                    e.audit.uv0InBounds ? "PASS" : "FAIL", e.audit.rootBMax, e.audit.vcolGMin, e.audit.vcolGMax);
        if (!e.audit.vcolAlphaAll255 || !e.audit.uv0InBounds || e.audit.degenCount > 0 || e.audit.rootBMax > 0) {
            std::printf("  FAIL assertion on %s!\n", e.mesh.name.c_str());
            allOk = false;
        }
    }

    // 输出完整元数据 JSON（供 import_r9_flora.py 无损校验与 Dressing.inl 精准读取）
    std::ofstream fj(outDir + "/R9_Flora_meta.json");
    fj << std::fixed << std::setprecision(6);
    fj << "{\n"
       << "  \"format\": \"SAO_R9_GROUND_FLORA_V1\",\n"
       << "  \"destUEPath\": \"/Game/Runtime/FloraR9\",\n"
       << "  \"coordinateSpace\": \"OBJ=Z-up meters; glTF=Y-up meters (right-handed)\",\n"
       << "  \"vertexColorContract\": {\"R\": \"part_id_and_variation\", \"G\": \"cavity_and_root_ao\", \"B\": \"wind_weight_root_locked\", \"A\": \"constant_255\"},\n"
       << "  \"flora\": {\n";
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        double hM = e.audit.bboxMax.z - e.audit.bboxMin.z;
        fj << "    \"" << e.key << "\": {\n"
           << "      \"assetName\": \"" << e.mesh.name << "\",\n"
           << "      \"species\": \"" << e.speciesName << "\",\n"
           << "      \"materialPath\": \"" << e.mesh.materialPath << "\",\n"
           << "      \"verts\": " << e.mesh.verts.size() << ",\n"
           << "      \"tris\": " << e.mesh.triCount() << ",\n"
           << "      \"degenCount\": " << e.audit.degenCount << ",\n"
           << "      \"vcolAlphaAll255\": " << (e.audit.vcolAlphaAll255 ? "true" : "false") << ",\n"
           << "      \"uv0InBounds\": " << (e.audit.uv0InBounds ? "true" : "false") << ",\n"
           << "      \"rootBMax\": " << int(e.audit.rootBMax) << ",\n"
           << "      \"vcolGMin\": " << int(e.audit.vcolGMin) << ",\n"
           << "      \"vcolGMax\": " << int(e.audit.vcolGMax) << ",\n"
           << "      \"boundsHeightM\": " << hM << ",\n"
           << "      \"recommendedScaleDivisorM\": " << e.mesh.recommendedScaleDivisorM << ",\n"
           << "      \"bboxMinM\": [" << e.audit.bboxMin.x << ", " << e.audit.bboxMin.y << ", " << e.audit.bboxMin.z << "],\n"
           << "      \"bboxMaxM\": [" << e.audit.bboxMax.x << ", " << e.audit.bboxMax.y << ", " << e.audit.bboxMax.z << "]\n"
           << "    }" << (i + 1 == entries.size() ? "\n" : ",\n");
    }
    fj << "  }\n}\n";
    return allOk ? 0 : 1;
}
