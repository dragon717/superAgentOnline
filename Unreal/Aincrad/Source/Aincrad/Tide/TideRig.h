#pragma once
#include "Clay.h"
#include "BindPoints.h"
#include <cstring>
namespace ain::tide::rig {
// Right-handed, X forward. Use the original bones of the measured sculpture
// on both the collision side and on the rendered, skinned triangle surface.
inline V direction(const Frame& f,V p){return f.x*p.x+f.y*p.y+f.z*p.z;}
inline V point(const Frame& f,V p){return f.o+direction(f,p);}
inline Frame pivot(Frame f,V before,V after){f.o=after-direction(f,before);return f;}
inline Frame bend(V a,V b,V A,V B,V lateral){
    const V x=unit(b-a),z=unit(cross(x,north)),y=cross(z,x);
    const V u=unit(B-A),w=unit(cross(u,lateral)),v=cross(w,u);
    const V forward=u*(length(B-A)/std::max(.001,length(b-a)));
    return pivot({{},forward*x.x+v*y.x+w*z.x,forward*x.y+v*y.y+w*z.y,forward*x.z+v*y.z+w*z.z},a,A);
}
inline V projected(V p,V n){return p-n*dot(p,n);}
struct Pose {
    std::array<Frame,32> maps{};
    std::array<V,4> knee{},ankle{};
    std::array<double,4> stretch{};
    Pose(const Beast& b,double t){
        const auto a=b.carrier();
        const Frame main{{},b.axis,b.side(),up};
        maps[0]=pivot(main.tilted(b.tilt(t)).rolled(b.bankAngle()),up*b.height(),b.body(t));
        const auto root=skull[b.id];
        maps[1]=pivot(main.tilted(b.headPitch(t)),root,b.head(t));
        auto hinge=[&](int index,int parent,V center,double tilt,double roll,double yaw){
            maps[index]=pivot(maps[parent].tilted(tilt).rolled(roll).yawed(yaw),center,point(maps[parent],center));
        };
        hinge(2,1,{7.95,0,5.68},-.143*b.wind()-.039*(.5+.5*std::sin(2.8*t)),0,0);
        for(int j:{0,1}){
            double sign=j?1.:-1.;
            hinge(3+j,1,{16.,sign*2.87,11.4},.066*std::sin(t*1.2),sign*(.105*std::sin(t*1.8+j)-.139*b.lean()),0);
        }
        // Hair roots follow the skull and the pennant roots follow the
        // carrier. Trim supplies their independent, pinned deformation.
        maps[5]=maps[1];maps[7]=maps[0];
        hinge(6,1,{13.73,0.,6.04},-.82*b.headPitch(t)+.17*std::sin(t*2.2)+.28*b.exertion(),.1*std::cos(3.31*t),0.);
        for(int i=0;i<4;i++){
            const auto* j=leg[b.id][i];
            const auto& foot=b.feet[i];const V hip=b.joint(i,t);
            double lift=foot.airborne()?std::sin(pi*sat(foot.elapsed/foot.span)):0.;
            const V along=bearing(foot.yaw);
            auto sole=Frame{{},along,perpendicular(along),up}.tilted(lift*.185+(foot.span<0?.16*b.lean():0.));
            const int q=8+4*i;
            maps[q+3]=pivot(sole,j[3],foot.sole);
            const V hock=point(maps[q+3],j[2]);ankle[i]=hock;
            V d=unit(hock-hip);
            double span=std::max(.01,length(hock-hip));
            double l0=length(j[1]-j[0]),l1=length(j[2]-j[1]);
            stretch[i]=span/(l0+l1);
            // Solve the knee in the animal's bend plane. The planted sole
            // and the arch deck do not inherit any change of bone length.
            const double extend=std::max(1.,span/(.985*(l0+l1)));
            l0*=extend;l1*=extend;
            double u=std::clamp((l0*l0-l1*l1+span*span)/(2*span),.1,std::max(.11,span-.1));
            double v=std::sqrt(std::max(.038,l0*l0-u*u));
            V neutralPole=projected(j[1]-j[0],unit(j[2]-j[0]));
            V pole=unit(projected(direction(main,unit(neutralPole)),d));
            if(length(pole)<.9)pole=unit(projected(b.side()*(i%2?-1.:1.),d));
            knee[i]=hip+d*u+pole*v;
            maps[q]=bend(j[0],j[1],hip,knee[i],b.side());
            maps[q+1]=bend(j[1],j[2],knee[i],hock,b.side());
            maps[q+2]=maps[q+3];
        }
        for(int k=0;k<8;k++){
            const double u=k/8.;
            const double delay=t-(a?.21:.138)*k;
            const V rootPoint=a?V{-10.4-14.*u,.36*std::sin(4.25*u),9.15-4.97*std::pow(u,2.27)}:
                V{-5.68-15.5*u,1.17*std::sin(pi*u),6.18-2.52*std::pow(std::sin(u*1.73),1.5)+1.98*std::pow(u,11)};
            double lag=std::clamp(-b.turnRate*(a?.179:.117),-.15,.15);
            hinge(24+k,k?23+k:0,rootPoint,(a?.018:.039)*std::sin(delay*1.94)-.019*b.lean(),0,
                (a?.035:.053)*std::sin(delay*(a?1.63:2.14))+lag);
        }
    }
};
struct Point {
    float p[3],n[3];uint32_t ink;uint8_t ids[4],w[4];
    void evaluate(const Pose& pose,V& pos,V& norm)const{
        const V in{p[0],p[1],p[2]},normal{n[0],n[1],n[2]};
        pos={};norm={};
        for(int i=0;i<4;i++)if(w[i]){
            const auto& f=pose.maps[ids[i]];const double k=w[i]/255.;
            pos=pos+point(f,in)*k;
            norm=norm+direction(f,normal)*k;
        }
        norm=unit(norm);
    }
};
static_assert(sizeof(Point)==36);
struct Mesh {
    std::vector<Point> v;
    std::vector<uint32_t> indices;
    bool load(const uint8_t* raw,size_t bytes){
        if(!raw||bytes<16||std::memcmp(raw,"TIDE",4))return false;
        uint32_t meta[3];std::memcpy(meta,raw+4,sizeof(meta));
        size_t vertices=meta[1],count=meta[2];
        if(meta[0]!=2||!vertices||vertices>3000000||!count||count>12000000||count%3||bytes!=16+vertices*sizeof(Point)+count*4)return false;
        std::vector<Point> points(vertices);std::memcpy(points.data(),raw+16,vertices*sizeof(Point));
        std::vector<uint32_t> ix(count);std::memcpy(ix.data(),raw+16+vertices*sizeof(Point),count*4);
        for(auto& p:points){
            int weight=0;
            for(int k=0;k<4;k++){if(p.ids[k]>31)return false;weight+=p.w[k];}
            if(weight!=255)return false;
            for(int k=0;k<3;k++)if(!std::isfinite(p.p[k])||!std::isfinite(p.n[k])||std::abs(p.p[k])>70.)return false;
        }
        for(auto i:ix)if(i>=vertices)return false;
        v=std::move(points);indices=std::move(ix);return true;
    }
};
}
