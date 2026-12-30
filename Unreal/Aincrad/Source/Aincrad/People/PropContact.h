#pragma once
#include "People/PowerGrip.h"
#include "People/Outfit.h"
#include "Play/DuelBlades.h"
namespace ain::people::town {
// Every contact is defined in the same moving frame that builds a work
// object. Distances and the thickness of a finger pad are world metres.
struct PropContact {
    enum Style { Free,Bar,Apple,Jar,Card,Pommel,Strings,Fingerboard };
    Style type=Free;
    Pose frame{};
    double radius=0.,scale=1.;
    V half{};
    double aspect=1.;
    struct Sample { V normal;double gap; };
    Sample plane(V x)const{
        const V a=frame.local(x);
        if(type==Fingerboard){
            // The crown of the neck carries strings above the frets.
            // Finger pads can wrap behind the neck along either bevel.
            const double r=std::abs(a.x);
            const V side=frame.r.x*(a.x<0.?-1.:1.);
            Sample p{side,r-.028};
            auto planeAt=[&](double nx,double ny,double support){
                const double gap=(nx*r+ny*a.y-support)/std::hypot(nx,ny);
                if(gap>p.gap)p={unit(side*nx+frame.r.y*ny),gap};
            };
            planeAt(0.,-1.,.032);planeAt(0.,1.,.0355);
            planeAt(1.,.58,.0388);planeAt(1.,-.5,.0425);
            return p;
        }
        if(type==Bar&&aspect!=1.){
            // Use a tangent plane of the grip ellipse. The narrow side
            // of a leather winding should not keep the palm in midair.
            const double r=std::hypot(a.x,a.y/aspect);
            if(r<1.e-9)return {frame.r.x,-radius};
            const auto n=unit(frame.r.x*a.x+frame.r.y*(a.y/(aspect*aspect)));
            return {n,dot(frame.r.x*a.x+frame.r.y*a.y,n)*(1.-radius/r)};
        }
        if(type==Pommel){
            // The point, bevel and short side of the pommel are a
            // bounded support. A palm can rest on the end while the
            // finger pads curl below it on either side.
            using H=smith::NightHilt;
            constexpr double slope=(H::tip-H::flare)/H::inner;
            constexpr double bevel=(H::flare-H::shoulder)/(H::outer-H::inner);
            const double r=std::hypot(a.x,a.z/H::aspect);
            const V side=r>1.e-9?(frame.r.x*a.x+frame.r.z*(a.z/(H::aspect*H::aspect)))/r:frame.r.x;
            const V crown=frame.r.y+side*slope;
            Sample hit{unit(crown),(a.y-radius+r*slope)/length(crown)};
            const auto planeAt=[&](double up,double out,double limit){
                const V n=frame.r.y*up+side*out;
                const double gap=(up*a.y+out*r-limit)/length(n);
                if(gap>hit.gap)hit={unit(n),gap};
            };
            planeAt(1.,bevel,radius+(H::flare-H::tip+bevel*H::inner)*scale);
            planeAt(0.,1.,H::outer*scale);
            return hit;
        }
        if(type==Strings){
            const double slope=.006/(half.z+.187);
            return {unit(frame.r.y+frame.r.z*slope),a.y-radius+(a.z+.074)*slope};
        }
        if(type==Card){
            const V d{std::abs(a.x)-half.x,std::abs(a.y)-half.y,std::abs(a.z)-half.z};
            if(d.x>d.y&&d.x>d.z)return {frame.r.x*(a.x<0.?-1.:1.),d.x};
            if(d.z>d.y)return {frame.r.z*(a.z<0.?-1.:1.),d.z};
            return {frame.r.y*(a.y<0.?-1.:1.),d.y};
        }
        if(type==Apple){
            const V q{a.x/half.x,a.y/half.y,a.z/half.z};
            const double r=std::max(1.e-9,length(q));
            const V n=unit(V{q.x/half.x,q.y/half.y,q.z/half.z});
            return {frame.r.world(n),dot(a,n)*(1.-1./r)};
        }
        const double r=std::hypot(a.x,a.y);
        const V n=r>1.e-8?(frame.r.x*a.x+frame.r.y*a.y)/r:frame.r.x;
        if(type==Jar){
            // Supporting planes of the thrown clay, including the rim.
            double gap=-a.z;
            V axis=-frame.r.z;
            auto test=[&](double nr,double nz,double intercept){
                const double d=(nr*r+nz*a.z-intercept*scale)/std::hypot(nr,nz);
                if(d>gap){axis=unit(n*nr+frame.r.z*nz);gap=d;}
            };
            test(0.,1.,.143);
            test(1.,-.78,.0528);test(1.,-.311,.0654);
            test(1.,0.,.0875);test(1.,.35,.1159);
            return {axis,gap};
        }
        return {n,r-radius};
    }
    static void aimTip(Finger& hand,int base,V goal){
        auto& v=hand.joints;
        const V root=v[base];
        const double d[]={length(v[base+1]-root),length(v[base+2]-v[base+1]),length(v[base+3]-v[base+2])};
        for(int pass=0;pass<9;pass++){
            v[base+3]=goal;
            for(int k=2;k>=1;--k)v[base+k]=v[base+k+1]+unit(v[base+k]-v[base+k+1])*d[k];
            v[base]=root;
            for(int k=0;k<3;++k)v[base+k+1]=v[base+k]+unit(v[base+k+1]-v[base+k])*d[k];
        }
    }
    void articulate(Finger& hand,int side)const{
        if(type==Free)return;
        if(type==Bar||type==Fingerboard){
            Weapon::Contact c;
            if(Weapon::palm(hand,side,c)){
                PowerGrip grip(c,side,Tool::Sword,BladeForm::Night);
                grip.radius=radius+.0007;
                V direction=frame.r.z*(dot(c.a,frame.r.z)<0.?-1.:1.);
                grip.shaft={frame.p,tailoring::orient(direction,c.x)};
                grip.solve(hand);
            }
        }
        if(type==Pommel){
            // Let the radial fingers rest against the shoulder of the
            // cap. The smaller fingers stay relaxed beyond its width.
            for(int base:{5,9}){
                const V at=frame.local(hand.joints[base+3]);
                const V radial=unit({at.x,0.,at.z});
                const double radiusAtPad=smith::NightHilt::outer*scale+(base==5?.00693:.00976);
                V goal=radial*radiusAtPad;
                goal.y=std::max(at.y,radius-.038);
                aimTip(hand,base,frame.at(goal));
            }
        }
        if(type==Card){
            const V point=frame.at({-.046*scale,0.,.049*scale});
            aimTip(hand,1,point-frame.r.y*(half.y+.0054));
            aimTip(hand,5,point+frame.r.y*(half.y+.0048));
        }
        const auto raw=hand.joints;
        for(int base:{1,5,9,13,17}){
            for(int k=0;k<3;++k){
                const auto i=base+k;
                const V original=raw[i+1]-raw[i];
                const double len=length(original);
                const double pad=type==Card&&(base==1||base==5)?(base==1?.0055:.0048):
                                 type==Strings?.005:(base==1?.010:base==17?.007:.0086)-k*.00072;
                V a=hand.joints[i],next=a+original;
                for(int it=0;it<4;++it){
                    bool hit=false;
                    for(double v:{.5,1.}){
                        const auto p=plane(a+(next-a)*v);
                        if(p.gap<pad){
                            next=a+unit(next-a+p.normal*((pad-p.gap)/v))*len;
                            hit=true;
                        }
                    }
                    if(!hit)break;
                }
                hand.joints[i+1]=next;
            }
        }
        hand.tip=hand.joints[8];hand.grasp.p=(hand.joints[4]+hand.tip)*.5;
    }
    // Seat triangles, including the interior of a chord. An anatomical
    // link can clear a round handle while its weighted skin still cuts it.
    double seat(Mesh& m,size_t first,size_t indices)const{
        if(type==Free)return 0.;
        double peak=0.;
        constexpr double gap=.00038;
        for(size_t i=first;i<m.vertices.size();++i){
            auto& v=m.vertices[i];
            const auto p=plane(v.position);
            if(p.gap>=gap)continue;
            const double d=gap-p.gap;
            peak=std::max(peak,d);
            v.position=v.position+p.normal*d;
            v.normal=unit(v.normal-(v.normal+p.normal)*(.37*smooth(d/.002)));
        }
        if(type==Strings)return peak;
        for(int pass=0;pass<2;++pass){
            bool hit=false;
            for(size_t i=indices;i+2<m.indices.size();i+=3){
                auto& a=m.vertices[m.indices[i]].position;
                auto& b=m.vertices[m.indices[i+1]].position;
                auto& c=m.vertices[m.indices[i+2]].position;
                const auto centre=(a+b+c)/3.;
                auto support=plane(centre);
                if(support.gap>.019)continue;
                auto distance=[&](V origin,Sample s){
                    return s.gap+std::min({dot(a-origin,s.normal),dot(b-origin,s.normal),
                                           dot(c-origin,s.normal)});
                };
                double margin=distance(centre,support);
                if(margin>=gap)continue;
                V anchor=centre;
                // A triangle can span a rounded corner while an adjacent
                // face already separates it. Pick the least invasive plane.
                for(V p:{a,b,c}){
                    const auto trial=plane(p);
                    const double score=distance(p,trial);
                    if(score>margin){margin=score;support=trial;anchor=p;}
                    if(margin>=gap)break;
                }
                if(margin>=gap)continue;
                for(auto* v:{&a,&b,&c}){
                    const double delta=gap-support.gap-dot(*v-anchor,support.normal);
                    if(delta>.00001){
                        *v=*v+support.normal*delta;peak=std::max(peak,delta);hit=true;
                    }
                }
            }
            if(!hit)break;
        }
        return peak;
    }
};
} // namespace ain::people::town
