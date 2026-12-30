// 梦幻国度确定性三态渲染管线（R4 零闪烁架构）：
// WIREFRAME（SAO 起始之城全息线框占位） -> MATERIALIZING（青白/鎏金扫描波前展开） -> SETTLED（永久稳态，严禁修修补补！）
struct FFieldDressing {
    struct Place : ain::plants::Placement { uint32_t slot; };
    uint32_t plantBase=0;
    std::vector<uint32_t> sitePatch;
    std::shared_ptr<const ain::breakage::Damage> AppliedDamage;
    bool removed(uint32_t id)const{
        if(!AppliedDamage || !id)return false;
        auto it=AppliedDamage->find(id);
        return it!=AppliedDamage->end() && it->second.broken();
    }
    double TreeRange=1.,GroundRange=1.;
    bool LimitedRange=false,ReactiveWater=false;
    enum class ESectionState : uint8 {
        Unloaded = 0,
        Wireframe = 1,
        Materializing = 2,
        Settled = 3
    };
    struct Patch {
        ain::V centre{};
        double radius = 0;
        int kind = 0, detail = 0;
        bool instanced=false, rangeHidden=false;
        ESectionState state = ESectionState::Unloaded;
        std::vector<Place> instances;
        UProceduralMeshComponent* mesh = nullptr;
    };
    // 单个 64m 确定性空间区块记录（每个子区块独立持有 Solid/Water/Holo 组件，彻底规避 UE 5.9 多 Section>=3 材质槽回退 WorldGridMaterial！）
    struct FSectorRecord {
        TWeakObjectPtr<UProceduralMeshComponent> MainComp;
        TWeakObjectPtr<UProceduralMeshComponent> SectorComp;
        TWeakObjectPtr<UProceduralMeshComponent> HoloComp;
        int32 SolidSection = -1;
        int32 WaterSection = -1;
        int32 HoloSection = -1;
        ain::V CenterLocal{};
        double RadiusM = 32.0;
        ESectionState State = ESectionState::Settled;
    };
    struct FPageHoloHost {
        TWeakObjectPtr<UProceduralMeshComponent> MainComp;
        TArray<TWeakObjectPtr<UProceduralMeshComponent>> Children;
    };
    struct FUpperPlateRef {
        TWeakObjectPtr<UProceduralMeshComponent> Comp;
        int32 Section = 0;
    };
    struct FVinePart {
        UProceduralMeshComponent* mesh = nullptr;
        ain::V center{};
        double radius = 0.0;
        ESectionState state = ESectionState::Unloaded;
    };
    ain::plants::Placements Sites;
    ain::plants::Grove Grove;
    ain::plants::RealTreeLibrary RealTrees;
    ain::plants::VineLibrary Vines;
    bool HasRealTrees = false;
    bool HasVines = false;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
    // R8/R9 全面 HISM 实例化架构：
    // 1) 7 个树种各自使用 1 对共享 HISM（Trunk/Leaves）；
    // 2) 6 套 R9 实体地被/溪石各自使用 1 枚共享 HISM（配合合理 CullDistance 与 PerInstanceRandom 色彩微差）；
    // 3) 额外使用 SM_R9_MossRock 大尺度雕塑实例化补充瀑布峡谷/大 S 弯凹岸/L5 巨石拱门悬崖巨岩群；
    // 仅在 Mac 非 Shipping 下启用，VisionOS 与 Shipping 保持原有 RealTrees.bin / Grove.bin 回退路径。
    struct FR8TreePair {
        UHierarchicalInstancedStaticMeshComponent* Trunk = nullptr;
        UHierarchicalInstancedStaticMeshComponent* Leaves = nullptr;
        double BoundsHeightM = 1.0;
        int32 InstanceCount = 0;
        bool bDirty = false;
        const TCHAR* Name = TEXT("");
    };
    struct FR9GroundSlot {
        UHierarchicalInstancedStaticMeshComponent* Mesh = nullptr;
        double ScaleDivisorM = 1.0;
        int32 fadeEndCm = 0;
        int32 InstanceCount = 0;
        bool bDirty = false;
        const TCHAR* Name = TEXT("");
    };
    static constexpr int32 kR8SpeciesCount = 7;
    static constexpr int32 kR9GroundCount = 6;
    FR8TreePair R8Trees[kR8SpeciesCount];
    FR9GroundSlot R9Ground[kR9GroundCount];
    UHierarchicalInstancedStaticMeshComponent* R9ValleyCliffs = nullptr;
    TArray<UHierarchicalInstancedStaticMeshComponent*> R9VineHISMs;
    bool HasR8Trees = false;
    bool HasR9Ground = false;
    bool HasR9Vines = false;
    int32 R8TotalInstances = 0;
    int32 R9GroundTotalInstances = 0;
    int32 R9ValleyCliffInstances = 0;
    int32 R9VineInstances = 0;
    struct Instance {
        UHierarchicalInstancedStaticMeshComponent* a=nullptr;
        UHierarchicalInstancedStaticMeshComponent* b=nullptr;
        int32 i=0,j=0;
    };
    TMap<uint32_t,Instance> Placed;
    TMap<uint32_t,FTransform> Hidden;
    TSet<uint32_t> Falling,ChangedSites;
    struct Extra {Instance instance;FTransform transform;ain::breakage::Kind material;};
    TArray<Extra> Extras;
    struct Lily { uint32_t id;int32 index;FTransform rest;float rise; };
    TArray<Lily> Lilies;
    double LilyClock=-1.;

    static int32 R8SlotForSpecies(int species) {
        using namespace ain::plants;
        switch (species) {
            case Broadleaf:       return 0;
            case SakuraTree:      return 1;
            case GoldenTree:      return 2;
            case Conifer:         return 3;
            case UnderstoryShrub: return 4;
            case GinkgoTree:      return 5;
            case MapleTree:       return 6;
            default:              return -1;
        }
    }

    static int32 R9GroundSlotForSpecies(int species) {
        using namespace ain::plants;
        switch (species) {
            case MeadowGrass: return 0;
            case Wildflower:  return 1;
            case WetlandReed: return 2;
            case WaterLily:   return 3;
            case GlowFlora:   return 4;
            case ForestRock:  return 5;
            default:          return -1;
        }
    }

    bool UseR8HISM(int species) const {
        const int32 slot = R8SlotForSpecies(species);
        return HasR8Trees && slot >= 0 && R8Trees[slot].Trunk && R8Trees[slot].Leaves;
    }

    bool UseR9GroundHISM(int species) const {
        const int32 slot = R9GroundSlotForSpecies(species);
        return HasR9Ground && slot >= 0 && R9Ground[slot].Mesh != nullptr;
    }

    // 批量提交脏 HISM（树 + 地被），避免逐株 AddInstance 触发重复构建 BVH
    void FlushR8Trees() {
        for (int32 i = 0; i < kR8SpeciesCount; ++i) {
            auto& p = R8Trees[i];
            if (!p.bDirty) continue;
            if (p.Trunk) p.Trunk->MarkRenderStateDirty();
            if (p.Leaves) p.Leaves->MarkRenderStateDirty();
            p.bDirty = false;
        }
        for (int32 i = 0; i < kR9GroundCount; ++i) {
            auto& g = R9Ground[i];
            if (!g.bDirty) continue;
            if (g.Mesh) g.Mesh->MarkRenderStateDirty();
            g.bDirty = false;
        }
    }

    // 利用 SM_R9_MossRock 大尺度雕塑实例化补充山谷悬崖巨岩群（瀑布峡谷双翼、大 S 弯凹岸、L5 巨石拱门峡崖与湖岸滚石），
    // 显著强化参考片级竖直断裂层理峭壁的包裹感与立体剪影，且全部按 field(wx,wy) 埋根贴地并避让道路/河心/运镜走廊。
    void InitR9ValleyCliffs(AActor* Owner, UStaticMesh* RockMesh, UMaterialInterface* RockMat) {
        if (!Owner || !RockMesh || R9ValleyCliffs) return;
        R9ValleyCliffs = Fixture<UHierarchicalInstancedStaticMeshComponent>(Owner);
        R9ValleyCliffs->SetStaticMesh(RockMesh);
        R9ValleyCliffs->SetMobility(EComponentMobility::Movable);
        R9ValleyCliffs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        R9ValleyCliffs->SetCanEverAffectNavigation(false);
        R9ValleyCliffs->SetCastShadow(true);
        R9ValleyCliffs->bCastDynamicShadow = true;
        // 1.4km~1.85km 超远剔除距离，确保鸟瞰与 L5 山谷全览中远景悬崖巨岩群稳态可见
        R9ValleyCliffs->SetCullDistances(140000, 185000);
        R9ValleyCliffs->NumCustomDataFloats = 1;
        if (RockMat) R9ValleyCliffs->SetMaterial(0, RockMat);

        struct FCliffSpec {
            double wx, wy;
            float sx, sy, sz;
            float yawDeg, pitchDeg, rollDeg;
            float sinkFrac; // 按 sz 比例埋入山体消除陡坡悬空角
            float tint;
        };
        // 所有坐标均经 Geography.h 与 6 支 R9 镜头航线净空核验：零挡主路、零挡瀑布水幕、零挡相机
        static const FCliffSpec kCliffs[] = {
            // === 1. 上瀑与中瀑峡谷双翼峭壁护崖（强化三段飞瀑峡谷幽深包裹感） ===
            {-148.0, -2912.0, 5.2f, 4.4f, 6.0f,  22.f,  6.f, -4.f, 0.36f, 0.25f},
            {-134.0, -2916.0, 6.2f, 4.8f, 7.2f, 118.f, -5.f,  6.f, 0.38f, 0.42f},
            {-122.0, -2904.0, 4.8f, 3.8f, 5.4f, -45.f,  7.f, -5.f, 0.36f, 0.62f},
            {-146.0, -2870.0, 5.4f, 4.2f, 5.8f,  75.f, -4.f,  5.f, 0.36f, 0.33f},
            {-130.0, -2862.0, 4.6f, 3.6f, 5.2f, 152.f,  5.f, -6.f, 0.38f, 0.55f},
            {-114.0, -2848.0, 5.0f, 4.0f, 5.6f, -20.f, -6.f,  4.f, 0.36f, 0.48f},
            // 中瀑双叠南护崖（y <= -2878，避开 -2858±11m 瀑布宽幕）
            { -82.0, -2884.0, 6.8f, 5.2f, 7.6f,  34.f,  5.f, -5.f, 0.38f, 0.30f},
            { -68.0, -2884.0, 5.8f, 4.6f, 6.8f, 128.f, -6.f,  4.f, 0.38f, 0.52f},
            { -54.0, -2886.0, 4.8f, 3.8f, 5.0f, -62.f,  4.f, -7.f, 0.36f, 0.68f},
            // 中瀑双叠北护崖（y >= -2836）
            { -82.0, -2834.0, 6.6f, 5.0f, 7.4f, -15.f, -5.f,  6.f, 0.38f, 0.38f},
            { -66.0, -2832.0, 5.6f, 4.4f, 6.4f,  95.f,  6.f, -4.f, 0.38f, 0.58f},
            { -52.0, -2832.0, 4.5f, 3.6f, 4.8f, 165.f, -4.f,  5.f, 0.36f, 0.74f},
            // 碧潭外缘南北岸巨礁（dPool ∈ [23, 30]m，形成半抱碧潭的自然岩框）
            { -44.0, -2885.0, 3.4f, 2.8f, 2.8f,  48.f,  4.f, -3.f, 0.32f, 0.44f},
            { -30.0, -2884.0, 2.8f, 2.2f, 2.2f, 132.f, -5.f,  4.f, 0.32f, 0.66f},
            { -42.0, -2834.0, 3.6f, 2.9f, 3.0f, -38.f,  5.f,  4.f, 0.32f, 0.36f},
            { -24.0, -2835.0, 2.9f, 2.3f, 2.4f,  86.f, -3.f, -5.f, 0.32f, 0.54f},

            // === 2. 大 S 弯河道侵蚀凹岸与下瀑两岸巨岩群（强化河流转折与跌水地质骨骼） ===
            {   4.0, -2818.0, 3.0f, 2.2f, 2.4f,  18.f,  5.f, -4.f, 0.34f, 0.40f},
            {  14.0, -2817.0, 3.6f, 2.6f, 2.9f, 108.f, -4.f,  5.f, 0.34f, 0.58f},
            {  24.0, -2824.0, 2.6f, 2.0f, 2.0f, -52.f,  4.f, -3.f, 0.32f, 0.72f},
            {  34.0, -2896.0, 3.2f, 2.4f, 2.5f,  64.f, -5.f,  4.f, 0.34f, 0.34f},
            {  44.0, -2900.0, 3.8f, 2.8f, 3.0f, 146.f,  6.f, -5.f, 0.34f, 0.50f},
            {  54.0, -2894.0, 2.8f, 2.1f, 2.2f, -24.f, -4.f,  3.f, 0.32f, 0.64f},
            {  66.0, -2858.0, 3.2f, 2.4f, 2.6f,  82.f,  5.f, -4.f, 0.34f, 0.46f},
            {  78.0, -2852.0, 2.8f, 2.2f, 2.1f, 168.f, -4.f,  5.f, 0.32f, 0.62f},
            {  68.0, -2827.0, 3.4f, 2.6f, 2.8f, -40.f,  4.f, -4.f, 0.34f, 0.38f},
            {  84.0, -2823.0, 2.6f, 2.0f, 2.0f,  52.f, -3.f,  4.f, 0.32f, 0.70f},

            // === 3. L5 天穹巨石拱门山谷（-145,520,48）两翼悬崖层理巨岩群（告别平滑山坡！） ===
            // 西侧峡崖群（画面左翼，对标参考片左崖陡峭层理绝壁）
            {-226.0,  450.0, 8.2f, 6.2f, 8.8f,  28.f,  6.f, -5.f, 0.40f, 0.28f},
            {-212.0,  482.0, 9.0f, 6.8f, 9.6f, 112.f, -5.f,  6.f, 0.42f, 0.44f},
            {-202.0,  515.0, 8.6f, 6.4f, 9.2f, -34.f,  5.f, -4.f, 0.40f, 0.56f},
            {-196.0,  552.0, 7.8f, 5.8f, 8.4f,  74.f, -6.f,  5.f, 0.40f, 0.36f},
            {-218.0,  588.0, 9.4f, 7.2f, 9.8f, 155.f,  4.f, -6.f, 0.42f, 0.62f},
            {-242.0,  530.0, 9.6f, 7.5f,10.2f, -68.f, -5.f,  4.f, 0.42f, 0.32f},
            {-182.0,  496.0, 5.8f, 4.4f, 6.2f,  42.f,  4.f, -3.f, 0.36f, 0.48f},
            {-174.0,  526.0, 6.4f, 4.8f, 6.8f, 136.f, -4.f,  5.f, 0.38f, 0.66f},
            // 东侧峡崖群（画面右翼，严格让开 r9_valley_arch 视线走廊 x∈[-138,-104], y∈[350,455]）
            { -72.0,  458.0, 7.4f, 5.6f, 7.8f, -22.f,  5.f, -5.f, 0.40f, 0.34f},
            { -64.0,  498.0, 8.4f, 6.2f, 8.6f,  88.f, -6.f,  4.f, 0.40f, 0.52f},
            { -82.0,  535.0, 7.2f, 5.4f, 7.6f, 162.f,  5.f, -4.f, 0.38f, 0.42f},
            { -98.0,  565.0, 6.6f, 5.0f, 7.0f, -54.f, -4.f,  6.f, 0.38f, 0.64f},
            { -70.0,  585.0, 8.8f, 6.6f, 9.0f,  38.f,  6.f, -5.f, 0.42f, 0.30f},
            {-116.0,  524.0, 5.4f, 4.2f, 5.8f, 124.f, -5.f,  4.f, 0.36f, 0.58f},
            // 拱门后方峡谷纵深岩脊（增强前中远立体层次）
            {-164.0,  610.0, 7.6f, 5.8f, 8.0f,  15.f,  5.f, -4.f, 0.40f, 0.46f},
            {-126.0,  625.0, 7.2f, 5.4f, 7.4f, 105.f, -4.f,  5.f, 0.40f, 0.60f},

            // === 4. 英雄湖畔浅滩错落滚石群（对标参考片 ref_01/ref_07 左岸散落入水的雕塑滚石） ===
            { 276.5, -2713.2, 1.35f, 1.05f, 0.92f,  26.f,  5.f, -4.f, 0.26f, 0.32f},
            { 278.4, -2710.8, 0.95f, 0.80f, 0.68f, 114.f, -4.f,  6.f, 0.24f, 0.56f},
            { 274.2, -2704.5, 1.15f, 0.90f, 0.78f, -48.f,  3.f, -5.f, 0.25f, 0.44f},
            { 280.6, -2707.2, 0.85f, 0.72f, 0.62f,  72.f, -5.f,  4.f, 0.24f, 0.68f},
            { 272.0, -2696.4, 1.55f, 1.20f, 1.05f, 152.f,  4.f, -3.f, 0.26f, 0.38f},
            { 277.8, -2694.8, 1.10f, 0.88f, 0.74f, -18.f, -3.f,  5.f, 0.24f, 0.62f},
        };
        for (const auto& c : kCliffs) {
            const double gz = ain::land::field(c.wx, c.wy);
            const double wz = gz - double(c.sz) * double(c.sinkFrac);
            const FTransform xf(FRotator(c.pitchDeg, c.yawDeg, c.rollDeg),
                                FieldCM(ain::V{c.wx, c.wy, wz} - ain::play::origin),
                                FVector(c.sx, c.sy, c.sz));
            const int32 idx = R9ValleyCliffs->AddInstance(xf);
            R9ValleyCliffs->SetCustomDataValue(idx, 0, c.tint, false);
            Extras.Add(Extra{{R9ValleyCliffs,nullptr,idx,0},xf,ain::breakage::Kind::LooseRock});
            ++R9ValleyCliffInstances;
        }
        R9ValleyCliffs->MarkRenderStateDirty();
    }

    // R9 Round-2：全面替换旧 Vines.bin 塑料方片与圣诞彩带！
    // 严格按 Art/People/Vines_R8/Vines_R8_world_mounts.json 的 1:1 大世界坐标契约，
    // 通过共享 HISM 挂载全部 5 套真 3D 螺旋缠绕藤蔓与 L2 桥上 3D 立体多瓣桥花（SM_R8_Vine_L2Bridge_Flowers），
    // VisionOS 与 Shipping 仍保留原有 Vines.bin 回退路径零破坏！
    void InitR9LandmarkVines(AActor* Owner) {
        if (!Owner || HasR9Vines) return;
        auto* VineStemMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/MI_R8_VineStem.MI_R8_VineStem"));
        auto* IvyLeafMat  = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/MI_R8_IvyLeaf.MI_R8_IvyLeaf"));
        auto* FlowerMat   = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/MI_R9_Wildflower.MI_R9_Wildflower"));

        auto MakeVineHISM = [&](const TCHAR* MeshPath, UMaterialInterface* Mat, int32 CullMaxCm) -> UHierarchicalInstancedStaticMeshComponent* {
            auto* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
            if (!Mesh) {
                UE_LOG(LogTemp, Warning, TEXT("SAO_R9_VINE_MISSING mesh=%s"), MeshPath);
                return nullptr;
            }
            auto* Comp = Fixture<UHierarchicalInstancedStaticMeshComponent>(Owner);
            Comp->SetStaticMesh(Mesh);
            Comp->SetMobility(EComponentMobility::Movable);
            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Comp->SetCanEverAffectNavigation(false);
            Comp->SetCastShadow(true);
            Comp->bCastDynamicShadow = true;
            Comp->SetCullDistances(CullMaxCm > 0 ? int32(CullMaxCm * 0.85) : 0, CullMaxCm);
            Comp->NumCustomDataFloats = 1;
            if (Mat) Comp->SetMaterial(0, Mat);
            R9VineHISMs.Add(Comp);
            return Comp;
        };

        auto AddMount = [&](UHierarchicalInstancedStaticMeshComponent* Comp,
                            double wx, double wy, double wz, float yawDeg,
                            float sx, float sy, float sz, float tint) {
            if (!Comp) return;
            const FTransform xf(FRotator(0.f, yawDeg, 0.f),
                                FieldCM(ain::V{wx, wy, wz} - ain::play::origin),
                                FVector(sx, sy, sz));
            const int32 idx = Comp->AddInstance(xf);
            Comp->SetCustomDataValue(idx, 0, tint, false);
            Extras.Add(Extra{{Comp,nullptr,idx,0},xf,ain::breakage::Kind::Fabric});
            Comp->MarkRenderStateDirty();
            ++R9VineInstances;
        };

        // 1) L5 天穹巨石拱门（1:1 真实 76m 跨度三维大螺旋缠绕主藤 + 不规则垂帘）
        auto* l5Stem   = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L5Arch_Stem.SM_R8_Vine_L5Arch_Stem"), VineStemMat, 180000);
        auto* l5Leaves = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L5Arch_Leaves.SM_R8_Vine_L5Arch_Leaves"), IvyLeafMat, 180000);
        AddMount(l5Stem,   -145.0, 520.0, 48.0, 0.f, 1.f, 1.f, 1.f, 0.42f);
        AddMount(l5Leaves, -145.0, 520.0, 48.0, 0.f, 1.f, 1.f, 1.f, 0.42f);

        // 2) L2 星落三孔青石拱桥（1:1 真实 28m 跨度螺旋缠柱藤茎 + 3D 三裂叶 + 582 朵真实 3D 立体五色多瓣桥花）
        auto* l2Stem    = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Stem.SM_R8_Vine_L2Bridge_Stem"), VineStemMat, 120000);
        auto* l2Leaves  = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Leaves.SM_R8_Vine_L2Bridge_Leaves"), IvyLeafMat, 120000);
        auto* l2Flowers = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L2Bridge_Flowers.SM_R8_Vine_L2Bridge_Flowers"), FlowerMat, 120000);
        AddMount(l2Stem,    157.0, -2820.0, 4.30, 0.f, 1.f, 1.f, 1.f, 0.46f);
        AddMount(l2Leaves,  157.0, -2820.0, 4.30, 0.f, 1.f, 1.f, 1.f, 0.46f);
        AddMount(l2Flowers, 157.0, -2820.0, 4.30, 0.f, 1.f, 1.f, 1.f, 0.50f);

        // 3) L3 中瀑双叠分水礁与南北护崖（不对称攀根抓岩 + 湿润深森绿垂帘）
        auto* l3Stem   = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L3Falls_Stem.SM_R8_Vine_L3Falls_Stem"), VineStemMat, 150000);
        auto* l3Leaves = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L3Falls_Leaves.SM_R8_Vine_L3Falls_Leaves"), IvyLeafMat, 150000);
        AddMount(l3Stem,   -63.0, -2858.0, 14.80, 0.f, 1.f, 1.f, 1.f, 0.38f);
        AddMount(l3Leaves, -63.0, -2858.0, 14.80, 0.f, 1.f, 1.f, 1.f, 0.38f);

        // 4) L6 浮空晶石群岛 4 座共享 HISM 实例（严格匹配 Vines_R8_world_mounts.json 缩放与 180° 错相）
        auto* l6Stem   = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Stem.SM_R8_Vine_L6Island_Stem"), VineStemMat, 200000);
        auto* l6Leaves = MakeVineHISM(TEXT("/Game/Runtime/FoliageR8/SM_R8_Vine_L6Island_Leaves.SM_R8_Vine_L6Island_Leaves"), IvyLeafMat, 200000);
        struct FIslandMount { double wx, wy, wz; float yaw, sx, sy, sz, tint; };
        static const FIslandMount kIslands[] = {
            {-240.0,   660.0, 74.0,   0.f, 1.0000f, 1.0000f, 1.0000f, 0.44f},
            { -80.0,   720.0, 64.0, 180.f, 0.6250f, 0.6250f, 0.7143f, 0.56f},
            {-190.0,   410.0, 58.0, 180.f, 0.5625f, 0.5625f, 0.6429f, 0.36f},
            { -95.0, -2890.0, 52.0,   0.f, 0.4062f, 0.4062f, 0.5179f, 0.48f},
        };
        for (const auto& m : kIslands) {
            AddMount(l6Stem,   m.wx, m.wy, m.wz, m.yaw, m.sx, m.sy, m.sz, m.tint);
            AddMount(l6Leaves, m.wx, m.wy, m.wz, m.yaw, m.sx, m.sy, m.sz, m.tint);
        }

        HasR9Vines = (R9VineInstances > 0);
        UE_LOG(LogTemp, Display, TEXT("SAO_R9_VINES_MOUNTED components=%d instances=%d active=%d"),
               R9VineHISMs.Num(), R9VineInstances, HasR9Vines ? 1 : 0);
    }

    void InitR8Trees(AActor* Owner,bool live) {
        if (!Owner) return;
        struct FR8Spec {
            const TCHAR* Name;
            const TCHAR* TrunkMesh;
            const TCHAR* LeavesMesh;
            const TCHAR* BarkMat;
            const TCHAR* LeafMat;
            double HeightM;
        };
        // meshBoundsHeightM 与 R9 Round-2 升级后的 Art/People/RealTrees_R8/ue_import_report.json 严格一致
        static const FR8Spec kSpecs[kR8SpeciesCount] = {
            {TEXT("Broadleaf"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Broadleaf_Trunk.SM_R8_Broadleaf_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Broadleaf_Leaves.SM_R8_Broadleaf_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_BroadleafBark.MI_R8_BroadleafBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_BroadleafLeaf.MI_R8_BroadleafLeaf"),
             5.6741},
            {TEXT("Sakura"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Sakura_Trunk.SM_R8_Sakura_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Sakura_Leaves.SM_R8_Sakura_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_SakuraBark.MI_R8_SakuraBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_SakuraLeaf.MI_R8_SakuraLeaf"),
             4.9167},
            {TEXT("Golden"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Golden_Trunk.SM_R8_Golden_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Golden_Leaves.SM_R8_Golden_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_GoldenBark.MI_R8_GoldenBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_GoldenLeaf.MI_R8_GoldenLeaf"),
             6.0275},
            {TEXT("Conifer"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Conifer_Trunk.SM_R8_Conifer_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Conifer_Leaves.SM_R8_Conifer_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_ConiferBark.MI_R8_ConiferBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_ConiferLeaf.MI_R8_ConiferLeaf"),
             9.0282},
            {TEXT("Shrub"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Shrub_Trunk.SM_R8_Shrub_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Shrub_Leaves.SM_R8_Shrub_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_ShrubBark.MI_R8_ShrubBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_ShrubLeaf.MI_R8_ShrubLeaf"),
             1.4868},
            {TEXT("Ginkgo"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Ginkgo_Trunk.SM_R8_Ginkgo_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Ginkgo_Leaves.SM_R8_Ginkgo_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_GinkgoBark.MI_R8_GinkgoBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_GinkgoLeaf.MI_R8_GinkgoLeaf"),
             5.6620},
            {TEXT("Maple"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Maple_Trunk.SM_R8_Maple_Trunk"),
             TEXT("/Game/Runtime/FoliageR8/SM_R8_Maple_Leaves.SM_R8_Maple_Leaves"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_MapleBark.MI_R8_MapleBark"),
             TEXT("/Game/Runtime/FieldLight/MI_R8_MapleLeaf.MI_R8_MapleLeaf"),
             4.9305},
        };
        // The original seven pairs remain untouched for reels. Only live
        // play selects the editor-built screen-size LODs, once per species.
        const bool useLods=live && !(FParse::Param(FCommandLine::Get(),TEXT("FieldProof")) &&
                                     FParse::Param(FCommandLine::Get(),TEXT("AuthorTrees")));
        int32 loaded=0;
        auto MakeHISM = [&](const TCHAR* MeshPath, const TCHAR* MatPath, bool bCastShadow,
                            int32 StartCullCm, int32 EndCullCm, bool tree=false) -> UHierarchicalInstancedStaticMeshComponent* {
            UStaticMesh* Mesh=nullptr;
            if(useLods && tree){
                const auto path=FString(MeshPath).Replace(TEXT("/Runtime/FoliageR8/"),TEXT("/Desktop/PlayerTrees/"));
                Mesh=LoadObject<UStaticMesh>(nullptr,*path,nullptr,LOAD_NoWarn|LOAD_Quiet);
                if(Mesh)++loaded;
            }
            if(!Mesh)Mesh=LoadObject<UStaticMesh>(nullptr,MeshPath);
            auto* Mat = LoadObject<UMaterialInterface>(nullptr, MatPath);
            if (!Mesh) {
                UE_LOG(LogTemp, Warning, TEXT("SAO_R8_HISM_MISSING mesh=%s"), MeshPath);
                return nullptr;
            }
            auto* Comp = Fixture<UHierarchicalInstancedStaticMeshComponent>(Owner);
            Comp->SetStaticMesh(Mesh);
            Comp->SetMobility(EComponentMobility::Movable);
            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Comp->SetCanEverAffectNavigation(false);
            Comp->SetCastShadow(bCastShadow);
            Comp->bCastDynamicShadow = bCastShadow;
            Comp->SetCullDistances(StartCullCm, EndCullCm);
            Comp->NumCustomDataFloats = 1;
            if (Mat) Comp->SetMaterial(0, Mat);
            return Comp;
        };
        int32 ReadyPairs = 0;
        for (int32 i = 0; i < kR8SpeciesCount; ++i) {
            auto& slot = R8Trees[i];
            slot.Name = kSpecs[i].Name;
            slot.BoundsHeightM = kSpecs[i].HeightM;
            slot.Trunk = MakeHISM(kSpecs[i].TrunkMesh, kSpecs[i].BarkMat, true, 0, 0, true);
            slot.Leaves = MakeHISM(kSpecs[i].LeavesMesh, kSpecs[i].LeafMat, true, 0, 0, true);
            if (slot.Trunk && slot.Leaves) ++ReadyPairs;
        }
        HasR8Trees = (ReadyPairs == kR8SpeciesCount);
        UE_LOG(LogTemp,Display,TEXT("SAO_TREE_LODS requested=%d loaded=%d expected=%d"),int(useLods),loaded,2*kR8SpeciesCount);

        // R9 新增：6 套全不透明实体地被/溪石共享 HISM（严格匹配 Flora_R9/ue_import_report.json 推荐缩放除数与安全视距）
        struct FR9GroundSpec {
            const TCHAR* Name;
            const TCHAR* MeshPath;
            const TCHAR* MatPath;
            double ScaleDivisorM;
            bool bCastShadow;
            int32 StartCullCm;
            int32 EndCullCm;
        };
        static const FR9GroundSpec kGroundSpecs[kR9GroundCount] = {
            // 为什么草/花关闭阴影且控制在 110~150m 剔除：单景可达 3~5 万簇，关 VSM 阴影靠顶点色根部 AO + 合理剔除可稳控 18GB 统一内存/Swap < 7GB！
            {TEXT("GrassClump"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_GrassClump.SM_R9_GrassClump"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_GrassClump.MI_R9_GrassClump"),
             0.5600, false, 10500, 14000},
            {TEXT("Wildflower"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_Wildflower.SM_R9_Wildflower"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_Wildflower.MI_R9_Wildflower"),
             0.5200, false, 11500, 15000},
            {TEXT("ReedClump"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_ReedClump.SM_R9_ReedClump"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_ReedClump.MI_R9_ReedClump"),
             1.9500, true, 22000, 26500},
            // WaterLily.height 为水平簇尺（0.44..1.08m），必须按 0.78m 缩放而非垂直高 0.1602m
            {TEXT("WaterLily"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_WaterLily.SM_R9_WaterLily"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_WaterLily.MI_R9_WaterLily"),
             0.7800, false, 19000, 23500},
            {TEXT("GlowFlora"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_GlowFlora.SM_R9_GlowFlora"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_GlowFlora.MI_R9_GlowFlora"),
             0.4500, false, 14500, 18500},
            {TEXT("MossRock"),
             TEXT("/Game/Runtime/FloraR9/SM_R9_MossRock.SM_R9_MossRock"),
             TEXT("/Game/Runtime/FieldLight/MI_R9_MossRock.MI_R9_MossRock"),
             0.7800, true, 22000, 27000},
        };
        int32 ReadyGround = 0;
        for (int32 i = 0; i < kR9GroundCount; ++i) {
            auto& g = R9Ground[i];
            g.Name = kGroundSpecs[i].Name;
            g.ScaleDivisorM = kGroundSpecs[i].ScaleDivisorM;
            g.Mesh = MakeHISM(kGroundSpecs[i].MeshPath, kGroundSpecs[i].MatPath,
                              kGroundSpecs[i].bCastShadow, kGroundSpecs[i].StartCullCm, kGroundSpecs[i].EndCullCm);
            if (g.Mesh) ++ReadyGround;
            if(live && i<2 && g.Mesh){
                const auto path=FString(kGroundSpecs[i].MatPath).Replace(TEXT("/Runtime/FieldLight/"),TEXT("/Desktop/PlayerTrees/"));
                if(auto* edge=LoadObject<UMaterialInterface>(nullptr,*path,nullptr,LOAD_NoWarn|LOAD_Quiet)){
                    // Fade each clump around its own root before its 10/11 m patch ends.
                    const auto shape=FString(kGroundSpecs[i].MeshPath).Replace(TEXT("/Runtime/FloraR9/"),TEXT("/Desktop/PlayerTrees/"));
                    if(auto* clump=LoadObject<UStaticMesh>(nullptr,*shape,nullptr,LOAD_NoWarn|LOAD_Quiet)){
                        g.Mesh->SetStaticMesh(clump);
                        g.Mesh->SetMaterial(0,edge);
                        g.fadeEndCm=i==0?7400:7800;
                        g.Mesh->SetCullDistances(i==0?2400:2800,g.fadeEndCm);
                    }
                }
            }
        }
        HasR9Ground = (ReadyGround == kR9GroundCount);
        if(live)UE_LOG(LogTemp,Display,TEXT("SAO_GRASS_EDGE grass_cm=%d flower_cm=%d"),
            R9Ground[0].fadeEndCm,R9Ground[1].fadeEndCm);
        if (R9Ground[5].Mesh) {
            InitR9ValleyCliffs(Owner, R9Ground[5].Mesh->GetStaticMesh(), R9Ground[5].Mesh->GetMaterial(0));
        }
        InitR9LandmarkVines(Owner);
        UE_LOG(LogTemp, Display, TEXT("SAO_R9_HISM_INIT treePairs=%d/%d ground=%d/%d cliffs=%d vines=%d activeTree=%d activeGround=%d activeVines=%d"),
               ReadyPairs, kR8SpeciesCount, ReadyGround, kR9GroundCount, R9ValleyCliffInstances, R9VineInstances,
               HasR8Trees ? 1 : 0, HasR9Ground ? 1 : 0, HasR9Vines ? 1 : 0);
    }
#endif
    std::vector<Patch> Patches;
    TArray<FVinePart> VineParts;
    struct Request { Patch* part; double distance; int detail; };
    std::vector<Request> Pending;
    UPointLightComponent* Stall = nullptr;
    int Lantern = -1;
    bool HasClouds = false;
    TStrongObjectPtr<UMaterialInterface> Ground;
    // 动态材质实例：M_Grove、M_RealTree（真 3D 树木/灌木）、M_DreamWater/M_ShallowWater、M_Day、M_Facet、M_Firefly、M_HoloGrid
    TStrongObjectPtr<UMaterialInstanceDynamic> Leaf, RealLeaf, Water, Sky, Facet, Firefly, HoloGrid;
    TStrongObjectPtr<UMaterialInstanceDynamic> Shallow;
    void WaterVector(FName key,FLinearColor value){
        Water->SetVectorParameterValue(key,value);
        if(Shallow)Shallow->SetVectorParameterValue(key,value);
    }
    UProceduralMeshComponent* Mist = nullptr;
    bool WetVisible = false;
    UProceduralMeshComponent* SkyShell = nullptr;
    TArray<FUpperPlateRef> UpperPlates;
    TArray<UProceduralMeshComponent*> FireflyClouds;
    TArray<FSectorRecord> Sectors;
    TArray<FPageHoloHost> HoloHosts;
    bool Above = false;
    // R4 统一扫描波前状态（驱动所有 64m 区块与植被 Patch 同步具现化）
    bool bWaveActive = false;
    bool bFreezeSettled = false;
    ain::V WaveOriginLocal{};
    float WaveRadiusM = 1e6f;
    float WaveWidthM = 28.0f;
    float WaveGridOpacity = 1.0f;
    AActor* Scene = nullptr;
    FFlameVolumes Flame;

    // 专用于挂载 M_Grove 的植被网格上传器（完整透传 VertexColor.A 高 8 位线性模式字节）
    static void UploadFoliage(UProceduralMeshComponent* Target, const ain::people::Mesh& Body) {
        if (Body.vertices.empty() || Body.indices.empty()) { Target->SetVisibility(false); return; }
        FProcMeshSection section;
        section.bEnableCollision = false;
        auto& verts = section.ProcVertexBuffer;
        auto& tris = section.ProcIndexBuffer;
        verts.Reserve(int(Body.vertices.size()));
        tris.Reserve(int(Body.indices.size()));
        for (const auto& v : Body.vertices) {
            FProcMeshVertex a;
            a.Position = FieldCM(v.position);
            a.Normal = FieldCM(v.normal).GetSafeNormal();
            FColor rgb{uint8(v.color >> 16), uint8(v.color >> 8), uint8(v.color), 255};
            a.Color = FLinearColor::FromSRGBColor(rgb).ToFColor(false);
            a.Color.A = uint8(v.color >> 24);
            a.UV0 = FVector2D(v.u, v.v);
            a.UV1 = FVector2D(double(v.rough), double(v.metal));
            a.Tangent = FProcMeshTangent(FVector::ZeroVector, false);
            section.SectionLocalBox += a.Position;
            verts.Add(a);
        }
        for (size_t i = 0; i + 2 < Body.indices.size(); i += 3) {
            const auto x = Body.indices[i], y = Body.indices[i + 1], z = Body.indices[i + 2];
            auto& a = verts[x];
            auto& b = verts[y];
            auto& c = verts[z];
            auto ab = b.Position - a.Position, ac = c.Position - a.Position;
            auto n = FVector::CrossProduct(ac, ab);
            if (n.SizeSquared() < 1.e-16) continue;
            bool reverse = FVector::DotProduct(n, a.Normal + b.Normal + c.Normal) < 0.;
            tris.Add(x);
            tris.Add(reverse ? z : y);
            tris.Add(reverse ? y : z);
            auto s = b.UV0 - a.UV0, t = c.UV0 - a.UV0;
            double det = s.X * t.Y - s.Y * t.X;
            const auto dir = FMath::Abs(det) > 1.e-13 ? ((ab * t.Y - ac * s.Y) * (det < 0 ? -1. : 1.)).GetSafeNormal() : ab.GetSafeNormal();
            for (auto* v : {&a, &b, &c}) {
                v->Tangent.TangentX += dir;
                v->Tangent.bFlipTangentY = reverse ? (det < 0) : (det > 0);
            }
        }
        for (auto& v : verts) {
            auto& d = v.Tangent.TangentX;
            d = (d - v.Normal * FVector::DotProduct(v.Normal, d)).GetSafeNormal();
            if (d.IsNearlyZero()) {
                d = FVector::CrossProduct(FMath::Abs(v.Normal.Z) > .95 ? FVector::ForwardVector : FVector::UpVector, v.Normal).GetSafeNormal();
            }
        }
        Complete(Target, section);
        Target->SetVisibility(true);
    }

    // 专用于挂载 M_Land 的不透明苔石（ForestRock）网格上传器（严格清零 Alpha 杜绝触发自发光）
    static void UploadOpaque(UProceduralMeshComponent* Target, const ain::people::Mesh& Body) {
        if (Body.vertices.empty() || Body.indices.empty()) { Target->SetVisibility(false); return; }
        FProcMeshSection section;
        section.bEnableCollision = false;
        auto& verts = section.ProcVertexBuffer;
        auto& tris = section.ProcIndexBuffer;
        verts.Reserve(int(Body.vertices.size()));
        tris.Reserve(int(Body.indices.size()));
        for (const auto& v : Body.vertices) {
            FProcMeshVertex a;
            a.Position = FieldCM(v.position);
            a.Normal = FieldCM(v.normal).GetSafeNormal();
            FColor rgb{uint8(v.color >> 16), uint8(v.color >> 8), uint8(v.color), 255};
            a.Color = FLinearColor::FromSRGBColor(rgb).ToFColor(false);
            a.Color.A = 0;
            a.UV0 = FVector2D(v.u, v.v);
            a.UV1 = FVector2D(double(v.rough), double(v.metal));
            a.Tangent = FProcMeshTangent(FVector::ZeroVector, false);
            section.SectionLocalBox += a.Position;
            verts.Add(a);
        }
        for (size_t i = 0; i + 2 < Body.indices.size(); i += 3) {
            const auto x = Body.indices[i], y = Body.indices[i + 1], z = Body.indices[i + 2];
            auto& a = verts[x];
            auto& b = verts[y];
            auto& c = verts[z];
            auto ab = b.Position - a.Position, ac = c.Position - a.Position;
            auto n = FVector::CrossProduct(ac, ab);
            if (n.SizeSquared() < 1.e-16) continue;
            bool reverse = FVector::DotProduct(n, a.Normal + b.Normal + c.Normal) < 0.;
            tris.Add(x);
            tris.Add(reverse ? z : y);
            tris.Add(reverse ? y : z);
            auto s = b.UV0 - a.UV0, t = c.UV0 - a.UV0;
            double det = s.X * t.Y - s.Y * t.X;
            const auto dir = FMath::Abs(det) > 1.e-13 ? ((ab * t.Y - ac * s.Y) * (det < 0 ? -1. : 1.)).GetSafeNormal() : ab.GetSafeNormal();
            for (auto* v : {&a, &b, &c}) {
                v->Tangent.TangentX += dir;
                v->Tangent.bFlipTangentY = reverse ? (det < 0) : (det > 0);
            }
        }
        for (auto& v : verts) {
            auto& d = v.Tangent.TangentX;
            d = (d - v.Normal * FVector::DotProduct(v.Normal, d)).GetSafeNormal();
            if (d.IsNearlyZero()) {
                d = FVector::CrossProduct(FMath::Abs(v.Normal.Z) > .95 ? FVector::ForwardVector : FVector::UpVector, v.Normal).GetSafeNormal();
            }
        }
        Complete(Target, section);
        Target->SetVisibility(true);
    }

    // 供 DreamLighting.inl 联动控制：显隐旧 2D 天空壳，释放真实 SkyAtmosphere 与 VolumetricCloud
    void SetSkyShellVisible(bool bVisible) {
        if (SkyShell) SkyShell->SetVisibility(bVisible);
    }

    // 仅当 RealTrees.bin 与 M_RealTree 同时就绪时，把 5 类乔木与灌木整体切至真 3D 管线；否则安全回退旧 Grove.bin
    bool UseRealTree(int species) const {
        return HasRealTrees && RealLeaf.IsValid() && ain::plants::RealTreeLibrary::handlesSpecies(species);
    }

    // 供 DreamLighting.inl 联动控制：同步驱动萤火、落樱、荧光蕈与水体情绪
    void SetDreamAmbience(float FireflyGlow, float PetalGlow, float TimeMood) {
        if (Firefly) {
            Firefly->SetScalarParameterValue(TEXT("FireflyGlow"), FireflyGlow);
            Firefly->SetScalarParameterValue(TEXT("PetalGlow"), PetalGlow);
        }
        const float twilight = (TimeMood > 2.5f) ? 1.0f : FMath::Clamp(FireflyGlow * 0.25f, 0.08f, 0.45f);
        if (Leaf) {
            Leaf->SetScalarParameterValue(TEXT("TwilightGlow"), twilight);
            Leaf->SetScalarParameterValue(TEXT("TimeMood"), TimeMood);
        }
        // 与 M_Grove 同步刷新真 3D 树木材质参数，保证黄昏与正午全场景植被光影节奏一致
        if (RealLeaf) {
            RealLeaf->SetScalarParameterValue(TEXT("TwilightGlow"), twilight);
            RealLeaf->SetScalarParameterValue(TEXT("TimeMood"), TimeMood);
        }
        if (Water) {
            Water->SetScalarParameterValue(TEXT("TimeMood"), TimeMood);
            if(Shallow)Shallow->SetScalarParameterValue(TEXT("TimeMood"), TimeMood);
        }
    }

    // 开拍前沿世界坐标航点预加载植被，并固定已生成的地块。
    void PreloadAllAndLock(const std::vector<ain::V>& Waypoints, double MarginM = 115.0) {
        if (Waypoints.empty()) return;
        if (Waypoints.size() == 1) {
            PreloadCorridor(Waypoints[0], Waypoints[0], MarginM);
            return;
        }
        for (size_t i = 0; i + 1 < Waypoints.size(); ++i) {
            PreloadCorridor(Waypoints[i], Waypoints[i + 1], MarginM);
        }
        bFreezeSettled = true;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        FlushR8Trees();
        if (HasR8Trees || HasR9Ground) {
            UE_LOG(LogTemp, Display,
                   TEXT("SAO_R9_HISM_STATS total=%d trees=%d (Broadleaf=%d Sakura=%d Golden=%d Conifer=%d Shrub=%d Ginkgo=%d Maple=%d) ground=%d (Grass=%d Flower=%d Reed=%d Lily=%d Glow=%d Rock=%d) cliffs=%d"),
                   R8TotalInstances + R9GroundTotalInstances + R9ValleyCliffInstances,
                   R8TotalInstances,
                   R8Trees[0].InstanceCount, R8Trees[1].InstanceCount, R8Trees[2].InstanceCount,
                   R8Trees[3].InstanceCount, R8Trees[4].InstanceCount, R8Trees[5].InstanceCount,
                   R8Trees[6].InstanceCount,
                   R9GroundTotalInstances,
                   R9Ground[0].InstanceCount, R9Ground[1].InstanceCount, R9Ground[2].InstanceCount,
                   R9Ground[3].InstanceCount, R9Ground[4].InstanceCount, R9Ground[5].InstanceCount,
                   R9ValleyCliffInstances);
        }
#endif
    }

    bool EntryActive = false;
    void EntryWave(const field::EntryReveal& entry,bool active){
        EntryActive=active;
        if(HoloGrid){
            HoloGrid->SetScalarParameterValue(TEXT("FootEntry"),active?1.f:0.f);
            HoloGrid->SetScalarParameterValue(TEXT("GridScaleCm"),active?72.f:320.f);
        }
        SetMaterializeWave(active,entry.atFoot,float(entry.radius()),float(entry.width()),active?.81f:0.f);
    }

    // 辅助：依据当前扫描波前裁决单个 64m 区块的精确三态显隐
    void ApplyWaveToSector(FSectorRecord& sec) {
        auto* main = sec.SectorComp.IsValid() ? sec.SectorComp.Get() : sec.MainComp.Get();
        auto* holo = sec.HoloComp.Get();
        if (!main) return;
        if (!bWaveActive) {
            if (sec.SolidSection >= 0) main->SetMeshSectionVisible(sec.SolidSection, true);
            if (sec.WaterSection >= 0) main->SetMeshSectionVisible(sec.WaterSection, true);
            main->SetVisibility(true);
            if (holo) {
                if (sec.HoloSection >= 0) holo->SetMeshSectionVisible(sec.HoloSection, false);
                holo->SetVisibility(false);
            }
            sec.State = ESectionState::Settled;
            return;
        }
        // 按区块包围球半径 sec.RadiusM 做保守三态裁决（根治 #56 扫描波峰后方出现 25m 天蓝虚空断层）：
        // 只要波前边缘触及该块，立刻提前打开 Solid/Water 并保持 Holo 覆盖，由 M_HoloGrid 逐像素无缝揭幕！
        auto delta = sec.CenterLocal - WaveOriginLocal;
        // M_HoloGrid gives height a 0.32 weight. Preserve opaque depth ahead
        // of the crest so Compositor Services can cut on the actual surface.
        if(EntryActive)delta.z *= .32;
        const double distM = ain::length(delta);
        const double guard = double(WaveWidthM);
        if (distM + sec.RadiusM < double(WaveRadiusM) - guard) {
            // 整块已完全位于波后：永久稳态实景显示，全息线框彻底退场
            if (sec.SolidSection >= 0) main->SetMeshSectionVisible(sec.SolidSection, true);
            if (sec.WaterSection >= 0) main->SetMeshSectionVisible(sec.WaterSection, true);
            main->SetVisibility(true);
            if (holo) {
                if (sec.HoloSection >= 0) holo->SetMeshSectionVisible(sec.HoloSection, false);
                holo->SetVisibility(false);
            }
            sec.State = ESectionState::Settled;
        } else if (distM - sec.RadiusM > double(WaveRadiusM) + guard) {
            if(EntryActive){
                main->SetVisibility(true);
                if(holo)holo->SetVisibility(false);
                sec.State=ESectionState::Wireframe;
                return;
            }
            // 整块尚未触及波前：隐藏实景，呈现清晰统一的《起始之城》青蓝全息线框占位
            if (sec.SolidSection >= 0) main->SetMeshSectionVisible(sec.SolidSection, false);
            if (sec.WaterSection >= 0) main->SetMeshSectionVisible(sec.WaterSection, false);
            main->SetVisibility(false);
            if (holo) {
                if (sec.HoloSection >= 0) holo->SetMeshSectionVisible(sec.HoloSection, true);
                holo->SetVisibility(true);
            }
            sec.State = ESectionState::Wireframe;
        } else {
            // 波前正在扫过该块：Solid/Water 与 Holo 同时启用，杜绝近角透明后露出虚空破洞！
            if (sec.SolidSection >= 0) main->SetMeshSectionVisible(sec.SolidSection, true);
            if (sec.WaterSection >= 0) main->SetMeshSectionVisible(sec.WaterSection, true);
            main->SetVisibility(true);
            if (holo) {
                if (sec.HoloSection >= 0) holo->SetMeshSectionVisible(sec.HoloSection, true);
                holo->SetVisibility(true);
            }
            sec.State = ESectionState::Materializing;
        }
    }

    // 辅助：依据同一波前裁决单个植被 Patch 的三态显隐（绝不重建网格！）
    void ApplyWaveToPatch(Patch& p) {
        if (!p.mesh) return;
        if (!bWaveActive) {
            p.mesh->SetVisibility(true);
            p.state = ESectionState::Settled;
            return;
        }
        const double distM = ain::length(p.centre - WaveOriginLocal);
        if (distM <= double(WaveRadiusM)) {
            p.mesh->SetVisibility(true);
            p.state = ESectionState::Settled;
        } else {
            p.mesh->SetVisibility(false);
            p.state = ESectionState::Wireframe;
        }
    }

    // 辅助：将 5 组地标 3D 爬山虎/悬垂藤帘严格注册进《起始之城》三态波前裁决；
    // 未扫到的地标藤蔓保持隐身绝不提前悬空漏在全息线框外，扫波到达后随地标永久 SETTLED 锁死。
    void ApplyWaveToVine(FVinePart& vp) {
        if (!vp.mesh) return;
        if (!bWaveActive) {
            vp.mesh->SetVisibility(true);
            vp.state = ESectionState::Settled;
            return;
        }
        const double distM = ain::length(vp.center - WaveOriginLocal);
        if (distM <= double(WaveRadiusM)) {
            vp.mesh->SetVisibility(true);
            vp.state = ESectionState::Settled;
        } else {
            vp.mesh->SetVisibility(false);
            vp.state = ESectionState::Wireframe;
        }
    }

    // R4 核心接口：统一驱动《起始之城》全息线框与一次性具现化扫描波前
    void SetMaterializeWave(bool bActive, ain::V WorldOrigin, float RadiusM, float BandWidthM, float GridOpacity = 1.0f) {
        bWaveActive = bActive;
        WaveOriginLocal = WorldOrigin - ain::play::origin;
        WaveRadiusM = RadiusM;
        WaveWidthM = FMath::Max(BandWidthM, EntryActive ? .06f : 2.0f);
        WaveGridOpacity = FMath::Clamp(GridOpacity, 0.0f, 1.0f);

        if (HoloGrid) {
            const FVector originCM = FieldCM(WaveOriginLocal);
            HoloGrid->SetVectorParameterValue(TEXT("WaveOrigin"), FLinearColor(originCM.X, originCM.Y, originCM.Z, 0.f));
            HoloGrid->SetScalarParameterValue(TEXT("WaveRadius"), bActive ? RadiusM * 100.f : 1.0e7f);
            HoloGrid->SetScalarParameterValue(TEXT("WaveWidth"), WaveWidthM * 100.f);
            HoloGrid->SetScalarParameterValue(TEXT("GridMode"), bActive ? 1.0f : 2.0f);
            HoloGrid->SetScalarParameterValue(TEXT("GridOpacity"), bActive ? WaveGridOpacity : 0.0f);

        }
        UpdateMaterializeStates();
    }

    // 同步清理已卸载页面的全息宿主，并按波前更新全图区块与植被显隐
    void UpdateMaterializeStates() {
        for (int32 i = HoloHosts.Num() - 1; i >= 0; --i) {
            if (!HoloHosts[i].MainComp.IsValid()) {
                for (auto& ch : HoloHosts[i].Children) {
                    if (auto* c = ch.Get()) c->DestroyComponent();
                }
                HoloHosts.RemoveAtSwap(i);
            }
        }
        for (int32 i = Sectors.Num() - 1; i >= 0; --i) {
            if (!Sectors[i].MainComp.IsValid()) {
                Sectors.RemoveAtSwap(i);
                continue;
            }
            ApplyWaveToSector(Sectors[i]);
        }
        for (Patch& p : Patches) {
            if (p.mesh) ApplyWaveToPatch(p);
        }
        for (FVinePart& vp : VineParts) {
            if (vp.mesh) ApplyWaveToVine(vp);
        }
    }

    // 按 Vines.bin 中每个地标 Part 构建独立 UProceduralMeshComponent 挂 M_RealTree，
    // 复用同一张 T_RealCanopy (4x2) 图集与零闪烁三态波前裁决，避免新增材质采样器。
    void BuildVines() {
        if (!HasVines || !RealLeaf.IsValid() || !Scene) return;
        VineParts.Empty();
        for (size_t pi = 0; pi < Vines.parts.size(); ++pi) {
            const auto& part = Vines.parts[pi];
            if (part.verts.empty() || part.indices.empty()) continue;
            ain::people::Mesh geo;
            Vines.buildPartMesh(pi, geo);
            if (geo.vertices.empty() || geo.indices.empty()) continue;
            auto* comp = FieldMesh(Scene, RealLeaf.Get(), true);
            UploadFoliage(comp, geo);
            FVinePart vp;
            vp.mesh = comp;
            vp.center = part.center;
            vp.radius = part.radius;
            ApplyWaveToVine(vp);
            VineParts.Add(vp);
        }
    }

    // 在 L1~L7 梦幻地标上空构建纯 GPU 顶点动画的 3D 萤火虫、落樱花瓣与森林灵尘云团
    void BuildFireflyClouds() {
        if (!Firefly || !Scene) return;
        auto hash01 = [](uint32_t s) -> double {
            s = (s ^ 61u) ^ (s >> 16);
            s *= 9u;
            s = s ^ (s >> 4);
            s *= 0x27d4eb2du;
            s = s ^ (s >> 15);
            return double(s & 0xFFFFFFu) / double(0x1000000u);
        };

        struct CloudBuilder {
            FProcMeshSection section;
            void addParticle(ain::V worldPos, float sizeCM, float phaseRad, float kind, float driftCM, FLinearColor col) {
                const FVector center = FieldCM(worldPos - ain::play::origin);
                const FColor vc = col.ToFColor(false);
                const uint32_t base = uint32_t(section.ProcVertexBuffer.Num());
                const FVector2D uvs[4] = {{0., 0.}, {1., 0.}, {1., 1.}, {0., 1.}};
                for (int i = 0; i < 4; ++i) {
                    FProcMeshVertex v;
                    v.Position = center;
                    v.Normal = FVector::UpVector;
                    v.Tangent = FProcMeshTangent(FVector::ForwardVector, false);
                    v.Color = vc;
                    v.UV0 = uvs[i];
                    v.UV1 = FVector2D(sizeCM, phaseRad);
                    v.UV2 = FVector2D(kind, driftCM);
                    section.ProcVertexBuffer.Add(v);
                }
                section.ProcIndexBuffer.Add(base + 0);
                section.ProcIndexBuffer.Add(base + 1);
                section.ProcIndexBuffer.Add(base + 2);
                section.ProcIndexBuffer.Add(base + 0);
                section.ProcIndexBuffer.Add(base + 2);
                section.ProcIndexBuffer.Add(base + 3);
                const FVector pad(650., 650., 650.);
                section.SectionLocalBox += (center - pad);
                section.SectionLocalBox += (center + pad);
            }
            UProceduralMeshComponent* commit(AActor* owner, UMaterialInterface* mat) {
                if (section.ProcIndexBuffer.IsEmpty()) return nullptr;
                section.bEnableCollision = false;
                auto* comp = FieldMesh(owner, mat, false);
                comp->SetTranslucentSortPriority(4);
                Complete(comp, section);
                return comp;
            }
        };

        uint32_t seed = 91001u;
        auto next01 = [&]() { return hash01(seed++); };

        // 云团 1：L1 樱金古道拱廊 & L7 星辉萤火秘境（y ∈ [-3170, -2790]）
        {
            CloudBuilder cb;
            for (int i = 0; i < 420; ++i) {
                const double y = -3165.0 + next01() * 375.0;
                const double lat = (next01() - 0.5) * 34.0;
                const double x = ain::land::axis(y) + lat;
                const double gz = ain::land::field(x, y);
                const double rKind = next01();
                const float phase = float(next01() * 6.2831853);
                if (rKind < 0.46) {
                    const double z = gz + 1.0 + next01() * 6.8;
                    const bool cyan = next01() > 0.70;
                    const FLinearColor col = cyan ? FLinearColor(0.32f, 0.90f, 1.0f, 1.f)
                                                  : FLinearColor(1.0f, 0.80f, 0.28f, 1.f);
                    cb.addParticle({x, y, z}, 6.0f + float(next01() * 5.8), phase, 0.0f,
                                   140.f + float(next01() * 155.0), col);
                } else if (rKind < 0.84) {
                    const double z = gz + 5.8 + next01() * 5.2;
                    const bool pearl = next01() > 0.65;
                    const FLinearColor col = pearl ? FLinearColor(1.0f, 0.88f, 0.94f, 1.f)
                                                   : FLinearColor(1.0f, 0.60f, 0.80f, 1.f);
                    cb.addParticle({x, y, z}, 5.5f + float(next01() * 4.2), phase, 1.0f,
                                   220.f + float(next01() * 130.0), col);
                } else {
                    const double z = gz + 2.0 + next01() * 9.5;
                    cb.addParticle({x, y, z}, 4.5f + float(next01() * 3.8), phase, 2.0f,
                                   170.f + float(next01() * 130.0), FLinearColor(1.0f, 0.90f, 0.56f, 1.f));
                }
            }
            if (auto* c = cb.commit(Scene, Firefly.Get())) FireflyClouds.Add(c);
        }

        // 云团 2：L2 星落青石拱桥、L3 星落大瀑布碧潭与 L4 翡翠花海湖湾
        {
            CloudBuilder cb;
            for (int i = 0; i < 420; ++i) {
                const bool lakeBay = (i >= 220);
                double x, y, gz;
                if (!lakeBay) {
                    x = -78.0 + next01() * 298.0;
                    y = -2905.0 + next01() * 125.0;
                    const auto rq = ain::land::riverQuery(x, y);
                    const double fg = ain::land::field(x, y);
                    gz = (rq.dist < rq.halfWidth + 2.0) ? std::max(fg, rq.waterZ) : fg;
                } else {
                    x = 200.0 + next01() * 220.0;
                    y = -2815.0 + next01() * 230.0;
                    gz = std::max(ain::land::field(x, y), 3.0);
                }
                const double rKind = next01();
                const float phase = float(next01() * 6.2831853);
                if (rKind < 0.42) {
                    const double z = gz + 0.9 + next01() * 5.8;
                    const bool aqua = next01() > 0.58;
                    const FLinearColor col = aqua ? FLinearColor(0.35f, 0.96f, 0.88f, 1.f)
                                                  : FLinearColor(1.0f, 0.82f, 0.34f, 1.f);
                    cb.addParticle({x, y, z}, 6.0f + float(next01() * 5.5), phase, 0.0f,
                                   145.f + float(next01() * 150.0), col);
                } else if (rKind < 0.72) {
                    const double z = gz + 4.8 + next01() * 6.5;
                    cb.addParticle({x, y, z}, 5.5f + float(next01() * 4.2), phase, 1.0f,
                                   230.f + float(next01() * 130.0), FLinearColor(1.0f, 0.68f, 0.85f, 1.f));
                } else {
                    const double z = gz + 1.5 + next01() * 10.0;
                    const FLinearColor col = (!lakeBay && x < -10.0)
                        ? FLinearColor(0.70f, 0.96f, 1.0f, 1.f)
                        : FLinearColor(1.0f, 0.92f, 0.62f, 1.f);
                    cb.addParticle({x, y, z}, 4.8f + float(next01() * 4.2), phase, 2.0f,
                                   180.f + float(next01() * 150.0), col);
                }
            }
            if (auto* c = cb.commit(Scene, Firefly.Get())) FireflyClouds.Add(c);
        }

        // 云团 3：L5 天穹巨石拱门与 L6 浮空晶石群岛奇观
        {
            CloudBuilder cb;
            const ain::V anchors[] = {
                {-145.0, 520.0, 44.0},
                {-240.0, 660.0, 74.0},
                { -80.0, 720.0, 64.0},
                {-190.0, 410.0, 58.0},
                { -95.0, -2890.0, 52.0}
            };
            for (int a = 0; a < 5; ++a) {
                const ain::V c = anchors[a];
                const int n = (a == 0 || a == 1) ? 72 : 44;
                for (int i = 0; i < n; ++i) {
                    const double ang = next01() * 6.2831853;
                    const double rad = 6.0 + next01() * (a == 0 ? 46.0 : 32.0);
                    const double dz = (next01() - 0.35) * 20.0;
                    const ain::V pos{c.x + std::cos(ang) * rad, c.y + std::sin(ang) * rad, std::min(85.0, c.z + dz)};
                    const float phase = float(next01() * 6.2831853);
                    const double rKind = next01();
                    if (rKind < 0.35) {
                        cb.addParticle(pos, 6.5f + float(next01() * 4.8), phase, 1.0f,
                                       250.f + float(next01() * 150.0), FLinearColor(1.0f, 0.72f, 0.88f, 1.f));
                    } else {
                        const bool crystal = next01() > 0.45;
                        const FLinearColor col = crystal ? FLinearColor(0.42f, 0.90f, 1.0f, 1.f)
                                                         : FLinearColor(1.0f, 0.88f, 0.48f, 1.f);
                        cb.addParticle(pos, 7.5f + float(next01() * 6.5), phase, 2.0f,
                                       210.f + float(next01() * 170.0), col);
                    }
                }
            }
            if (auto* c = cb.commit(Scene, Firefly.Get())) FireflyClouds.Add(c);
        }
    }

    // 构建指定植被 Patch 网格（统一按传入 detail 一次性锁定，严禁二次切换重建）
    void BuildPatchOnce(Patch& p, int detail) {
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        // R8/R9 全面替换：7 树种与 6 套实体地被/溪石均直接写入共享 HISM，
        // 彻底淘汰旧低模三角草、五边形纸花与 UProceduralMeshComponent 深拷贝！
        if (UseR8HISM(p.kind)) {
            if (p.detail > 0) return;
            const int32 slot = R8SlotForSpecies(p.kind);
            auto& pair = R8Trees[slot];
            for (const auto& site : p.instances) {
                if (!(site.height > 0.0)) continue;
                const float scale = float(std::max(0.05, site.height / pair.BoundsHeightM));
                const float yawDeg = float(FMath::RadiansToDegrees(site.yaw));
                const FTransform xform(FRotator(0.f, yawDeg, 0.f), FieldCM(site.position), FVector(scale));
                // 基于坐标与元数据生成确定性 [0.15, 0.85] 个体色相偏移供材质读取
                const double h = std::sin(site.position.x * 12.9898 + site.position.y * 78.233 + double(site.meta) * 0.37) * 43758.5453;
                const float tint = float(0.15 + 0.70 * (h - std::floor(h)));
                const int32 idxT = pair.Trunk->AddInstance(xform);
                const int32 idxL = pair.Leaves->AddInstance(xform);
                if(plantBase){
                    Placed.Add(plantBase+site.slot,Instance{pair.Trunk,pair.Leaves,idxT,idxL});
                    if(removed(plantBase+site.slot))ChangedSites.Add(plantBase+site.slot);
                }
                pair.Trunk->SetCustomDataValue(idxT, 0, tint, false);
                pair.Leaves->SetCustomDataValue(idxL, 0, tint, false);
                pair.InstanceCount++;
                R8TotalInstances++;
                pair.bDirty = true;
            }
            p.instanced=true;
            p.detail = detail;
            p.state = ESectionState::Settled;
            return;
        }
        if (UseR9GroundHISM(p.kind)) {
            if (p.detail > 0) return;
            const int32 slot = R9GroundSlotForSpecies(p.kind);
            auto& gslot = R9Ground[slot];
            for (const auto& site : p.instances) {
                if (!(site.height > 0.0)) continue;
                const double h1 = std::sin(site.position.x * 12.9898 + site.position.y * 78.233 + double(site.meta) * 0.37) * 43758.5453;
                const double r1 = h1 - std::floor(h1);
                const double h2 = std::sin(site.position.x * 39.346 + site.position.y * 11.135 + double(slot) * 3.17) * 24634.6345;
                const double r2 = h2 - std::floor(h2);
                const float yawDeg = float(FMath::RadiansToDegrees(site.yaw));
                const double rawScale = site.height / gslot.ScaleDivisorM;
                FVector sc = FVector(rawScale);
                FRotator rot(0.f, yawDeg, 0.f);
                ain::V pos = site.position;
                if (p.kind == ain::plants::MeadowGrass) {
                    // Round-2 略放大草丛保底铺盖尺（搭配新 124×118cm 宽幅 40 丝草丛与加密 Plants.bin），
                    // 彻底消灭“孤簇插秧露黑地”，让水岸与林下形成参考片级丰茂连片阳光草海！
                    const float s = float(std::clamp(rawScale, 0.56, 1.95));
                    sc = FVector(s * float(1.12 + 0.16 * r2), s * float(1.12 + 0.16 * (1.0 - r2)), s);
                } else if (p.kind == ain::plants::Wildflower) {
                    const float s = float(std::clamp(rawScale, 0.56, 1.95));
                    sc = FVector(s * 1.12f, s * 1.12f, s);
                } else if (p.kind == ain::plants::WetlandReed) {
                    const float s = float(std::clamp(rawScale, 0.45, 1.65));
                    sc = FVector(s, s, s);
                } else if (p.kind == ain::plants::WaterLily) {
                    // 睡莲严格保持水平浮水零倾斜，按水平簇尺缩放避免放大穿帮
                    const float s = float(std::clamp(rawScale, 0.55, 1.55));
                    sc = FVector(s, s, s);
                } else if (p.kind == ain::plants::GlowFlora) {
                    const float s = float(std::clamp(rawScale, 0.55, 1.75));
                    sc = FVector(s, s, s);
                } else if (p.kind == ain::plants::ForestRock) {
                    // 苔藓溪石赋予自然非均匀长宽与轻微倾角，打破重复感且稳固嵌地
                    const float s = float(std::clamp(rawScale, 0.34, 2.25));
                    sc = FVector(s * float(0.88 + 0.32 * r1), s * float(0.88 + 0.32 * r2), s * float(0.85 + 0.25 * (1.0 - r1)));
                    rot.Pitch = float((r1 - 0.5) * 14.0);
                    rot.Roll = float((r2 - 0.5) * 14.0);
                }
                const FTransform xform(rot, FieldCM(pos), sc);
                // 融合 BiomeFlora.cpp 写入的群落色阶（metaBiomeHue）与随机抖动，令同心圆花海既成片呼应又有自然微差
                const float hueBase = float(ain::plants::metaBiomeHue(site.meta)) / 15.0f;
                const float tint = FMath::Clamp(0.65f * hueBase + 0.35f * float(r1), 0.04f, 0.96f);
                const int32 idx = gslot.Mesh->AddInstance(xform);
                if(plantBase){
                    Placed.Add(plantBase+site.slot,Instance{gslot.Mesh,nullptr,idx,0});
                    if(removed(plantBase+site.slot))ChangedSites.Add(plantBase+site.slot);
                }
                if(plantBase && p.kind==ain::plants::WaterLily)Lilies.Add(Lily{plantBase+site.slot,idx,xform,0.f});
                gslot.Mesh->SetCustomDataValue(idx, 0, tint, false);
                gslot.InstanceCount++;
                R9GroundTotalInstances++;
                gslot.bDirty = true;
            }
            p.instanced=true;
            p.detail = detail;
            p.state = ESectionState::Settled;
            return;
        }
#endif
        const bool isOpaque = (p.kind == ain::plants::ForestRock);
        const bool useReal = UseRealTree(p.kind);
        const bool castShadow = (p.kind != ain::plants::MeadowGrass &&
                                 p.kind != ain::plants::Wildflower &&
                                 p.kind != ain::plants::WaterLily &&
                                 p.kind != ain::plants::GlowFlora);
        ain::people::Mesh geometry;
        for (const auto& site : p.instances) {
            if(plantBase && removed(plantBase+site.slot))continue;
            if (isOpaque) {
                Grove.addOpaque(geometry, site.species, site.position, site.height, site.yaw, detail == 2, site.meta);
            } else if (useReal) {
                // RealTrees.bin 就绪时 5 类乔木与灌木一律走真 3D 骨架 + M_RealTree，绝不再混入旧 4 分体树
                RealTrees.addRealTree(geometry, site.species, site.position, site.height, site.yaw, detail == 2, site.meta);
            } else {
                Grove.add(geometry, site.species, site.position, site.height, site.yaw, detail == 2, site.meta);
            }
        }
        UMaterialInterface* mat = isOpaque ? Ground.Get() : (useReal ? RealLeaf.Get() : Leaf.Get());
        if (!p.mesh) p.mesh = FieldMesh(Scene, mat, castShadow);
        if (isOpaque) UploadOpaque(p.mesh, geometry);
        else UploadFoliage(p.mesh, geometry);
        p.detail = detail;
        ApplyWaveToPatch(p);
    }

    // 预构建给定世界线段/走廊上的全部植被并锁死为稳态（供 dream_* 录屏零 Pop-in 调用）
    void PreloadCorridor(ain::V WorldA, ain::V WorldB, double MarginM = 110.0) {
        using namespace ain::plants;
        const ain::V a = WorldA - ain::play::origin;
        const ain::V b = WorldB - ain::play::origin;
        const ain::V ab = b - a;
        const double lenSq = ain::dot(ab, ab);
        for (Patch& p : Patches) {
            if (p.detail > 0) continue;
            const double t = lenSq > 1e-4 ? std::clamp(ain::dot(p.centre - a, ab) / lenSq, 0.0, 1.0) : 0.0;
            const ain::V closest = a + ab * t;
            const double d = ain::length(p.centre - closest) - p.radius;
            double maxR = MarginM;
            double det2R = 72.0;
            switch (p.kind) {
                // 新版真 3D 逐叶 LOD0 单株约 9,054~13,824 三角面（1.1~2.2 万顶点），UProceduralMeshComponent
                // 为无实例化深拷贝；按 45m/26m 收紧 LOD0 半径既保证近中景主角树 100% 为真 3D 独立叶片，
                // 又避免 160m 走廊爆出千万级三角面击穿 18GB 统一内存与 VSM 非 Nanite 标记队列。
                case SakuraTree:
                case GoldenTree:
                case GinkgoTree:
                case MapleTree: maxR = FMath::Max(MarginM, 2050.0); det2R = 45.0; break;
                case Broadleaf:
                case Conifer: maxR = FMath::Max(MarginM, 1950.0); det2R = 45.0; break;
                case UnderstoryShrub: maxR = FMath::Max(MarginM, 420.0); det2R = 26.0; break;
                case WetlandReed: maxR = FMath::Max(MarginM, 260.0); det2R = 95.0; break;
                case WaterLily: maxR = FMath::Max(MarginM, 230.0); det2R = 105.0; break;
                case ForestRock: maxR = FMath::Max(MarginM, 265.0); det2R = 85.0; break;
                case GlowFlora: maxR = FMath::Max(MarginM, 175.0); det2R = 90.0; break;
                // Round-2 加密 551k Plants.bin 下将草/花预载半径精准对齐 CullDistance（132/145m），
                // 既确保视野近中景 100% 满目丰茂花海，又将 HISM 总量与 M3 Pro 18GB Swap 稳控 < 8 GB！
                case Wildflower: maxR = FMath::Max(MarginM, 145.0); det2R = 80.0; break;
                case MeadowGrass:
                default: maxR = FMath::Max(MarginM, 132.0); det2R = 68.0; break;
            }
            if (d <= maxR) {
                BuildPatchOnce(p, d < det2R ? 2 : 1);
            }
        }
        bFreezeSettled = true;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        FlushR8Trees();
#endif
    }

    bool Open(AActor* Owner, [[maybe_unused]] bool live=false) {
        Scene = Owner;
        Flame.Open(Owner);
        Ground.Reset(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_Land.M_Land")));
        auto* leafMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_Grove.M_Grove"));
#if !AINCRAD_VISIONOS && !defined(SAO_UI_REHEARSAL)
        auto* wet = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_DreamWater.M_DreamWater"));
        if (!wet) wet = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_ShallowWater.M_ShallowWater"));
#else
        auto* wet = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_ShallowWater.M_ShallowWater"));
#endif
        if(live || AINCRAD_VISIONOS){
#if AINCRAD_VISIONOS || defined(SAO_UI_REHEARSAL)
            const TCHAR* flowPath=TEXT("/Game/Runtime/WaterResponse/M_ShallowWater.M_ShallowWater");
#else
            const TCHAR* flowPath=TEXT("/Game/Runtime/WaterResponse/M_DreamWater.M_DreamWater");
#endif
            if(auto* flow=LoadObject<UMaterialInterface>(nullptr,flowPath)){
                wet=flow;ReactiveWater=true;
                UE_LOG(LogTemp,Display,TEXT("SAO_FLOW surface=%s"),flowPath);
            }else UE_LOG(LogTemp,Error,TEXT("SAO_FLOW missing surface %s"),flowPath);
        }
        if (!Ground || !leafMat || !wet) return false;
        Leaf.Reset(UMaterialInstanceDynamic::Create(leafMat, Owner));
        Leaf->SetScalarParameterValue(TEXT("WindStrength"), 1.0f);
        Leaf->SetVectorParameterValue(TEXT("WindDir"), FLinearColor(0.82f, 0.57f, 0.f, 0.f));
        Leaf->SetScalarParameterValue(TEXT("TwilightGlow"), 0.25f);
        Leaf->SetScalarParameterValue(TEXT("TimeMood"), 1.0f);
        // 加载真 3D 树木主材质（VisionOS 未打包该资产时允许置空并自动回退至 M_Grove）
        if (auto* realTreeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_RealTree.M_RealTree"))) {
            RealLeaf.Reset(UMaterialInstanceDynamic::Create(realTreeMat, Owner));
            RealLeaf->SetScalarParameterValue(TEXT("WindStrength"), 1.0f);
            RealLeaf->SetVectorParameterValue(TEXT("WindDir"), FLinearColor(0.82f, 0.57f, 0.f, 0.f));
            RealLeaf->SetScalarParameterValue(TEXT("TwilightGlow"), 0.25f);
            RealLeaf->SetScalarParameterValue(TEXT("TimeMood"), 1.0f);
        }
        Water.Reset(UMaterialInstanceDynamic::Create(wet, Owner));
#if !AINCRAD_VISIONOS && !defined(SAO_UI_REHEARSAL)
        // The 2.27 cm training pool lies below the depth window of the
        // single-layer river. Keep both paths on the same interaction map.
        const TCHAR* sheet=ReactiveWater?TEXT("/Game/Runtime/WaterResponse/M_ShallowWater.M_ShallowWater"):
            TEXT("/Game/Runtime/FieldLight/M_ShallowWater.M_ShallowWater");
        if(auto* surface=LoadObject<UMaterialInterface>(nullptr,sheet)){
            if(surface!=wet)Shallow.Reset(UMaterialInstanceDynamic::Create(surface,Owner));
        }else UE_LOG(LogTemp,Warning,TEXT("Missing shallow water surface %s"),sheet);
#endif
        // Only the headset entry and cinematic wave actually use the grid.
        // Without it Page() keeps the authored page and skips hidden replicas.
        const bool wave=!live || (FParse::Param(FCommandLine::Get(),TEXT("FieldProof")) &&
                                  FParse::Param(FCommandLine::Get(),TEXT("GridControl")));
        if (auto* holoMat = wave?LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/Atmosphere/M_HoloGrid.M_HoloGrid")):nullptr) {
            HoloGrid.Reset(UMaterialInstanceDynamic::Create(holoMat, Owner));
            HoloGrid->SetScalarParameterValue(TEXT("GridMode"), 2.0f);
            HoloGrid->SetScalarParameterValue(TEXT("WaveRadius"), 1.0e7f);
            HoloGrid->SetScalarParameterValue(TEXT("WaveWidth"), 2800.f);
            HoloGrid->SetScalarParameterValue(TEXT("GridOpacity"), 0.0f);
        }
        if (auto* ffMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/Landscape/M_Firefly.M_Firefly"))) {
            Firefly.Reset(UMaterialInstanceDynamic::Create(ffMat, Owner));
            Firefly->SetScalarParameterValue(TEXT("FireflyGlow"), 1.0f);
            Firefly->SetScalarParameterValue(TEXT("PetalGlow"), 1.4f);
            Firefly->SetVectorParameterValue(TEXT("WindDir"), FLinearColor(0.82f, 0.57f, 0.f, 0.f));
            BuildFireflyClouds();
        }
        if (auto* layer = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/Magic/M_Facet.M_Facet"))) {
            Facet.Reset(UMaterialInstanceDynamic::Create(layer, Owner));
            Mist = FieldMesh(Scene, Facet.Get(), false);
            Mist->SetVisibility(false);
            Mist->SetTranslucentSortPriority(1);
        }
        auto* clear = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Runtime/FieldLight/M_Day.M_Day"));
        if (clear) {
            Sky.Reset(UMaterialInstanceDynamic::Create(clear, Owner));
#if !AINCRAD_VISIONOS
            field::Model geo;
            geo.ball({}, {3420., 3420., 3420.}, field::shade(field::dye::Blue), 36, 20);
            FProcMeshSection dome;
            for (auto& part : geo.w.parts) for (auto& t : part.tris) Triangle(dome, t, field::dye::Blue);
            SkyShell = FieldMesh(Scene, Sky.Get(), false);
            Complete(SkyShell, dome);
            SkyShell->SetVisibility(false);
#endif
        }
        auto read = [](const char* name, auto& object) {
#if AINCRAD_VISIONOS
            std::vector<uint8_t> bytes;
            return field::readCharacter(name, bytes) && object.load(bytes.data(), bytes.size());
#else
            bool streamAsset = (FCStringAnsi::Strcmp(name, "Plants") == 0) ||
                               (FCStringAnsi::Strcmp(name, "Vines") == 0);
            const auto file = FPaths::Combine(FPaths::ProjectDir(), streamAsset ? TEXT("LocalProof/Stream") : TEXT("Art/People"),
                                              FString(UTF8_TO_TCHAR(name)) + TEXT(".bin"));
            TArray<uint8> bytes;
            return FFileHelper::LoadFileToArray(bytes, *file) && object.load(bytes.GetData(), bytes.Num());
#endif
        };
#if AINCRAD_VISIONOS
        if (!read("Grove", Grove) || !field::readPlantSites(Sites)) {
            UE_LOG(LogTemp, Error, TEXT("SAO_ENTRY invalid Grove or Plants payload"));
            return false;
        }
#else
        if (!read("Grove", Grove) || !read("Plants", Sites)) return false;
#endif
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        InitR8Trees(Owner,live);
#endif
        // 优先加载真 3D 树木骨架 RealTrees.bin；若在 VisionOS 未打包或文件缺失则自动回退 Grove.bin
        HasRealTrees = read("RealTrees", RealTrees);
        if (!HasRealTrees || !RealLeaf.IsValid()) {
            UE_LOG(LogTemp, Warning, TEXT("SAO_GROVE RealTrees fallback active (bin=%d mat=%d)"),
                   HasRealTrees ? 1 : 0, RealLeaf.IsValid() ? 1 : 0);
        }
        // 可选加载 3D 贴岩爬山虎/垂藤 Vines.bin：
        // R9 Round-2 在 Mac 非 Shipping 下若全新 3D 螺旋藤蔓 HISM（HasR9Vines）已就绪，
        // 严格跳过旧 BuildVines() 彻底淘汰 Vines.bin 正方形塑料纸片与圣诞彩带；VisionOS 与 Shipping 保持原有回退！
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        if (!HasR9Vines) {
            HasVines = read("Vines", Vines);
            if (HasVines && RealLeaf.IsValid()) {
                BuildVines();
            }
        } else {
            HasVines = false;
            UE_LOG(LogTemp, Display, TEXT("SAO_GROVE Legacy Vines.bin skipped (replaced by R9 3D spiral vine HISM)"));
        }
#else
        HasVines = read("Vines", Vines);
        if (HasVines && RealLeaf.IsValid()) {
            BuildVines();
        } else {
            UE_LOG(LogTemp, Warning, TEXT("SAO_GROVE Vines skipped (bin=%d mat=%d)"),
                   HasVines ? 1 : 0, RealLeaf.IsValid() ? 1 : 0);
        }
#endif

        // 清洗 Grove.bin 树干（Part 0/2）内部的共面反向重复三角形，根治树干棋盘花脸
        for (int partIdx : {0, 2}) {
            auto& part = Grove.parts[partIdx];
            auto isBarkVert = [](const ain::plants::Grove::Point& q) {
                return q.u >= 0.49f && q.u <= 0.76f && q.v >= 0.74f;
            };
            auto quantKey = [&](uint32_t ia, uint32_t ib, uint32_t ic) {
                auto q1 = [&](uint32_t idx) {
                    const auto& p = part.points[idx];
                    return FIntVector(FMath::RoundToInt(p.x * 10000.f),
                                      FMath::RoundToInt(p.y * 10000.f),
                                      FMath::RoundToInt(p.z * 10000.f));
                };
                FIntVector ks[3] = {q1(ia), q1(ib), q1(ic)};
                auto lessVec = [](const FIntVector& a, const FIntVector& b) {
                    if (a.X != b.X) return a.X < b.X;
                    if (a.Y != b.Y) return a.Y < b.Y;
                    return a.Z < b.Z;
                };
                if (lessVec(ks[1], ks[0])) std::swap(ks[0], ks[1]);
                if (lessVec(ks[2], ks[1])) std::swap(ks[1], ks[2]);
                if (lessVec(ks[1], ks[0])) std::swap(ks[0], ks[1]);
                return FString::Printf(TEXT("%d_%d_%d|%d_%d_%d|%d_%d_%d"),
                                       ks[0].X, ks[0].Y, ks[0].Z,
                                       ks[1].X, ks[1].Y, ks[1].Z,
                                       ks[2].X, ks[2].Y, ks[2].Z);
            };
            TMap<FString, TPair<size_t, double>> bestBark;
            std::vector<uint32_t> cleaned;
            cleaned.reserve(part.faces.size());
            for (size_t f = 0; f + 2 < part.faces.size(); f += 3) {
                const uint32_t ia = part.faces[f], ib = part.faces[f + 1], ic = part.faces[f + 2];
                const auto& a = part.points[ia];
                const auto& b = part.points[ib];
                const auto& c = part.points[ic];
                if (isBarkVert(a) && isBarkVert(b) && isBarkVert(c)) {
                    const ain::V ab{b.x - a.x, b.y - a.y, b.z - a.z};
                    const ain::V ac{c.x - a.x, c.y - a.y, c.z - a.z};
                    const ain::V ng = ain::unit(ain::cross(ab, ac));
                    const ain::V nr = ain::unit(ain::V{a.nx + b.nx + c.nx, a.ny + b.ny + c.ny, a.nz + b.nz + c.nz});
                    const double score = ain::dot(ng, nr);
                    const FString key = quantKey(ia, ib, ic);
                    auto* existing = bestBark.Find(key);
                    if (!existing) {
                        bestBark.Add(key, TPair<size_t, double>(cleaned.size(), score));
                        cleaned.push_back(ia);
                        cleaned.push_back(ib);
                        cleaned.push_back(ic);
                    } else if (score > existing->Value) {
                        const size_t pos = existing->Key;
                        cleaned[pos + 0] = ia;
                        cleaned[pos + 1] = ib;
                        cleaned[pos + 2] = ic;
                        existing->Value = score;
                    }
                } else {
                    cleaned.push_back(ia);
                    cleaned.push_back(ib);
                    cleaned.push_back(ic);
                }
            }
            part.faces.swap(cleaned);
        }
        Stall = Fixture<UPointLightComponent>(Scene);
        Stall->SetLightColor(FLinearColor(1.f, .685f, .436f));
        Stall->SetCastShadows(false);
        Stall->SetSourceRadius(36.f);
        Stall->SetIntensity(1450.f);
        Stall->SetAttenuationRadius(416.f);
        Stall->SetVisibility(false);

        auto cellSize = [](int species) -> double {
            using namespace ain::plants;
            switch (species) {
                case MeadowGrass: return 10.0;
                case Wildflower: return 11.0;
                case GlowFlora: return 12.0;
                case WetlandReed: return 12.5;
                case WaterLily: return 14.0;
                case UnderstoryShrub: return 16.0;
                case ForestRock: return 20.0;
                case SakuraTree:
                case GoldenTree:
                case GinkgoTree:
                case MapleTree: return 42.0;
                default: return 48.0;
            }
        };
        TMap<FIntVector, int> grid;
        sitePatch.reserve(Sites.items.size());
        for (auto& site : Sites.items) {
            const double cell = cellSize(site.species);
            const FIntVector key(FMath::FloorToInt(site.position.x / cell),
                                 FMath::FloorToInt(site.position.y / cell),
                                 site.species);
            auto* loc = grid.Find(key);
            if (!loc) {
                grid.Add(key, int(Patches.size()));
                Patches.emplace_back();
                auto& p = Patches.back();
                p.kind = site.species;
                p.centre = {(key.X + .5) * cell, (key.Y + .5) * cell, site.position.z};
                p.radius = cell * .7072;
            }
            auto& bucket = Patches[grid.FindChecked(key)];
            bucket.instances.push_back({site,uint32_t(sitePatch.size())});
            sitePatch.push_back(uint32_t(grid.FindChecked(key)));
            bucket.centre.z += (site.position.z - bucket.centre.z) / double(bucket.instances.size());
        }
        UE_LOG(LogTemp, Display, TEXT("SAO_GROVE instances=%d patches=%d fireflyClouds=%d holoReady=%d realTrees=%d realLeaf=%d realParts=%u vines=%d vineParts=%d"),
               int(Sites.items.size()), int(Patches.size()), FireflyClouds.Num(), HoloGrid ? 1 : 0,
               HasRealTrees ? 1 : 0, RealLeaf.IsValid() ? 1 : 0, RealTrees.loadedPartCount,
               HasVines ? 1 : 0, VineParts.Num());
        return true;
    }

    // 辅助：将源三角形截面按 64m 确定性网格拆分为独立子截面（同时生成外扩 2.5cm 的全息线框截面），
    // 让远端未加载区呈整齐划一的《起始之城》64m 区块线框，扫描波前推进时零整页瞬变！
    static void AppendTriToSection(FProcMeshSection& dst, const FProcMeshVertex& v0,
                                   const FProcMeshVertex& v1, const FProcMeshVertex& v2, float holoOffsetCM = 0.f) {
        const uint32_t base = uint32_t(dst.ProcVertexBuffer.Num());
        for (const FProcMeshVertex* src : {&v0, &v1, &v2}) {
            FProcMeshVertex out = *src;
            if (holoOffsetCM != 0.f) {
                out.Position += out.Normal * holoOffsetCM;
            }
            dst.SectionLocalBox += out.Position;
            dst.ProcVertexBuffer.Add(out);
        }
        dst.ProcIndexBuffer.Add(base + 0);
        dst.ProcIndexBuffer.Add(base + 1);
        dst.ProcIndexBuffer.Add(base + 2);
    }

    UProceduralMeshComponent* Page(bool shadow, const std::vector<field::RegionTri>& faces) {
        auto* component = FieldMesh(Scene, Ground.Get(), shadow);
        FProcMeshSection solid, water, plate;
        TArray<uint8> solidSmooth;
        bool thinSheet=Shallow.IsValid();
        solid.ProcVertexBuffer.Reserve(int(faces.size()) * 3);
        solid.ProcIndexBuffer.Reserve(int(faces.size()) * 3);
        solidSmooth.Reserve(int(faces.size()) * 3);
        for (const auto& f : faces) {
            bool wet = f.shade == field::dye::Pond;
            if(wet)thinSheet=thinSheet && field::trainingPond(f.shade,f.tri.tone);
            const auto& t = f.tri;
            const bool ceiling = std::min({t.a.z, t.b.z, t.c.z}) > 89. &&
                (f.shade == int(ain::Finish::Vault) || f.shade == int(ain::Finish::Hull) ||
                 (f.shade == int(ain::Finish::Limestone) && std::abs(t.a.z + field::origin.z - ain::levelRise) < .006 &&
                  std::abs(t.b.z - t.a.z) + std::abs(t.c.z - t.a.z) < .005));
            const int32 prevVerts = solid.ProcVertexBuffer.Num();
            Triangle(ceiling ? plate : wet ? water : solid, f.tri, f.shade);
            if (!ceiling && !wet) {
                const bool isNatural = (f.shade == int(ain::Finish::Bedrock) ||
                                        f.shade == int(ain::Finish::Meadow) ||
                                        f.shade == int(ain::Finish::Road) ||
                                        f.shade == int(ain::Finish::FieldStone) ||
                                        f.shade == int(ain::Finish::Spring));
                const int32 added = solid.ProcVertexBuffer.Num() - prevVerts;
                const bool peel=IsMarketFinish(t,f.shade)&&ain::orchard::band(t.tone)<ain::orchard::Finish::Stem;
                for (int32 k = 0; k < added; ++k) solidSmooth.Add(isNatural ? 1 : peel ? 2 : 0);
            }
        }
        // 第一步：在整页切分前执行自然地貌、崖岩、巨石拱门与浮空岛的共享顶点平滑法线焊接，
        // 确保后续拆分成 64m 区块后边界法线依旧 100% C1 连续无缝！
        if (!solid.ProcIndexBuffer.IsEmpty()) {
            auto& verts = solid.ProcVertexBuffer;
            const auto& idxs = solid.ProcIndexBuffer;
            TMap<FIntVector, TArray<int32>> buckets;
            for (int32 vi = 0; vi < verts.Num(); ++vi) {
                if (!solidSmooth[vi]) continue;
                const FVector& p = verts[vi].Position;
                // Resolve a fruit at one tenth of a millimetre. A landscape
                // cell spans two centimetres and would weld opposing dimples.
                const double scale=solidSmooth[vi]==2?100.:.5;
                const FIntVector key(FMath::RoundToInt(p.X*scale),
                                     FMath::RoundToInt(p.Y*scale),
                                     FMath::RoundToInt(p.Z*scale));
                buckets.FindOrAdd(key).Add(vi);
            }
            if (buckets.Num() > 0) {
                TArray<FVector> origNormals;
                origNormals.SetNumUninitialized(verts.Num());
                for (int32 vi = 0; vi < verts.Num(); ++vi) origNormals[vi] = verts[vi].Normal;
                TArray<double> vertWeight;
                vertWeight.Init(1.0, verts.Num());
                for (int32 t = 0; t + 2 < idxs.Num(); t += 3) {
                    const uint32 i0 = idxs[t], i1 = idxs[t + 1], i2 = idxs[t + 2];
                    const double area = FVector::CrossProduct(verts[i1].Position - verts[i0].Position,
                                                              verts[i2].Position - verts[i0].Position).Size();
                    const double w = FMath::Max(1.0, area * 1e-3);
                    vertWeight[i0] = w; vertWeight[i1] = w; vertWeight[i2] = w;
                }
                for (const auto& pair : buckets) {
                    const TArray<int32>& list = pair.Value;
                    if (list.Num() < 2) continue;
                    if (solidSmooth[list[0]]==2) {
                        FLinearColor sum(0.f,0.f,0.f,0.f);
                        for (int32 index : list) sum+=verts[index].Color.ReinterpretAsLinear();
                        const FColor paint=(sum/float(list.Num())).ToFColor(false);
                        for (int32 index : list) verts[index].Color=paint;
                    }
                    for (int32 vi : list) {
                        const FVector& baseN = origNormals[vi];
                        FVector acc = baseN * vertWeight[vi];
                        for (int32 vj : list) {
                            if (vj == vi) continue;
                            if (FVector::DotProduct(baseN, origNormals[vj]) > 0.22) {
                                acc += origNormals[vj] * vertWeight[vj];
                            }
                        }
                        const FVector smoothN = acc.GetSafeNormal();
                        if (!smoothN.IsNearlyZero()) {
                            verts[vi].Normal = smoothN;
                            FVector tx = verts[vi].Tangent.TangentX;
                            tx = (tx - smoothN * FVector::DotProduct(smoothN, tx)).GetSafeNormal();
                            if (!tx.IsNearlyZero()) verts[vi].Tangent.TangentX = tx;
                        }
                    }
                }
            }
        }

        // 第二步：保留二层封顶板（若非空则挂在主 component 槽位 0，记录真实索引）
        if (!plate.ProcIndexBuffer.IsEmpty()) {
            plate.bEnableCollision = false;
            component->SetProcMeshSection(0, plate);
            component->SetMaterial(0, Ground.Get());
            component->SetMeshSectionVisible(0, Above);
            UpperPlates.Add({component, 0});
        }

        // 第三步：小页直接用 slot 0/1；大跨度页（>72m）按 64m 网格拆为独立子组件，
        // 为什么改为每个 64m 子区块独立组件（Solid 恒占 slot 0、Water 恒占 slot 1、Holo 恒占 slot 0）：
        // R4 实测发现 UProceduralMeshComponent 跳过空槽 0..2 从 section 3 开始塞截面会导致 UE 5.9
        // 回退绑定默认灰格子 WorldGridMaterial！改为独立子组件恒用 slot 0/1 彻底根治该引擎坑。
        auto* surface=thinSheet?Shallow.Get():Water.Get();
        const FBox pageBounds = solid.SectionLocalBox + water.SectionLocalBox;
        const bool wantSplit = HoloGrid.IsValid() && pageBounds.IsValid &&
                               (pageBounds.GetSize().X > 7200.0 || pageBounds.GetSize().Y > 7200.0);

        FPageHoloHost host;
        host.MainComp = component;

        if (!wantSplit) {
            int32 solidSec = -1, waterSec = -1, holoSec = -1;
            UProceduralMeshComponent* targetComp = plate.ProcIndexBuffer.IsEmpty() ? component : nullptr;
            if (!targetComp && (!solid.ProcIndexBuffer.IsEmpty() || !water.ProcIndexBuffer.IsEmpty())) {
                targetComp = FieldMesh(Scene, Ground.Get(), shadow);
                host.Children.Add(targetComp);
            }
            if (!solid.ProcIndexBuffer.IsEmpty() && targetComp) {
                solidSec = 0;
                solid.bEnableCollision = false;
                targetComp->SetProcMeshSection(0, solid);
                targetComp->SetMaterial(0, Ground.Get());
            }
            if (!water.ProcIndexBuffer.IsEmpty() && targetComp) {
                waterSec = solidSec >= 0 ? 1 : 0;
                water.bEnableCollision = false;
                targetComp->SetProcMeshSection(waterSec, water);
                targetComp->SetMaterial(waterSec, surface);
            }
            UProceduralMeshComponent* holoComp = nullptr;
            if (HoloGrid.IsValid() && (!solid.ProcIndexBuffer.IsEmpty() || !water.ProcIndexBuffer.IsEmpty())) {
                FProcMeshSection holoBuf;
                holoBuf.bEnableCollision = false;
                if (!solid.ProcIndexBuffer.IsEmpty()) {
                    const auto& sv = solid.ProcVertexBuffer;
                    const auto& si = solid.ProcIndexBuffer;
                    for (int32 t = 0; t + 2 < si.Num(); t += 3) {
                        AppendTriToSection(holoBuf, sv[si[t]], sv[si[t + 1]], sv[si[t + 2]], 0.5f);
                    }
                }
                if (!water.ProcIndexBuffer.IsEmpty()) {
                    const auto& wv = water.ProcVertexBuffer;
                    const auto& wi = water.ProcIndexBuffer;
                    for (int32 t = 0; t + 2 < wi.Num(); t += 3) {
                        AppendTriToSection(holoBuf, wv[wi[t]], wv[wi[t + 1]], wv[wi[t + 2]], 0.8f);
                    }
                }
                if (!holoBuf.ProcIndexBuffer.IsEmpty()) {
                    holoComp = FieldMesh(Scene, HoloGrid.Get(), false);
                    holoComp->SetTranslucentSortPriority(2);
                    holoComp->SetProcMeshSection(0, holoBuf);
                    holoComp->SetMaterial(0, HoloGrid.Get());
                    holoComp->SetVisibility(bWaveActive);
                    holoSec = 0;
                    host.Children.Add(holoComp);
                }
            }
            if (host.Children.Num() > 0) HoloHosts.Add(host);
            if (pageBounds.IsValid && (solidSec >= 0 || waterSec >= 0) && targetComp) {
                FSectorRecord rec;
                rec.MainComp = component;
                rec.SectorComp = targetComp;
                rec.HoloComp = holoComp;
                rec.SolidSection = solidSec;
                rec.WaterSection = waterSec;
                rec.HoloSection = holoSec;
                rec.CenterLocal = LocalMetres(pageBounds.GetCenter());
                rec.RadiusM = pageBounds.GetExtent().Size() * 0.01;
                ApplyWaveToSector(rec);
                Sectors.Add(rec);
            }
            return component;
        }

        // 大跨度地形/水体页：按 64m（6400cm）网格切分为独立稳态子组件（slot 0=Ground, slot 1=Water）
        struct CellBuf {
            FProcMeshSection Solid, Water, Holo;
            FBox Box{EForceInit::ForceInit};
        };
        TMap<FIntPoint, CellBuf> cells;
        constexpr double cellCM = 6400.0;
        auto scatter = [&](const FProcMeshSection& src, bool isWater) {
            const auto& sv = src.ProcVertexBuffer;
            const auto& si = src.ProcIndexBuffer;
            for (int32 t = 0; t + 2 < si.Num(); t += 3) {
                const auto& v0 = sv[si[t]];
                const auto& v1 = sv[si[t + 1]];
                const auto& v2 = sv[si[t + 2]];
                const FVector c = (v0.Position + v1.Position + v2.Position) / 3.0;
                const FIntPoint key(FMath::FloorToInt(c.X / cellCM), FMath::FloorToInt(c.Y / cellCM));
                CellBuf& cb = cells.FindOrAdd(key);
                AppendTriToSection(isWater ? cb.Water : cb.Solid, v0, v1, v2, 0.f);
                if (HoloGrid.IsValid()) AppendTriToSection(cb.Holo, v0, v1, v2, isWater ? 0.8f : 0.5f);
                cb.Box += v0.Position;
                cb.Box += v1.Position;
                cb.Box += v2.Position;
            }
        };
        if (!solid.ProcIndexBuffer.IsEmpty()) scatter(solid, false);
        if (!water.ProcIndexBuffer.IsEmpty()) scatter(water, true);

        for (auto& pair : cells) {
            CellBuf& cb = pair.Value;
            auto* secComp = FieldMesh(Scene, Ground.Get(), shadow);
            host.Children.Add(secComp);
            FSectorRecord rec;
            rec.MainComp = component;
            rec.SectorComp = secComp;
            if (!cb.Solid.ProcIndexBuffer.IsEmpty()) {
                rec.SolidSection = 0;
                cb.Solid.bEnableCollision = false;
                secComp->SetProcMeshSection(0, cb.Solid);
                secComp->SetMaterial(0, Ground.Get());
            }
            if (!cb.Water.ProcIndexBuffer.IsEmpty()) {
                rec.WaterSection = rec.SolidSection >= 0 ? 1 : 0;
                cb.Water.bEnableCollision = false;
                secComp->SetProcMeshSection(rec.WaterSection, cb.Water);
                secComp->SetMaterial(rec.WaterSection, surface);
            }
            if (HoloGrid.IsValid() && !cb.Holo.ProcIndexBuffer.IsEmpty()) {
                auto* holoComp = FieldMesh(Scene, HoloGrid.Get(), false);
                holoComp->SetTranslucentSortPriority(2);
                cb.Holo.bEnableCollision = false;
                holoComp->SetProcMeshSection(0, cb.Holo);
                holoComp->SetMaterial(0, HoloGrid.Get());
                holoComp->SetVisibility(bWaveActive);
                rec.HoloComp = holoComp;
                rec.HoloSection = 0;
                host.Children.Add(holoComp);
            }
            rec.CenterLocal = LocalMetres(cb.Box.GetCenter());
            rec.RadiusM = cb.Box.GetExtent().Size() * 0.01;
            ApplyWaveToSector(rec);
            Sectors.Add(rec);
        }
        if (host.Children.Num() > 0) HoloHosts.Add(host);
        return component;
    }

    void HideMist() {
        if (!Mist || !WetVisible) return;
        Mist->SetVisibility(false);
        Mist->ClearAllMeshSections();
        WetVisible = false;
    }

    void Display(UProceduralMeshComponent* body, const field::Model& model, const field::Session& state) {
        using namespace field::dye;
        FProcMeshSection solid, thin;
        for (const auto& part : model.w.parts)
            for (const auto& t : part.tris) {
                const int id = int(t.tone);
                Triangle(Mist && id >= Rime && id <= Condensation ? thin : solid, t, id);
            }
        body->SetVisibility(!solid.ProcIndexBuffer.IsEmpty());
        if (!solid.ProcIndexBuffer.IsEmpty()) Complete(body, solid);
        if (thin.ProcIndexBuffer.IsEmpty()) { HideMist(); return; }
        Facet->SetScalarParameterValue(TEXT("ClockSec"), float(std::fmod(state.sim.now, 800.)));
        Facet->SetScalarParameterValue(TEXT("Weather"), float(state.sim.weather.shade()));
        Complete(Mist, thin);
        Mist->SetVisibility(true);
        WetVisible = true;
    }

    void WeatherSky(const field::Session& s, ain::V eye) {
        if (!Sky) return;
        const auto& w = s.sim.weather;
        if (w.active && w.t < 55.) {
            const auto phase = field::storm::sample(w, eye);
            const auto offset = eye - field::storm::cloudCentre(s);
            Sky->SetVectorParameterValue(TEXT("LocalEye"), FLinearColor(offset.x, offset.y, offset.z));
            Sky->SetVectorParameterValue(TEXT("Weather"), FLinearColor(phase.cloud, phase.rain, phase.flash));
            Sky->SetScalarParameterValue(TEXT("PhaseSec"), float(w.t));
            HasClouds = true;
        } else if (HasClouds) {
            Sky->SetVectorParameterValue(TEXT("Weather"), FLinearColor::Black);
            HasClouds = false;
        }
    }

    #include "DamagedSites.inl"
    void Tick(const field::Session& s, ain::V eye, bool film, [[maybe_unused]] bool firstBankFrame=false) {
        using namespace ain::play;
        using namespace ain::plants;
        if(!film && plantBase)SyncDamage(s);
        if (Sky) Sky->SetScalarParameterValue(TEXT("TimeSec"), float(std::fmod(s.elapsed, 1200.)));
        if (SkyShell) SkyShell->SetWorldLocation(FieldCM(eye));
        if (film) WeatherSky(s, eye);

        // The MPC supplies vegetation wind for both the headset and R8
        // instances. Only the cinematic path retains the authored breeze.
        if(film && Firefly){
            const float angle=.10f*std::sin(float(s.elapsed)*.14f);
            Firefly->SetVectorParameterValue(TEXT("WindDir"),FLinearColor(.82f*std::cos(angle)-.57f*std::sin(angle),
                .82f*std::sin(angle)+.57f*std::cos(angle),0.f,0.f));
        }

        const ain::V shops[] = {{71.86, -4788.41, 2.08}, {71.14, -4754.84, 1.46}, {71.97, -4770.91, 2.02}};
        int nearest = -1;
        double best = 8.8;
        for (int k = 0; k < 3; k++) {
            double d = ain::length(eye + origin - shops[k]);
            if (d < best) { nearest = k; best = d; }
        }
        if (nearest != Lantern) {
            Lantern = nearest;
            if (nearest >= 0) {
                Stall->SetWorldLocation(FieldCM(shops[nearest] - origin));
                Stall->SetIntensity(nearest == 1 ? 714.f : 6400.f);
                Stall->SetLightColor(nearest == 1 ? FLinearColor(1.f, .538f, .24f) : FLinearColor(1.f, .832f, .721f));
            }
            Stall->SetVisibility(nearest >= 0);
        }
        if (UpperPlates.Num() > 256) UpperPlates.RemoveAllSwap([](const auto& item) { return !item.Comp.IsValid(); });
        const bool upper = eye.z + origin.z > ain::levelRise - 6.;
        if (Above != upper) {
            Above = upper;
            for (auto& ref : UpperPlates)
                if (auto* component = ref.Comp.Get()) component->SetMeshSectionVisible(ref.Section, upper);
        }
        if(!ReactiveWater)for (auto it = s.events.rbegin(); it != s.events.rend(); ++it) {
            if (s.elapsed - it->time > 3.2) break;
            if (it->cue == Sound::Splash) {
                const auto p = FieldCM(it->pos);
                WaterVector(TEXT("Ripple"), FLinearColor(p.X, p.Y, s.elapsed - it->time, sat(it->level)));
                break;
            }
        }
        WaterVector(TEXT("Weather"), FLinearColor(float(s.sim.weather.shade()), 0, 0, 0));

        // 同步清理已卸载页面的全息宿主与 64m 子区块，确保无内存泄漏
        for (int32 i = HoloHosts.Num() - 1; i >= 0; --i) {
            if (!HoloHosts[i].MainComp.IsValid()) {
                for (auto& ch : HoloHosts[i].Children) {
                    if (auto* c = ch.Get()) c->DestroyComponent();
                }
                HoloHosts.RemoveAtSwap(i);
            }
        }
        for (int32 i = Sectors.Num() - 1; i >= 0; --i) {
            if (!Sectors[i].MainComp.IsValid()) Sectors.RemoveAtSwap(i);
        }

        // R4 铁律：彻底消灭 detail 1 <-> 2 视野内原地销毁重建与闪烁！
        // 任何 Patch 一旦首次构建完成（p.detail > 0），严禁在视野内切换细节或重调 UploadFoliage！
        Pending.clear();
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        const auto facing=heading(s.player.yaw);
        const double startBank=firstBankFrame?FPlatformTime::Seconds():0.;
        int32 arrivals=0;
#endif
        for (Patch& p : Patches) {
            const double d = ain::length(p.centre - eye) - p.radius;
            double far = 0.0, nearRadius = 0.0;
            bool alwaysDetailed = false;
            switch (p.kind) {
                case SakuraTree:
                case GoldenTree:
                case GinkgoTree:
                case MapleTree:
                    far = film ? 2150. : 740.;
                    nearRadius = film ? 45. : 44.;
                    break;
                case Broadleaf:
                case Conifer:
                    far = film ? 2050. : 700.;
                    nearRadius = film ? 45. : 44.;
                    break;
                case UnderstoryShrub:
                    far = film ? 460. : 165.;
                    nearRadius = film ? 26. : 24.;
                    break;
                case WetlandReed:
                    far = film ? 280. : 90.;
                    nearRadius = film ? 100. : 30.;
                    break;
                case WaterLily:
                    far = film ? 240. : 62.;
                    nearRadius = film ? 110. : 30.;
                    break;
                case GlowFlora:
                    far = film ? 180. : 48.;
                    nearRadius = film ? 90. : 26.;
                    break;
                case ForestRock:
                    far = film ? 280. : 96.;
                    nearRadius = film ? 85. : 32.;
                    break;
                case Wildflower:
                    far = film ? 195. : 38.;
                    nearRadius = film ? 85. : 20.;
                    break;
                case MeadowGrass:
                default:
                    far = film ? 155. : 30.;
                    nearRadius = film ? 68. : 18.;
                    alwaysDetailed = (d < nearRadius);
                    break;
            }
            if(!film){
                const bool tree=p.kind==Broadleaf || p.kind==Conifer || p.kind==SakuraTree || p.kind==GoldenTree ||
                    p.kind==GinkgoTree || p.kind==MapleTree;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
                if(p.kind==MeadowGrass || p.kind==Wildflower){
                    const int end=R9Ground[R9GroundSlotForSpecies(p.kind)].fadeEndCm;
                    if(end)far=end*.01;
                }
#endif
                const double scale=tree?TreeRange:GroundRange;
                far*=scale;
                if(p.detail>0 && p.mesh && !bWaveActive && !bFreezeSettled){
                    const bool hide=LimitedRange && d>far*1.1;
                    if(p.rangeHidden!=hide){p.mesh->SetVisibility(!hide);p.rangeHidden=hide;}
                }
            }
            if (p.detail > 0) {
                // HISM clusters own their instances for their lifetime and
                // perform distance culling themselves. Clearing p.detail
                // here would add duplicate trees every time we return.
                if(p.instanced)continue;
                // 已加载稳态保护：录屏或扫描波激活期间绝不卸载；交互漫游仅在 2.6x 远端彻底卸载
                if (!film && !bWaveActive && !bFreezeSettled && d > far * 2.6) {
                    if (p.mesh) { p.mesh->DestroyComponent(); p.mesh = nullptr; }
                    p.detail = 0;p.rangeHidden=false;
                    p.state = ESectionState::Unloaded;
                } else if (bWaveActive && p.mesh) {
                    ApplyWaveToPatch(p);
                }
                continue;
            }
            if (d > far) continue;
            const int detail = (alwaysDetailed || d < nearRadius) ? 2 : 1;
            // A tree and the undergrowth at its base should be visible
            // together before distant small ground-cover patches.
            const bool middle=p.kind==UnderstoryShrub || p.kind==Broadleaf || p.kind==Conifer ||
                p.kind==GoldenTree || p.kind==MapleTree || p.kind==GinkgoTree || p.kind==SakuraTree;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
            // A teleport has no approach frames for streaming. Seed the visible
            // bank once. Off-camera and distant patches keep the normal budget.
            if(firstBankFrame && (UseR8HISM(p.kind) || UseR9GroundHISM(p.kind))){
                const auto delta=flat(p.centre-eye);
                const double radius=middle?(p.kind==UnderstoryShrub?75.:140.):48.;
                if(d<radius && (d<6. || ain::dot(delta,facing)+p.radius>=.58*ain::length(delta))){
                    BuildPatchOnce(p,detail);++arrivals;
                    continue;
                }
            }
#endif
            const double priority=(!film&&middle&&d<72.)?d-31.:d;
            Pending.push_back({&p, priority, detail});
        }
        if (bWaveActive) {
            for (FVinePart& vp : VineParts) {
                if (vp.mesh) ApplyWaveToVine(vp);
            }
        }
        if (!film && Pending.size() > 2) {
            std::partial_sort(Pending.begin(), Pending.begin() + 2, Pending.end(),
                [](const Request& a, const Request& b) { return a.distance < b.distance; });
            Pending.resize(2);
        }
        for (const auto& request : Pending) {
            BuildPatchOnce(*request.part, request.detail);
        }
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        if(!film && plantBase){AnimateSites(s);FloatLilies(s);}
        // Commit the first visible canopy as a complete cluster before this
        // frame is submitted. Later streaming keeps its asynchronous rebuilds.
        if(firstBankFrame)for(auto& pair:R8Trees)if(pair.bDirty){
            if(pair.Trunk)pair.Trunk->BuildTreeIfOutdated(false,false);
            if(pair.Leaves)pair.Leaves->BuildTreeIfOutdated(false,false);
        }
        FlushR8Trees();
        if(firstBankFrame)UE_LOG(LogTemp,Display,TEXT("SAO_BANK_START patches=%d trees=%d ground=%d dressing_ms=%.3f"),
            arrivals,R8TotalInstances,R9GroundTotalInstances,(FPlatformTime::Seconds()-startBank)*1000.);
#endif
    }
};
