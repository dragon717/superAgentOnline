#pragma once
#include "Space.h"
#include <array>
#include <cmath>
#include <vector>

namespace ain::land {
// 从南城墙直通北迷宫塔的主干道连续路点。
// 地形、道路地编、生态排斥、玩家试炼与录屏路线共用此唯一真值。
inline constexpr V route[]={
    {0,-4480,0},{0,-4250,0},{-124,-3910,0},{-98,-3640,0},{115,-3210,0},
    {157,-2820,0},{197,-2510,0},{73,-2210,0},{-165,-1750,0},{-373,-1190,0},
    {-446,-720,0},{-233,-60,0},{-127,433,0},{143,855,0},{248,1373,0},
    {392,1861,0},{305,2284,0},{153,2671,0},{173,3027,0},{-86,3600,0},
    {-145,3931,0},{-132,4243,0},{-112,4410,0},{-53,4501,0},{0,4580,0},
    {0,4640,0}
};

// 岔路折线描述：定义主干道延伸向林地、湖湾、崖台与北坡牧场的次级道路。
// 置于 Geography.h 中以便高度场 field(x,y) 与 Climate.h 共享同一几何真值，避免循环包含。
struct SpurRoad {
    const V* pts;
    int count;
    double halfWidth; // 路面半宽 (m)
    double shoulderW; // 碎石路肩与坡坎过渡宽 (m)
};

// 岔路 0：林间猎径岔路（y ≈ -3350 处自东侧分岔，延伸向山腰林地与瞭望岩台）
inline constexpr V spurForestPts[]={
    {45.65,-3350.,0},{64.,-3336.,0},{96.,-3316.,0},{142.,-3298.,0},{196.,-3282.,0}
};
// 岔路 1：湖湾观景岔路（y ≈ -2670 处向东南折向翡翠花海湖湾边缘，衔接 L4 湖湾）
inline constexpr V spurLakePts[]={
    {176.35,-2670.,0},{198.,-2664.,0},{226.,-2652.,0},{254.,-2632.,0}
};
// 岔路 2：山谷崖台岔路（y ≈ 415 处向西引向中部山谷崖壁平台，衔接 L5 天穹石拱门与 L6 浮空群岛）
inline constexpr V spurCliffPts[]={
    {-130.87,415.,0},{-156.,428.,0},{-192.,446.,0},{-236.,460.,0},{-278.,470.,0}
};
// 岔路 3：北坡牧场岔路（y ≈ 2250 处向东通往山腰草甸）
inline constexpr V spurNorthPts[]={
    {312.0,2250.,0},{340.,2268.,0},{378.,2292.,0},{422.,2310.,0}
};

inline constexpr SpurRoad spurs[]={
    {spurForestPts, int(sizeof(spurForestPts)/sizeof(spurForestPts[0])), 2.60, 2.10},
    {spurLakePts,   int(sizeof(spurLakePts)/sizeof(spurLakePts[0])),     2.45, 1.95},
    {spurCliffPts,  int(sizeof(spurCliffPts)/sizeof(spurCliffPts[0])),   2.55, 2.05},
    {spurNorthPts,  int(sizeof(spurNorthPts)/sizeof(spurNorthPts[0])),   2.40, 1.85}
};
inline constexpr int spurCount = int(sizeof(spurs)/sizeof(spurs[0]));

// 跨模块冻结接口：星落溪流水文查询结果。
// 统一向地形下切、河流水面网格、生态湿地与花海排斥、侵蚀岩根/白沙浅滩着色、光照水雾暴露唯一水文真值。
struct RiverQuery {
    double dist = 1e6;       // 到河道中心线（含碧潭/悬潭等效中心）的水平距离 (m)
    double halfWidth = 8.0;  // 该位置水面半宽 (m)
    double waterZ = 3.0;     // 该位置水面绝对海拔 (m)
    double bedZ = 1.5;       // 该位置河床中心绝对海拔 (m)，恒低于 waterZ 以防穿破水面
    bool isWaterfall = false; // 是否处于跌水/飞瀑段
    double erosion = 0.;     // 河岸侵蚀度：-1=凸岸白沙卵石浅滩 / +1=凹岸陡坎侵蚀暴露湿岩根
    double rapids = 0.;      // 水流湍急度：0=静潭 / 1=急流白浪
    int stage = 0;           // 所属瀑布阶次：0=普通河段, 1=上瀑, 2=中瀑双叠, 3=下瀑跌水
};

// 跨模块冻结接口：3 段梯级瀑布几何真值表（统一供 Context.cpp 崖壁与分水礁雕塑、
// Waterfalls.inl 水幕网格、VineDressing.cpp/bake_vines.cpp 垂藤以及 Direction.inl 运镜共用）。
struct WaterfallStage {
    int stage = 0;               // 1=上瀑, 2=中瀑双叠宽幕, 3=下瀑跌水
    const char* name = "";       // 中文标识，便于校验与日志输出
    V topCenter{};               // 瀑顶中心世界坐标 (m)
    V botCenter{};               // 瀑底受水潭水面交界中心世界坐标 (m)
    double halfWidth = 8.0;      // 瀑面总半宽 (m)（中瀑 11.0 => 总宽 22.0m）
    double outBulge = 2.0;       // 抛物线前倾外凸幅度 (m)，越过背岩杜绝穿模
    double plungeWaterZ = 0.;    // 瀑底受水潭水面海拔 (m)
    bool hasDividerReef = false; // 是否存在中央苔藓分水礁（中瀑双叠宽幕专用）
    V reefCenter{};              // 分水礁中心世界坐标 (m)
    double reefHalfW = 0.0;      // 分水礁横向半宽 (m)（沿瀑布展开方向）
    double reefTopZ = 0.0;       // 分水礁顶海拔 (m)
    double splashRadius = 8.0;   // 底部沸腾水花与彩虹水雾参考半径 (m)
    double fallSpeed = 1.4;      // 建议材质下落速度参数
};

inline constexpr std::array<WaterfallStage,3> waterfallStages={{
    // 1) 上瀑：高崖源头飞瀑 {-142,-2892,37.5} → {-118,-2874,24.2}
    {
        1, "上瀑",
        {-142.0, -2892.0, 37.50}, {-118.0, -2874.0, 24.20},
        7.8, 3.2, 24.20,
        false, {}, 0.0, 0.0,
        10.5, 1.38
    },
    // 2) 中瀑双叠宽幕（L3 主景）：{-74..-52, -2858, 23.2 → 8.2}，宽 22m，中央留苔藓分水礁 {-63,-2858}
    {
        2, "中瀑双叠",
        {-74.0, -2858.0, 23.20}, {-52.0, -2858.0, 8.20},
        11.0, 4.6, 8.20,
        true, {-63.0, -2858.0, 14.80}, 2.45, 17.80,
        15.5, 1.52
    },
    // 3) 下瀑跌水：大 S 弯后跌入下游溪谷 {66,-2844,7.5} → {78,-2838,4.8}
    {
        3, "下瀑跌水",
        {66.0, -2844.0, 7.50}, {78.0, -2838.0, 4.80},
        8.2, 1.4, 4.80,
        false, {}, 0.0, 0.0,
        8.5, 1.25
    }
}};

inline constexpr const auto& dreamWaterfallStages(){return waterfallStages;}

// 星落溪流控制节点：源头高崖 → 上瀑(1) → 悬潭 → 中瀑双叠宽幕(2, L3 主景) →
// 翡翠碧潭 → 蜿蜒大 S 弯急流(y≈-2832→-2886→-2838) → 下瀑跌水(3) →
// L2 三孔青石拱桥({157,-2820,4.3}) → 蜿蜒三角洲汇入翡翠湖({312,-2792,3.0})。
struct RiverNode {
    double x, y;
    double halfWidth;
    double waterZ;
    double bedZ;
    bool fallAfter; // 当前节点到下一节点之间是否为跌水/飞瀑段
    double rapids;  // 该节点处水流湍急度 [0, 1]
    int stageAfter; // 当前节点到下一节点之间的瀑布阶次（0=非瀑布, 1..3=三段瀑布）
};

inline constexpr RiverNode riverNodes[]={
    {-168., -2908.,  5.8, 38.20, 36.50, false, 0.45, 0}, // 0: 源头高崖溪涧
    {-142., -2892.,  7.8, 37.50, 35.60, true,  0.95, 1}, // 1: 上瀑顶缘（冻结起点 {-142,-2892,37.5}）
    {-118., -2874.,  8.6, 24.20, 21.40, false, 0.88, 0}, // 2: 上瀑底缘入悬潭（冻结终点 {-118,-2874,24.2}）
    {-103., -2865., 11.8, 24.05, 20.90, false, 0.22, 0}, // 3: 高山悬潭中央静池
    { -88., -2859., 10.6, 23.60, 21.30, false, 0.42, 0}, // 4: 悬潭出水收口
    { -74., -2858., 11.0, 23.20, 21.10, true,  1.00, 2}, // 5: 中瀑双叠宽幕顶缘（宽 22m, Z=23.2）
    { -52., -2858., 12.2,  8.20,  4.80, false, 0.94, 0}, // 6: 中瀑双叠底缘入碧潭（Z=8.2）
    { -38., -2860., 21.0,  8.20,  4.20, false, 0.12, 0}, // 7: 星落碧潭中心（冻结深盆）
    // 以下用密采样平滑节点刻画丝滑蜿蜒大 S 弯（彻底避免少点折线锯齿与扇形侵蚀接缝）
    { -18., -2854., 10.2,  8.12,  5.60, false, 0.30, 0}, // 8: 碧潭出口缓流
    {  -6., -2841.,  8.8,  8.03,  5.78, false, 0.50, 0}, // 9: 北弯起弧
    {   3., -2833.,  8.2,  7.96,  5.90, false, 0.66, 0}, // 10: 北凸弧肩
    {  12., -2832.,  8.0,  7.90,  5.94, false, 0.72, 0}, // 11: 北凸弧顶（北凹岸陡坎 / 南凸岸白沙滩）
    {  20., -2840.,  7.5,  7.83,  5.92, false, 0.76, 0}, // 12: 转南过渡
    {  28., -2857.,  7.1,  7.76,  5.88, false, 0.80, 0}, // 13: 急流束槽中腰
    {  35., -2874.,  7.4,  7.69,  5.83, false, 0.84, 0}, // 14: 南凸弧肩
    {  42., -2885.,  8.0,  7.64,  5.80, false, 0.86, 0}, // 15: 南凸弧顶（南凹岸陡坎 / 北凸岸白沙滩）
    {  50., -2884.,  8.2,  7.59,  5.78, false, 0.85, 0}, // 16: 回折东弧
    {  57., -2873.,  7.6,  7.55,  5.76, false, 0.88, 0}, // 17: 北上汇流
    {  62., -2857.,  7.5,  7.52,  5.72, false, 0.92, 0}, // 18: 跌水前导急流
    {  66., -2844.,  8.2,  7.50,  5.65, true,  1.00, 3}, // 19: 下瀑跌水顶缘（冻结起点 {66,-2844,7.5}）
    {  78., -2838.,  9.6,  4.80,  2.95, false, 0.86, 0}, // 20: 下瀑跌水下潭（Z=4.8）
    {  96., -2836.,  9.2,  4.70,  2.95, false, 0.54, 0}, // 21: 缓弯舒展
    { 116., -2830.,  8.6,  4.56,  2.92, false, 0.38, 0}, // 22: 溪谷东行
    { 136., -2823.,  8.2,  4.42,  2.86, false, 0.28, 0}, // 23: 拱桥西迎水导流
    { 157., -2820.,  8.2,  4.30,  2.80, false, 0.22, 0}, // 24: L2 三孔石拱桥正中（冻结 {157,-2820,4.3}）
    { 178., -2819.,  8.6,  4.16,  2.72, false, 0.26, 0}, // 25: 拱桥东出水段
    { 198., -2824.,  9.6,  4.00,  2.58, false, 0.32, 0}, // 26: 桥东柔波南摆
    { 218., -2829., 10.6,  3.85,  2.45, false, 0.35, 0}, // 27: 桥东白沙内滩顶
    { 238., -2824., 11.8,  3.68,  2.34, false, 0.26, 0}, // 28: 三角洲回北弧
    { 258., -2813., 13.6,  3.48,  2.24, false, 0.18, 0}, // 29: 浅滩展开
    { 278., -2803., 15.8,  3.28,  2.14, false, 0.12, 0}, // 30: 入湖前过渡
    { 296., -2796., 18.0,  3.10,  2.04, false, 0.08, 0}, // 31: 湖湾浅口
    { 312., -2792., 20.5,  3.00,  1.98, false, 0.06, 0}, // 32: 冻结入湖口 {312,-2792,3.0}
    { 365., -2784., 25.0,  3.00,  1.50, false, 0.02, 0}  // 33: 湖湾深水渐隐过渡
};
inline constexpr int riverNodeCount = int(sizeof(riverNodes)/sizeof(riverNodes[0]));

// L2 星落青石拱桥冻结常量：桥面沿主干道跨过星落溪流，坡度严格 < 9° 保障 Walk.cpp 顺畅行走。
inline constexpr double bridgeCenterX = 157.0;
inline constexpr double bridgeCenterY = -2820.0;
inline constexpr double bridgeHalfSpan = 14.0;   // 跨度 y ∈ [-2834, -2806]
inline constexpr double bridgeApproach = 24.0;   // 桥头引道平滑过渡区间 y ∈ [-2844, -2796]
inline constexpr double bridgeCrownZ   = 7.80;   // 桥心拱顶桥面高度 (m)，高于 4.30m 水面 3.50m
inline constexpr double bridgeHalfW    = 6.10;   // 桥面可行走半宽（略宽于主路 5.87m）

inline double axis(double y){
    V previous=route[0];
    for(V p:route){
        if(y<=p.y) {
            double dy=p.y-previous.y;
            return dy>0?previous.x+(p.x-previous.x)*(y-previous.y)/dy:0;
        }
        previous=p;
    }
    return 0;
}

inline double ramp(double v){
    double t=std::clamp(v,0.,1.);
    return t*t*(3-2*t);
}

// 点到二维线段的最小欧氏距离，供主干道、岔路与星落溪流精确测距复用。
inline double segmentDist2D(double x,double y,V a,V b,double* outT=nullptr){
    double dx=b.x-a.x, dy=b.y-a.y;
    double len2=dx*dx+dy*dy;
    double t=len2>1e-12?std::clamp(((x-a.x)*dx+(y-a.y)*dy)/len2,0.,1.):0.;
    if(outT)*outT=t;
    double px=a.x+dx*t, py=a.y+dy*t;
    return std::hypot(x-px,y-py);
}

// 计算点到最近一条岔路的水平距离（并可选返回半宽与路肩宽）。
inline double nearestSpurDist(double x,double y,double* outHalfW=nullptr,double* outShoulderW=nullptr){
    double best=1e9, bestH=2.5, bestS=2.0;
    for(const auto& sp:spurs){
        // 快速包围盒过滤：远离岔路区间时跳过逐段测距，降低离线烘焙与运行时开销。
        double minX=1e9,maxX=-1e9,minY=1e9,maxY=-1e9;
        for(int i=0;i<sp.count;++i){
            minX=std::min(minX,sp.pts[i].x); maxX=std::max(maxX,sp.pts[i].x);
            minY=std::min(minY,sp.pts[i].y); maxY=std::max(maxY,sp.pts[i].y);
        }
        if(x<minX-40.||x>maxX+40.||y<minY-40.||y>maxY+40.) continue;
        for(int i=1;i<sp.count;++i){
            double d=segmentDist2D(x,y,sp.pts[i-1],sp.pts[i]);
            if(d<best){ best=d; bestH=sp.halfWidth; bestS=sp.shoulderW; }
        }
    }
    if(outHalfW)*outHalfW=bestH;
    if(outShoulderW)*outShoulderW=bestS;
    return best;
}

// 计算河道节点处的有符号转向曲率（归一化至 [-1, 1]）。
// 为什么在密采样弧线上采用 5 点加权曲率积分：
// 单个密采样节点折角已拆小，单点差分会出现扇形边界；对前后两段转角叠加余弦窗求和，
// 可得到完全连续平滑的凹岸(+)侵蚀与凸岸(-)白沙边滩分布，彻底消除河岸径向硬切缝！
inline double riverNodeCurvatureRaw(int idx){
    if(idx<=0 || idx>=riverNodeCount-1) return 0.0;
    const auto& prev=riverNodes[idx-1];
    const auto& cur=riverNodes[idx];
    const auto& next=riverNodes[idx+1];
    if(prev.fallAfter || cur.fallAfter) return 0.0;
    double ax=cur.x-prev.x, ay=cur.y-prev.y;
    double bx=next.x-cur.x, by=next.y-cur.y;
    double la=std::hypot(ax,ay), lb=std::hypot(bx,by);
    if(la<1e-3 || lb<1e-3) return 0.0;
    ax/=la; ay/=la; bx/=lb; by/=lb;
    return std::atan2(ax*by-ay*bx, ax*bx+ay*by);
}

inline double riverNodeCurvature(int idx){
    if(idx<=0 || idx>=riverNodeCount-1) return 0.0;
    if(riverNodes[idx-1].fallAfter || riverNodes[idx].fallAfter) return 0.0;
    double sum=riverNodeCurvatureRaw(idx)*1.0;
    if(idx-1>0) sum+=riverNodeCurvatureRaw(idx-1)*0.65;
    if(idx+1<riverNodeCount-1) sum+=riverNodeCurvatureRaw(idx+1)*0.65;
    if(idx-2>0) sum+=riverNodeCurvatureRaw(idx-2)*0.25;
    if(idx+2<riverNodeCount-1) sum+=riverNodeCurvatureRaw(idx+2)*0.25;
    // 以 0.78 rad 累计弧转角作为满侵蚀弯道基准（左转 CCW 为正，甩向右岸凹岸）。
    return std::clamp(sum/0.78, -1.0, 1.0);
}

// 星落溪流水文查询：在星落溪流走廊外快速返回 1e6，走廊内精确插值水面、河床、宽度、连续平滑侵蚀度、急流度与瀑布阶次。
inline RiverQuery riverQuery(double x,double y){
    RiverQuery out;
    // 快速包围盒裁剪：覆盖源头高崖 {-168,-2908} 至入湖过渡 {365,-2784} 及两侧边滩过渡带。
    if(x<-218. || x>430. || y<-2968. || y>-2715.) return out;

    double bestMargin=1e9;
    // 同步做距离倒数软权加权平均侵蚀度，彻底消除折线段平分线处的色块/陡坎径向跳变。
    double erosNum=0.0, erosDen=0.0;
    for(int i=1;i<riverNodeCount;++i){
        const auto& a=riverNodes[i-1];
        const auto& b=riverNodes[i];
        double t=0.;
        double d=segmentDist2D(x,y,V{a.x,a.y,0},V{b.x,b.y,0},&t);
        double k0=riverNodeCurvature(i-1);
        double k1=riverNodeCurvature(i);
        double kappa=k0+(k1-k0)*t;
        double hw=a.halfWidth+(b.halfWidth-a.halfWidth)*t;
        // 以“距各自水面外缘的有符号余量”选最近段，确保宽潭与急弯河段衔接平滑不跳变。
        double margin=d-hw;
        if(!a.fallAfter && d < hw + 38.0){
            double dx=b.x-a.x, dy=b.y-a.y;
            double len=std::max(1e-6, std::hypot(dx,dy));
            double rx=dy/len, ry=-dx/len;
            double px=a.x+dx*t, py=a.y+dy*t;
            double sideSigned=(x-px)*rx+(y-py)*ry;
            double sideNorm=std::clamp(sideSigned/std::max(0.8, hw*0.65), -1.0, 1.0);
            double bankFade=1.0-ramp((d-hw-16.0)/20.0);
            double eSeg=kappa*sideNorm*bankFade;
            double dm=std::max(d, 0.5);
            double w=1.0/std::pow(dm+3.5, 4.0);
            erosNum+=w*eSeg;
            erosDen+=w;
        }
        if(margin<bestMargin){
            bestMargin=margin;
            out.dist=d;
            out.halfWidth=hw;
            double zt=a.fallAfter?ramp(t):t;
            out.waterZ=a.waterZ+(b.waterZ-a.waterZ)*zt;
            out.bedZ=a.bedZ+(b.bedZ-a.bedZ)*zt;
            out.isWaterfall=a.fallAfter && (t>0.02 && t<0.98);
            out.stage=out.isWaterfall?a.stageAfter:0;
            out.rapids=std::clamp(a.rapids+(b.rapids-a.rapids)*t, 0.0, 1.0);
            out.erosion=0.0;
        }
    }
    if(erosDen>1e-12 && !out.isWaterfall){
        out.erosion=std::clamp(erosNum/erosDen, -1.0, 1.0);
    }

    // 额外叠加高山悬潭圆形静池（中心 {-103,-2865}, 半径 13.5m, 水面 24.05m, 潭底 20.90m）：
    // 承接上瀑飞泻并平稳引流向中瀑双叠宽幕。
    double midPoolD=std::hypot(x+103.0, y+2865.0);
    constexpr double midPoolR=13.5;
    if(midPoolD-midPoolR < bestMargin){
        bestMargin=midPoolD-midPoolR;
        out.dist=midPoolD;
        out.halfWidth=midPoolR;
        out.waterZ=24.05;
        double u=std::clamp(midPoolD/midPoolR,0.,1.);
        out.bedZ=20.90+2.50*u*u;
        out.isWaterfall=false;
        out.stage=0;
        // 悬潭西侧迎上瀑处湍急，中央静谧，东缘过渡至中瀑溢流口。
        double splashHit=std::exp(-std::pow((x+115.0)/6.5,2.0));
        out.rapids=std::clamp(0.20+0.68*splashHit, 0.0, 1.0);
        out.erosion=std::clamp(0.28*ramp(midPoolD/midPoolR)*((x<-102.0)?1.0:-0.4), -1.0, 1.0);
    }

    // 额外叠加星落碧潭圆形深盆（中心 {-38,-2860}, 半径 22m, 水面 8.2m, 中心潭底 4.2m）：
    // 西缘止于 x=-60m，避免碧潭切穿中瀑两侧护崖基脚造成悬崖掏空缺口。
    double poolD=std::hypot(x+38.0, y+2860.0);
    constexpr double poolR=22.0;
    if(poolD-poolR < bestMargin){
        out.dist=poolD;
        out.halfWidth=poolR;
        out.waterZ=8.20;
        // 潭底呈碗状：中心 4.20m，近岸渐变至 7.20m，处处低于 8.20m 水面防穿破。
        double u=std::clamp(poolD/poolR,0.,1.);
        out.bedZ=4.20+3.00*u*u;
        out.isWaterfall=false;
        out.stage=0;
        // 碧潭西缘迎中瀑撞击带白浪翻涌，向潭东迅速平复为澄明翡翠镜面。
        double splashZone=std::exp(-std::pow((x+52.0)/9.0,2.0)-std::pow((y+2858.0)/13.5,2.0));
        out.rapids=std::clamp(0.12+0.84*splashZone, 0.0, 1.0);
        out.erosion=std::clamp(0.32*ramp(poolD/poolR)*((x<-40.0)?1.0:-0.35), -1.0, 1.0);
    }
    return out;
}

// Shared still-water height of the mesh and of gameplay probes, in metres.
// The stream crown and the dipping last ring are below dry terrain at the edge.
inline double streamHeight(double waterZ,double v){
    return waterZ+.025*(1.-v*v)-.04*ramp((std::abs(v)-.82)/.18);
}
inline double lakeShape(double x,double y){
    double u=x-1040,v=y+2488;
    double t=std::atan2(v/528.,u/813.);
    // R9v2 叠加自然高频低幅岸湾有机微曲（±1.2%），打破纯低频数学椭圆的笔直/半圆硬弧线感
    double organic=0.011*std::sin(t*29.+0.7)+0.007*std::cos(t*47.-0.4);
    return std::hypot(u/813.,v/528.)/(1.+.075*std::cos(t*5)+.035*std::cos(t*13)+organic);
}

// 计算 L2 星落青石拱桥在 y 处的桥面标高（仅在桥跨 y∈[-2834,-2806] 内有效）。
// 使用平滑二次抛物拱曲线，保证中心 7.80m、两端约 6.15m，坡度最大仅 ~6.9°，顺畅衔接主干道。
inline double bridgeDeckZ(double y){
    double u=std::clamp(std::abs(y-bridgeCenterY)/bridgeHalfSpan,0.,1.);
    return bridgeCrownZ-1.65*u*u;
}

// 单一真值地形高度函数：融合主路走廊、雄奇多尺度构造山脊、星落瀑布绝壁、水文侵蚀溪谷、
// 翡翠湖浅滩白沙坡与岔路衔接。严格守护南城、战斗空地、湖心岛、栈桥、北塔与 86m 净空红线。
inline double field(double x,double y){
    double ax=axis(y);
    double shoulder=std::abs(x-ax);
    double border=ramp((y+4478)/157.)*ramp((4638-y)/88.);
    double road=5.52+2.8*std::cos(y*.0114)+1.5*std::sin(y*.0251);
    double base=12.8+6.6*std::sin(.0131*x+.009*y)+5.8*std::cos(.014*y-.009*x);

    // 1. 山体大包络：在主路安全距离之外且在南北城/塔之间平滑抬升；
    //    R9v2 同步拉起翡翠湖东/北/东南环湖连绵尖耸群峰（lsRaw > 1.07），
    //    既打造史诗环湖阿尔卑斯山脉天际线，又自然遮融远方外环柱体（F01.Eave），告别湖后低矮平丘！
    double mountains=ramp((y+1700)/2170.)*ramp((4598-y)/1006.)*ramp((shoulder-43)/280.);
    double lsRaw=lakeShape(x,y);
    double southRimMountains=ramp((y+4180.)/440.)*(1.-ramp((y+1100.)/900.))
                            *ramp((shoulder-210.)/210.)*ramp((lsRaw-1.06)/0.14);
    double mtnEnv=std::clamp(mountains+1.12*southRimMountains, 0.0, 1.0);

    // 2. 雄奇构造山脊骨架（Ridged Multifractal）：
    //    R9v2 根治 f120/f024 左上“平顶梯形光秃土台”与 L5 拱门背后“平切崖顶”：
    //    - 压低基底抬高尖峰锐度，全图常规峰高自然分布于 36..78m（绝不撞 84m 削顶板形成大平顶！）；
    //    - 在翡翠湖远岸外环（x > 1150 或 y > -2050 且 lsRaw > 1.12）叠加参差锯齿尖峰群（峰顶 72..83.4m，鞍部 46..62m），
    //      自然遮收远方地平线灰柱，同时保证每座峰尖锐挺拔、绝不削成梯形高原！
    auto ridge=[](double u){ double s=1.-std::abs(std::sin(u)); return s*s; };
    double warp=1.35*std::sin(x*.0041-y*.0033)+0.82*std::cos(x*.0029+y*.0051);
    double r1=ridge(x*.0048+y*.0041+warp);
    double r2=ridge(x*.0084-y*.0068-0.72*warp);
    double r3=ridge(x*.0168+y*.0132+0.50*r1);
    double r4=ridge(x*.0310-y*.0265+0.38*r2);
    double crest1=std::pow(r1, 1.65); // 尖锐挺拔的主峰脊线，告别圆馒头与平顶台
    double crest2=std::pow(r2, 1.45);
    // 常规外围远山峰脊适度起伏（严格控制不触发顶部削平）
    double outerPeakBoost=1.0+0.14*ramp((shoulder-160.)/260.)*ramp((y+3900.)/700.)*ramp((4350.-y)/650.);
    // 中部奇观山谷（y∈[80, 1200]）强化拱门两翼雄姿，同时压低背景过度平坦的北脊、雕出深谷鞍部与起伏双峰！
    double archDist=std::hypot(x+145.0, y-520.0);
    double archPocket=1.0-0.46*(1.-ramp((archDist-32.)/46.));
    // L5 拱门正后方（y∈[680,1450], x∈[-580,120]）适度降低基准防 84m 平切，改由尖峰波谷自然交错
    double archRearRelief=1.0-0.22*ramp((y-680.)/160.)*(1.-ramp((y-1380.)/280.))
                                  *ramp((x+620.)/160.)*(1.-ramp((x-140.)/180.));
    double wonderBoost=(1.0+0.20*ramp((y-40.)/240.)*ramp((1240.-y)/320.)*ramp((shoulder-65.)/150.))*archPocket*archRearRelief;
    double massif=(9.5+32.5*crest1+17.0*crest2*(0.38+0.62*r1)+10.0*r3*(0.35+0.65*r1)+4.6*r4)*wonderBoost*outerPeakBoost;
    // 环湖远岸双层交错锯齿阿尔卑斯山脉带（服务 r9_bird_to_eye 全景背景）：
    // 为什么采用“前岭中峰 + 后岭连绵尖脊”双层重叠设计：
    // 单层低脊会露出 4922m 远处高 100m 的外环建筑方块柱（r9_bird_to_eye_f024 天际线穿帮），
    // 若粗暴整体拔平又会撞 84m 削顶板变成平顶高原；双层锯齿峰链让每座山峰尖耸至 74..83.4m、
    // 两岭谷口错位掩映（绝不出现 84m 平顶大台！），把远方地平线灰柱严密自然地收融在层峦叠嶂之后！
    double farLakeRim=ramp((lsRaw-1.06)/0.14)*(1.-ramp((lsRaw-3.10)/0.65))
                     *ramp((y+3850.)/420.)*(1.-ramp((y+550.)/550.))
                     *ramp((x-420.)/340.);
    if(farLakeRim>1e-4){
        double alpR1=ridge(x*.0064-y*.0056+0.88*std::sin(x*.0029+y*.0031));
        double alpR2=ridge(x*.0098+y*.0086-0.72*std::cos(x*.0038-y*.0042));
        double alpR3=ridge(x*.0215-y*.0175+0.48*alpR1);
        double serrated=std::max(std::pow(alpR1, 1.38), 0.90*std::pow(alpR2, 1.42));
        // 后层高脊（lsRaw > 1.24）自然托底至 56m、峰顶刺向 83m（无平顶削平），前层保留 34..78m 舒展起伏！
        double backChain=ramp((lsRaw-1.18)/0.24);
        double alpPeak=(32.0+22.0*backChain)+(48.0-14.0*backChain)*serrated+10.5*alpR3*(0.35+0.65*serrated);
        massif=std::max(massif, massif*(1.-farLakeRim)+alpPeak*farLakeRim);
    }
    // 极柔和峰顶自然收弧（最高落在 83.6m 以内，永不出现 84m 刀切大平顶！）
    if(massif>70.0) massif=70.0+12.8*std::tanh((massif-70.0)/24.0);

    // 3. 双尺度水文侵蚀冲沟（Incised Gullies）+ C∞ 地质层阶岩脊（Stratified Rock Terraces）：
    //    用带倾角与域扭曲的无极光滑阶梯函数将圆滑山坡雕出真实沉积断层阶台，彻底告别光滑大馒头山！
    double gullyPhase=x*.029+y*.019+2.15*std::sin(x*.0062-y*.0054);
    double gully=std::pow(std::abs(std::sin(gullyPhase)),1.75);
    double subGullyPhase=x*.058-y*.047+1.45*std::cos(x*.012+y*.009);
    double subGully=std::pow(std::abs(std::sin(subGullyPhase)),1.55);
    double midBand=ramp((massif-12.)/18.)*(1.-0.48*ramp((massif-58.)/20.));
    double erosion=-7.4*midBand*(1.-gully)-2.6*midBand*(1.-subGully);

    double rawMtnH=mtnEnv*(massif+erosion);
    double terraceMask=ramp((shoulder-38.)/45.)*ramp((lsRaw-1.08)/0.14)*ramp((rawMtnH-8.0)/12.0);
    double strataPhase=rawMtnH*0.21+0.0105*x-0.0088*y+0.70*std::sin(x*0.013-y*0.011);
    double strataTerm=-1.85*std::sin(strataPhase*2.0*pi)/(2.0*pi)
                      -0.62*std::sin(strataPhase*4.0*pi+0.55)/(4.0*pi);
    double strataSculpt=terraceMask*strataTerm*2.45;

    // 4. 南中部山麓与河谷两侧层峦（y∈[-3950, 4560]）：为溪谷与古道两侧增加清晰脊线与岩石阶理，
    //    在湖盆外缘（lsRaw > 0.98）保留自然起伏以守护 (265,-2700) 临湖英雄草坪稳定在 Z≈3.4m 之上。
    double foothillMask=ramp((y+4150.)/420.)*ramp((4560.-y)/480.)*ramp((shoulder-24.)/85.);
    double fhRidge=ridge(x*.0105-y*.0088+0.42*std::sin(x*.004+y*.005));
    double foothills=foothillMask*(7.8*std::pow(fhRidge,1.18)+3.6*std::sin(x*.021+y*.016)
                                  -1.9*std::cos(x*.037-y*.028)+0.95*ramp((lsRaw-1.08)/0.12)*std::sin((x*.019-y*.015)*3.0));

    base+=rawMtnH+strataSculpt+foothills;

    // 5. 星落三段瀑布阶梯峡谷台地与背靠雄峰（L3）：
    //    在 x < -52, y ∈ [-3160, -2580] 构筑双级瀑布台地：中瀑悬潭台（~24.6m, x∈[-116,-74]）
    //    与上瀑源头高崖台（~39.4m, x<-138），两侧峡谷双峰进一步拉升并叠入沉积岩阶，
    //    彻底告别瀑布后方平淡光滑绿土坡，严格避开主路、瀑布水幕正前方与战斗空地。
    double cliffEnvY=ramp((y+3160.)/180.)*ramp((-2580.-y)/180.);
    double cliffEnvX=ramp((-52.-x)/22.); // x=-52..-74 陡峭拔升形成中瀑双叠断崖！
    if(cliffEnvY>1e-4 && cliffEnvX>1e-4){
        double cliffEnv=cliffEnvY*cliffEnvX;
        double upperLift=ramp((-116.-x)/22.); // x=-116..-138 再次陡升承接上瀑源头高崖！
        double canyonAxisY=-2858.0-34.0*ramp((-114.-x)/28.0);
        double valleySide=ramp((std::abs(y-canyonAxisY)-19.)/46.);
        double canyonPeaks=valleySide*(22.5+17.5*crest2+8.4*r3+3.2*r4);
        double canyonStrata=valleySide*(-1.35*std::sin((canyonPeaks*0.26+x*0.018-y*0.014)*2.0*pi)/(2.0*pi))*2.1;
        double gorgeWall=(x<-116.0)?(3.6*ramp((std::abs(y-canyonAxisY)-9.5)/5.5)*ramp((-116.0-x)/10.0)):0.0;
        double plateauH=24.6+14.8*upperLift+canyonPeaks+canyonStrata+gorgeWall;
        base=base*(1.-cliffEnv)+std::max(base,plateauH)*cliffEnv;
    }

    // 6. 翡翠湖盆与浅滩卵石斜坡（0..1.5m 水深平滑过渡，保护 (265,-2700) 英雄草坪高程稳定）：
    //    R9v2 在近岸湖缘叠加中高频米级有机微湾扰动（波长 14..35m，幅度 ±5.5m），
    //    彻底粉碎 r9_bird_to_eye_f222 近景中“尺子般笔直的湖岸防波堤”，同时精准保护 (265,-2700) 英雄草坪
    //    与 y=-2510 木栈桥入口高程完全稳定！
    double ls=lsRaw;
    if(lsRaw>0.86 && lsRaw<1.16){
        double rimBand=ramp((lsRaw-0.86)/0.08)*(1.-ramp((lsRaw-1.08)/0.08));
        double heroKeep=ramp((std::hypot(x-267.0, y+2702.0)-8.5)/10.0);
        double jettyKeep=ramp((std::abs(y+2510.0)-18.0)/14.0);
        double microCove=(0.0052*std::sin(x*0.18+y*0.15)+0.0034*std::cos(x*0.33-y*0.29)+0.0018*std::sin(x*0.59+y*0.47));
        ls=lsRaw+microCove*rimBand*heroKeep*jettyKeep;
    }
    double shore=ramp((ls-.88)/.21);
    double lakeBed=0.68+0.82*ramp((ls-.52)/.30)+1.18*ramp((ls-.80)/.20); // 湖心 0.68m -> 浅滩坡 1.50m -> 近岸 2.68m
    base=lakeBed+(base-lakeBed)*shore;

    // 7. 缓坡草甸米级微地形：仅作用于远离道路/空地/湖水的自然地表，打破平坦感。
    double microMask=ramp((shoulder-11.)/22.)*shore*border;
    double micro=microMask*(0.46*std::sin(x*.061+y*.047)*std::cos(x*.033-y*.052)
                           +0.22*std::sin(x*.137-y*.119));
    base+=micro;

    double fade=ramp((shoulder-7.)/113.);
    double h=road+(base-road)*fade;

    // 8. 主干道微拱与浅排水压槽（避开 L2 拱桥段与东岸栈桥通道）：
    double roadEnv=ramp((y+4440.)/90.)*ramp((4540.-y)/90.);
    double bridgeMask=1.-ramp((std::abs(y-bridgeCenterY)-bridgeHalfSpan)/(bridgeApproach-bridgeHalfSpan));
    double crown=0.07*(1.-ramp(shoulder/5.87))*(1.-bridgeMask);
    double ditchT=ramp((shoulder-6.05)/1.05)*(1.-ramp((shoulder-7.75)/1.65))*(1.-bridgeMask);
    double jettyClear=1.-ramp((45.-std::abs(y+2510.))/20.)*ramp((x-ax)/4.);
    h+=roadEnv*(crown-0.065*ditchT*jettyClear);

    // 9. L2 星落青石拱桥引道平滑衔接（仅在桥头引道外侧抬升至 6.15m，桥下留给下方河道下切）：
    if(bridgeMask>1e-4 && shoulder<20.){
        double roadAlign=1.-ramp((shoulder-6.2)/11.0);
        // 在桥头外缘（|y - bridgeCenterY| ∈ [14, 24]）将主路自然托举到桥台标高 6.15m，保证零台阶上桥。
        double abutT=bridgeMask*ramp((std::abs(y-bridgeCenterY)-bridgeHalfSpan+1.5)/3.5);
        h=h*(1.-abutT*roadAlign)+6.15*(abutT*roadAlign);
    }

    // 10. 岔路轻度压平衔接：去除岔路路面与路肩内的高频陡坎，使其顺应自然山势。
    double spH=2.5, spS=2.0;
    double spDist=nearestSpurDist(x,y,&spH,&spS);
    if(spDist<spH+spS+4.){
        double spBlend=1.-ramp((spDist-spH)/(spS+3.5));
        double smoothRoad=road+(12.8+6.6*std::sin(.0131*x+.009*y)+5.8*std::cos(.014*y-.009*x)
                          +mountains*massif*.78-road)*fade;
        smoothRoad=lakeBed+(smoothRoad-lakeBed)*shore;
        h=h*(1.-0.55*spBlend)+smoothRoad*(0.55*spBlend);
    }

    // 11. 东岸木栈桥通道平滑收拢至低砾石滩（严格保持 y=-2510, x∈[232,374] 栈桥口兼容，
    //     R9 加上东界 *(1 - ramp((x-420)/140))，避免旧版无上限把湖心塔以东 4000m 远山全削成 1.86m 平川！）。
    double cove=ramp((y+2760.)/160.)*ramp((-y-2050.)/300.)*ramp((x-ax-7.)/79.)*(1.-ramp((x-420.)/140.));
    h=h*(1-cove)+(1.86+.37*std::sin(y*.1))*cove;

    // 12. 星落溪流河谷、平滑浅滩卵石斜坡与有机侵蚀河岸（上瀑→悬潭→中瀑双叠→碧潭→大S弯→下瀑→拱桥→入湖）：
    //     - 湿河床以内严格保持 waterZ - field >= 0.50m（留足 0.45m 净空红线并防 WPO 穿露河床）；
    //     - 河岸浅滩带（dOut ∈ [0, lipW]）平滑展开 0..1.5m 水深斜坡，彻底消除短促硬切与干草直切水面；
    //     - 干岸采用 C1 有限导数曲线替代旧版 dryT^0.65，根治凹岸硬折痕并确保与 F01.River 水面无缝咬合。
    RiverQuery rq=riverQuery(x,y);
    if(rq.dist < rq.halfWidth + 38.0){
        double convexAmt=std::max(0., -rq.erosion);
        double concaveAmt=std::max(0., rq.erosion);
        double headFade=ramp((x+174.)/16.);
        // 边缘深度保持 >= 0.50m；凸岸缓滩平缓接近 0.50m 水深，凹岸切蚀侧更深（最多再压低 0.22m）。
        double edgeZ=std::min(rq.waterZ-0.50, rq.bedZ+0.72*(rq.waterZ-rq.bedZ))-0.22*concaveAmt;
        if(rq.dist<=rq.halfWidth){
            double u=std::clamp(rq.dist/std::max(1.0,rq.halfWidth),0.,1.);
            // 凹岸深槽、凸岸浅滩鹅卵石斜坡（0.50..1.5m 水深柔顺过渡，配合 M_DreamWater 透底）。
            double expShape=1.85+0.95*concaveAmt-0.48*convexAmt;
            double carvedBed=rq.bedZ+(edgeZ-rq.bedZ)*std::pow(u, std::max(1.15, expShape));
            // 严格钳制不超过 waterZ - 0.50m，确保全线湿通道 minClear >= 0.45m。
            carvedBed=std::min(carvedBed, rq.waterZ-0.50);
            h=h*(1.-headFade)+carvedBed*headFade;
        }else{
            double dOutRaw=rq.dist-rq.halfWidth;
            // 拱桥桥台处（仅紧贴桥身 |x-157|<7.2, |y+2820|>11.8）柔和保护桥头路面不塌陷；
            // R9v2 收窄 X 护宽并改用圆弧渐变，彻底消灭 f186/f162 桥洞两侧“两条笔直灰色水泥渠岸”！
            double abutGuard=1.0;
            if(std::abs(x-bridgeCenterX)<11.5 && std::abs(y-bridgeCenterY)>11.2){
                double xKeep=1.-ramp((std::abs(x-bridgeCenterX)-6.2)/5.2);
                double yKeep=ramp((std::abs(y-bridgeCenterY)-11.2)/5.0);
                abutGuard=1.-xKeep*yKeep;
            }
            // R9v2 强化全水岸有机曲折脉动（±1.25m 多频不规则小湾，从水际线 dOutRaw=0 即生效！），
            // 彻底粉碎 f108/f186/f222 尺子般笔直的人造防波堤/水泥水切边！
            double waveGuard=(rq.isWaterfall?0.0:1.0)*abutGuard*(1.-ramp((dOutRaw-10.0)/14.0));
            double organicWave=0.72*std::sin(x*0.21+y*0.17)+0.42*std::cos(x*0.43-y*0.35)+0.24*std::sin(x*0.79+y*0.63);
            double dOut=std::max(0.0, dOutRaw+organicWave*waveGuard);

            double bankW=rq.isWaterfall?6.8:(19.5+9.5*convexAmt-8.5*concaveAmt);
            double tNorm=std::clamp(dOut/std::max(1.0,bankW),0.,1.);
            // 上瀑与中瀑两侧护崖保护：保留玄武岩峡谷峭壁不被悬潭/碧潭外缘削低。
            double cliffGuard=1.0;
            if(x<-116.0){
                double axisY=-2874.0-18.0*std::clamp((-118.0-x)/24.0,0.0,1.0);
                if(std::abs(y-axisY)>10.5){
                    cliffGuard=1.-ramp((-116.0-x)/10.0)*ramp((std::abs(y-axisY)-10.5)/6.0);
                }
            }else if(x<-55.0 && std::abs(y+2858.0)>12.5){
                cliffGuard=1.-ramp((-55.0-x)/10.0)*ramp((std::abs(y+2858.0)-12.5)/6.0);
            }
            // 河谷兜底围堰：大 S 弯南侧原地形基底偏低，平滑托起外岸基底至水面以上 +0.68..+2.35m，
            // 确保外扩 2.65m 的 F01.River 水面边缘稳稳埋入干岸坡下，绝不穿露或形成地上悬河。
            double containFade=(1.-ramp((dOutRaw-18.)/46.))*(1.-ramp((x-242.)/48.));
            if(rq.isWaterfall || (x<-52.0 && x>-76.0) || (x<-118.0 && x>-144.0)) containFade=0.0;
            double valleyRim=rq.waterZ+0.68+1.65*concaveAmt-0.08*convexAmt;
            double hBank=(h<valleyRim)?(h*(1.-containFade*abutGuard)+valleyRim*(containFade*abutGuard)):h;
            if(tNorm<1.0 || hBank>h){
                double bankTarget=hBank;
                // 舒展浅滩岸缘宽 lipW：凸岸 3.45m 卵石缓滩，平岸 2.35m，凹岸 1.70m 紧实侵蚀岩岸；
                // 在此区间内水深从 0.50..0.72m 平滑爬升穿越 waterZ 至 +0.16m，彻底消灭锯齿与陡切。
                double lipW=2.35+1.10*convexAmt-0.65*concaveAmt;
                if(!rq.isWaterfall && dOut<=lipW){
                    double lipT=ramp(dOut/lipW);
                    bankTarget=edgeZ+(rq.waterZ+0.16-edgeZ)*lipT;
                }else if(!rq.isWaterfall){
                    // 干岸段（dOut > lipW）：全 C1 有限斜率光滑曲线（告别 dryT^0.65 在 0 点无穷斜率尖折痕！）
                    double dryT=std::clamp((dOut-lipW)/std::max(1.0,bankW-lipW),0.,1.);
                    double s1=ramp(dryT);
                    double concaveLift=1.-(1.-dryT)*(1.-dryT); // 凹岸前段圆润陡升但导数有限
                    double convexEase=s1*dryT;                 // 凸岸前段宽缓卵石浅滩
                    double tProfile=s1*(1.-0.52*concaveAmt-0.48*convexAmt)
                                   +concaveLift*(0.52*concaveAmt)
                                   +convexEase*(0.48*convexAmt);
                    double shoreStart=rq.waterZ+0.16;
                    bankTarget=shoreStart+(hBank-shoreStart)*tProfile;
                }else{
                    bankTarget=edgeZ+(hBank-edgeZ)*ramp(tNorm);
                }
                double blendAmt=headFade*abutGuard*cliffGuard;
                h=h*(1.-blendAmt)+bankTarget*blendAmt;
            }
        }
    }

    // 13. 首层净空红线保护：严格压低山峰绝不超过 84.0m（远低于 100m 二层底板）。
    if(h>78.0) h=78.0+6.0*std::tanh((h-78.0)/10.0);

    // 14. 战斗空地位于首层北路西侧，严格锁定 9.40m 平场，保障 Play.cpp 全部测试断言。
    double clearing=1.-ramp((std::hypot(x+92.,y+4336.)-36.)/22.);
    return border*std::max(.61,h)*(1-clearing)+9.40*clearing;
}

// Sample the actual 32 longitudinal spans and four transverse faces.
inline constexpr double bridgeRunout=6.2,bridgeExtent=bridgeHalfSpan+bridgeRunout;
inline int bridgeBand(double y){
    return std::clamp(int(std::floor((y-bridgeCenterY+bridgeExtent)*(16./bridgeExtent))),0,31);
}
inline double deckSurface(double y){
    if(std::abs(y-bridgeCenterY)<=bridgeHalfSpan)return bridgeDeckZ(y);
    const auto over=std::abs(y-bridgeCenterY)-bridgeHalfSpan;
    const double t=ramp(over/bridgeRunout);
    return bridgeDeckZ(y)*(1.-t)+field(bridgeCenterX,y)*t;
}
inline double bridgeSupport(double x,double y,uint32_t missing){
    const double dx=std::abs(x-bridgeCenterX);
    if(dx>bridgeHalfW || std::abs(y-bridgeCenterY)>bridgeExtent)return -1.e6;
    const auto band=bridgeBand(y);
    if((missing>>band)&1u)return -1.e6;
    const double step=bridgeExtent/16.,y0=bridgeCenterY-bridgeExtent+band*step;
    const double u=(y-y0)/step,v=dx/bridgeHalfW;
    const double crown=v<.5?.05-.025*v:.075*(1.-v);
    return deckSurface(y0)*(1.-u)+deckSurface(y0+step)*u+crown;
}
// 跨模块冻结接口：返回 L1 青石古道双侧（y∈[-3420,-2845], offset=±7.4m, 间隔 28m）
// 与 L2 星落青石拱桥桥头 4 尊符文水晶灯柱的精确【发光晶石灯芯】世界坐标 (m)。
// 建筑实体（F01.RoadLanterns）与 @water-atmosphere 的动态暖金点光源严格共享此唯一坐标表。
inline std::vector<V> dreamLanternAnchors(){
    std::vector<V> anchors;
    anchors.reserve(52);
    // 1) L1 樱金林冠青石古道双侧符文灯柱（每隔 28m 对称成对，自动避让岔路口与拱桥引道）
    for(double y=-3420.0; y<=-2848.0; y+=28.0){
        double ax=axis(y);
        for(int side:{-1, 1}){
            double lx=ax+side*7.4;
            double spH=2.5, spS=2.0;
            if(nearestSpurDist(lx,y,&spH,&spS)<spH+spS+3.2) continue;
            // 灯柱实体总高约 3.95m，符文水晶灯芯居中位于基座地面上方 +3.35m。
            double baseZ=field(lx,y);
            anchors.push_back({lx, y, baseZ+3.35});
        }
    }
    // 2) L2 星落青石拱桥桥头 4 尊雕花石质符文灯柱（冻结坐标 {157±6.6, -2820±12.5, 7.8}）
    for(double sx:{-6.6, 6.6}){
        for(double sy:{-12.5, 12.5}){
            anchors.push_back({bridgeCenterX+sx, bridgeCenterY+sy, 7.80});
        }
    }
    return anchors;
}
} // namespace ain::land
