#pragma once
#include "People/Performance.h"

namespace ain::people::tailoring {
// Horizontal support of the pose under a long garment. Build a set of
// cross-sections once per fitting, including the space swept between
// adjacent sample rows. All panels, lining and trim read the same support.
struct GarmentSupport {
    static constexpr int rows=48,sides=24;
    using Planes=std::array<double,sides>;
    std::array<Planes,rows> hull;
    std::array<V,sides> dir;
    V waist,right,front;
    double pitch=0.,scale=1.;
    bool ready=false;
    void start(const BodyPose& p){
        waist=p.waist;scale=p.scale;pitch=1.19*scale/(rows-1);
        right=unit(flat(p.pelvis.x));front=cross(Z,right);
        for(int i=0;i<sides;++i)dir[i]=right*std::cos(2*pi*i/sides)+front*std::sin(2*pi*i/sides);
        for(auto& ring:hull)ring.fill(-1.e3);
        ready=true;
    }
    void include(V q,double r){
        const double h=(waist.z-q.z)/pitch;
        const int a=std::max(0,int(std::floor(h-r/pitch))-1);
        const int b=std::min(rows-1,int(std::ceil(h+r/pitch))+1);
        for(int j=a;j<=b;++j){
            const double dz=std::max(0.,std::abs(h-j)-1.)*pitch;
            if(dz>=r)continue;
            const double pad=std::sqrt(r*r-dz*dz);
            for(int i=0;i<sides;++i)
                hull[j][i]=std::max(hull[j][i],dot(q-waist,dir[i])+pad);
        }
    }
    void bind(const BodyPose& p,bool guard,bool stride){
        start(p);
        for(int j:{0,1}){
            const auto hip=p.thigh[j],knee=p.knee[j],ankle=p.ankle[j];
            for(int k=0;k<=12;++k){
                const double t=k/12.;
                include(hip+(knee-hip)*t,scale*(guard?.118:.108-.014*t));
                include(knee+(ankle-knee)*t,scale*(.091-.012*t));
            }
            const V toe=stride?unit(p.toe[j]-ankle):unit(flat(p.toe[j]-ankle));
            const V up=unit(cross(unit(cross(toe,Z)),toe));
            for(int k=0;k<=6;++k)
                include(ankle+(toe*(-.045+.0325*k)-up*.046)*scale,.077*scale);
        }
        // Tension bridges the hollow behind a bent knee. It should not
        // pull the material back under the kneecap or under the shoe.
        for(int i=0;i<sides;++i){
            for(int j=1;j<rows;++j)
                hull[j][i]=std::max(hull[j][i],hull[j-1][i]-.255*pitch);
            for(int j=rows-2;j>=0;--j)
                hull[j][i]=std::max(hull[j][i],hull[j+1][i]-1.08*pitch);
            for(int pass=0;pass<6;++pass)for(int j=1;j+1<rows;++j)
                hull[j][i]=std::max(hull[j][i],.5*(hull[j-1][i]+hull[j+1][i]));
        }
    }
    Planes section(double z)const{
        const double axial=std::clamp((waist.z-z)/pitch,0.,rows-1.);
        const int a=std::min(rows-2,int(axial)),b=a+1;
        Planes ring;
        for(int j=0;j<sides;++j){
            const double first=hull[a][j],second=hull[b][j];
            ring[j]=first< -100.?second:second< -100.?first:first+(second-first)*(axial-a);
        }
        return ring;
    }
    V skirt(V point,double angle,double phase,double lift)const{
        if(!ready||phase<=0.)return point;
        const auto ring=section(point.z);
        if(ring[0]<-100.)return point;
        const V radial0=right*std::cos(angle)+front*std::sin(angle);
        const V middle=right*((ring[0]-ring[sides/2])*.5)+front*((ring[sides/4]-ring[3*sides/4])*.5);
        const double fall=smooth((waist.z-point.z)/(.63*scale));
        double radius=10.;
        for(int i=0;i<sides;++i){
            const double facing=dot(dir[i],radial0);
            if(facing<.001)continue;
            radius=std::min(radius,(ring[i]-dot(middle,dir[i])+(.035+.037*fall+lift)*scale)/facing);
        }
        const double crease=(.008*std::cos(13.*angle)+.005*std::sin(7.*angle))*fall*scale;
        const V expanded=flat(waist)+middle+radial0*(radius+crease)+Z*point.z;
        return point+(expanded-point)*phase;
    }
    V bib(V point,double ease,double weight)const{
        if(!ready||weight<=0.)return point;
        const auto ring=section(point.z);
        if(ring[0]<-100.)return point;
        double edge=10.;
        const V q=point-waist;
        for(int i=1;i<sides/2;++i){
            const double facing=dot(front,dir[i]);
            if(facing<.001)continue;
            edge=std::min(edge,(ring[i]+ease*scale-dot(q,dir[i]))/facing);
        }
        return point+front*(std::max(.0,edge)*weight);
    }
};
// The support describes where fabric can go, not how much fabric
// there is. Measure each warp line before relaxing it so raising a knee
// takes up the available cloth at the hem.
struct LengthTable {
    static constexpr int columns=25,levels=24;
    std::array<std::array<float,levels+1>,columns> warp{};
    bool active=false;
    template<class Chart>void measure(Chart chart,double reach,double load){
        if(load<=0.)return;
        active=true;
        for(int i=0;i<columns;++i){
            const double u=i/double(columns-1);
            auto& row=warp[i];V prev=chart(u,0.);
            for(int j=1;j<=levels;++j){
                V p=chart(u,j/double(levels));
                row[j]=row[j-1]+float(length(p-prev));
                prev=p;
            }
            const double span=row[levels];
            const double limit=std::max(.02,span*(1.-load)+std::min(reach,span)*load);
            for(auto& x:row)x=float(x/limit);
        }
    }
    double sample(double u,double v)const{
        if(!active)return v;
        const double x=sat(u)*(columns-1);
        const int i=std::min(columns-2,int(x));
        auto line=[&](int k){
            const auto& row=warp[k];
            const int j=std::clamp(int(std::lower_bound(row.begin(),row.end(),v)-row.begin()),1,levels);
            const double distance=std::max(1.e-7,double(row[j]-row[j-1]));
            return (j-1.+sat((v-row[j-1])/distance))/levels;
        };
        return line(i)*(1.-(x-i))+line(i+1)*(x-i);
    }
};
} // namespace ain::people::tailoring
