#pragma once
#include "People/Performance.h"
#include "Play/ResidentStrands.h"

namespace ain::people {
// Guide the layers above the scalp without cutting apart a continuous
// sculpt. The shoulder-length fall uses its own sewn strip binding.
struct Scalp {
    static constexpr int columns=12,rows=5,knots=portrait::knots;
    static constexpr double dt=1./60.;
    struct Attachment {
        unsigned vertex;
        uint16_t cell;
        float u,v,free;
    };
    struct Binding {
        V centre{0.,-.066,.024},radii{.079,.089,.102};
        std::vector<Attachment> visible;
        void fit(V low,V high){
            const auto span=high-low;
            if(span.x>.065&&span.y>.055&&span.z>.075){
                centre=(high+low)*.5;radii=span*.5;
            }
        }
        void add(unsigned vertex,V p,double free=1.){
            const V q=p-centre;
            const V ellipse{q.x/radii.x,q.y/radii.y,q.z/radii.z};
            const double radius=length(ellipse);
            free*=smooth((radius-.975)/.318);
            if(free<.00001)return;
            const V normal=ellipse/radius;
            const double arc=std::atan2(normal.x,normal.y)/(2.*pi);
            const double x=(arc-std::floor(arc))*columns;
            const double y=sat((normal.z+.72)/1.72)*(rows-1);
            const int i=std::min(columns-1,int(x)),j=std::min(rows-2,int(y));
            visible.push_back({vertex,uint16_t(j*columns+i),float(x-i),float(y-j),float(free)});
        }
    };
    struct Lock {
        portrait::GuideState solve;
        V root{},tip{},prior{},span{};
        V offset[knots]{},speed[knots]{},carry[knots]{};
    };
    std::vector<Lock> guides;
    Pose observed{};
    V support{};
    double stamp=-1.,clock=0.;
    int model=-1;
    unsigned steps=0;
    static V blend(V a,V b,double f){return a+(b-a)*f;}
    void advance(const Binding& binding,Pose head,double scale,int identity,double now,V air,double wet){
        if(binding.visible.empty())return;
        const double elapsed=now-stamp;
        const bool reset=model!=identity||stamp<0.||elapsed<0.||elapsed>.25||
            length(head.p-observed.p)>.56||dot(head.r.y,observed.r.y)<.39;
        if(!reset&&elapsed==0.)return;
        if(reset){
            guides.assign(columns*rows,Lock{});steps=0;clock=0.;model=identity;
        }else clock+=elapsed;
        const int count=reset?1:int((clock+1.e-10)/dt);
        if(!reset)clock=std::max(0.,clock-count*dt);
        wet=sat(wet);
        for(int row=0;row<rows;++row)for(int col=0;col<columns;++col){
            auto& lock=guides[row*columns+col];
            const double h=-.72+1.72*row/(rows-1),az=2.*pi*col/columns;
            const double r=std::sqrt(std::max(0.,1.-h*h));
            const V n{r*std::sin(az),r*std::cos(az),h};
            const auto& b=binding.radii;
            const V base=binding.centre+V{b.x*n.x,b.y*n.y,b.z*n.z};
            const V axis=unit(n*.69-Z*.48-Y*(.28+.27*std::max(0.,h)));
            const V root=head.at(base*scale),tip=head.r.world(axis*((.039+.018*r)*scale));
            if(reset){lock.root=lock.prior=root;lock.tip=lock.span=tip;}
            for(int k=0;k<count;++k){
                const double phase=reset?1.:sat(1.-(clock+(count-1-k)*dt)/elapsed);
                const V anchor=blend(lock.root,root,phase);
                const V end=blend(lock.tip,tip,phase);
                const double segment=length(end)/(knots-1);
                double rest[knots]{};
                portrait::Point trial[knots]{};
                for(int j=1;j<knots;++j){
                    const double f=double(j)/(knots-1),loose=f*f;
                    const V shift=anchor-lock.prior+(end-lock.span)*f;
                    const V reversal=nedo::limit(lock.carry[j]-shift,.012);
                    const V wind=nedo::limit(air-shift/dt,8.);
                    const V drive=(wind*(1.45/(1.+.82*wet))-Z*(.74+.98*wet))*(dt*dt);
                    V next=lock.offset[j]*(.82-.04*(1.-f))+lock.speed[j]*(.75-.11*wet)+
                           (reversal*.49+drive)*loose;
                    next=nedo::limit(next,segment*(.21+1.5*loose));
                    const V a=(end*f+next)*1000.;
                    trial[j]={a.x,a.y,a.z};
                    rest[j]=segment*1000.;lock.carry[j]=shift;
                }
                lock.solve.relax(trial,rest);
                // Restore true arclength after the neural step. All positions
                // above are relative to the root, including the fixed knot 0.
                V p{};
                for(int j=1;j<knots;++j){
                    const auto a=trial[j];
                    const V next=V{a.x,a.y,a.z}*.001;
                    p=p+unit(next-p)*segment;
                    const V delta=p-end*(double(j)/(knots-1));
                    lock.speed[j]=nedo::limit(delta-lock.offset[j],.005);
                    lock.offset[j]=delta;
                }
                lock.prior=anchor;lock.span=end;
            }
            lock.root=root;lock.tip=tip;
        }
        steps+=count;observed=head;support=head.at(binding.centre*scale);stamp=now;
    }
    void place(Mesh& mesh,size_t first,const Binding& binding)const{
        if(guides.empty())return;
        for(const auto& a:binding.visible){
            auto& vertex=mesh.vertices[first+a.vertex];
            const int left=a.cell,right=left%columns==columns-1?left-columns+1:left+1;
            auto row=[&](int offset){
                return blend(guides[left+offset].offset[knots-1],guides[right+offset].offset[knots-1],a.u);
            };
            const V displacement=blend(row(0),row(columns),a.v)*a.free;
            const V radial=unit(vertex.position-support);
            const double inward=std::min(0.,dot(displacement,radial)+.0017*a.free);
            const V delta=displacement-radial*inward;
            vertex.position=vertex.position+delta;
            vertex.normal=unit(vertex.normal+cross(cross(radial,delta)*5.,vertex.normal));
        }
    }
};
} // namespace ain::people
