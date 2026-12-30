#include "People/TownLife.h"
#include "Play/SpellWind.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
#include <map>
using namespace ain;
using namespace ain::people;

template<class ModelType>bool openModel(const char* key,ModelType& thing){
    std::ifstream f(std::string("Art/People/")+key+".bin",std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    return f&&thing.load(bytes.data(),bytes.size());
}
// Compare both complete actors at the same instant. Include clothing,
// hair and hand props, not just the static height recorded by Scale GM.
static void checkMovingLevels(const Cast& cast,const town::ResidentHeads& heads){
    auto controls=portrait::Controls::field();
    double peak=0.;
    unsigned count=0;
    for(int i=0;i<8;++i){
        const auto id=town::Local(i);
        Person actors[2];
        double error=0.;
        for(int tick=0;tick<240;++tick){
            const double at=(tick+.04)/24.;
            const Motion motion=tick<72?Motion::Idle:tick<144?Motion::Talk:tick<192?Motion::Walk:Motion::Carry;
            const double phase=std::fmod(at/cast.clips.duration(motion),1.);
            auto b=cast.clips.sample(motion,phase,{},0.,town::height(id),false);
            town::stature(b,id,0.,at);
            double limits[2][6];
            for(int level:{0,1}){
                auto& actor=actors[level];
                actor.hairFrame.wind={.7*std::sin(2.4*at),-.42,.03};
                town::Life(cast,actor,heads.models[i],id,b,at,!level).play(motion,b.eyes+Y*1.8,&controls.actors[i]);
                for(int j:{0,1}){
                    auto bone=[](V x,V y,V a,V b){return std::abs(length(x-y)-length(a-b));};
                    const auto& p=actor.pose;
                    assert(bone(p.knee[j],p.thigh[j],b.knee[j],b.thigh[j])<1.e-6);
                    assert(bone(p.ankle[j],p.knee[j],b.ankle[j],b.knee[j])<1.e-6);
                }
                auto& e=limits[level];for(auto& v:e)v=-1.e6;
                const auto& mesh=actor.parts[Fabric];
                assert(mesh.indices.size()/3<96000);
                for(auto index:mesh.indices){
                    const auto p=mesh.vertices.at(index).position;
                    const double v[]={p.x,-p.x,p.y,-p.y,p.z,-p.z};
                    for(int k=0;k<6;++k)e[k]=std::max(e[k],v[k]);
                }
                if(tick<144)assert(std::abs(e[5])<.001);
            }
            for(int k=0;k<6;++k)error=std::max(error,std::abs(limits[0][k]-limits[1][k]));
            ++count;
        }
        std::cout<<"Resident "<<i<<" peak LOD extent mm "<<error*1000.<<std::endl;
        assert(error<=.005);
        peak=std::max(peak,error);
    }
    std::cout<<"PASS "<<count<<" paired LOD poses, maximum extent change "<<peak*1000.<<" mm\n";
}
// Each sleeve cap is sewn into the actual front and back panel indices.
// Check both triangle windings and the finished line, including a cut
// outside the supplied cards. Seam allowance never changes the body size.
struct FittingChecks {
    int seams=0,poses=0,variants=0;
    void sample(const Mesh& garment,const town::Costume& coat){
        struct Use {int count=0,direction=0;};
        std::map<std::pair<uint32_t,uint32_t>,Use> edges;
        const auto& points=garment.vertices;
        const auto& indices=garment.indices;
        const auto& cut=coat.cut;
        const auto& paper=*cut.workwear;
        for(int side:{0,1}){
            const auto& loop=cut.opening[side];
            assert(loop.n>0 && loop.n<=int(loop.stitches.size()));
            assert(loop.slot(0)==(side?loop.n/2:0));
            double arc=0.,added=0.;
            for(int j=0;j<loop.n;++j){
                const auto a=loop.stitches[j],b=loop.stitches[(j+1)%loop.n];
                assert(a!=b&&a<points.size()&&b<points.size());
                const double length0=length(points[a].position-points[b].position);
                assert(length0>.0001&&length0<.092);
                arc+=length0;added+=loop.intake[j];
                assert(loop.intake[j]>=0.);
                assert(edges.emplace(std::minmax(a,b),Use{}).second);
            }
            assert(std::abs(arc-loop.length)<1.e-7);
            assert(std::abs(added-.001*paper.capEase)<1.e-7);
            assert(std::abs(arc+added-loop.flatLength)<1.e-7);
            assert(loop.intake[0]==0.&&loop.intake[loop.n/2]==0.);
        }
        for(size_t k=0;k<indices.size();k+=3)for(unsigned j=0;j<3;++j){
            const auto a=indices[k+j],b=indices[k+(j+1)%3],c=indices[k+(j+2)%3];
            auto match=edges.find(std::minmax(a,b));
            if(match==edges.end())continue;
            const auto ab=points[b].position-points[a].position;
            const auto ac=points[c].position-points[a].position;
            assert(length(cross(ab,ac))>1.e-9);
            ++match->second.count;
            match->second.direction+=a<b?1:-1;
        }
        for(const auto& link:edges){
            assert(link.second.count==2&&link.second.direction==0);++seams;
        }
        ++poses;
    }
    void run(const Cast& cast,const town::ResidentHeads& heads){
        for(int i=0;i<8;++i){
            const auto id=town::Local(i);
            const auto& head=heads.models[i];
            for(int varied:{0,1}){
                Person wearer;
                wear::CourierMantle mantle;
                auto paper=*afedit::workwear[i];
                if(varied){
                    const double old=paper.radialEase();
                    paper.allowance+=2.75;
                    assert(old==paper.radialEase());
                    paper.design+=17.;paper.armscye+=9.;paper.capEase+=4.;
                    assert(paper.valid()&&paper.radialEase()>old);++variants;
                }
                for(int k=0;k<(varied?8:42);++k){
                    const double stamp=k*.147;
                    Motion move=k<24?Motion::Idle:k<28?Motion::Talk:k<34?Motion::Walk:Motion::Carry;
                    auto b=cast.clips.sample(move,std::fmod(stamp/cast.clips.duration(move),1.),{},0.,
                                              town::height(id),false);
                    town::stature(b,id,0.,stamp);
                    if(varied){
                        for(int j:{0,1}){
                            const auto shift=b.chest.x*(j?.006:-.006);
                            b.shoulder[j]=b.shoulder[j]+shift;b.elbow[j]=b.elbow[j]+shift;b.wrist[j]=b.wrist[j]+shift;
                        }
                    }
                    for(bool fine:{true,false}){
                        town::Life action(cast,wearer,head,id,b,stamp,fine);
                        action.act(move);
                        Mesh garment;
                        town::Costume coat(garment,action.b,id,stamp,fine);
                        coat.cut.workwear=&paper;
                        coat.make(&mantle,{.3,-.2,.0},.1,&head);
                        sample(garment,coat);
                    }
                }
            }
        }
        std::cout<<"PASS "<<poses<<" outfits and "<<seams<<" two-sided seams with "
                 <<variants<<" uncalibrated cuts\n";
    }
};

// Remove each solved displacement in turn on a duplicate fitting. A solver
// counter alone cannot prove that a visible vertex ever read its result.
static void checkPanels(const Cast& cast,const town::ResidentHeads& heads){
    using wear::Piece;
    size_t panels=0,used=0;
    for(int i=0;i<8;++i){
        const auto id=town::Local(i);const auto& head=heads.models[i];
        Person actor;
        auto b=cast.clips.sample(Motion::Idle,.24,{},0.,town::height(id),false);
        town::stature(b,id,0.,.27);
        town::Life work(cast,actor,head,id,b,.27,true);
        work.act(Motion::Idle);
        auto outfit=[&](wear::Panels& fit,wear::CourierMantle& cape,double now,V wind){
            Mesh garment;
            town::Costume c(garment,work.b,id,now,true);
            c.cut.motion=&fit;
            c.cut.planted=true;
            if(id==town::Local::Bard)c.cut.soundboard=&work.lute;
            fit.begin(i,now,wind,.36);
            c.make(&cape,wind,.36,&head);
            return garment;
        };
        const V wind{2.1,-3.8,.31};
        auto& state=actor.wardrobe.panels;
        for(int k=0;k<24;++k)outfit(state,actor.mantle,k/30.,wind);
        auto actual=outfit(state,actor.mantle,.8,wind);
        auto same=outfit(state,actor.mantle,.8,wind);
        assert(same.vertices.size()==actual.vertices.size());
        auto diff=[&](const Mesh& other){
            assert(other.indices==actual.indices&&other.vertices.size()==actual.vertices.size());
            double peak=0;
            for(auto index:actual.indices){
                const double d=length(other.vertices[index].position-actual.vertices[index].position);
                assert(std::isfinite(d));peak=std::max(peak,d);
            }
            return peak;
        };
        assert(diff(same)<1.e-9);
        auto required=[&](Piece key){
            switch(key){
            case Piece::Bodice:case Piece::LeftLeg:case Piece::RightLeg:
            case Piece::LeftArm:case Piece::RightArm:case Piece::Skirt:return true;
            case Piece::LeftDrop:case Piece::RightDrop:return id==town::Local::Herbalist;
            case Piece::Cape:return id==town::Local::Warden||id==town::Local::Scout;
            case Piece::Back:return id==town::Local::Warden;
            case Piece::Sash:return id==town::Local::Herbalist||id==town::Local::Bard;
            case Piece::Apron:return id==town::Local::Smith||id==town::Local::Potter;
            case Piece::LeftTie:case Piece::RightTie:return id==town::Local::Potter||id==town::Local::Bard;
            default:return false;
            }
        };
        for(size_t k=0;k<state.cuts.size();++k){
            const auto& sheet=state.cuts[k];
            assert(!sheet.field.empty()==required(Piece(k)));
            if(sheet.field.empty())continue;
            assert(sheet.steps==49);
            assert(sheet.neural.accepted>0&&sheet.neural.energySaved>0.);
            for(size_t a=0;a<sheet.field.size();++a){
                const auto& q=sheet.field[a];
                if(!sheet.pattern.vertices[a].mobile)assert(length(q.displacement)<1.e-9);
                assert(length(q.displacement)<=sheet.fit.play+1.e-9);
            }
            auto muted=state;
            for(auto& point:muted.cuts[k].field)point.displacement={};
            auto cape=actor.mantle;
            const double travel=diff(outfit(muted,cape,.8,wind));
            std::cout<<"Panel "<<i<<"/"<<k<<" accepted "<<sheet.neural.accepted<<"/"<<sheet.neural.trials
                     <<" visible mm "<<travel*1000.<<std::endl;
            assert(travel>.00001);
            ++panels;used+=sheet.neural.accepted;
        }
        // A time reversal or disappearance is a new fitting. Keep no
        // velocity from the pose on the other side of the discontinuity.
        auto stopped=state;
        auto cape=actor.mantle;
        auto reset=outfit(stopped,cape,.1,{});
        wear::Panels empty;wear::CourierMantle clean;
        actual=outfit(empty,clean,.1,{});
        assert(diff(reset)<1.e-9);
        auto resumed=outfit(state,actor.mantle,2.,{});
        assert(diff(resumed)<1.e-9);
        assert(state.cuts[size_t(Piece::Bodice)].steps==1);
    }
    std::cout<<"PASS "<<panels<<" moving cuts, "<<used<<" accepted NeDO steps, stationary eyes and rewind\n";
}

// Stream the indexed game meshes directly to the independent triangle test.
// One actor per LOD, with history retained across samples of the work cycle.
static void contactMeshes(const Cast& cast,const town::ResidentHeads& heads,int samples,bool gale){
    assert(samples>=2&&samples<=600);
    for(unsigned i=0;i<8;++i)for(unsigned detailed:{1u,0u}){
        const auto id=town::Local(i);
        Person actor;WindLoad load;
        for(int k=0;k<samples;++k){
            actor.clear();
            const double at=.13+9.13*k/(samples-1);
            const auto move=k<samples/2?Motion::Idle:Motion::Talk;
            auto b=cast.clips.sample(move,std::fmod(at/cast.clips.duration(move),1.),{},0.,town::height(id),false);
            town::stature(b,id,0.,at);
            actor.hairFrame.wind={3.1*std::sin(at*2.4),-1.72,.16};
            actor.hairFrame.rain=.44*smooth((at-2.1)/2.6);
            town::Life work(cast,actor,heads.models[i],id,b,at,detailed);
            if(gale){
                // Bring the same moving cyclone around the work station.
                // All four quadrants matter for the idle hand and loose cuffs.
                const double phase=k/double(samples-1);
                const double radius=1.75+7.75*(1.-std::min(smooth(phase/.15),smooth((1.-phase)/.15)));
                const V eye=heading(phase*2.*pi)*radius;
                const V wind=airflow::funnel(Z*1.22,eye,at,0.);
                airflow::respond(load,wind,9.13/(samples-1));
                actor.hairFrame.wind=load.air;work.weather=&load;
            }
            work.act(move);
            auto& m=actor.parts[Fabric];
            auto write=[](const void* data,size_t bytes){
                std::cout.write(static_cast<const char*>(data),std::streamsize(bytes));
            };
            const uint32_t label[]={i,detailed,uint32_t(k),
                unsigned(work.touch[0].type!=town::PropContact::Free),
                unsigned(work.touch[1].type!=town::PropContact::Free)};
            write(label,sizeof(label));
            auto part=[&]{
                const uint32_t count[]={uint32_t(m.vertices.size()),uint32_t(m.indices.size())};
                write(count,sizeof(count));
                for(const auto& vertex:m.vertices){
                    const V p=vertex.position*1000.;
                    const float mm[]={float(p.x),float(p.y),float(p.z)};
                    write(mm,sizeof(mm));
                }
                write(m.indices.data(),m.indices.size()*sizeof(uint32_t));
                m.clear();
            };
            work.dress();part();
            work.handMesh(0);part();work.handMesh(1);part();
            work.props(move);part();
            for(const auto& hand:actor.fingers)for(int joint:{0,9}){
                const V p=hand.joints[joint];
                const double mm[]={1000.*p.x,1000.*p.y,1000.*p.z};
                write(mm,sizeof(mm));
            }
            assert(std::cout.good());
        }
    }
}

// Material names survive to referenced vertices in the single resident
// section. A change of weather cannot recolour the skin or change the cut.
static void checkFinishes(const Cast& cast,const town::ResidentHeads& heads){
    using F=ClothFinish;
    std::array<size_t,unsigned(F::Glaze)+1> total{};
    static_assert(sizeof(Vertex)==80);
    auto controls=portrait::Controls::field();
    for(int i=0;i<8;++i){
        const auto id=town::Local(i);
        const auto& head=heads.models[i];
        for(bool fine:{false,true}){
            Person person;person.hairFrame.rain=.6;
            const auto field=[&]{
                town::perform(cast,person,head,id,{},0.,.81,.81,Motion::Idle,{0.,1.88,1.56},fine,&controls.actors[i]);
            };
            field();
            auto& mesh=person.parts[Fabric];
            auto counts=decltype(total){};
            for(auto index:mesh.indices){
                const auto& v=mesh.vertices[index];
                auto k=unsigned(v.finish);
                assert(k<counts.size());
                if(v.surface!=SurfaceGroup::Cloth)assert(v.finish==F::None);
                if(v.finish==F::None)assert(!v.damp);
                if(v.finish==F::Plain||v.finish==F::Twill||v.finish==F::Satin||
                    v.finish==F::Wool||v.finish==F::Brocade)assert(v.damp==153);
                ++counts[k];++total[k];
            }
            assert(counts[unsigned(F::Twill)]&&counts[unsigned(F::Leather)]&&counts[unsigned(F::Metal)]);
            if(i==1||i==3||i==6)assert(counts[unsigned(F::Wool)]);
            if(i==2||i==7)assert(counts[unsigned(F::Satin)]);
            if(i==7)assert(counts[unsigned(F::Brocade)]&&counts[unsigned(F::Timber)]);
            const auto painted=mesh.vertices;
            controls.actors[i].value[portrait::Pigment]=0;
            field();
            assert(painted.size()==mesh.vertices.size());
            for(auto k:mesh.indices){
                const auto& v=mesh.vertices[k];
                assert(v.finish==F::None&&!v.damp);
                assert(length(v.position-painted[k].position)<1.e-8);
            }
            controls.actors[i].value[portrait::Pigment]=100;
        }
    }
    for(auto amount:total)assert(amount>0);
    std::cout<<"PASS "<<total.size()-1<<" surface finishes, rain and clay on both levels of eight residents\n";
}

int main(int argc,char** argv){
    Cast cast;
    assert(cast.load([](const char* name,auto& asset){return openModel(name,asset);}));
    town::ResidentHeads heads;assert(openModel("ResidentHeads",heads));
    if(argc==3&&(std::string(argv[1])=="--contacts"||std::string(argv[1])=="--wind-contacts")){
        contactMeshes(cast,heads,std::stoi(argv[2]),std::string(argv[1])=="--wind-contacts");return 0;
    }
    if(argc==2&&std::string(argv[1])=="--finishes")checkFinishes(cast,heads);
    if(argc==2&&std::string(argv[1])=="--panels")checkPanels(cast,heads);
    if(argc==2&&std::string(argv[1])=="--fittings")FittingChecks{}.run(cast,heads);
    if(argc==2&&std::string(argv[1])=="--levels")checkMovingLevels(cast,heads);
    World world;build(world);
    Session session;session.mode=Entry::Field;
    std::set<int> seen;
    int samples=0;
    for(int slot=0;slot<8;++slot){
        const auto actor=town::castOrder[slot];const auto& head=heads.models[int(actor)];
        assert(seen.insert(int(actor)).second);const V foot=town::mark(session,slot);
        if(slot==7){
            for(int j=0;j<8;++j){
                V v=foot+heading(j*pi*.25)*.41;
                assert(session.permitted(v) && !session.sim.water(v) && canStand(world,session.player,origin+v));
            }
        }
        Person current;size_t high=0,low=~size_t(0);
        const double yaw=slot==0?1.15:slot==7?-2.433:(slot%2?-.5:.5)*pi;
        const auto actorForward=heading(yaw);
        V anvil{};double error=0.;
        for(int k=0;k<32;++k){
            const double time=k*.177;
            Motion m=slot==0&&k>=24?(k<28?Motion::Walk:Motion::Carry):Motion::Idle;
            auto pose=cast.clips.sample(m,std::fmod(time/cast.clips.duration(m),1.),foot,yaw,town::height(actor),false);
            town::stature(pose,actor,yaw,time);
            town::Life life(cast,current,head,actor,pose,time,k%2==0,foot,yaw);
            life.play(m,pose.eyes+actorForward*1.8);
            auto& b=current.pose;
            assert(valid(b.skull)&&valid(b.pelvis)&&valid(b.chest));
            for(int j:{0,1}){
                double u=length(pose.shoulder[j]-pose.elbow[j]),v=length(pose.elbow[j]-pose.wrist[j]);
                error=std::max({error,std::abs(length(b.shoulder[j]-b.elbow[j])-u),std::abs(length(b.elbow[j]-b.wrist[j])-v)});
                assert(length(current.fingers[j].joints[0]-b.wrist[j])<.0002);
            }
            if(actor==town::Local::Smith){
                if(k==0)anvil=life.stock;
                assert(length(anvil-life.stock)<1.e-8);
                double gap=life.headOfHammer.z-life.stock.z-(life.dieHeight+.079)*life.s;
                assert(gap>=-.0001&&gap<=.294);
            }
            if(actor==town::Local::Warden&&m==Motion::Idle){
                const auto& cap=life.touch[1];
                const auto& shaft=life.touch[0];
                assert(cap.type==town::PropContact::Pommel&&shaft.type==town::PropContact::Bar);
                // At equal distance the narrow side sits farther from the
                // wrap. Check both the finger posture and the contact hull.
                assert(shaft.plane(shaft.frame.at({0.,.020,0.})).gap>
                       shaft.plane(shaft.frame.at({.020,0.,0.})).gap+.001);
                const auto& lower=current.fingers[0].joints;
                for(int root:{5,9,13,17}){
                    const auto a=shaft.frame.local(lower[root]),z=shaft.frame.local(lower[root+3]);
                    assert(a.x<-.018&&z.x>.010);
                }
                const auto& top=current.fingers[1].joints;
                for(int root:{5,9}){
                    const auto a=cap.frame.local(top[root]),z=cap.frame.local(top[root+3]);
                    assert(a.y-z.y>.024&&z.y<cap.radius-.019);
                    assert(cap.plane(top[root+3]).gap>.003);
                }
            }
            if(actor==town::Local::Courier&&m==Motion::Idle){
                const auto& finger=current.fingers[1].joints;
                const auto forearm=unit(b.wrist[1]-b.elbow[1]);
                assert(dot(forearm,unit(finger[9]-finger[0]))>std::cos(.30));
                const V pair=(finger[4]+finger[8])*.5;
                const V target=life.paper.at({-.046*life.s,0.,.049*life.s});
                assert(length(target-pair)<.003);
            }
            if(actor==town::Local::Scout && m==Motion::Idle){
                assert(length(life.eyepiece-(life.telescope-life.aim.z*(.111*life.s)))<.0001);
                const V q=b.skull.local(life.eyepiece-b.eyes);
                if(life.observation>.999){
                    assert(length(q-V{head.eye*.001,.016,head.optic*.001})<.0001);
                    assert(dot(life.aim.z,b.skull.y)>.9999);
                }
                // The glass may cross lip height only after moving clear.
                if(q.z<-.023&&q.z>-.097)assert(q.y>.081);
            }
            const auto& mesh=current.parts[Fabric];size_t count=mesh.indices.size()/3;
            low=std::min(low,count);high=std::max(high,count);
            assert(count>10000 && count<96000 && mesh.indices.size()%3==0);
            for(auto i:mesh.indices)assert(i<mesh.vertices.size());
            std::array<size_t,6> surfaces{};
            for(const auto& v:mesh.vertices){
                assert(length(v.position-foot)<3.1&&std::isfinite(length(v.normal)));
                assert(std::isfinite(v.u+v.v) && unsigned(v.surface)<surfaces.size());
                ++surfaces[unsigned(v.surface)];
                if(v.surface==SurfaceGroup::Hair){
                    assert(std::abs(v.u)<=1.0001 && std::abs(v.v)<=1.0001);
                    // A smaller inner envelope detects deep passes through
                    // the shoulders independently of the garment projector.
                    const auto a=b.chest.local(v.position-b.neck);
                    if(a.z<.038 && a.z>-.28){
                        V q{a.x/.185,(a.y-.004)/.110,(a.z+.106)/.138};
                        assert(dot(q,q)>=.81);
                    }
                }
            }
            for(auto group:{SurfaceGroup::Skin,SurfaceGroup::Globe,SurfaceGroup::BrowLash,SurfaceGroup::Hair})
                assert(surfaces[unsigned(group)]>0);
            ++samples;
        }
        assert(error<.0001);
        std::cout<<"PASS resident "<<int(actor)<<" triangles "<<low<<".."<<high<<" bone length drift "<<error*1000<<" mm\n";
    }
    assert(seen.size()==8);
    std::cout<<"PASS "<<samples<<" near/distant samples, eight residents, calibrated eye and bench, dry courier mark, inspect and carry poses\n";
}
