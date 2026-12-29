#pragma once
#include "People/TownHair.h"
#include "People/CourierDress.h"

namespace ain::people::town {
struct Costume {
    using Finish=tailoring::Finish;
    tailoring::Cutter cut;
    const BodyPose& p;
    Local id;
    const Identity& m;
    double time;
    bool fine;
    double scale;
    const Finish trim,outer,lining;
    Costume(Mesh& dest,const BodyPose& pose,Local who,double stamp,bool detailed):
       cut{dest,pose,lady(who)?1:who==Local::Warden?0:2,detailed,pose.scale},
       p(pose),id(who),m(style(who)),time(stamp),fine(detailed),scale(pose.scale),
       trim{m.trim,.40f,.54f},outer{m.coat,.75f},lining{m.shirt,.75f}{
        cut.bespoke=true;
        if(who==Local::Courier)cut.courierSkin=m.skin;
        cut.withApron=who==Local::Smith||who==Local::Potter;
        cut.withPouch=who==Local::Courier||who==Local::Scout||who==Local::Orchard;
        cut.hide={m.sash,.63f};cut.welt=trim;cut.skirt={m.panel,.73f};
        cut.wool=who==Local::Potter||who==Local::Warden?outer:lining;
        cut.shirt=lining;cut.brass=trim;
        cut.dark={tailoring::tint(m.sash,.66),.71f};
    }
    V upper(V local)const{return p.neck+p.chest.world(local)*scale;}
    V neckAxis(double t)const{
        const V base=upper({0,.001,-.064}),top=headPoint(p,{0,-.070,-.049});
        return tailoring::between(base,top,t)+p.chest.y*(.004*std::sin(t*pi));
    }
    void neck(const FaceBase* owner=nullptr){
        if(owner&&owner->continuousNeck(id,fine))return;
        const auto& size=dimensions[int(id)];
        const int first=int(cut.mesh.vertices.size());
        // The root blends into the shoulders. Each pair of ridges follows
        // the sternocleidomastoid from the clavicle up behind the jaw.
        cut.cut(fine?36:18,12,{m.skin,.55f},[&](double u,double t){
            const double a=u*2*pi,x=std::cos(a),y=std::sin(a);
            const double base=1.-smooth((t-.23)/.49),mastoid=smooth((t-.65)/.35);
            const double ridge=gauss((std::abs(x)-(.28+.65*t))/.18)*std::max(y,0.)*std::sin(t*pi);
            const double width=.845+.52*base+.084*mastoid;
            const double depth=.856+.21*base+.071*mastoid;
            const V ring{x*(size.neckX*width+.0027*ridge),y*(size.neckY*depth+.0021*ridge),0};
            return neckAxis(t)+tailoring::between(p.chest.world(ring),p.skull.world(ring),smooth((t-.40)/.6)*.51);
        });
        for(size_t j=first;j<cut.mesh.vertices.size();++j){
            auto& v=cut.mesh.vertices[j];
            v.surface=SurfaceGroup::Skin;
            const V local=p.skull.local(v.position-p.eyes);
            v.color=tailoring::tint(m.skin,.96-.17*smooth((local.z+.155)/.068));
        }
    }
    void wrap(){
        if(hasMantle(id)){
            auto drape=[&](double u,double v,double lift){
                double a=pi*.5+2*pi*u,x=std::cos(a),y=std::sin(a);
                const double spread=smooth(v/.65);
                const double hem=.015*std::sin(a*5+v*3+time*.57)+.007*std::sin(a*14-v*3.);
                const bool guard=id==Local::Warden;
                double w=.067+(guard?.147:.182)*spread+.026*v+lift;
                const double front=std::max(.0,y);
                const double side=std::pow(std::abs(x),1.39);
                double along=.035-.02*front-.144*smooth(v)-.023*v;
                double shoulder=.051-.042*v-.164*smooth((v-.345)/.65);
                const double pin=side*(guard?.4:1.);
                double z=along+(shoulder-along)*pin+v*hem+.013*v*x;
                w+=v*(.008*std::sin(8.*a+time*.31)+.006*std::cos(13.*a-v*1.4));
                const double attachment=std::max(.0,front)*std::exp(-26.*(x-.115)*(x-.115));
                z+=.012*std::sin(a*8.+v*4.)*v+.041*attachment*smooth(v);
                double folds=.006*std::sin(a*14.+v*2.)*smooth(v/.37);
                return upper({w*x,(.071+.137*spread+lift+folds)*y,z+lift*.42});
            };
            auto panel=[&](double a,double b,double offset,Finish finish,int rows){
                cut.cut(fine?66:35,rows,finish,[&](double u,double v){return drape(u,a+(b-a)*v,offset);});
            };
            panel(0.,1.,0.,outer,fine?14:8);
            panel(.94,.973,.0026,trim,2);
            panel(.82,.838,.0032,trim,2);
            panel(.078,.106,.0027,trim,2);
            if(fine)for(int k=0;k<38;++k){
                auto at=[&](double q){return drape((k+q)/38.,.893-.043*std::sin(q*pi),.0048);};
                cut.rod(at(.03),at(.5),.0015,trim);cut.rod(at(.5),at(.95),.0015,trim);
            }
            const V clasp=drape(.025,.378,.018);
            cut.pad(clasp,p.chest,.025,.007,.026,trim,.98,12);
            cut.pad(clasp+p.chest.y*.006,p.chest,.016,.008,.017,{m.panel,.35f},1.,12);
            if(id==Local::Warden||id==Local::Scout){
                V mark=drape(.131,.727,.014);
                for(int i=0;i<8;++i){
                    double phi=2*pi*i/8;
                    auto d=p.chest.x*std::cos(phi)+p.chest.z*std::sin(phi);
                    cut.rod(mark,mark+d*(i%2?.021:.035),.0038,trim);
                }
                cut.pad(mark,p.chest,.013,.01,.013,{0x6385ae,.33f,.4f},.69,10);
            }
        }else lapels();
    }
V cloth(double angle,double t,double air=.0)const{
        const double x=std::sin(angle),y=std::cos(angle);
        const double chest=std::sin(pi*t),top=smooth((t-.786)/.214),f=smooth(t*2.);
        const double female=lady(id)?1.:0.;
        double width=.156-.022*female+.022*chest+.041*smooth((t-.45)/.33);
        double depth=.108-.011*female+.021*chest+.018*female*gauss((t-.56)/.21)*std::max(.0,y);
        width+=(.062-width)*smooth((t-.835)/.165);depth+=(.057-depth)*top;
        const double fold=.009*std::sin(angle*9+3*t)*gauss((t-.14)/.32)+.0032*std::sin(angle*12+t*7)
                         +.0046*std::sin(t*41+angle*4)*chest+.003*std::sin(angle*18+7*t)*smooth(t/.21);
        V local{x*(width+fold+air),y*(depth+fold+air),-.016*x*x*smooth((t-.69)/.27)};
        return tailoring::between(p.waist,p.neck,t)+tailoring::between(p.pelvis.world(local),p.chest.world(local),f)*scale;
    }
    void collar(int n,bool loose){
        constexpr double tau=2*pi;
        // Collar cut from this resident's measured shoulder-to-neck opening.
        // The top follows the neck axis gently. The sewn lower edge belongs
        // to the chest. The inner return covers the seam from above.
        const auto& size=dimensions[int(id)];
        const auto pivot=(p.shoulder[0]+p.shoulder[1])*.5;
        const double low=dot(neckAxis(0.)-pivot,p.chest.z);
        const double high=dot(neckAxis(1.)-pivot,p.chest.z);
        const bool upright=id==Local::Warden||id==Local::Scout||id==Local::Herbalist;
        const bool ivory=id==Local::Orchard||id==Local::Smith;
        const Finish facing=ivory?Finish{0xede1cf,.73f}:id==Local::Herbalist?Finish{0x7194ad,.66f}:
            id==Local::Bard?Finish{0x826482,.69f}:upright?Finish{tailoring::tint(m.coat,.84),.68f}:outer;
        auto upperEdge=[&](double a,double t,double extra){
            const double x=std::sin(a),y=std::cos(a);
            const double notch=std::pow(std::max(0.,y),loose?5.:2.4);
            const double rise=size.collarStand+(size.collarFront-size.collarStand)*notch;
            const double onNeck=std::clamp((rise-low)/std::max(.09,high-low),.19,.84);
            const double margin=(upright?.008:loose?.016:.012)+extra;
            const V target=neckAxis(onNeck)+p.chest.world({x*(size.neckX+margin),y*(size.neckY+margin+.004),0.});
            // Seat the lower fold on the shirt neckline, above the lapels.
            const auto foot=cloth(a,.966,.017+extra);
            const double bulge=std::sin(pi*t)*(.003+.003*gauss(x/.52));
            return tailoring::between(foot,target,t)+p.chest.world({x*bulge,y*bulge,0.});
        };
        cut.cut(n,9,facing,[&](double u,double t){return upperEdge(u*tau,t,.003);});
        cut.cut(n,2,facing,[&](double u,double t){
            return tailoring::between(upperEdge(u*tau,0.,.003),cloth(u*tau,.963,.0),t);
        });
        if(id==Local::Potter || id==Local::Herbalist || id==Local::Bard){
            // One overfold travels around the back into the diagonal lapel.
            cut.cut(n,2,trim,[&](double u,double t){
                const double a=u*tau;
                return upperEdge(a,.39+.042*t+.18*std::sin(a),.0049);
            });
        }
        cut.cut(n,2,ivory?Finish{0xcab492,.64f}:trim,[&](double u,double t){return upperEdge(u*tau,.946+.054*t,.0047);});
        cut.cut(n,4,lining,[&](double u,double t){
            const double a=u*tau;
            return tailoring::between(upperEdge(a,1.,.003),upperEdge(a,.83,-.006),t);
        });
        if(upright){
            const double v=.82;
            auto centre=upperEdge(0.,v,.009);
            cut.pad(centre,p.chest,.010,.0035,.010,trim,.84,fine?12:7);
            cut.pad(centre+p.chest.y*.0034,p.chest,.006,.002,.006,{m.panel,.33f,.25f},1.,8);
        }
    }
    void garment(){
        constexpr double tau=2*pi;
        const bool apron=id==Local::Potter||id==Local::Smith;
        const bool loose=id==Local::Orchard||id==Local::Bard;
        int n=fine?56:24;
        auto baseColor=(id==Local::Smith||id==Local::Potter||id==Local::Warden)?outer:lining;
        cut.cut(n,fine?31:12,baseColor,[&](double u,double t){return cloth(u*tau,t);});
        if(id!=Local::Courier)collar(n,loose);
        if(apron){
            Finish leather{m.sash,.63f};
            auto bib=[&](double u,double t,double f){return cloth((u-.5)*(1.9-.81*t),t*.69,.012+f);};
            cut.cut(20,14,leather,[&](double u,double v){return bib(u,v,.0);},false);
            cut.cut(20,2,cut.dark,[&](double u,double v){return bib(u,.946+.054*v,.002);},false);
            for(double side:{-1.,1.}){
                auto suspender=[&](double u,double t){
                    double a=side*(.385+.44*t+.073*(u-.5));
                    return cloth(a,.641+.345*t,.018);
                };
                cut.cut(4,17,leather,suspender,false);
                auto buckle=suspender(.5,.078);
                cut.pad(buckle,p.chest,.012,.005,.016,trim,.41,10);
                cut.pad(buckle+p.chest.y*.004,p.chest,.008,.002,.012,cut.dark,.57,8);
            }
            for(int j=0;j<16;++j)cut.rod(bib(.07+.055*j,.962,.004),bib(.099+.055*j,.962,.004),.00086,trim);
        }
        if(id==Local::Courier||id==Local::Scout){
            auto strap=[&](double u,double t,double extra){
                return cloth(-1.21+2.08*t+.277*(u-.5),.011+.909*t,.017+extra);
            };
            cut.cut(6,22,cut.hide,[&](double u,double t){return strap(u,t,0.);},false);
            for(double edge:{.09,.91})cut.cut(2,22,trim,[&](double u,double t){return strap(edge+.021*u,t,.002);},false);
            V button=strap(.5,.46,.004);cut.pad(button,p.chest,.024,.008,.031,trim,.32,12);
            cut.pad(button+p.chest.y*.005,p.chest,.019,.005,.024,cut.hide,.34);
        }
    }
    void lapels(){
        for(double side:{-1.,1.}){
            auto lapel=[&](double u,double t,double over){
                double opening=.115+.31*smooth((t-.48)/.38);
                if(id==Local::Herbalist||id==Local::Potter)opening=-.17+.621*t;
                double fall=std::sin(pi*t);
                double angle=side*(opening+(.823-.237*t+.093*fall)*u);
                if(id==Local::Smith)angle+=.14*side;
                return cloth(angle,.033+.946*t,(id==Local::Smith?.016:.012)+over+.003*std::sin(pi*u)+.011*fall*u);
            };
            Finish broad=id==Local::Potter?Finish{0x225759,.71f}:id==Local::Smith?Finish{0x6c2820,.72f}:outer;
            if(id!=Local::Smith)cut.cut(9,20,broad,[&](double u,double t){return lapel(u,t,.0);},false);
            if(id==Local::Smith)continue;
            cut.cut(3,22,trim,[&](double u,double t){return lapel(.033*u,t,.0025);},false);
            cut.cut(2,20,cut.dark,[&](double u,double t){return lapel(.082+.031*u,t,.0025);},false);
            if(fine)for(int j=0;j<5;++j){
                double s0=.272+j*.133;
                auto knot=[&](double u,double t){
                    return lapel(.212+.057*std::sin(t*pi)+u,s0+.127*t,.0037);
                };
                for(int l=0;l<5;++l)cut.rod(knot(.0,.2*l),knot(.0,.2*(l+1)),.001,trim);
                for(double f:{-1.,1.}){
                    auto bud=knot(f*.104,.586+.203*f);
                    cut.rod(knot(.0,.36+.143*f),bud,.0011,trim);
                    cut.pad(bud,p.chest,.0034,.002,.0062,trim,.86,6);
                }
            }
        }
    }
    void make(wear::CourierMantle* saved=nullptr,V wind={},double rain=0.,const FaceBase* owner=nullptr){
        cut.dress();neck(owner);garment();
        if(id!=Local::Courier){wrap();return;}
        // Pose-only visitors get a fresh fitting. A live resident keeps one
        // state across views and LOD changes, separate from the GM controls.
        wear::CourierMantle fitting;
        auto& mantle=saved?*saved:fitting;
        if(mantle.advance(p,time,wind,rain))CourierDress(cut,mantle).make();
    }
};
}
