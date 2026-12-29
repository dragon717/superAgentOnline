// Use the same collision and terrain pages as the headset. This is the
// live player's camera, with normal locomotion, streaming and save handling.
struct FDesktopFloor {
    std::FILE* Source=nullptr;
    field::Regions Stream;
    TMap<int32,UProceduralMeshComponent*> Tiles;
    double Next=0.;
    bool atBank=false;
    ~FDesktopFloor(){if(Source)std::fclose(Source);}
    bool Open(){
        const auto path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("LocalProof/Stream/Field.regions"));
        Source=std::fopen(TCHAR_TO_UTF8(*path),"rb");
        return Source && fseeko(Source,0,SEEK_END)==0 &&
            Stream.open(uint64(ftello(Source)),[this](uint64_t at,void* dst,size_t n){
                return fseeko(Source,off_t(at),SEEK_SET)==0 && std::fread(dst,1,n,Source)==n;
            });
    }
    bool Update(FFieldRuntime& L,double dt){
        auto& s=L.Game;
        if(!L.Dressing || s.elapsed<Next)return true;
        const auto t0=FPlatformTime::Seconds();
        const int before=Tiles.Num();
        if(!Stream.tick(s.head()+field::origin,s.aim(),dt,
            [&](int key,bool shadow,const std::vector<field::RegionTri>& faces){
                Tiles.Add(key,L.Dressing->Page(shadow,faces));
            },[&](int key){
                if(auto** found=Tiles.Find(key)){(*found)->DestroyComponent();Tiles.Remove(key);}
            },24000,true))return false;
        const auto t1=FPlatformTime::Seconds();
        const bool firstBankFrame=L.UI.atCreek && !atBank;
        atBank=L.UI.atCreek;
        L.Dressing->Tick(s,s.head(),false,firstBankFrame);
        const auto t2=FPlatformTime::Seconds();
        if(L.People){
            if(s.mode==field::Entry::Field)L.People->Populate(s);else L.People->HideAll();
        }
        const auto t3=FPlatformTime::Seconds();
        if((t3-t0>.008 || firstBankFrame) && FParse::Param(FCommandLine::Get(),TEXT("FieldProof")))
            UE_LOG(LogTemp,Display,TEXT("FLOOR_UPDATE atBank=%d pages=%d->%d sectors=%d terrain_ms=%.3f flora_ms=%.3f cast_ms=%.3f"),
                int(atBank),before,Tiles.Num(),L.Dressing->Sectors.Num(),(t1-t0)*1000.,(t2-t1)*1000.,(t3-t2)*1000.);
        Next=s.elapsed+(Stream.viewReady() && L.Dressing->Pending.empty()?.048:0.);
        return true;
    }
};
