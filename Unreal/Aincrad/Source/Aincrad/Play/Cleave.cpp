#include "PlaneCut.h"
#include "Draw.h"

namespace ain::play {
namespace {
using Kind=breakage::Kind;
using Section=breakage::Section;
bool timber(Kind k){return k==Kind::Wood || k==Kind::Tree;}
// Instanced trees and loose stones do not own a stream of individual
// triangles. Use the local trunk/rock dimensions from their physical proxy.
slice::Mesh proxy(const breakage::Piece& p){
    Model model;
    const auto h=p.half(),c=p.centre();
    if(p.kind==Kind::Tree){
        const auto r=std::clamp(h.x*.72,.105,.69);
        model.line(c-Z*h.z,c+Z*(h.z*.85),r,r*.46,0.,12);
    }else if(p.kind==Kind::LooseRock)model.ball(c,h,0.,12,8);
    else model.box({c,{}},h,0.);
    return std::move(model.w.parts.back().tris);
}
// A streamed column can have separate meshes for its shaft, capital and
// collars. Carry only coaxial members that are touching and wholly above
// the stroke. A nearby pillar or a lintel crossing the shaft stays separate.
std::vector<breakage::Id> columnTop(const breakage::Catalog& catalogue,const breakage::State& state,
                                   const breakage::Piece& shaft,const slice::Fan& stroke,slice::Mesh& mesh){
    const auto h=shaft.half(),c=shaft.centre();
    if(stroke.n.z<.4 || h.z<.72 || h.z<1.2*std::max(h.x,h.y) ||
       (shaft.kind!=Kind::Stone && shaft.kind!=Kind::Wood))return {};
    std::vector<breakage::Id> found;
    catalogue.visit(shaft.low(),shaft.high()+Z*9.,[&](auto id,const auto& other){
        if(id>=catalogue.plantBase || state.broken(id) || other.kind!=shaft.kind)return;
        const auto half=other.half();
        if(length(flat(other.centre()-c))>.04 || half.x>h.x*1.4 || half.y>h.y*1.4 ||
           other.high().z>shaft.high().z+9. || other.high().z<shaft.high().z-.35)return;
        const auto n=stroke.n;
        const double span=std::abs(n.x)*half.x+std::abs(n.y)*half.y+std::abs(n.z)*half.z;
        if(dot(other.centre()-stroke.plane,n)>span+.002)found.push_back(id);
    });
    std::sort(found.begin(),found.end(),[&](auto a,auto b){
        const auto za=catalogue.find(a)->lo[2],zb=catalogue.find(b)->lo[2];
        return za==zb?a<b:za<zb;
    });
    double top=shaft.high().z;
    size_t added=0;
    for(const auto id:found){
        const auto& part=*catalogue.find(id);
        if(part.low().z>top+.045)break;
        const auto it=catalogue.surfaces.find(id);
        if(it==catalogue.surfaces.end() || it->second.empty() || mesh.size()+it->second.size()>Section::faceLimit)continue;
        for(const auto& f:it->second)mesh.push_back({f.a,f.b,f.c,f.tone});
        found[added++]=id;top=std::max(top,part.high().z);
    }
    found.resize(added);
    return found;
}
}
int Session::splitWorld(V start,V r0,V r1,V& contact,double inclination){
    auto& damage=sim.breakage;
    auto& pieces=damage.sections;
    const slice::Fan sweep(start,r0,r1);
    const auto anchor=contact;
    const auto fan=sweep.through(anchor,inclination);
    int made=0;
    double best=1.e6;
    bool wood=false;
    size_t total=0;
    for(const auto& f:pieces)total+=f.faces->size();
    if(pieces.size()+2>Section::limit || total>Section::faceBudget-2*Section::faceLimit){
        // Keep recent cuts in play. Resting rubble outside the interaction
        // range can retire, without restoring the broken parent on the page.
        pieces.erase(std::remove_if(pieces.begin(),pieces.end(),[&](const Section& part){
            if(!part.resting || length(part.p-start)<36.+part.radius)return false;
            total-=part.faces->size();return true;
        }),pieces.end());
    }
    auto bisect=[&](const slice::Mesh& faces,Section body,int old=-1){
        if(pieces.size()+(old<0?2:1)>Section::limit)return false;
        slice::Mesh halves[2];
        V point;
        if(!slice::bisect(faces,fan,halves,point) || length(point-anchor)>11.)return false;
        const size_t next=total+halves[0].size()+halves[1].size()-(old>=0?faces.size():0);
        if(next>Section::faceBudget)return false;
        total=next;
        auto a=slice::shard(halves[0],body,fan,-1.,sim.now);
        auto b=slice::shard(halves[1],body,fan, 1.,sim.now);
        if(old<0 && ((inclination>0. && fan.n.z>.4) || (body.kind==Kind::Tree && std::abs(fan.n.z)>.25))){
            auto& lower=a.p.z<b.p.z?a:b;
            auto& upper=a.p.z<b.p.z?b:a;
            lower.resting=true;lower.v=lower.spin={};
            upper.v=unit(r1-r0)*3.2+fan.n*1.84+fan.forward*.9;
            upper.spin={.8,-1.2,.43};
        }
        if(old>=0)pieces[old]=std::move(a);
        else pieces.push_back(std::move(a));
        pieces.push_back(std::move(b));
        const double score=length(point-anchor);
        if(score<best){contact=point;best=score;wood=timber(body.kind);}
        ++made;
        return true;
    };
    // Snapshot the range. Fresh sections cannot intersect their own stroke.
    const int initial=int(pieces.size());
    for(int i=0;i<initial;i++){
        const auto& part=pieces[i];
        if(length(part.p-anchor)>11.+part.radius || std::abs(dot(part.p-fan.plane,fan.n))>part.radius)continue;
        const auto pose=slice::pose(part);
        slice::Mesh mesh;
        for(const auto& f:*part.faces)mesh.push_back({pose.at(f.a),pose.at(f.b),pose.at(f.c),f.tone});
        if(bisect(mesh,part,i) && damage.loss)
            damage.loss=std::make_shared<breakage::Damage>(*damage.loss);
    }
    const double depthRange=inclination>0.?std::clamp(length(anchor-start)*.46,2.5,8.):11.;
    auto cut=[&](uint32_t id,const breakage::Piece& part){
        if(damage.broken(id) || part.kind==Kind::Grass || part.kind==Kind::Shrub ||
           part.kind==Kind::Bridge || length(part.closest(anchor)-anchor)>depthRange)return;
        const auto h=part.half();
        const double span=std::abs(fan.n.x)*h.x+std::abs(fan.n.y)*h.y+std::abs(fan.n.z)*h.z;
        if(span<.018 || std::abs(dot(part.centre()-fan.plane,fan.n))>span-.016)return;
        const auto centre=part.centre();
        if(destruct::isProtectedLocalAnchor(centre))return;
        Section body;body.owner=id;body.kind=part.kind;body.p=centre;
        body.creek=std::abs(centre.x-310.)<170. && std::abs(centre.y-1507.)<170.;
        slice::Mesh mesh;
        std::vector<breakage::Id> carried;
        if(catalogue && id<catalogue->plantBase){
            auto it=catalogue->surfaces.find(id);
            if(it==catalogue->surfaces.end() || it->second.size()>Section::faceLimit)return;
            mesh.reserve(it->second.size());
            for(const auto& f:it->second)mesh.push_back({f.a,f.b,f.c,f.tone});
            if(inclination>0.)carried=columnTop(*catalogue,damage,part,fan,mesh);
        }else mesh=proxy(part);
        if(!bisect(mesh,body))return;
        carried.push_back(id);
        for(auto owner:carried){
            damage.damage(owner,1.,body.creek);
            auto& h0=damage.loss->at(owner);
            h0.at=sim.now;h0.azimuth=float(std::atan2(sweep.forward.x,sweep.forward.y));
        }
    };
    if(catalogue){
        const V reach{11,11,11};
        catalogue->visit(anchor-reach,anchor+reach,cut);
    }
    // Standalone props are not part of the baked catalogue.
    auto prop=[&](uint32_t id,V p,V h){
        cut(id,breakage::box(p-h,p+h,Kind::Wood));
    };
    prop(breakage::trayId,tray-Z*.07,{.32,.253,.08});
    prop(breakage::stumpId,firewood-Z*.2,{.36,.36,.2});
    if(damage.broken(breakage::trayId) && !kept.fruit.stowed && kept.fruit.hand<0)kept.fruit.settled=false;
    if(damage.broken(breakage::stumpId))for(auto& log:sim.logs)if(!log.falling && length(flat(log.p-firewood))<.5){
        log.falling=true;log.settled=false;log.omega=.8;
    }
    if(made)emit(wood?Sound::Timber:Sound::Stone,contact,.77,made,Element::Cleave);
    return made;
}
void Session::stepSections(double dt){
    for(auto& part:sim.breakage.sections){
        if(part.resting)continue;
        const auto water=surfaceAt(part.p);
        const double wet=water.immersion(part.p.z,part.radius*.58,0.);
        part.v.z+=(wet*(timber(part.kind)?15.:3.4)-9.81)*dt;
        part.v=(part.v+water.stream*(wet*dt))*std::exp(-dt*(.16+wet*3.));
        part.p=part.p+part.v*dt;part.angle=part.angle+part.spin*dt;
        const auto frame=slice::pose(part);
        const auto floor=itemFloor(part.p);
        if(part.p.z-floor>part.radius)continue;
        double lowest=0.;
        for(const auto& tri:*part.faces)
            for(const auto q:{tri.a,tri.b,tri.c})lowest=std::min(lowest,frame.r.world(q).z);
        if(part.p.z+lowest>=floor)continue;
        if(part.v.z< -2.1 && sim.now-sim.breakage.lastFracture>.09){
            emit(timber(part.kind)?Sound::Timber:Sound::Stone,part.p,std::min(.8,-part.v.z*.083));
            sim.breakage.lastFracture=sim.now;
        }
        part.p.z=floor-lowest;
        part.v={part.v.x*.7,part.v.y*.7,std::abs(part.v.z)*.16};
        part.spin=part.spin*.62;
        if(length(part.v)<.16 && length(part.spin)<.13){part.resting=true;part.v=part.spin={};}
    }
}
void drawSections(Model& g,const Session& s){
    using namespace dye;
    for(const auto& part:s.sim.breakage.sections){
        if(!nearTrialProp(s.head(),part.p,part.radius))continue;
        const auto pose=slice::pose(part);
        const bool wood=timber(part.kind);
        const int finish=wood?BarkFace:part.kind==Kind::Metal?Steel:part.kind==Kind::Glass?Glass:Stone;
        const double after=s.sim.now-part.born;
        for(const auto& tri:*part.faces){
            const double surface=tri.tone==0.?shade(finish,.66):tri.tone!=1.?tri.tone:
                after<.1?shade(Flare,.9-.62*after/.1):shade(wood?FreshWood:FreshStone,.85);
            g.tri(pose.at(tri.a),pose.at(tri.b),pose.at(tri.c),surface);
        }
    }
}
} // namespace ain::play
