void SubmitSignals(UProceduralMeshComponent* piece,const tide::Clay& m){
    FProcMeshSection section;
    auto& vertices=section.ProcVertexBuffer;
    auto& indices=section.ProcIndexBuffer;
    vertices.Reserve(int32(m.faces.size()*3));indices.Reserve(int32(m.faces.size()*3));
    // M_Field receives linear RGB. Flat normals keep the changes of plane legible.
    static const auto transfer=[](){
        std::array<uint8,256> l{};
        for(int i=0;i<256;i++)l[i]=uint8(std::lround(255.*std::pow(i/255.,2.18)));
        return l;
    }();
    for(auto& face:m.faces){
        const FVector a=FieldCM(face.a),b=FieldCM(face.b),c=FieldCM(face.c);
        FVector n=FVector::CrossProduct(c-a,b-a);
        if(!n.Normalize())continue;
        FProcMeshVertex v;
        v.Normal=n;v.Tangent=FProcMeshTangent((b-a).GetSafeNormal(),false);
        v.Color=FColor(transfer[(face.ink>>16)&255],transfer[(face.ink>>8)&255],transfer[face.ink&255],uint8(tide::sat(face.glow)*255.));
        for(FVector q:{a,b,c}){
            v.Position=q;section.SectionLocalBox+=q;
            indices.Add(vertices.Add(v));
        }
    }
    section.bEnableCollision=false;piece->SetProcMeshSection(0,section);
}
struct FTideSurface {
    tide::rig::Mesh mesh;
    tide::rig::Trim trim;
    TArray<FVector> pts,normals;
    TArray<FColor> colors;
    TArray<FVector2D> uv;
    TArray<FProcMeshTangent> tangents;
    UProceduralMeshComponent* piece=nullptr;
    bool visible=false,forming=false;
    TStrongObjectPtr<UMaterialInterface> skin;
    TStrongObjectPtr<UMaterialInstanceDynamic> reveal;
    tide::arrival::Sequence sequence;
    void phase(const tide::Beast& b,double time){
        if(!reveal.IsValid())return;
        const auto cue=tide::arrival::Sequence::at(b,time);
        const bool active=cue.building()&&cue.light<1.;
        if(active!=forming){
            forming=active;
            UMaterialInterface* selected=active?reveal.Get():skin.Get();
            piece->SetMaterial(0,selected);
            for(auto& part:mounted)part.component->SetMaterial(0,selected);
        }
        if(active){
            reveal->SetVectorParameterValue(TEXT("AFBuild"),FLinearColor(cue.form,cue.feature,cue.garment,1.f));
            reveal->SetScalarParameterValue(TEXT("AFDye"),float(cue.dye));
            reveal->SetScalarParameterValue(TEXT("AFLight"),float(cue.light));
        }
    }
    void letters(tide::Clay& target,const tide::Beast& b,double time,ain::V camera)const{
        if(!forming)return;
        const auto cue=tide::arrival::Sequence::at(b,time);
        if(cue.code<.001)return;
        ain::people::Mesh signs;
        sequence.glyphs(signs,b,tide::rig::Pose(b,time),cue,camera-tide::creekOffset);
        for(size_t i=0;i<signs.indices.size();i+=3){
            auto at=[&](int j){return signs.vertices[signs.indices[i+j]].position;};
            target.tri(at(0),at(1),at(2),signs.vertices[signs.indices[i]].color,.96);
        }
    }
    struct Fixed { int bone;UProceduralMeshComponent* component; };
    TArray<Fixed> mounted;
    static FColor pigment(uint32 c,double charge){
        auto channel=[](uint32 q){const double u=(q&255)/255.;return uint8(u*u*255.+.5);};
        return FColor(channel(c>>16),channel(c>>8),channel(c),(c>>24)?uint8(91+146*charge):0);
    }
    void attributes(FProcMeshVertex& v,const uint8* slot,const tide::rig::Point& authored)const{
        const auto tag=sequence.mark(authored);
        v.UV2=FVector2D(double(tag.layer),tag.order);
        v.UV0=FVector2D(slot[0]/255.,slot[1]/255.);
        v.UV1=FVector2D(slot[2]/255.,slot[3]/255.);
        v.Tangent=FProcMeshTangent(FVector::CrossProduct(v.Normal,std::abs(v.Normal.Z)>.84?
            FVector::RightVector:FVector::UpVector).GetSafeNormal(),false);
    }
    void show(bool enabled){
        if(!enabled)trim.reset();
        if(piece)piece->SetVisibility(enabled);
        for(auto& part:mounted)part.component->SetVisibility(enabled);
    }
    void mount(){
        auto batches=tide::rig::splitRigid(mesh);
        for(auto& batch:batches){
            if(batch.bone<0 || batch.indices.empty())continue;
            auto* child=FieldMesh(piece->GetOwner(),piece->GetMaterial(0));
            child->SetVisibility(false);
            FProcMeshSection buffer;
            buffer.ProcVertexBuffer.Reserve(int32(batch.originals.size()));
            buffer.ProcIndexBuffer.Append(batch.indices.data(),int32(batch.indices.size()));
            for(uint32 index:batch.originals){
                const auto& point=mesh.v[index];FProcMeshVertex v;
                v.Position=FVector(point.p[1]*100.,point.p[0]*100.,point.p[2]*100.);
                v.Normal=FVector(point.n[1],point.n[0],point.n[2]).GetSafeNormal();
                v.Color=pigment(point.ink,0.);
                attributes(v,finish.data()+12+index*4,point);
                buffer.ProcVertexBuffer.Add(v);buffer.SectionLocalBox+=v.Position;
            }
            Complete(child,buffer);
            mounted.Add(Fixed{batch.bone,child});
        }
        auto& deform=batches[0];
        std::vector<tide::rig::Point> points;points.reserve(deform.originals.size());
        std::vector<uint8_t> channels(12+deform.originals.size()*4);
        for(size_t i=0;i<deform.originals.size();i++){
            const auto index=deform.originals[i];
            points.push_back(mesh.v[index]);
            std::memcpy(channels.data()+12+i*4,finish.data()+12+index*4,4);
        }
        mesh.v.swap(points);mesh.indices.swap(deform.indices);finish.swap(channels);
    }
    std::vector<uint8_t> finish;
    bool read(int id,bool data,std::vector<uint8_t>& bytes){
#if AINCRAD_VISIONOS
        return field::readTide(id,data,bytes);
#else
        const FString file=FPaths::ProjectDir()/TEXT("Art/Tide")/FString::Printf(
            TEXT("%s.%s"),id?TEXT("B"):TEXT("A"),data?TEXT("surf"):TEXT("mesh"));
        TArray<uint8> src;
        if(!FFileHelper::LoadFileToArray(src,*file) || !src.Num())return false;
        bytes.assign(src.GetData(),src.GetData()+src.Num());
        return true;
#endif
    }
    bool start(int id,UProceduralMeshComponent* component){
        piece=component;
        std::vector<uint8_t> bytes;
        if(!read(id,false,bytes)||!mesh.load(bytes.data(),bytes.size()) || !read(id,true,finish)
            || finish.size()!=12+mesh.v.size()*4 || std::memcmp(finish.data(),"SRF1",4))return false;
        uint32 info[2];std::memcpy(info,finish.data()+4,8);
        if(info[0]!=mesh.v.size() || info[1]!=FCrc::MemCrc32(bytes.data(),int(bytes.size())))return false;
        const int authored=int(mesh.v.size()),triangles=int(mesh.indices.size()/3);
        skin.Reset(component->GetMaterial(0));
        sequence.bind(mesh);
        auto* entry=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Runtime/FieldLight/M_TideReturn.M_TideReturn"));
#if WITH_EDITOR
        if(entry&&!entry->IsComplete())entry->EnsureIsComplete();
#endif
        if(entry)reveal.Reset(UMaterialInstanceDynamic::Create(entry,component));
        if(!reveal.IsValid())UE_LOG(LogTemp,Warning,TEXT("SAO_TIDE missing assembly material"));
#if !UE_BUILD_SHIPPING && PLATFORM_MAC
        if(!FParse::Param(FCommandLine::Get(),TEXT("AllDeforming")))
#endif
        mount();
        trim.bind(mesh);
        int count=int(mesh.v.size());
        UE_LOG(LogTemp,Display,TEXT("ENV_GEOMETRY id=%d authored=%d moving=%d fixed_bodies=%d triangles=%d"),
            id,authored,count,mounted.Num(),triangles);
        pts.SetNumUninitialized(count);normals.SetNumUninitialized(count);colors.SetNumUninitialized(count);
        UE_LOG(LogTemp,Display,TEXT("TIDE_SCULPT %d pts=%d triangles=%d"),id,authored,triangles);
        return true;
    }
    void draw(const tide::Beast& b,double time,ain::V breeze,double wet){
        phase(b,time);
        tide::rig::Pose rig(b,time);
        trim.advance(rig,time,breeze,wet);
        for(auto& part:mounted){
            const auto& pose=rig.maps[part.bone];
            const auto q=FRotationMatrix::MakeFromXY(FieldCM(pose.y),FieldCM(pose.x)).ToQuat();
            part.component->SetWorldLocationAndRotation(FieldCM(tide::creekOffset+pose.o),q);
        }
        const int block=4096;
        ParallelFor((pts.Num()+block-1)/block,[&](int chunk){
          const int stop=FMath::Min(pts.Num(),(chunk+1)*block);
          for(int i=chunk*block;i<stop;i++){
            const auto& vert=mesh.v[i];
            ain::V p,n;vert.evaluate(rig,p,n);
            pts[i]=FieldCM(p);normals[i]=FVector(n.y,n.x,n.z);
            if(!visible||(vert.ink>>24)){
                colors[i]=pigment(vert.ink,b.wind());
            }
          }
        });
        for(const auto& sheet:trim.cloth)sheet.transfer([&](unsigned i,const tide::rig::Trim::Output& delta){
            pts[i]+=FieldCM(delta.offset);
            const ain::V normal{normals[i].Y,normals[i].X,normals[i].Z};
            const auto n=ain::unit(normal+ain::cross(delta.spin,normal));
            normals[i]=FVector(n.y,n.x,n.z);
        });
        if(!visible){
            FProcMeshSection section;
            auto& verts=section.ProcVertexBuffer;
            verts.SetNumUninitialized(pts.Num());section.ProcIndexBuffer.Reserve(mesh.indices.size());
            for(int i=0;i<pts.Num();i++){
                FProcMeshVertex v;v.Position=pts[i];v.Normal=normals[i];v.Color=colors[i];
                attributes(v,finish.data()+12+4*i,mesh.v[i]);
                verts[i]=v;section.SectionLocalBox+=v.Position;
            }
            for(auto i:mesh.indices)section.ProcIndexBuffer.Add(i);
            section.bEnableCollision=false;piece->SetProcMeshSection(0,section);visible=true;std::vector<uint8_t>().swap(finish);std::vector<uint32_t>().swap(mesh.indices);
        }else piece->UpdateMeshSection(0,pts,normals,uv,colors,tangents);
    }
};
