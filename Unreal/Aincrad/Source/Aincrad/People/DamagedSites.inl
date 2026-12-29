// Included inside FFieldDressing. Do not remove an HISM instance by index:
// swapping the last element would change the identity of another plant.
void BindSites(ain::breakage::Catalog& list){
    if(!list.plantBase || list.plantBase-1+Sites.items.size()!=list.entries.size()){
        UE_LOG(LogTemp,Error,TEXT("SAO_BREAK mismatched vegetation catalogue"));return;
    }
    plantBase=list.plantBase;
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
    for(const auto& item:Extras){
        UStaticMesh* mesh=item.instance.a->GetStaticMesh();
        if(!mesh)continue;
        const FBox extent=mesh->GetBoundingBox().TransformBy(item.transform);
        const auto id=list.append(ain::breakage::box(LocalMetres(extent.Min),LocalMetres(extent.Max),item.material));
        Placed.Add(id,item.instance);
    }
#endif
    UE_LOG(LogTemp,Display,TEXT("SAO_BREAK binding parts=%u sites=%d total=%d"),plantBase-1,int(Sites.items.size()),int(list.entries.size()));
}
void SyncDamage(const field::Session& game){
    const auto& state=game.sim.breakage;
    if(AppliedDamage==state.loss)return;
    TSet<uint32_t> rebuild;
    auto visit=[&](uint32_t id){
        if(id<plantBase)return;
        const auto slot=id-plantBase;
        if(slot<sitePatch.size()){
            const auto p=sitePatch[slot];
            if(Patches[p].detail==0)return;
            if(!Patches[p].instanced){rebuild.Add(p);return;}
        }
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
        ChangedSites.Add(id);
#endif
    };
    if(AppliedDamage)for(auto& h:*AppliedDamage)if(h.second.broken() && !state.broken(h.first))visit(h.first);
    if(state.loss)for(auto& h:*state.loss)if(h.second.broken() && !removed(h.first))visit(h.first);
    AppliedDamage=state.loss;
    for(auto i:rebuild){
        auto& p=Patches[i];
        // The headset uses the original batch of real geometry. Only this
        // patch is rebuilt, at its established resolution and with no duplicate.
        const int detail=p.detail;
        if(p.mesh)p.mesh->ClearAllMeshSections();
        p.detail=0;
        BuildPatchOnce(p,detail);
    }
}
#if !AINCRAD_VISIONOS && PLATFORM_MAC && !UE_BUILD_SHIPPING
void FloatLilies(const field::Session& game){
    auto* batch=R9Ground[3].Mesh;
    if(!batch || Lilies.IsEmpty())return;
    if(game.sim.now>=LilyClock && game.sim.now-LilyClock<.031)return;
    LilyClock=game.sim.now;
    bool dirty=false;
    const bool previous=batch->bAutoRebuildTreeOnInstanceChanges;
    for(auto& leaf:Lilies){
        if(removed(leaf.id)){leaf.rise=-99.f;continue;}
        const auto p=LocalMetres(leaf.rest.GetLocation());
        const float z=ain::length(game.head()-p)<55.?float(game.current(p).rise*100.):0.f;
        if(std::abs(leaf.rise-z)<.48f)continue;
        if(!dirty)batch->bAutoRebuildTreeOnInstanceChanges=false;
        dirty=true;leaf.rise=z;
        auto transform=leaf.rest;transform.AddToTranslation(FVector(0.,0.,z));
        batch->UpdateInstanceTransform(leaf.index,transform,false,false,true);
    }
    if(dirty){
        batch->bAutoRebuildTreeOnInstanceChanges=previous;
        batch->BuildTreeIfOutdated(true,false);
        batch->MarkRenderStateDirty();
    }
}
void AnimateSites(const field::Session& game){
    if(ChangedSites.IsEmpty() && Falling.IsEmpty())return;
    TSet<UHierarchicalInstancedStaticMeshComponent*> dirty;
    for(uint32_t id:Falling)ChangedSites.Add(id);
    Falling.Reset();
    for(auto id:ChangedSites){
        auto* slot=Placed.Find(id);
        if(!slot || !slot->a)continue;
        const bool cut=removed(id);
        FTransform xf;
        auto* saved=Hidden.Find(id);
        if(!saved){
            if(!cut || !slot->a->GetInstanceTransform(slot->i,xf,false))continue;
            Hidden.Add(id,xf);
        }else xf=*saved;
        if(cut){
            const auto& h=AppliedDamage->at(id);
            const auto* asset=game.catalogue->find(id);
            if(asset && asset->kind==ain::breakage::Kind::Tree && game.sim.now<h.at+1.56){
                const double age=std::max(0.,game.sim.now-h.at);
                const double part=std::min(1.,age/1.08);
                FVector axis(-std::sin(h.azimuth),std::cos(h.azimuth),0.);
                xf.SetRotation(FQuat(axis,1.49*part*part)*xf.GetRotation());
                xf.SetScale3D(xf.GetScale3D()*(1.-field::smooth((age-1.12)/.44)));
                Falling.Add(id);
            }else xf.SetScale3D(FVector::ZeroVector);
        }else Hidden.Remove(id);
        slot->a->UpdateInstanceTransform(slot->i,xf,false,false,true);dirty.Add(slot->a);
        if(slot->b){slot->b->UpdateInstanceTransform(slot->j,xf,false,false,true);dirty.Add(slot->b);}
    }
    for(auto* mesh:dirty)mesh->MarkRenderStateDirty();
    ChangedSites.Reset();
}
#endif
