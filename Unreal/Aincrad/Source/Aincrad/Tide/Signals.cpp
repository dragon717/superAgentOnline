#include "Clay.h"
namespace ain::tide {
namespace {
V surf(const State& s,V p,double lift=.0){
    const double floor=s.stand(p),waterline=water(p);
    double rise=0.;
    if(waterline>floor)for(const auto& w:s.swell.active){
        rise+=ain::water::height(w,gap(p,w.at),s.time()-w.born);
    }
    p.z=std::max(floor,waterline+std::clamp(rise*1.17,0.,1.38))+lift;
    return p;
}
void cairn(Clay& m,Frame f,double h,double r,int seed){
    const int count=std::max(2,int(h/.87));
    for(int k=0;k<count;k++){
        const double span=h/count;
        auto g=f.moved(0,0,(k+.5)*span).yawed(.08*std::sin(k*2.769+seed));
        double sz=r*(1.98-.31*k/count);
        if(k==0||k==count-1)sz*=1.17;
        m.box(g,{sz,sz,span*.984},shade(0xc2bfb1,.79+.20*hash01(k+seed*7)));
        if(k==count-2)m.box(g.moved(0,0,.09),{sz+.05,sz+.05,.136},brass);
    }
}
void bell(Clay& m,Frame f,double h,double t,bool intact){
    for(double j:{-1.,1.}){
        auto side=f.moved(j*1.06,0,0);
        m.box(side.moved(0,0,.23),{.67,.69,.73},slate);
        m.box(side.moved(0,0,h*.5),{.264,.34,h},0x64594d);
        for(int i=0;i<3;i++)m.box(side.moved(0,0,.67+i*1.2),{.313,.41,.165},gold);
        m.beam(side.at(0,0,h-.97),side.at(-j*.98,0,h),.18,.2,brass);
    }
    m.box(f.moved(0,0,h),{3.26,.44,.28},slate);
    m.box(f.moved(0,0,h+.212),{3.36,.505,.134},gold);
    for(int i=0;i<2;i++){
        auto a=f.moved((i?1.:-1.)*1.29,-.19,h-.44);
        m.tube(a.o,a.at(0,0,-.87),.035,.027,brass,6);
        m.ridge(a.at(-.088,0,-.76),a.at(.088,0,-.76),a.at(0,.18*std::sin(t*1.8),-1.20),a.y,.025,coral);
    }
    Frame b=f.moved(0,0,h-.112).rolled(intact&&t>=0?.71*std::sin(t*6.71)*std::exp(-t*.79):0.);
    const V base=b.at(0,0,-1.31);
    m.tube(b.o,b.at(0,0,-.44),.12,.17,brass,8);
    m.tube(b.at(0,0,-.28),b.at(0,0,-.58),.22,.46,0xd5a75a,18);
    m.tube(b.at(0,0,-.56),base,.46,.61,0xa77745,18);
    m.tube(base,b.at(0,0,-1.49),.62,.79,0xd49d52,18);
    m.tube(b.at(0,0,-1.49),b.at(0,0,-1.52),.79,.81,gold,18);
    m.tube(b.at(0,0,-1.52),b.at(0,0,-1.54),.77,.73,0x463932,18);
    m.tube(b.at(0,0,-.85),b.at(0,0,-.92),.53,.56,ivory,18,.16);
    m.tube(base,b.at(0,0,-1.84),.077,.077,0x583e2b,8);
    m.oval(b.moved(0,0,-1.88),{.16,.16,.22},0xebb959,10,6,.21);
    for(int i=0;i<2;i++){
        V prev=b.at(0,0,-1.91);
        for(int j=1;j<8;j++){
            V end=b.at(std::sin(t*2.47+j*.82)*.073+i*.055,-.11*j,-1.91-.13*j);
            m.tube(prev,end,.043,.045,i?gold:0xb35131,5);prev=end;
        }
    }
}
void renderObjects(Clay& m,const State& s){
    const double now=s.time();
    for(int i=0;i<int(s.objects.size());i++){
        const auto& o=s.objects[i];Frame f{o.p};
        if(o.kind==PropKind::Rock){
            if(!o.intact())continue;
            m.oval(f.moved(0,0,o.height*.32).yawed(i*1.3).tilted(.27),
                  {o.radius*1.13,o.radius,o.height*.68},0x7f898a,9,5);
            m.oval(f.moved(.48*o.radius,-.13,o.height*.65).tilted(.23),{o.radius*.71,o.radius*.89,o.height*.39},0xa4a69f,7,4);
            continue;
        }
        double h=o.height;
        if(!o.intact()){
            const double age=o.settled?5.:now-o.broke;
            const double fraction=sat(age/(.89));
            const V top=o.p+o.fall*(h*.88);
            const double a=std::atan2(s.ground(top)-o.p.z,h*.88);
            double fall=(pi*.5-a)*std::pow(fraction,1.66);
            double bounce=age-(.89);
            if(bounce>0)fall-=.117*std::abs(std::sin(12*bounce))*std::exp(-bounce*5.);
            f=f.moved(0,0,.17).yawed(angleOf(o.fall)).tilted(-fall);
            m.tube(o.p,o.p+up*.34,o.radius*1.17,o.radius*.93,0x625951);
        }
        if(o.kind==PropKind::Bell)bell(m,f.yawed(-.72),h,s.lureIndex==i?now-s.lastBell:-1.,o.intact());
        if(o.kind==PropKind::Pillar)cairn(m,f,h,o.radius,i);
        if(o.kind==PropKind::Post){
            m.tube(f.o,f.at(0,0,h),o.radius,o.radius*.83,0x806c55,8);
            for(int j=0;j<2;j++)m.tube(f.at(0,0,h-.47+j*.21),f.at(0,0,h-.29+j*.21),o.radius,o.radius,gold,8);
        }
    }
}
}
void traceGround(Clay& m,const State& s,V p,double r,double width,Ink color,double glow,double begin,double end,int n){
    auto edge=[&](int i,double out){return surf(s,p+bearing(begin+(end-begin)*i/n)*(r+out),.102);};
    V a=edge(0,0),b=edge(0,width);
    for(int i=1;i<=n;i++){
        V c=edge(i,width),d=edge(i,0);m.quad(a,b,c,d,color,glow);a=d;b=c;
    }
}
namespace {
void impact(Clay& m,const State& s,const Ripple& r){
    const double t=s.time()-r.at;const bool wet=r.type==1;
    if(t<0 || wet)return;
    if(r.type==2){
        if(t<1.8){
            for(int i=0;i<3;i++)if(t>.22*i)traceGround(m,s,r.p,(t-i*.22)*5.14,.12*(1.-t/1.86),0xffcf70,.64,0,2*pi,36);
        }
        return;
    }
    const double power=r.energy;
    if(t>1.73)return;
    int n=r.type==3?38:(power>.95?28:11);
    for(int i=0;i<n;i++){
        int seed=int(r.at*1240)+i*41;
        V side=bearing(hash01(seed+4)*pi*2.);
        const double speed=(1.4+hash01(seed+6)*4.1)*power;
        double speedZ=(1.47+hash01(seed+9)*4.53)*power;
        if(r.type==3)speedZ*=.78;
        const double z=speedZ*t-4.905*t*t;
        if(z<0)continue;
        V p=r.p+side*(speed*t+.47)+up*z;
        if(p.z<s.ground(p))continue;
        double radius=(.049+hash01(seed+32)*.145)*power*(1.-sat(t/1.73));
        if(r.type==3){
            V dir=unit(side*speed+up*(speedZ-t*9.81));
            m.tube(p-dir*radius*2.3,p+dir*radius*2.3,radius*.63,radius*.24,0xffbc73,4,.87);
        }else{
            m.box(Frame{p}.yawed(i*1.7+t*2.1).tilted(t*4.2),{radius*1.6,radius,radius*1.6},i%3?0x99887a:0x6d716e);
        }
    }
}
}
void effects(Clay& m,const State& s){
    const double now=s.time();
    renderObjects(m,s);
    for(auto& b:s.beasts){
        // The skinned meshes are submitted once by the viewport adapter.
        if(b.mode==Mode::Attack&&b.carrier()){
            const double r=s.wave(b),p=sat(b.age*5)*sat((1.-b.age)*6);
            traceGround(m,s,b.slam,r,.41*p,0xf5cd8a,.57*p,0,pi*2,86);
            if(r>1.)traceGround(m,s,b.slam,r-.87,.175*p,0xf5e7c6,.29*p,0,pi*2,74);
            for(int j=0;j<52;j++){
                const V k=bearing(j*2*pi/52);
                V pt=surf(s,b.slam+k*r);
                m.ridge(pt,pt+k*.41,pt+up*(p*(.21+.69*hash01(j+12)))-k*.17,perpendicular(k),.11,0xe8dec1,.15);
            }
        }
        if(b.mode==Mode::Brace&&b.committed){
            if(b.carrier()){
                const double a=b.wind(),radius=2.1+2.24*(1-a);
                traceGround(m,s,b.slam,radius,.28,coral,.53);
                // A narrow vertical lip stays legible against a bright water
                // reflection at the player's low grazing angle. It is part
                // of the world, occluded by feet and never drawn over them.
                for(int k=0;k<48;++k){
                    const V u=surf(s,b.slam+bearing(2*pi*k/48)*radius,.115);
                    const V v=surf(s,b.slam+bearing(2*pi*(k+1)/48)*radius,.115);
                    const double h=.058+.065*a;
                    m.quad(u,v,v+up*h,u+up*h,0xff8231,.46);
                }
                for(int i=0;i<9;i++){
                    V e=surf(s,b.slam+bearing(i*.698)*1.62);
                    e.z+=.53*std::sin(a*8.94+i)+.6;
                    m.oval(Frame{e},{.157,.157,.23},0xb9b5a0,5,3);
                }
            }else{
                for(int sign:{-1,1}){
                    V previous=surf(s,b.p+b.lock*12.+b.side()*(sign*2.76),.13);
                    for(int i=0;i<18;i++){
                        V p=surf(s,b.p+b.lock*(13.+i*.86)+b.side()*(sign*2.76),.14);
                        if(i%4!=3)m.tube(previous,p,.077,.043,teal,5,.53);
                        previous=p;
                    }
                }
            }
        }
    }
    for(const auto& r:s.rings)impact(m,s,r);
    if(s.pebble.span>0){
        const double spin=s.pebble.age*11.;
        m.oval(Frame{s.pebble.p}.rolled(spin).yawed(.61*spin),{.071,.055,.042},0x9a8d76,8,4);
    }
    if(s.lureUntil>now){
        const double age=now-s.noiseAt;
        const double v=std::fmod(age*.86,1.);
        const double distance=length(s.lure-s.player.eye());
        if(s.lureIndex==-2){
            // The sound and moving water locate a close impact. A slim,
            // broken amber arc still reads at range during the lure window.
            const double far=smooth((distance-1.3)/11.);
            const double life=far+(1.-far)*(1.-smooth((age-.27)/.52));
            if(life>.04){
                const double radius=(.116+far*.71)*(1.+v*.54);
                for(int i=0;i<4;i++){
                    const double a=i*pi*.5+.29;
                    traceGround(m,s,s.lure,radius,(.0035+.041*far)*life,0xd8bb80,.21*life,
                                a,a+.47+.47*far,7);
                }
            }
        }else{
            traceGround(m,s,s.lure,1.+v*3.54,.091+.107*(1-v),0xf3ae49,.55,0,pi*2,34);
            if(distance>3.5)m.oval(Frame{s.lure+up*.3},{.13,.13,.22},0xffba53,8,4,.48);
        }
    }
}
} // namespace ain::tide
