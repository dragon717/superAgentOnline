#pragma once
#include "Relax.h"

namespace ain::wear {
// The cut is sampled in stitch coordinates, independently of draw density.
// A turned edge, lining and embroidery all read the same displacement.
enum class Piece : unsigned char {
    Bodice, LeftArm, RightArm, LeftLeg, RightLeg, Skirt, Apron, Cape,
    LeftDrop, RightDrop, LeftTie, RightTie, Back, Sash, Count
};
struct PanelFit {
    int columns,rows;
    double play;     // available space away from the fitted surface, m
    bool cylinder=false,twoEnds=false;
    // Remaining room behind the lining after fitting the moving body.
    // Negative means the chart has no prescribed inside surface.
    double inward=-1.;
    static PanelFit wrap(int w,int h,double span){
        // A 27 mm swing allowance on the wrap leaves 3 mm for inward
        // motion once the lining and the interpolated thigh are included.
        return {w,h,span,true,false,span/9.};
    }
};
struct Panel {
    static constexpr double dt=1./60.;
    struct Point {
        V observed{},target{},previous{},carrier{},speed{},displacement{};
    };
    Pattern pattern;
    Relax neural;
    std::vector<Point> field;
    std::vector<V> x;
    PanelFit fit{};
    double stamp=0.,clock=0.;
    unsigned steps=0;

    unsigned at(int i,int j)const{return unsigned(j*fit.columns+i);}
    void build(PanelFit spec){
        fit=spec;
        const int w=fit.columns,h=fit.rows;
        field.assign(w*h,{});
        x.resize(w*h);
        pattern.vertices.clear();pattern.links.clear();
        pattern.cut.guides=w;pattern.cut.rows=h;pattern.anchors=pattern.seams=0;
        pattern.vertices.reserve(w*h);pattern.links.reserve(w*h*6);
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            Pin pin;
            pin.u=double(i)/(fit.cylinder?w:w-1);pin.v=double(j)/(h-1);
            pin.mobile=!j||(fit.twoEnds&&j==h-1)?0.:1.;
            if(!pin.mobile)++pattern.anchors;
            pattern.vertices.push_back(pin);
            const unsigned a=at(i,j);
            auto connect=[&](int dx,int dy,EdgeKind kind){
                if(i+dx<0&&!fit.cylinder)return;
                if(j+dy<0)return;
                pattern.links.push_back({a,at((i+dx+w)%w,j+dy),0.,kind});
            };
            connect(0,-1,EdgeKind::Warp);connect(-1,0,EdgeKind::Weft);
            connect(-1,-1,EdgeKind::Bias);
            if(i+1<w||fit.cylinder)connect(1,-1,EdgeKind::Bias);
            connect(0,-2,EdgeKind::Bend);
            if(!fit.cylinder||w>4)connect(-2,0,EdgeKind::Bend);
        }
    }
    void reset(){
        for(size_t i=0;i<x.size();++i){
            auto& node=field[i];
            const V start=node.target;
            node={start,start,start};
            pattern.vertices[i].initial=x[i]=start;
        }
        for(auto& e:pattern.links)e.natural=length(x[e.a]-x[e.b]);
        neural.reset(pattern);steps=0;clock=0.;
    }
    static V mix(V a,V b,double f){return a+(b-a)*f;}
    void advance(double alpha,V air,double wet){
        const int w=fit.columns,h=fit.rows;
        const double freedom=fit.play/(.022+fit.play);
        const double drag=.895-.091*wet;
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            const unsigned k=at(i,j);
            const Pin& pin=pattern.vertices[k];
            auto& node=field[k];
            const V path=mix(node.observed,node.target,alpha);
            const V step=path-node.previous;
            const V change=step-node.carrier;
            node.previous=path;node.carrier=step;
            if(!pin.mobile){x[k]=path;continue;}
            const int west=i?i-1:fit.cylinder?w-1:0;
            const int east=i+1<w?i+1:fit.cylinder?0:w-1;
            const V chord=field[at(east,j)].target-field[at(west,j)].target;
            const V warp=field[at(i,std::min(h-1,j+1))].target-field[at(i,j-1)].target;
            const V n=unit(cross(chord,warp));
            const V relative=bounded(air-(step+node.speed)/dt,9.);
            const double pressure=dot(relative,n);
            const V force=(relative*1.8+n*(pressure*std::abs(pressure)*1.05))/(1.+.8*wet);
            // Rest charts already carry their own weight. Gravity acts on
            // the excess length, and acceleration is measured at each pin.
            const double release=fit.twoEnds?.66:.25+.75*pin.v;
            const double recovery=.030+.143*(1.-freedom)+.028*(1.-release);
            const V drive=((force-V{0,0,1.35+.52*wet})*(dt*dt)*.65-bounded(change,.021))*
                (freedom*release);
            x[k]=path+node.displacement+bounded(node.speed*drag+drive-node.displacement*recovery,.032);
        }
        neural.apply(pattern,x,std::min(.0031,fit.play*.21));
        // Bound tensile strain against the cut. Changing a joint can pull
        // the fitted surface itself taut. Never fight its prescribed motion.
        for(int pass=0;pass<2;++pass){
            for(size_t i=0;i<pattern.links.size();++i){
                const auto& e=pattern.links[pass?pattern.links.size()-1-i:i];
                if(e.type==EdgeKind::Bend||e.type==EdgeKind::Bias)continue;
                const double a=pattern.vertices[e.a].mobile,b=pattern.vertices[e.b].mobile;
                if(!(a+b))continue;
                const V d=x[e.b]-x[e.a];
                const double limit=std::max(e.natural,length(field[e.a].previous-field[e.b].previous))*1.018;
                const double r=length(d);
                if(r<=limit)continue;
                const V correction=d*((r-limit)/(r*(a+b)));
                x[e.a]=x[e.a]+correction*a;x[e.b]=x[e.b]-correction*b;
            }
        }
        for(size_t i=0;i<field.size();++i){
            auto& node=field[i];
            const auto& pin=pattern.vertices[i];
            const double space=fit.play*(fit.twoEnds?1.:.12+.88*pin.v);
            V d=bounded(x[i]-node.previous,space*pin.mobile);
            if(fit.inward>=0. && pin.mobile){
                const int col=int(i)%w,row=int(i)/w;
                const int west=col?col-1:fit.cylinder?w-1:0;
                const int east=col+1<w?col+1:fit.cylinder?0:w-1;
                const V across=field[at(east,row)].previous-field[at(west,row)].previous;
                const V down=field[at(col,std::min(h-1,row+1))].previous-field[at(col,row-1)].previous;
                const V outside=unit(cross(across,down));
                // Correct velocity as well as position. Keep tangential
                // sliding and the full outward NeDO displacement.
                const double clearance=dot(d,outside)+fit.inward;
                if(clearance<0.)d=d-outside*clearance;
            }
            node.speed=bounded(d-node.displacement,.024);
            node.displacement=d;
            x[i]=node.previous+d;
        }
        ++steps;
    }
    template<class Chart>void solve(PanelFit spec,Chart chart,double time,V air,double rain){
        const bool changed=spec.columns!=fit.columns||spec.rows!=fit.rows||
            spec.twoEnds!=fit.twoEnds||spec.cylinder!=fit.cylinder||fit.play!=spec.play||fit.inward!=spec.inward;
        if(changed)build(spec);
        const double elapsed=time-stamp;
        for(size_t i=0;i<field.size();++i){
            const auto& pin=pattern.vertices[i];
            field[i].target=chart(pin.u,pin.v);
        }
        const double wet=clip(rain);
        if(changed||elapsed<0.||elapsed>.26||
           length(field.front().target-field.front().observed)>.72){
            reset();advance(1.,air,wet);
        }else if(elapsed>0.){
            clock+=elapsed;
            while(clock+1.e-10>=dt){
                clock=std::max(0.,clock-dt);
                advance(clip(1.-clock/elapsed),air,wet);
            }
        }
        for(auto& node:field)node.observed=node.target;
        stamp=time;
    }
    V sample(double u,double v)const{
        if(field.empty())return {};
        const int w=fit.columns,h=fit.rows;
        const double x0=fit.cylinder?(u-std::floor(u))*w:clip(u)*(w-1),y0=clip(v)*(h-1);
        const int i=std::min(w-1,int(x0)),j=std::min(h-2,int(y0));
        const int next=i+1<w?i+1:fit.cylinder?0:i;
        auto row=[&](int r){return mix(field[at(i,r)].displacement,field[at(next,r)].displacement,x0-i);};
        return mix(row(j),row(j+1),y0-j);
    }
};
struct Panels {
    std::array<Panel,size_t(Piece::Count)> cuts;
    double time=0.,rain=0.;
    V wind{};
    int wearer=-1;
    void begin(int who,double at,V air,double wet){
        if(who!=wearer){
            if(wearer!=-1)for(auto& p:cuts)p=Panel{};
            wearer=who;
        }
        time=at;rain=wet;wind=air;
    }
    template<class Chart>void solve(Piece key,PanelFit spec,Chart chart){
        cuts[size_t(key)].solve(spec,chart,time,wind,rain);
    }
    V sample(Piece key,double u,double v)const{return cuts[size_t(key)].sample(u,v);}
};
} // namespace ain::wear
