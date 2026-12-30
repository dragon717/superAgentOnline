// The simulated surface and the sheets torn off it share the same impulse
// and simulation clock. No particle emitter is keyed to a recorded shot.
struct FFieldSurf {
    TStrongObjectPtr<UTexture2D> Texture;
    UProceduralMeshComponent* Spray=nullptr;
    UProceduralMeshComponent* Fragments=nullptr;
    tide::Clay Pieces;
    double LastDebris=-1.;
    ain::V LastDebrisEye{};
    std::weak_ptr<ain::breakage::Damage> LastBroken;
    bool Quiet=false;
    ain::water::Map Map;
    tide::Clay Drops;
    double LastTime=-1.,LastTide=-1.;
    ain::V LastEye{};
    bool Active=false;
    uint32 Seen=0,SeenTide=0;
#if !AINCRAD_VISIONOS
    UProceduralMeshComponent* Curtain=nullptr;
    TArray<FVector> Rest,Displaced;
    bool MovingSheet=false;
    void BindSheet(UProceduralMeshComponent* mesh,ain::breakage::Catalog& catalogue){
        if(!mesh)return;
        const auto* section=mesh->GetProcMeshSection(0);
        if(!section)return;
        const auto& vertices=section->ProcVertexBuffer;
        const auto& indices=section->ProcIndexBuffer;
        for(int i=0;i+2<indices.Num();i+=3){
            const auto& a=vertices[indices[i]];
            if(a.Color.G!=0)continue;
            catalogue.bindSheet(LocalMetres(a.Position),LocalMetres(vertices[indices[i+1]].Position),
                                LocalMetres(vertices[indices[i+2]].Position));
        }
        Curtain=mesh;Rest.Reserve(vertices.Num());
        for(auto& v:vertices)Rest.Add(v.Position);
        UE_LOG(LogTemp,Display,TEXT("SAO_FLOW curtains cells=%d vertices=%d"),int(catalogue.sheets.size()),Rest.Num());
    }
    void Sheet(const field::Session& game){
        if(!Curtain)return;
        bool active=false;
        for(const auto& pulse:game.sim.waterMotion.active){
            const double age=game.sim.now-pulse.born;
            if(pulse.stream.z>=-.05 || age<0. || age>.96 || ain::length(game.head()-pulse.at)>67.)continue;
            if(!active){Displaced=Rest;active=true;}
            const auto heading=ain::unit(ain::play::flat(pulse.stream));
            const auto centre=FieldCM(pulse.at+pulse.stream*age);
            const double width=100.*(1.+pulse.radius*.71+age*1.61);
            const double drive=std::min(1.,pulse.lift*3.2+.04)*(1.-tide::smooth(age/.96));
            for(int i=0;i<Rest.Num();++i){
                const double d2=(Rest[i]-centre).SizeSquared()/(width*width);
                if(d2>=1.)continue;
                const double front=std::sqrt(d2)-age*.75;
                Displaced[i]+=FieldCM(heading*(drive*(1.-d2)*(1.-d2)*std::cos(7.4*front)));
            }
        }
        if(active || MovingSheet)Curtain->UpdateMeshSection(0,active?Displaced:Rest,{},{},{},{});
        MovingSheet=active;
    }
#endif
    void Start(AActor* stage,FFieldDressing& dressing){
        const int size=ain::water::Map::side;
        Texture.Reset(UTexture2D::CreateTransient(size,size*2,PF_B8G8R8A8));
        Texture->SRGB=false;Texture->NeverStream=true;
        Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;
        Texture->Filter=TF_Bilinear;Texture->UpdateResource();
        dressing.Water->SetTextureParameterValue(TEXT("FlowMap"),Texture.Get());
        if(dressing.Shallow)dressing.Shallow->SetTextureParameterValue(TEXT("FlowMap"),Texture.Get());
        auto* mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Runtime/WaterResponse/M_CreekSpray.M_CreekSpray"));
        if(mist){
            Spray=FieldMesh(stage,mist,false);
            Spray->SetTranslucentSortPriority(5);
        }else UE_LOG(LogTemp,Error,TEXT("SAO_FLOW missing spray"));
    }
    void Draw(const ain::water::Pulse& w,double time,ain::V offset,ain::V eye){
        using namespace ain;
        const double t=time-w.born;
        const auto at=w.at+offset+w.stream*(std::min(.7,t)*.53);
        if(t<=0. || t>w.life || w.spray<.01)return;
        const bool stomp=w.cause==water::Cause::Stomp;
        const bool large=w.massive();
        const double range=length(at-eye);
        if(range>(large?71.:24.) || range>15.+w.radius*36.)return;
        const double rise=std::sqrt(19.62*w.spray);
        const double duration=rise/4.905;
        if(t>duration+.24)return;
        const int seed=int(w.seed&65535)*143;
        auto random=[&](int i){return tide::hash01(seed+i);};
        const double r=w.radius;
        const int count=stomp?174:large?48:r>.23?32:16;
        const double start=random(52)*2.*pi;
        // Discontinuous curling lobes, a thinner translucent foot and a
        // bright breaking lip. Weight is vertex alpha in the spray material.
        auto lip=[&](int i,double f){
            const double a=start+2.*pi*i/count;
            const auto side=tide::bearing(a);
            // Small impacts have a short rounded crown. High frequency
            // lobes alias into triangular, ice-like facets on a small ring.
            const double crest=large?
                .59+.20*std::sin(5.*a+.23)+.13*std::sin(12.*a+2.)+.081*std::cos(26.*a)+.085*random(i%count+7):
                .68+.14*std::sin(3.*a+.23)+.083*std::sin(5.*a+2.)+.041*std::cos(7.*a)+.056*random(i%count+7);
            const double v=rise*std::clamp(crest,.22,1.);
            const double flight=t-std::min(.11,duration*.13)*(.5+.5*std::sin(7.*a));
            const double z=std::max(0.,flight*(v-4.905*flight));
            const double throwRate=(large?.58+.11*std::sin(8.*a+.4)+.075*random(i%count+309):
                .44+.063*std::sin(4.*a+.4)+.034*random(i%count+309))*w.speed;
            const double dist=r*(.72+.15*crest)+throwRate*t*(.43+.57*f)+z*.17*f*f;
            return at+side*dist+w.axis*(.14*f*t*w.speed)+V{0,0,z*f-.043*(1.-f)};
        };
        const double sheetLife=duration*(large?.84:.53);
        if(t<sheetLife){
            const double opacity=tide::smooth((sheetLife-t)*3.5/duration)*(large?1.:.69);
            auto a=lip(0,0.),b=lip(0,.63),c=lip(0,1.);
            for(int j=1;j<=count;++j){
                auto d=lip(j,0.),e=lip(j,.63),f=lip(j,1.);
                if(std::max(c.z,f.z)>at.z+.022 && random(456+j)>(large?.115:.21)){
                    Drops.quad(a,d,e,b,0x57a7c2,(large?.27:.16)*opacity);
                    Drops.quad(b,e,f,c,0xabe4ef,(large?.39:.24)*opacity);
                    if(random(776+j)>.18){
                        auto inner=c*.86+b*.14,outer=f*.86+e*.14;
                        Drops.quad(inner,outer,f,c,0xe2f9ff,.81*opacity);
                    }
                }
                a=d;b=e;c=f;
            }
        }
        const int n=stomp?510:large?(range>42?16:45):r>.25?49:12;
        for(int j=0;j<n;++j){
            const int k=j*13+601;
            const double u=t-.165*random(k+4)*std::min(1.,duration);
            if(u<=0.)continue;
            const auto direction=tide::bearing(2.*pi*random(k));
            const double speedZ=rise*(.46+.54*random(k+1));
            const double z=u*(speedZ-4.905*u);
            if(z<0)continue;
            const auto velocity=direction*(w.speed*(.27+.85*random(k+2)))+w.axis*(.19*w.speed);
            auto p=at+direction*(r*(.56+.43*random(k+3)))+velocity*u+V{0,0,z};
            auto tangent=unit(velocity+V{0,0,speedZ-u*9.81});
            const double size=std::clamp((large?.021:.045)*r,.006,.083)*(.36+.94*random(k+5));
            const double stretch=size*(1.2+2.6*random(k+6));
            const auto side=unit(cross(tangent,unit(eye-p)));
            const auto col=(j%4==0)?0x86cadf:0xe6fbff;
            Drops.quad(p-tangent*stretch,p+side*size,p+tangent*stretch,p-side*size,col,.79);
            if(large && j%3==0)Drops.quad(p-tangent*(stretch*.73),p+side*(size*1.73),
                p+tangent*(stretch*.8),p-side*(size*1.6),0xa5e5ec,.35);
        }
    }
    // Broken ashlar has a rough, slightly tapered fracture plane and a
    // lighter fresh edge. Stable per-piece variations follow a tumbling stone.
    void Stone(const tide::Frame& frame,ain::V h,int seed,tide::Ink color){
        auto jitter=[&](int i){return tide::hash01(seed+73*i);};
        ain::V lo[6],hi[6];
        for(int i=0;i<6;++i){
            const double a=i*ain::pi/3.+.14*jitter(i);
            const double x=h.x*std::cos(a),y=h.y*std::sin(a);
            const double base=.83+.28*jitter(8+i),top=.62+.42*jitter(14+i);
            lo[i]=frame.at(x*base,y*base,-h.z*(.68+.31*jitter(28+i)));
            hi[i]=frame.at(x*top+h.x*.09,y*top-h.y*.11,h.z*(.49+.52*jitter(37+i)));
        }
        const auto cap=frame.at(-h.x*.16,h.y*.09,h.z);
        const auto bottom=frame.at(h.x*.12,0.,-h.z);
        for(int i=0;i<6;++i){
            const int next=(i+1)%6;
            Pieces.skin(lo[i],lo[next],hi[next],hi[i],frame.o,tide::shade(color,.79+.24*jitter(49+i)));
            Pieces.tri(hi[i],hi[next],cap,tide::shade(color,1.+.16*jitter(56+i)));
            Pieces.tri(lo[next],lo[i],bottom,tide::shade(color,.76));
        }
    }
    void Fractures(FFieldRuntime& L,AActor* stage,UMaterialInterface* material){
        const auto& sim=L.Game.sim;
        const auto& pieces=sim.breakage.pieces;
        if(pieces.empty() && sim.breakage.logs.empty() && !sim.breakage.spans){
            if(Fragments && Fragments->GetNumSections())Fragments->ClearAllMeshSections();
            Quiet=false;LastDebris=-1.;
            return;
        }
        if(!Fragments)Fragments=FieldMesh(stage,material,true);
        const auto eye=L.Game.head();
        const bool quiet=pieces.empty() && std::all_of(sim.breakage.logs.begin(),sim.breakage.logs.end(),
            [](const auto& tree){return tree.landed || tree.cut;});
        if(LastBroken.lock()==sim.breakage.loss && ain::length(LastDebrisEye-eye)<3. &&
           (LastDebris==sim.now || (Quiet && quiet && sim.now>LastDebris)))return;
        Quiet=quiet;LastBroken=sim.breakage.loss;
        LastDebris=sim.now;LastDebrisEye=eye;
        Pieces.faces.clear();
        if(sim.breakage.spans){
            for(int i=1;i<32;i++){
                const bool near=(sim.breakage.spans>>(i-1))&1u,far=(sim.breakage.spans>>i)&1u;
                if(near==far)continue;
                const double y=ain::land::bridgeCenterY-20.2+i*(40.4/32.);
                const auto edge=ain::V{ain::land::bridgeCenterX,y,ain::land::bridgeDeckZ(y)}-field::origin;
                if(ain::length(edge-L.Game.head())>122.)continue;
                for(int j=0;j<18;j++){
                    const auto p=edge+field::X*((j-8.5)*.68)+field::Y*(near?.13:-.13)-field::Z*(.32+.06*tide::hash01(i*53+j));
                    const double width=.32+.19*tide::hash01(i*109+j);
                    const auto edgeFrame=tide::Frame{p}.rolled(.22*std::sin(j*5.3));
                    Pieces.box(edgeFrame,{.69,width,.58},tide::shade(0x6a6156,.78+.20*tide::hash01(i*129+j)));
                    const auto face=edgeFrame.moved(0.,(near?-1.:1.)*(.08+.16*tide::hash01(i+j)),0.);
                    Stone(face,{.49,.33,.30},i*71+j,tide::shade(0x968572,.81+.27*tide::hash01(i*129+j)));
                }
            }
        }
        for(const auto& tree:sim.breakage.logs)if(!tree.cut && ain::length(tree.root-L.Game.head())<84.){
            const auto low=tree.root-field::Z*(tree.radius+.04);
            Pieces.tube(low,tree.root+field::Z*.21,tree.radius*1.14,tree.radius,0x4e412d,11);
            Pieces.tube(tree.root+field::Z*.21,tree.root+field::Z*.25,tree.radius*.83,tree.radius*.85,0xd5ad73,11);
            if(!tree.landed)continue;
            const auto axis=ain::unit(tree.tip-tree.root);
            Pieces.tube(tree.root,tree.tip,tree.radius,tree.radius*.48,0x66503c,10);
            Pieces.tube(tree.root-axis*.031,tree.root,tree.radius*.89,tree.radius*.90,0xc59b61,9);
            Pieces.tube(tree.tip,tree.tip+axis*.027,tree.radius*.41,tree.radius*.39,0xd2a269,9);
        }
        for(auto& f:pieces){
            if(ain::length(f.p-L.Game.head())>84.)continue;
            using K=ain::breakage::Kind;
            const auto frame=tide::Frame{f.p}.yawed(f.rotation.x).rolled(f.rotation.y).tilted(f.rotation.z);
            const auto base=f.kind==K::Tree || f.kind==K::Wood?0x906045u:f.kind==K::Metal?0xb28b52u:
                f.kind==K::Grass || f.kind==K::Shrub?0x73994bu:f.kind==K::Glass?0x98d8dcu:0x9b9890u;
            const int seed=int(f.owner%60000)+int(f.half.x*2761.);
            const auto tint=tide::shade(f.kind==K::Bridge?0x968572:base,
                (.73+.37*tide::hash01(seed))*(f.wet?.68:1.));
            if(f.kind==K::Stone || f.kind==K::LooseRock || f.kind==K::Bridge)
                Stone(frame,f.half,seed,tint);
            else if(f.kind==K::Wood || f.kind==K::Tree)
                Pieces.tube(frame.o-frame.y*f.half.y,frame.o+frame.y*f.half.y,
                    f.half.x,f.half.z*.77,tint,5);
            else Pieces.box(frame,f.half*2.,tint);
        }
        if(!Pieces.faces.empty())SubmitSignals(Fragments,Pieces);
        else if(Fragments->GetNumSections())Fragments->ClearAllMeshSections();
    }
    void Sync(FFieldRuntime& L,AActor* stage){
        if(!L.Dressing || !L.Dressing->Water || !L.Dressing->ReactiveWater)return;
        auto& s=L.Game;
        const auto* state=L.Creek->Visible && L.Creek->Model?&L.Creek->Model->s:nullptr;
        const auto& fieldWaves=s.sim.waterMotion;
        const auto* waves=state?&state->swell:nullptr;
        const auto tideTime=state?state->time():-1.;
        const auto eye=s.head();
        const auto count=waves?waves->sequence:0;
        if(LastTime==s.sim.now && LastTide==tideTime && fieldWaves.sequence==Seen &&
           count==SeenTide && ain::length(eye-LastEye)<.10)return;
        LastTime=s.sim.now;LastTide=tideTime;Seen=fieldWaves.sequence;SeenTide=count;LastEye=eye;
#if !AINCRAD_VISIONOS
        Sheet(s);
#endif
        const bool wet=Map.build(eye,fieldWaves,s.sim.now,waves,tideTime,tide::creekOffset);
        if(!wet){
            if(Active){
                L.Dressing->WaterVector(TEXT("FlowWindow"),FLinearColor(0,0,0,0));
                if(Spray)Spray->ClearAllMeshSections();
                Active=false;
            }
            return;
        }
        if(!Texture)Start(stage,*L.Dressing);
        Active=true;
        constexpr int side=ain::water::Map::side;
        static_assert(sizeof(ain::water::Texel)==4);
        const auto bytes=side*side*8;
        auto* data=static_cast<uint8*>(FMemory::Malloc(bytes));
        FMemory::Memcpy(data,Map.pixels.data(),bytes);
        Texture->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,side,side*2),side*4,4,data,
            [](uint8* stream,const FUpdateTextureRegion2D* region){FMemory::Free(stream);delete region;});
        L.Dressing->WaterVector(TEXT("FlowWindow"),FLinearColor(Map.centre.x,Map.centre.y,
            1./ain::water::Map::diameter,1./ain::water::Map::detail));
        if(Spray){
            Drops.faces.clear();
            if(waves)for(auto& w:waves->active)Draw(w,tideTime,tide::creekOffset,eye);
            for(auto& w:fieldWaves.active)Draw(w,s.sim.now,{},eye);
            if(!Drops.faces.empty())SubmitSignals(Spray,Drops);
            else if(Spray->GetNumSections())Spray->ClearAllMeshSections();
        }
    }
};
