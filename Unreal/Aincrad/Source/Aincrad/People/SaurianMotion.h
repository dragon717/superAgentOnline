#pragma once
#include "People/Saurian.h"
#include "Play/SpellWind.h"
#include <cstdio>

namespace ain::people::saurian {
// Positions handed to the cloth solver include root motion. The palette
// handed to the renderer is relative to the foot to retain precision far
// from the field origin. Both cameras see the same solved pose.
struct MotionSample {
    Pose base{};
    double distance=0.,run=0.;
    static MotionSample enter(const Skin& mesh,Pose start,double seconds,double duration,double limit){
        const double t=std::max(0.,seconds-af::reconstruction::Timeline{}.enter*duration);
        const double speed=mesh.stride/mesh.period;
        if(limit<=0.)return {start};
        const double ramp=std::min(.32,limit/speed);
        const double stop=limit/speed+ramp;
        // Integral of a smooth pulse with zero slope at take-off and rest.
        auto lead=[&](double x){
            const double u=x/ramp;
            return speed*ramp*u*u*u*(1.-.5*u);
        };
        const double at=t<ramp?lead(t):t>stop-ramp?limit-lead(std::max(0.,stop-t)):speed*(t-.5*ramp);
        const double pace=smooth(std::min(t,stop-t)/ramp);
        return {{start.at(Y*at),start.r},at,pace};
    }
};
struct Motion {
    std::vector<Pose> bones,palette;
    std::vector<wear::Panel> panels;
    std::vector<V> drift;
    V foot{};
    WindLoad gust{};
    double previous=-1.;
    struct Pair {
        const Key &a,&b;
        double t;
        Rotation joint(size_t i)const{return Rotation::blend(a.local[i],b.local[i],t);}
        V hip()const{return a.hip+(b.hip-a.hip)*t;}
    };
    static Pair pair(const std::vector<Key>& keys,double phase){
        const double at=(phase-std::floor(phase))*(keys.size()-1);
        const size_t k=std::min(keys.size()-2,size_t(at));
        return {keys[k],keys[k+1],at-double(k)};
    }
    void sample(const Skin& mesh,MotionSample body,double seconds,V wind={},double wet=0.){
        const double dt=seconds-previous;
        if(previous<0.||dt<0.||dt>.26||length(body.base.p-foot)>.72){
            gust={};panels.clear();
        }
        airflow::respond(gust,wind,std::clamp(dt,0.,.1));
        previous=seconds;foot=body.base.p;
        const auto idle=pair(mesh.loops[0],seconds/3.1);
        const auto run=pair(mesh.loops[1],body.distance/mesh.stride);
        const size_t n=mesh.rest.size();
        palette.resize(n+mesh.stitches.size());
        bones.resize(n);
        for(size_t i=0;i<n;i++){
            const auto& joint=mesh.rest[i];
            const auto spin=Rotation::blend(idle.joint(i),run.joint(i),body.run).frame();
            auto& bone=bones[i];
            if(i==0){
                bone.p=body.base.r.world(idle.hip()+(run.hip()-idle.hip())*body.run);
                bone.r=body.base.r.combine(spin);
            }else{
                const auto parent=size_t(joint.parent);
                bone.p=bones[parent].at(joint.bind-mesh.rest[parent].bind);
                bone.r=bones[parent].r.combine(spin);
                if(i==1 && gust.active()){
                    const auto lean=body.base.r.local(gust.lean);
                    const auto brace=axes(0.,-.13*lean.y,-.14*lean.x);
                    bone.r=bone.r.combine(brace);
                }
            }
            palette[i]={bone.p-bone.r.world(joint.bind),bone.r};
        }
        // Interpolating the two knee rotations during the first step can
        // put a claw below the floor. Resolve it from the actual weighted
        // contact points before asking the garment to follow the body.
        double low=0.;
        for(auto i:mesh.sole){
            const auto& v=mesh.points[i];
            const auto at=v.rest(mesh.unitSize);
            double z=0.;
            for(int j=0;j<v.count();j++){
                const auto index=v.bone[j];
                const auto b=index<n?index:mesh.stitches[index-n].bone;
                z+=palette[b].at(at).z*(v.weight[j]/65535.);
            }
            low=std::min(low,z);
        }
        if(low<0.)for(size_t i=0;i<n;i++){
            palette[i].p.z-=low;
            bones[i].p.z-=low;
        }
        panels.resize(mesh.charts.size());drift.resize(mesh.pins.size());
        for(size_t i=0;i<panels.size();i++){
            const auto& sheet=mesh.charts[i];
            const auto& fit=sheet.cut;
            auto& panel=panels[i];
            panel.solve(fit,[&](double u,double v){
                const int a=int(std::lround(u*(fit.cylinder?fit.columns:fit.columns-1)));
                const int b=int(std::lround(v*(fit.rows-1)));
                const auto& anchor=mesh.pins[sheet.first+a+b*fit.columns];
                const auto p=palette[anchor.a].at(anchor.bind),q=palette[anchor.b].at(anchor.bind);
                return foot+q+(p-q)*anchor.mix;
            },seconds,wind,wet);
            for(size_t j=0;j<panel.field.size();j++)drift[sheet.first+j]=panel.field[j].displacement;
        }
        for(size_t i=0;i<mesh.stitches.size();i++){
            const auto binding=mesh.stitches[i];
            const auto& carrier=palette[binding.bone];
            palette[n+i]={carrier.p+drift[binding.pin],carrier.r};
        }
    }
    Vertex point(const Skin& mesh,size_t index)const{
        const auto& v=mesh.points[index];
        const V source=v.rest(mesh.unitSize),original=v.normal();
        V at{},normal{};
        for(int j=0;j<v.count();j++){
            const auto& b=palette[v.bone[j]];
            const double f=v.weight[j]/65535.;
            at=at+b.at(source)*f;
            normal=normal+b.r.world(original)*f;
        }
        Vertex q{foot+at,unit(normal),source.x+.34*source.y,source.z,v.color()};
        switch(v.finish()){
        case 1:q.rough=.23f;q.surface=SurfaceGroup::Globe;break;
        case 2:q.rough=.66f;q.finish=ClothFinish::Twill;break;
        case 3:q.rough=.64f;q.finish=ClothFinish::Leather;break;
        case 4:q.rough=.58f;q.finish=ClothFinish::Braid;break;
        case 5:q.rough=.23f;q.metal=.69f;q.finish=ClothFinish::Metal;break;
        case 6:q.rough=.51f;q.surface=SurfaceGroup::Accessory;break;
        default:q.rough=.66f;q.surface=SurfaceGroup::Skin;break;
        }
        return q;
    }
    rebuild::Subject subject(const Skin& mesh,V eye,char (&digits)[64])const{
        std::snprintf(digits,sizeof(digits),"AF[02].%.1f.%.1f.%u.%u",mesh.height*1000.,mesh.stride*1000.,
                      unsigned(mesh.rest.size()),unsigned(mesh.pins.size()));
        return {foot,eye,mesh.height,mesh.seed,digits};
    }
    void letters(const Skin& mesh,V eye,const rebuild::Frame& cue,Mesh& result)const{
        result.clear();
        if(cue.code<.001)return;
        char digits[64];const auto actor=subject(mesh,eye,digits);
        rebuild::Pattern stage(actor,cue,result);
        // Keep the CPU pass proportional to the glyph count, even when
        // the real mesh remains on the GPU during the entire entrance.
        constexpr unsigned count=844;
        Mesh sites;
        sites.vertices.reserve(3*count);sites.indices.reserve(3*count);
        std::array<uint16_t,count> ids;
        for(unsigned i=0;i<count;i++){
            const auto index=af::reconstruction::hash(mesh.seed+i*7u)%(mesh.indices.size()/3);
            ids[i]=uint16_t(i);
            for(int j=0;j<3;j++)sites.indices.push_back(sites.add(point(mesh,mesh.indices[index*3+j])));
        }
        stage.print(sites,count,ids.data());stage.stream();
    }
    // Editorial and validation path. The in-game material reads the same
    // point tags and pose palette without rebuilding this mesh each tick.
    void surface(const Skin& mesh,V eye,const rebuild::Frame& cue,Mesh& raw,Mesh& result)const{
        raw.vertices.resize(mesh.points.size());
        if(raw.indices.empty())raw.indices=mesh.indices;
        for(size_t i=0;i<mesh.points.size();i++)raw.vertices[i]=point(mesh,i);
        char digits[64];const auto actor=subject(mesh,eye,digits);
        rebuild::Pattern stage(actor,cue,result);
        stage.draw(raw,[&](size_t i){
            const auto tag=mesh.points[i].layer();
            // Tail, throat and dorsal crests span the full body height.
            const double u=actor.elevation(raw.vertices[i].position);
            const double progress=tag==Layer::Form?.021+.951*u:actor.sweep(raw.vertices[i].position);
            return rebuild::Surface{tag,false,cue.front(tag)-progress};
        });
    }
};
} // namespace ain::people::saurian
