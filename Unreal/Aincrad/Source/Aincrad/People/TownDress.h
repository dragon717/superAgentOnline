#pragma once
#include "People/TownHair.h"
#include "Play/AF/ResidentWear.h"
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
    const ShoulderFrame bind;
    Costume(Mesh& dest,const BodyPose& pose,Local who,double stamp,bool detailed):
       cut{dest,pose,lady(who)?1:who==Local::Warden?0:2,detailed,pose.scale},
       p(pose),id(who),m(style(who)),time(stamp),fine(detailed),scale(pose.scale),
       trim{afedit::workwear[int(who)]->trim,.40f,.54f},outer{m.coat,.75f},lining{m.shirt,.75f},bind(p,who){
        cut.bespoke=true;
        cut.clavicle=bind.axes0;
        cut.capHeight=bind.fit.outer+.008;
        cut.workwear=afedit::workwear[int(who)];
        cut.vambraces=who==Local::Scout||who==Local::Smith;
        cut.openRobe=who==Local::Bard;
        cut.drapedShoulder=who==Local::Scout;
        if(who==Local::Courier)cut.courierSkin=m.skin;
        cut.withApron=who==Local::Smith||who==Local::Potter;
        cut.withPouch=who==Local::Courier||who==Local::Scout||who==Local::Orchard;
        cut.hide={m.sash,.63f};cut.welt=trim;cut.skirt={m.panel,.73f};
        cut.wool={cut.workwear->sleeve,.78f};
        cut.shirt=lining;cut.brass={cut.workwear->trim,.41f,.58f};
        cut.dark={tailoring::tint(cut.workwear->leather,.66),.71f};
    }
    V upper(V local)const{return p.neck+p.chest.world(local)*scale;}
    V neckAxis(double t)const{
        const V base=upper({0,.001,-.064}),top=headPoint(p,{0,-.070,-.049});
        return tailoring::between(base,top,t)+p.chest.y*(.004*std::sin(t*pi));
    }
    void neck(const FaceBase* owner=nullptr){
        if(owner&&owner->continuousNeck(fine))return;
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
    // Mount the shoulder panels on the actual shoulder and spine, leaving
    // the front of each arm free for a weapon or the telescope.
    void mantle(V wind){
        const bool guard=id==Local::Warden;
        const Finish fabric{guard?0x243864u:0x253e30u,.83f};
        const Finish hem{guard?0x9f7b42u:0xb79760u,.43f,.37f};
        const double air=std::clamp(dot(wind,p.pelvis.x)*.018,-.095,.095);
        auto panel=[&](double u,double v,double extra){
            const double k=2.*u-1.;
            const double wave=std::sin(17.*u+2.6*v)+.36*std::sin(39.*u-v);
            if(guard){
                const V collar=upper({.06+.151*u,-.052-.037*std::sin(pi*u),.018-.035*u});
                const V high=upper({.028+.291*u,-.184+.04*u+.017*wave,-.171+.026*u});
                const double shift=std::sin(time*.89+.75*u)+.28*std::sin(2.74*time-u);
                const V low=p.hip+p.pelvis.world({.016+.431*u+air+.021*shift,
                    -.237+.074*u+.046*wave+.018*shift-extra,
                    -.557+.317*u-.094*std::sin(pi*u)+.028*wave})*scale;
                const double turn=1.-v;
                const V shoulder=tailoring::between(collar,high,std::min(1.,v/.24));
                const V body=tailoring::between(high,low,(v-.24)/.76);
                return tailoring::between(shoulder,body,smooth((v-.12)/.21))
                    -p.chest.y*((extra*turn+.063*std::sin(v*pi))*scale);
            }
            const double arch=std::sin(u*pi),angle=pi*.626*k;
            const double lateral=std::sin(angle),rear=std::cos(angle);
            const double spread=smooth(v/.77);
            const double width=.068+.212*spread+.008*v;
            const double rise=.037+.021*std::sin(pi*v)-(.119+.175*arch)*smooth(v);
            const double outside=std::pow(std::abs(k),4.);
            const double raised=smooth(dot(p.elbow[k<0?0:1]-p.shoulder[k<0?0:1],p.chest.y)/.234);
            const double ripple=.012*wave*spread+.006*std::sin(2.*time+4.*k)*v;
            const double shift=outside*v*raised;
            // A short scalloped back, with armholes open in front. Scoop
            // out the inner edge when an upper arm comes up under it.
            return upper({width*lateral+air*.12*v,
                -(.078+.118*spread+extra+.011*wave*spread)*rear-.044*shift,
                rise+.009*outside*v+.038*shift+ripple+.38*extra});
        };
        const int n=fine||guard?40:22,m0=fine||guard?18:10;
        cut.cut(n,m0,fabric,[&](double u,double v){return panel(u,v,0.);},false);
        for(double a:{.885,.963})cut.cut(n,1,hem,[&](double u,double v){return panel(u,a+.019*v,.004);},false);
        for(double edge:{.0,.989})cut.cut(1,m0,hem,[&](double u,double v){return panel(edge+.011*u,v,.004);},false);
        if(guard){
            if(fine)for(double side:{.088,.901})
                cut.sprig([&](double u,double v){return panel(side+.254*u,.86-.56*v,.006);},13,hem);
            return;
        }
        // Embroider the compass on the actual curved back rather than on
        // a floating disk. Its points remain attached as the cape flexes.
        for(int ray=0;ray<12;++ray){
            const double a=ray*pi/6.,reach=ray%3==0?.228:.134;
            cut.cut(2,5,hem,[&](double u,double v){
                const double width=(u-.5)*(.056-.053*v);
                const double x=.5+.4*(std::cos(a)*reach*v-std::sin(a)*width);
                const double y=.652+std::sin(a)*reach*v+std::cos(a)*width;
                return panel(x,y,.009+.004*std::sin(u*pi));
            },false);
        }
        const V gem=panel(.5,.652,.013);
        cut.pad(gem,p.chest,.014,.012,.014,{0x81a788,.38f,.3f},1.,10);
        for(double sign:{-1.,1.}){
            auto facing=[&](double u,double v,double extra){
                const double a=sign*(.017+u*(1.51-.33*v)+.38*v);
                const V chest=cloth(a,.974-(.451-.276*u)*v,.032+extra);
                const double ease=smooth((u-.56)/.44);
                const V fold=panel(sign>0.?1.:0.,v,extra);
                return tailoring::between(chest,fold,ease)+p.chest.z*(.047*std::sin(ease*pi)*scale);
            };
            cut.cut(fine?18:10,11,fabric,[&](double u,double v){return facing(u,v,.0);},false);
            cut.cut(15,2,hem,[&](double u,double v){return facing(u,.933+.032*v,.003);},false);
        }
        const auto pin=cloth(.0,.86,.028);
        cut.pad(pin,p.chest,.023,.009,.025,trim,.71,11);
        cut.pad(pin+p.chest.y*.007,p.chest,.014,.007,.017,{0x437464,.38f,.35f},.7,10);
    }
    void breastplate(){
        const Finish silver{0xa0acb9,.32f,.8f},blue{0x455570,.42f,.57f};
        const Finish white{0xc9d0d1,.41f,.70f};
        auto shell=[&](double u,double v,double height){
            const double a=(u-.5)*2.*pi;
            const double front=std::max(0.,std::cos(a));
            const double slope=.84-.156*std::pow(front,4.)+.056*std::sin(a)*std::sin(a);
            const double level=.011+slope*v;
            const double rib=.024*std::sin(pi*v)*std::pow(front,2.);
            const double ridge=.017*std::exp(-82.*a*a)*std::sin(pi*v);
            return cloth(a,level,.023+height+rib+ridge);
        };
        const int n=fine?46:26;
        cut.cut(n,fine?16:10,silver,[&](double u,double v){return shell(u,v,0.);});
        for(double h:{.046,.189,.326,.956}){
            cut.cut(n,1,blue,[&](double u,double v){return shell(u,h+.023*v,.0038);});
            cut.cut(n,1,white,[&](double u,double v){return shell(u,h+.023+.015*v,.0045);});
        }
        for(double sign:{1.,-1.}){
            auto wing=[&](double u,double v,double extra){
                const double a=.5+sign*(.006+.168*v);
                const double h=.344+.334*std::sin(v*pi*.8)+.018*u;
                return shell(a,h,extra);
            };
            cut.cut(3,18,blue,[&](double u,double v){return wing(u,v,.004);},false);
            cut.cut(1,18,white,[&](double u,double v){return wing(u+1.,v,.005);},false);
        }
        const V pin=cloth(.073,.771,.038);
        cut.pad(pin,p.chest,.031,.019,.034,trim,.65,12);
        cut.pad(pin+p.chest.y*.013,p.chest,.019,.013,.023,{0x507593,.3f,.53f},.68,12);
        for(int row=0;row<2;++row){
            auto link=[&](double t){
                const double a=.073+1.283*t;
                const double h=.771+.056*t-(.132+.128*row)*std::sin(pi*t);
                return cloth(a,h,.056+.023*std::sin(pi*t));
            };
            const int segments=fine?18:9;
            for(int i=0;i<segments;++i)cut.rod(link(i/double(segments)),link((i+1.)/segments),.0038,trim);
            if(fine)for(int i=1;i<segments;i+=2)cut.pad(link(i/double(segments)),p.chest,.006,.004,.005,trim,1.,6);
        }
    }
    double waistWidth()const{return lady(id)?.136:id==Local::Warden?.154:.168;}
    V cloth(double angle,double t,double air=.0)const{
        const double x=std::sin(angle),y=std::cos(angle);
        const double chest=std::sin(pi*t),top=smooth((t-.786)/.214),f=smooth(t*2.);
        const double female=lady(id)?1.:0.;
        const double waist=waistWidth();
        double width=waist+.021*chest+.043*smooth((t-.45)/.33);
        double depth=.108-.011*female+.021*chest+.018*female*gauss((t-.56)/.21)*std::max(.0,y);
        width+=(.062-width)*smooth((t-.835)/.165);depth+=(.057-depth)*top;
        const double fold=.006*std::sin(angle*9+3*t)*gauss((t-.14)/.32)+.0019*std::sin(angle*12+t*7)
                         +.0027*std::sin(t*41+angle*4)*chest+.0019*std::sin(angle*18+7*t)*smooth(t/.21);
        V local{x*(width+fold+air),y*(depth+fold+air),-.016*x*x*smooth((t-.69)/.27)};
        V result=tailoring::between(p.waist,p.neck,t)+tailoring::between(p.pelvis.world(local),p.chest.world(local),f)*scale;
        // The courier has a separately simulated, measured shoulder
        // yoke. Its shirt stays inside that support at all times.
        if(t<=.49||id==Local::Courier)return result;
        const double blend=smooth((t-.49)/.35);
        const double turn=smooth((t-.786)/.214);
        const auto& fit=bind.fit;
        const double crest=fit.halfSpan+.016;
        const double wx=crest+(fit.neck[3].radiusX+.011-crest)*turn;
        const double wy=.094+(fit.neck[3].radiusY+.010-.094)*turn;
        const double px=x*(wx+fold*.44+air*(1.-turn*.64));
        const double py=y*(wy+fold*.53+air*(1.-turn*.48))+fit.neck[3].centreY;
        const double edge=smooth((std::abs(px)-.71*fit.halfSpan)/(.39*fit.halfSpan));
        const double rise=bind.slope(px)+.008-.014*y*y-.013*edge;
        const double arc=std::max(0.,(.96-t)/.24);
        const double drop=(.046+.029*y*y)*arc*arc;
        const V goal=bind.world({px,py,rise-drop+air*(.23+.51*turn)});
        return tailoring::between(result,goal,blend);
    }
    void collar(int n,bool loose){
        constexpr double tau=2*pi;
        // Collar cut from this resident's measured shoulder-to-neck opening.
        // The top follows the neck axis gently. The sewn lower edge belongs
        // to the chest. The inner return covers the seam from above.
        const auto& size=dimensions[int(id)];
        const bool upright=id==Local::Warden||id==Local::Scout;
        const bool ivory=id==Local::Orchard||id==Local::Smith;
        const Finish facing=id==Local::Smith?Finish{0x642430,.75f}:ivory?Finish{0xe1cdb4,.73f}:
            id==Local::Herbalist?Finish{0x7194ad,.66f}:
            id==Local::Bard?Finish{0x826482,.69f}:upright?Finish{tailoring::tint(m.coat,.84),.68f}:outer;
        auto upperEdge=[&](double a,double t,double extra){
            const double x=std::sin(a),y=std::cos(a);
            const double notch=std::pow(std::max(0.,y),loose?5.:2.4);
            const double rise=size.collarStand+(size.collarFront-size.collarStand)*notch;
            const double margin=(upright?.007:loose?.009:.006)+extra;
            const V neck=bind.section(p,rise,x,y);
            const V target=neck+bind.axes0.world({x*margin,y*(margin+.002),0.});
            const auto foot=cloth(a,.91,.004+extra);
            const double bulge=std::sin(pi*t)*(.003+.003*gauss(x/.52));
            return tailoring::between(foot,target,t)+p.chest.world({x*bulge,y*bulge,0.});
        };
        cut.cut(n,6,facing,[&](double u,double t){return upperEdge(u*tau,t,.003);});
        cut.cut(n,2,facing,[&](double u,double t){
            return tailoring::between(upperEdge(u*tau,0.,.003),cloth(u*tau,.91,.0),t);
        });
        if(id==Local::Potter || id==Local::Herbalist || id==Local::Bard){
            // One overfold travels around the back into the diagonal lapel.
            cut.cut(n,2,trim,[&](double u,double t){
                const double a=u*tau;
                return upperEdge(a,.39+.042*t+.18*std::sin(a),.0049);
            });
        }
        cut.cut(n,2,ivory?Finish{0xcab492,.64f}:trim,[&](double u,double t){return upperEdge(u*tau,.946+.054*t,.0047);});
        cut.cut(n,2,lining,[&](double u,double t){
            const double a=u*tau;
            return tailoring::between(upperEdge(a,1.,.003),upperEdge(a,.82,-.012),t);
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
        const bool loose=id==Local::Orchard||id==Local::Bard||id==Local::Smith;
        int n=fine?48:26;
        const auto baseColor=id==Local::Herbalist?lining:
            id==Local::Smith?Finish{cut.workwear->sleeve,.76f}:Finish{cut.workwear->body,.76f};
        cut.cut(n,fine?23:12,baseColor,[&](double u,double t){return cloth(u*tau,t);});
        if(id!=Local::Courier)collar(n,loose);
        if(id==Local::Orchard||id==Local::Bard||id==Local::Potter){
            // Shirt inset beneath the two lapels, including a folded edge.
            auto inset=[&](double u,double v,double lift){
                const double t=(id==Local::Potter?.67:.34)+v*(id==Local::Potter?.303:.633);
                const double angle=(u-.5)*(.14+.86*v);
                return cloth(angle,std::min(.976,t),.008+lift+.0025*std::cos(11*u));
            };
            const Finish shirt{id==Local::Potter?0xe6d4bcu:cut.workwear->sleeve,.77f};
            cut.cut(9,13,shirt,[&](double u,double v){return inset(u,v,0.);},false);
            for(double s:{0.,1.})cut.cut(1,12,trim,[&](double u,double v){return inset(std::abs(s-.041*u),v,.0035);},false);
            if(id!=Local::Potter&&fine)for(int i=1;i<4;++i){
                const V point=inset(.5,.17*i,.005);
                cut.pad(point,p.chest,.004,.003,.004,trim,.73,6);
            }
        }
        if(apron){
            Finish leather{m.sash,.63f};
            auto bib=[&](double u,double t,double f){return cloth((u-.5)*(1.9-.81*t),t*.69,.012+f);};
            cut.cut(20,14,leather,[&](double u,double v){return bib(u,v,.0);},false);
            cut.cut(20,2,cut.dark,[&](double u,double v){return bib(u,.946+.054*v,.002);},false);
            for(double side:{-1.,1.}){
                auto suspender=[&](double u,double t){
                    double a=side*(.385+.44*t+.073*(u-.5));
                    return cloth(a,.641+.345*t,.005+.012*(1.-smooth((t-.16)/.74)));
                };
                cut.cut(4,17,leather,suspender,false);
                auto buckle=suspender(.5,.078);
                cut.pad(buckle,p.chest,.012,.005,.016,trim,.41,10);
                cut.pad(buckle+p.chest.y*.004,p.chest,.008,.002,.012,cut.dark,.57,8);
            }
            for(int j=0;j<16;++j)cut.rod(bib(.07+.055*j,.962,.004),bib(.099+.055*j,.962,.004),.00086,trim);
        }
        if(apron){
            // Continue each shoulder strip over the same shoulder seam
            // to a real belt anchor. The smith wears a crossed back.
            const bool crossed=id==Local::Smith;
            const Finish rawhide{m.sash,.65f};
            for(double side:{-1.,1.}){
                auto strap=[&](double u,double t,double extra){
                    double f=crossed?1.36*t-.652:.585+.173*t;
                    const double a=pi-side*(f+.143*(u-.5));
                    return cloth(a,.037+.908*t,.005+extra+(side>0.?0.:.002));
                };
                cut.cut(4,21,rawhide,[&](double u,double t){return strap(u,t,.0);},false);
                for(double edge:{.08,.92})cut.cut(1,18,cut.dark,[&](double u,double t){return strap(edge+.037*u,t,.003);},false);
                auto shoulder=[&](double u,double t){
                    const double start=pi-side*((crossed?.708:.758)+.143*(u-.5));
                    const double end=side*(.825+.073*(u-.5))+(side<0.?2.*pi:0.);
                    const double lift=(.005+(side>0.?.0:.002))*(1.-t)+.005*t;
                    return cloth(start+(end-start)*t,.945+.041*t-.051*std::sin(t*pi),lift);
                };
                cut.cut(4,9,rawhide,shoulder,false);
                cut.pad(strap(.5,.056,.003),p.chest,.008,.004,.008,trim,1.,8);
            }
            if(crossed){
                const V ring=cloth(pi,.468,.034);
                cut.pad(ring,p.chest,.029,.009,.033,cut.dark,.4,8);
                cut.pad(ring-p.chest.y*.009,p.chest,.009,.004,.009,trim,.7,8);
                // Two forged tongs in the belt loop on the free hip.
                auto hip=[&](V local){return p.waist+p.pelvis.world(local)*scale;};
                cut.pad(hip({-.189,.037,-.051}),p.pelvis,.029,.052,.021,rawhide,.46,8);
                for(double side:{-1.,1.}){
                    cut.rod(hip({-.209,.038+.022*side,-.011}),hip({-.211,.035-.024*side,-.192}),.0063,cut.steel);
                    cut.rod(hip({-.211,.035-.024*side,-.192}),hip({-.211,.035-.016*side,-.231}),.007,cut.iron);
                }
                cut.pad(hip({-.223,.035,-.103}),p.pelvis,.009,.009,.009,trim,.76,8);
            }else{
                const V centre=p.waist-p.pelvis.y*(.135*scale);
                for(double side:{-1.,1.}){
                    cut.cut(4,17,rawhide,[&](double u,double t){
                        return centre+p.pelvis.world({side*(.014+.074*t+.029*(u-.5)),
                            -.009-.075*std::sin(t*1.65)-.006*std::sin(11.*t),-.234*t-.02*t*side})*scale;
                    },false);
                    cut.pad(centre+p.pelvis.x*(.043*side),p.pelvis,.05,.016,.025,rawhide,.62,10);
                }
                cut.pad(centre-p.pelvis.y*.009,p.pelvis,.024,.024,.021,cut.dark,.51,8);
            }
        }
        if(id==Local::Courier||id==Local::Scout){
            auto strap=[&](double u,double t,double extra){
                return cloth(-1.21+2.08*t+.315*(u-.5),.011+.909*t,.026+extra);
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
                double opening=.046+.393*smooth((t-.34)/.58);
                if(id==Local::Herbalist||id==Local::Potter)opening=-.17+.621*t;
                double fall=std::sin(pi*t);
                double angle=side*(opening+(.932-.156*t+.041*fall)*u);
                if(id==Local::Smith)angle+=.14*side;
                return cloth(angle,.033+.946*t,(id==Local::Smith?.016:.012)+over+.003*std::sin(pi*u)+.011*fall*u);
            };
            Finish broad=id==Local::Potter?Finish{0x225759,.71f}:id==Local::Smith?Finish{0x6c2820,.72f}:outer;
            if(id!=Local::Smith)cut.cut(9,20,broad,[&](double u,double t){return lapel(u,t,.0);},false);
            if(id==Local::Smith)continue;
            cut.cut(3,22,trim,[&](double u,double t){return lapel(.033*u,t,.0025);},false);
            cut.cut(2,20,cut.dark,[&](double u,double t){return lapel(.082+.031*u,t,.0025);},false);
            if(fine)cut.sprig([&](double u,double v){return lapel(.287+u,.129+.706*v,.004);},9,trim,.74);
            if(fine&&id==Local::Potter)for(int j=0;j<3;++j){
                double s0=.272+j*.214;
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
    void sash(){
        // The two ribbon tails share the waist knot and follow the outer
        // left hip. The second tail rests on the first, with a shorter drop.
        const Finish silk{0x872d3d,.73f};
        const V knot=p.waist+p.pelvis.world({-.125,.101,.001})*scale;
        for(int i=0;i<2;++i){
            auto panel=[&](double u,double v,double lift){
                const double width=.063-.018*i;
                const double fold=std::sin(u*pi)*(.007+.003*std::sin(v*11.));
                const double side=-.132-.081*smooth(v*1.86)-.034*i*v+width*(u-.5);
                const double drift=.008*std::sin(v*6.+time*.94);
                const double drop=(.424-.166*i)*v+.027*(u-.5)*v;
                const V end=p.waist+p.pelvis.world({side+drift,.135+.109*smooth(v*2.9)+fold+
                    lift+.018*i-.014*std::sin(v*5.),-drop})*scale;
                return tailoring::between(knot,end,smooth((v+.018)/.165));
            };
            cut.cut(4,fine?16:9,silk,[&](double u,double v){return panel(u,v,.0);},false);
            cut.cut(4,1,trim,[&](double u,double v){return panel(u,.942+.015*v,.002);},false);
        }
        cut.pad(knot,p.pelvis,.039,.022,.04,trim,.71,10);
        cut.pad(knot+p.pelvis.y*.016,p.pelvis,.024,.014,.028,{0x8a2c37,.42f},.86,9);
    }
    void longSleeves(){
        const Finish silk{cut.workwear->sleeve,.82f},facing{0x5b7a82,.73f};
        for(int j:{0,1}){
            V wrist=p.wrist[j],elbow=p.elbow[j],shoulder=p.shoulder[j];
            const double sign=j?1.:-1.;
            const V out=p.chest.x*sign;
            const V roll=unit(wrist-elbow);
            auto point=[&](double u,double v,double face,double extra){
                // Hang both sides from the curved underside of the forearm.
                // The width falls under gravity as the hand turns the bottle.
                const double station=.05+1.38*u;
                const V origin=station<=1.?tailoring::between(wrist,elbow,station):
                    tailoring::between(elbow,shoulder,station-1.);
                const double fold=.017*std::sin(15.*u+2.4*v)+.008*std::sin(37.*u-2.6*v);
                const double height=.466+.19*std::sin(pi*u)-.206*u+.031*std::sin(4.*pi*u+.67);
                const double wave=std::sin(time*1.7+u*4.+v*1.94);
                const double thickness=(.039-.032*v)*face;
                const double fan=std::sin(v*pi);
                V cloth=origin+(out*(thickness+fold*(.3+.7*v)+.017*fan+extra)+
                    p.chest.y*((.209-u*.354)*v+.018*wave*v*v)-Z*(v*height+.012*fan))*scale;
                const auto q=p.pelvis.local(cloth-p.waist)/scale;
                const double h=smooth((.18-q.z)/.32);
                const double side=.198+.128*h;
                const double depth=.146+.104*h;
                const double limit=side*std::sqrt(std::max(0.,1.-(q.y*q.y)/(depth*depth)));
                const double push=std::max(0.,limit+.044*face+extra+.019-q.x*sign)*smooth(v/.35);
                return cloth+p.pelvis.x*(push*sign*scale)+roll*((.5-u)*.038*v*scale);
            };
            for(double layer:{-1.,1.})
                cut.cut(fine?26:14,fine?17:9,silk,[&](double u,double v){return point(u,v,layer,0);},false);
            for(double edge:{0.,1.})cut.cut(2,13,silk,[&](double u,double v){
                return point(edge,v,2.*u-1.,0.);
            },false);
            cut.cut(22,2,facing,[&](double u,double v){return point(u,1.,2.*v-1.,0.);},false);
            for(double station:{.023,.739}){
                auto border=[&](double u,double v,double over){return point(station+.154*u,v,1.,.003+over);};
                cut.cut(5,fine?17:9,facing,[&](double u,double v){return border(u,v,.0);},false);
                for(double edge:{.07,.94})cut.cut(1,13,trim,[&](double u,double v){return border(edge+.027*u,v,.002);},false);
                if(fine)cut.sprig([&](double u,double v){return border(.50+u,.959-.871*v,.0035);},12,trim,1.38);
            }
        }
    }
    void make(wear::CourierMantle* saved=nullptr,V wind={},double rain=0.,const FaceBase* owner=nullptr){
        cut.dress();neck(owner);garment();
        if(id==Local::Bard)sash();
        if(id==Local::Herbalist)longSleeves();
        if(id==Local::Warden)breastplate();
        if(id==Local::Warden||id==Local::Scout){mantle(wind);return;}
        if(id!=Local::Courier){lapels();return;}
        // Pose-only visitors get a fresh fitting. A live resident keeps one
        // state across views and LOD changes, separate from the GM controls.
        wear::CourierMantle fitting;
        auto& mantle=saved?*saved:fitting;
        if(mantle.advance(p,time,wind,rain))CourierDress(cut,mantle).make();
    }
};
}
