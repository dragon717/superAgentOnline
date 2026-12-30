#pragma once
#include "Relax.h"
#include "People/Performance.h"
#include "A02/CourierMantle.h"

namespace ain::wear {
// The garment is solved in the unscaled chest frame. The same sewn lattice
// drives both eyes, either mesh density and the modelling-room replay.
struct CourierMantle {
    using Cut=a02::MantleCut;
    static constexpr int cols=13,rows=13;
    static constexpr double dt=1./60.;
    struct Frame {
        play::Pose pose{};
        V waist{},arm[2][3]{},wind{};
        double scale=1.,wet=0.;
        V world(V q)const{return pose.at(q*scale);}
        V local(V x)const{return pose.local(x)/scale;}
        static Frame read(const people::BodyPose& p,V air,double rain){
            Frame f;f.pose={p.neck,p.chest};f.scale=p.scale;
            f.wind=air;f.wet=clip(rain);f.waist=f.local(p.waist);
            for(int k=0;k<2;++k){
                f.arm[k][0]=f.local(p.shoulder[k]);
                f.arm[k][1]=f.local(p.elbow[k]);
                f.arm[k][2]=f.local(p.wrist[k]);
            }
            return f;
        }
        static Frame between(const Frame& a,const Frame& b,double t){
            if(t>=1.-1.e-10)return b;
            auto lerp=[t](V q,V r){return q+(r-q)*t;};
            Frame f=b;
            f.pose.p=lerp(a.pose.p,b.pose.p);
            const V x=unit(lerp(a.pose.r.x,b.pose.r.x)),z=unit(cross(x,lerp(a.pose.r.y,b.pose.r.y)));
            if(length(z)>.99)f.pose.r={x,cross(z,x),z};
            f.waist=lerp(a.waist,b.waist);
            for(int k=0;k<2;k++)for(int j=0;j<3;j++)f.arm[k][j]=lerp(a.arm[k][j],b.arm[k][j]);
            f.wind=lerp(a.wind,b.wind);f.wet=a.wet+(b.wet-a.wet)*t;
            return f;
        }
    };
    Cut paper{};
    Pattern pattern;
    Relax neural;
    // The cape has welded indices. Each woven cell needs two-sided
    // limits on both diagonals as well as on warp and weft. The separate
    // hanging-skirt solver remains free to form compressed folds.
    struct Yarn {unsigned i,j;double lower,upper,a,b;};
    std::vector<Yarn> yarns;
    std::vector<unsigned> nodes;
    std::vector<V> pos,velocity,transport,predicted,display;
    std::vector<double> lambda;
    Frame shown{},last{};
    int claspRow=3;
    double clock=0.,stamp=-1.;
    unsigned steps=0;
    bool ready=false;

    unsigned at(int p,int u,int v)const{return nodes[(p*rows+v)*cols+u];}
    double fraction(int row)const{
        return row<=claspRow?paper.claspV*row/claspRow:
            paper.claspV+(1.-paper.claspV)*(row-claspRow)/(rows-1-claspRow);
    }
    // Share the vertex itself across sewn edges. Centre front has a single
    // closure at the brooch. Each panel still owns its 2D paper coordinates.
    bool cut(const Cut& draft){
        if(!draft.valid())return false;
        CourierMantle fresh;
        fresh.paper=draft;
        fresh.claspRow=int(std::round(draft.claspV*(rows-1)));
        fresh.nodes.resize(4*rows*cols);
        auto& pat=fresh.pattern;
        pat.vertices.reserve(4*rows*cols);pat.links.reserve(4*rows*cols*6);
        for(int panel=0;panel<4;panel++){
            a02::Paper flat[rows][cols];
            for(int r=0;r<rows;r++)for(int c=0;c<cols;c++){
                double u=c/double(cols-1),v=fresh.fraction(r);
                auto q=draft.sample(panel,u,v);
                flat[r][c]=draft.flat(panel,u,v);
                const V rest{q.x,q.y,q.z};
                const double mobility=draft.mobility(panel,u,v);
                if(!std::isfinite(q.x+q.y+q.z+flat[r][c].x+flat[r][c].y+mobility)||
                   mobility<0.||mobility>1.)return false;
                unsigned id=unsigned(pat.vertices.size());
                if(panel%2 && c==cols-1)id=fresh.at(panel-1,c,r);
                if(panel==3 && !c)id=fresh.at(1,0,r);
                if(panel==2 && !c && r==fresh.claspRow)id=fresh.at(0,0,r);
                if(id==pat.vertices.size()){
                    const auto pt=flat[r][c];
                    V normal=unit({rest.x,rest.y,.065*(1.-v)});
                    pat.vertices.push_back({pt.x,pt.y,rest,normal,u,v,panel,panel/2,mobility});
                    if(!mobility)++pat.anchors;
                }else{
                    if(length(rest-pat.vertices[id].initial)>.00001)return false;
                    ++pat.seams;
                }
                fresh.nodes[(panel*rows+r)*cols+c]=id;
                auto link=[&](int s,int t,EdgeKind kind){
                    const auto a=flat[r][c],b=flat[t][s];
                    double len=std::hypot(a.x-b.x,a.y-b.y);
                    pat.links.push_back({fresh.at(panel,s,t),id,len,kind});
                };
                const bool duplicate=(panel%2 && c==cols-1)||(panel==3 && !c);
                if(c)link(c-1,r,EdgeKind::Weft);
                if(r&&!duplicate)link(c,r-1,EdgeKind::Warp);
                if(r && c)link(c-1,r-1,EdgeKind::Bias);
                if(r && c+1<cols)link(c+1,r-1,EdgeKind::Bias);
                if(c>1)link(c-2,r,EdgeKind::Bend);
                if(r>1&&!duplicate)link(c,r-2,EdgeKind::Bend);
            }
        }
        for(const auto& e:pat.links)if(!(e.natural>1.e-6&&e.natural<.5))return false;
        const auto n=pat.vertices.size();
        fresh.pos.resize(n);fresh.predicted.resize(n);fresh.velocity.resize(n);fresh.transport.resize(n);
        fresh.lambda.resize(pat.links.size());fresh.neural.reset(pat);
        fresh.yarns.reserve(4*rows*cols*4);
        for(const auto& e:pat.links)if(e.type<=EdgeKind::Bias){
            const auto a=pat.vertices[e.a].mobile,b=pat.vertices[e.b].mobile;
            if(a+b<=0.)continue;
            const bool diagonal=e.type==EdgeKind::Bias;
            fresh.yarns.push_back({e.a,e.b,e.natural*(diagonal?.90:.93),
                                  e.natural*(diagonal?1.055:1.01),a/(a+b),b/(a+b)});
        }
        for(size_t i=0;i<n;++i)fresh.pos[i]=pat.vertices[i].initial;
        *this=std::move(fresh);return true;
    }
    double rowAt(double v)const{
        const double f=clip(v);
        return f<=paper.claspV?f*claspRow/paper.claspV:
            claspRow+(rows-1-claspRow)*(f-paper.claspV)/(1.-paper.claspV);
    }
    const std::vector<V>& visible()const{return display.empty()?pos:display;}
    struct Patch {V p,du,dv;};
    // Interpolate through the physical guides. The shoulder and centre
    // back borrow tangents across their stitched neighbours. The two open
    // front edges have independent tangents, even next to the clasp.
    Patch patch(int panel,double u,double v)const{
        const double x=clip(u)*(cols-1),y=rowAt(v);
        const int i=std::min(cols-2,int(x)),j=std::min(rows-2,int(y));
        auto cubic=[](V a,V b,V c,V d,double t){
            const V start=(c-a)*.5,bend=(d-b)*.5+start+(b-c)*2.;
            const V slope=c-b-start-bend;
            return std::pair<V,V>{b+(start+(slope+bend*t)*t)*t,
                                  start+(slope*2.+bend*(3.*t))*t};
        };
        const auto& points=visible();
        auto line=[&](int r){
            const V left=points[at(panel,i,r)],right=points[at(panel,i+1,r)];
            const V before=i?points[at(panel,i-1,r)]:(panel%2?points[at(panel^2,1,r)]:left*2.-right);
            const V after=i+2<cols?points[at(panel,i+2,r)]:points[at(panel^1,cols-2,r)];
            return cubic(before,left,right,after,x-i);
        };
        auto extend=[](const auto& edge,const auto& inner){
            return std::pair<V,V>{edge.first*2.-inner.first,edge.second*2.-inner.second};
        };
        auto a=line(j),b=line(j+1);
        auto prev=j?line(j-1):extend(a,b);
        auto next=j+2<rows?line(j+2):extend(b,a);
        auto along=cubic(prev.first,a.first,b.first,next.first,y-j);
        auto across=cubic(prev.second,a.second,b.second,next.second,y-j);
        return {along.first,across.first,along.second};
    }
    V localSample(int panel,double u,double v)const{
        if(!nodes.empty())return patch(panel,u,v).p;
        auto p=paper.sample(panel,u,v);return {p.x,p.y,p.z};
    }
    V sample(int panel,double u,double v)const{return shown.world(localSample(panel,u,v));}
    V clasp()const{return sample(0,0,paper.claspV);}
    // The thin shoulder layer slides on the shirt, strap and sleeves. Use
    // the same waist-to-neck parameter and sleeve taper as the resident mesh.
    static double contact(const Frame& f,V& q,V outward,double gap){
        double maximum=0.;
        const double s=clip(1.-q.z/std::min(-.18,f.waist.z));
        const double taper=ease((s-.786)/.214);
        const V centre=f.waist*(1.-s);
        const V d=q-centre;
        const double chest=std::sin(pi*s);
        double rx=.134+.022*chest+.041*ease((s-.45)/.33);
        double ry=.097+.021*chest;
        if(d.y>0)ry+=.018*std::exp(-std::pow((s-.56)/.21,2.));
        rx+=(.064-rx)*taper;ry+=(.059-ry)*taper;
        double extra=gap+.009;
        if(d.y>0. && s>=.15 && s<=.95){
            double strap=-1.21+2.08*((s-.011)/.909);
            extra+=.022*ease((.39-std::abs(std::atan2(d.x,d.y)-strap))/.244);
        }
        rx+=extra;ry+=extra;
        const double r2=d.x*d.x/(rx*rx)+d.y*d.y/(ry*ry);
        if(r2<1. && q.z<.085){
            const V move=r2>1.e-10?V{d.x,d.y,0}*(1./std::sqrt(r2)-1.):outward*rx;
            q=q+move;maximum=length(move);
        }
        auto capsule=[&](V a,V b,double start,double end){
            V ab=b-a;
            double t=clip(dot(q-a,ab)/std::max(1.e-10,dot(ab,ab)));
            V delta=q-a-ab*t;
            double r=start+(end-start)*t+gap;
            if(dot(delta,delta)>=r*r)return;
            double n=length(delta);
            q=q+(n>1.e-8?delta/n:outward)*(r-n);
            maximum=std::max(maximum,r-n);
        };
        for(const auto& side:f.arm){
            capsule({side[0].x*.39,-.012,-.023},side[0],.038,.057);
            capsule(side[0],side[1],.057,.051);
            capsule(side[1],side[2],.057,.039);
        }
        return maximum;
    }
    void project(const Frame& f,std::vector<V>& points)const{
        const double gap=.003+.5*paper.thickness;
        for(size_t i=0;i<points.size();++i){
            const auto& pin=pattern.vertices[i];
            if(!pin.mobile){points[i]=pin.initial;continue;}
            auto& q=points[i];
            if(!(pin.panel%2) && pin.u==0.){
                const double opening=std::abs(pin.initial.x)*.52;
                q.x=pin.side?std::max(q.x,opening):std::min(q.x,-opening);
            }
            contact(f,q,pin.normal,gap);
        }
    }
    // At the rounded strap a convex contact can pass through a triangle
    // whose three corners are clear. Resolve the interior against the
    // actual support. Spread each correction over the free barycentric
    // weights so pinned seams and the centred clasp cannot slide.
    void supportFaces(const Frame& f,std::vector<V>& points)const{
        const double edge=.125*paper.thickness;
        auto lift=[&](unsigned a,unsigned b,unsigned c){
            V p=(points[a]+points[b]+points[c])/3.;
            const double s=clip(1.-p.z/std::min(-.18,f.waist.z));
            if(p.y<=0.||s<.15||s>.95)return;
            const auto delta=p-f.waist*(1.-s);
            const double seam=-1.21+2.08*((s-.011)/.909);
            if(std::abs(std::atan2(delta.x,delta.y)-seam)>.58)return;
            V hit=p;
            if(contact(f,hit,{0.,1.,0.},edge)<=0.)return;
            const double ma=pattern.vertices[a].mobile,mb=pattern.vertices[b].mobile,mc=pattern.vertices[c].mobile;
            const double total=ma+mb+mc;
            if(total<=0.)return;
            const V step=(hit-p)*(3./total);
            points[a]=points[a]+step*ma;points[b]=points[b]+step*mb;points[c]=points[c]+step*mc;
        };
        for(int panel:{0,2})for(int r=1;r<rows;++r)for(int i=1;i<cols;++i){
            auto a=at(panel,i-1,r-1),b=at(panel,i,r-1),c=at(panel,i-1,r),d=at(panel,i,r);
            // Both diagonals can occur under the two render subdivisions.
            lift(a,b,c);lift(b,c,d);lift(a,b,d);lift(a,c,d);
        }
    }
    void elastic(bool reverse,double wet){
        constexpr double compliance[]={.000002,.000003,.000010,.00038,0.};
        for(size_t k=0;k<pattern.links.size();++k){
            const size_t i=reverse?pattern.links.size()-k-1:k;
            const auto& e=pattern.links[i];
            const double a=pattern.vertices[e.a].mobile,b=pattern.vertices[e.b].mobile;
            if(a+b<=0.)continue;
            const V edge=pos[e.a]-pos[e.b];
            const double len=length(edge);
            if(len<1.e-9)continue;
            const double alpha=compliance[unsigned(e.type)]*(1.+.36*wet)/(dt*dt);
            double change=(e.natural-len-alpha*lambda[i])/(a+b+alpha);
            lambda[i]+=change;
            V correction=edge*(change/len);
            pos[e.a]=pos[e.a]+correction*a;pos[e.b]=pos[e.b]-correction*b;
        }
    }
    void weave(bool reverse){
        constexpr double gain=1.83;
        for(size_t k=0;k<yarns.size();k++){
            const auto& e=yarns[reverse?yarns.size()-1-k:k];
            const V d=pos[e.j]-pos[e.i];
            const double r2=dot(d,d);
            if((r2<=e.upper*e.upper && r2>=e.lower*e.lower)||r2<1.e-18)continue;
            const double len=std::sqrt(r2);
            const double error=len-(len>e.upper?e.upper:e.lower);
            const V move=d*(error*gain/len);
            pos[e.i]=pos[e.i]+move*e.a;pos[e.j]=pos[e.j]-move*e.b;
        }
    }
    void step(const Frame& f){
        const V gravity=f.pose.r.local({0,0,-9.81});
        const V air=f.pose.r.local(f.wind);
        predicted=pos;
        for(size_t i=0;i<pos.size();++i){
            const auto& v=pattern.vertices[i];
            if(!v.mobile)continue;
            V& x=pos[i];
            V carry=(f.world(x)-last.world(x))/dt;
            V acceleration=f.pose.r.local(bounded(transport[i]-carry,1.7))/(dt*f.scale);
            transport[i]=carry;
            V relative=bounded(air-f.pose.r.local(carry)-velocity[i]*f.scale,10.);
            // Incident pressure uses the current tangent plane. The body
            // shelters the leeward panels, especially close to the clasp.
            const int c=int(std::round(v.u*(cols-1)));
            const int r=int(std::round(rowAt(v.v)));
            V across=predicted[at(v.panel,std::min(c+1,cols-1),r)]-
                     predicted[at(v.panel,std::max(0,c-1),r)];
            V down=predicted[at(v.panel,c,std::min(r+1,rows-1))]-
                   predicted[at(v.panel,c,std::max(0,r-1))];
            V n=unit(cross(across,down));
            double pressure=dot(n,relative);
            const double exposed=dot(v.normal,air)>.0?.21+.49*v.v:1.;
            V load=(relative*.48+n*(pressure*std::abs(pressure)*.61))*exposed;
            const double keep=45.+(1.-v.v)*(1.-v.v)*240.;
            V force=(gravity+load/(1.+.64*f.wet))/f.scale+acceleration+(v.initial-x)*keep;
            x=x+bounded(velocity[i]*(dt*(.91-.08*f.wet))+force*(dt*dt*v.mobile),.047);
        }
        neural.apply(pattern,pos,.0018);
        std::fill(lambda.begin(),lambda.end(),0.);
        for(int k=0;k<6;k++){
            elastic(k&1,f.wet);
            if(k==1 || k==4 || k==5)project(f,pos);
        }
        // Give each direction a continuous pass so that shoulder contact
        // propagates to the opposite edge before we reverse the sweep.
        constexpr int passes=72;
        for(int k=0;k<passes;k++){
            weave(k<passes/2);
            if(k%4==3)project(f,pos);
        }
        supportFaces(f,pos);
        for(size_t i=0;i<pos.size();++i)
            velocity[i]=bounded((pos[i]-predicted[i])/dt,1.75);
        last=f;++steps;
    }
    void reset(){
        stamp=-1.;clock=0.;steps=0;ready=false;display.clear();
        for(size_t i=0;i<pos.size();++i){
            pos[i]=pattern.vertices[i].initial;velocity[i]={};transport[i]={};
        }
        neural.reset(pattern);
    }
    bool advance(const people::BodyPose& p,double time,V wind={},double wetness=0.){
        if(!std::isfinite(time+wetness+wind.x+wind.y+wind.z+p.scale) || p.scale<.1)return false;
        auto finite=[](V q){return std::isfinite(q.x+q.y+q.z);};
        if(!play::valid(p.chest)||!finite(p.neck)||!finite(p.waist))return false;
        for(int side:{0,1})if(!finite(p.shoulder[side])||!finite(p.elbow[side])||!finite(p.wrist[side]))return false;
        if(nodes.empty()&&!cut(Cut{}))return false;
        const auto frame=Frame::read(p,wind,wetness);
        const double elapsed=time-stamp;
        if(!ready||elapsed<0.||elapsed>.25||length(frame.pose.p-shown.pose.p)>.8||
           dot(frame.pose.r.y,shown.pose.r.y)<.35||std::abs(frame.scale-shown.scale)>.00001){
            reset();
            shown=last=frame;stamp=time;ready=true;
            step(frame);return true;
        }
        if(elapsed==0.)return true;
        clock+=elapsed;
        while(clock+1.e-10>=dt){
            clock=std::max(0.,clock-dt);
            step(Frame::between(shown,frame,clip(1.-clock/elapsed)));
        }
        // A 90 Hz display may draw between 60 Hz steps. Advance the
        // visible surface only, then reproject it onto the current sleeves.
        // Both eyes and the hair read this same view, never its own clock.
        display.clear();
        if(clock>1.e-9){
            display=pos;
            for(size_t i=0;i<pos.size();i++)
                display[i]=display[i]+bounded(velocity[i]*clock,.008);
            project(frame,display);supportFaces(frame,display);
        }
        shown=frame;stamp=time;return true;
    }
};
} // namespace ain::wear
