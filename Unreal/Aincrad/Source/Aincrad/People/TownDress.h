#pragma once
#include "People/TownHair.h"
#include "Play/AF/ResidentWear.h"
#include "People/WorkShirt.h"
#include "People/CourierDress.h"

namespace ain::people::town {
struct Costume {
    using Finish=tailoring::Finish;
    using Fibre=ClothFinish;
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
       trim{afedit::workwear[int(who)]->trim,.48f,.41f,Fibre::Braid},
       outer{m.coat,.75f,0,Fibre::Twill},lining{m.shirt,.75f,0,Fibre::Plain},bind(p,who){
        cut.bespoke=true;
        cut.clavicle=bind.axes0;
        cut.capHeight=bind.fit.outer+.008;
        cut.workwear=afedit::workwear[int(who)];
        if(who==Local::Warden){
            const auto& fit=afedit::residents[int(who)].fit;
            cut.forearmSize=.0005*std::max(fit.forearm[0],fit.forearm[1]);
            cut.bicepSize=.0005*std::max(fit.upperArm[0],fit.upperArm[1]);
            cut.steel={0xa4a2b0,.305f,.82f,Fibre::Metal};
            cut.iron={0x666476,.385f,.73f,Fibre::Metal};
        }
        cut.vambraces=who==Local::Scout||who==Local::Smith;
        cut.openRobe=who==Local::Bard;
        cut.drapedShoulder=who==Local::Scout;
        if(who==Local::Courier)cut.courierSkin=m.skin;
        cut.withApron=who==Local::Smith||who==Local::Potter;
        cut.withPouch=who==Local::Courier||who==Local::Scout||who==Local::Orchard;
        cut.hide={m.sash,.61f,0,Fibre::Leather};cut.welt=trim;
        cut.skirt={m.panel,.73f,0,cut.openRobe?Fibre::Brocade:Fibre::Twill};
        cut.wool={cut.workwear->sleeve,.78f,0,who==Local::Warden?Fibre::Wool:Fibre::Plain};
        cut.shirt=lining;cut.brass={cut.workwear->trim,.41f,.58f,Fibre::Metal};
        cut.dark={tailoring::tint(cut.workwear->leather,.66),.71f,0,Fibre::Leather};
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
    void mantle(const Bodice& block){
        const bool guard=id==Local::Warden;
        const Finish fabric{guard?0x243864u:0x253e30u,.86f,0,Fibre::Wool};
        const Finish hem{guard?0x9f7b42u:0xb79760u,.52f,.31f,Fibre::Braid};
        auto cutBack=[&](double u,double v,double extra){
            const double k=2.*u-1.;
            const double wave=std::sin(17.*u+2.6*v)+.36*std::sin(39.*u-v);
            if(guard){
                const V collar=tailoring::between(cut.capeAnchor[0],cut.capeAnchor[1],u)
                    -bind.axes0.y*(.014*std::sin(pi*u));
                const V high=upper({.038+.271*u,-.20+.035*u+.013*wave,-.171+.026*u});
                const V low=p.hip+p.pelvis.world({.016+.431*u,
                    -.261+.08*u+.038*wave-extra,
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
            const double ripple=.012*wave*spread;
            const double shift=outside*v*raised;
            // A short scalloped back, with armholes open in front. Scoop
            // out the inner edge when an upper arm comes up under it.
            const V body=upper({width*lateral,
                -(.078+.118*spread+extra+.011*wave*spread)*rear-.044*shift,
                rise+.009*outside*v+.038*shift+ripple+.38*extra});
            const double side=k>0.?1.:-1.;
            const V collar=block.neckline(side,-1.,std::abs(k),.004+extra);
            const V curve=body+bind.axes0.z*(.031*std::sin(pi*smooth(v/.72))*(1.-.75*outside));
            const V shoulder=tailoring::between(collar,curve,smooth(v/.235));
            const V q=bind.axes0.local(shoulder-bind.root);
            const double depth=std::max(0.,std::abs(q.y)-.054);
            const double sideDrop=std::max(0.,std::abs(q.x)-bind.fit.halfSpan);
            const double support=bind.slope(q.x)+.021-11.8*depth*depth-15.*sideDrop*sideDrop+extra;
            const double lift=std::max(0.,support-q.z)*smooth(v/.106)*(1.-smooth((v-.38)/.265));
            return shoulder+bind.axes0.z*lift;
        };
        auto panel=cut.draped(wear::Piece::Cape,guard?wear::PanelFit{11,13,.134}:
            wear::PanelFit{13,8,.034},cutBack);
        const int n=fine||guard?40:22,m0=fine||guard?18:10;
        const tailoring::Cutter::Patch backing{cut.mesh,cut.mesh.vertices.size(),n,m0};
        cut.cut(n,m0,fabric,[&](double u,double v){return panel(u,v,0.);},false);
        auto embroidery=[&](double u,double v){
            return guard?backing.at(u,v,-.0026):panel(u,v,.004);
        };
        for(double a:{.885,.963})cut.cut(n,1,hem,[&](double u,double v){return embroidery(u,a+.019*v);},false);
        for(double edge:{.0,.989})cut.cut(1,m0,hem,[&](double u,double v){return embroidery(edge+.011*u,v);},false);
        if(guard){
            // Work from both lower corners. Each thread is on the actual
            // draped triangle, including where the cloth turns edge-on.
            for(double u:{.065,.933})cut.stud(backing.at(u,.006,-.002),-bind.axes0.y,.006*scale,cut.brass);
            for(double side:{.09,.91}){
                cut.sprig([&](double u,double v){return backing.at(side+.277*u,.863-.491*v,-.0036);},12,trim,1.1);
                cut.palmette([&](double u,double v){
                    return backing.at(side+(.075*u+(side<.5?1.:-1.)*.122)*(.75+.32*v),.879-.159*v,-.004);
                },trim);
            }
            for(int j=0;j<10;++j)cut.cut(1,9,trim,[&](double u,double v){
                return backing.at((j+v)*.1,.934+.022*std::sin(2.*pi*v)+.005*(u-.5),-.0035);
            },false);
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
        if(fine)for(int i=1;i<24;++i){
            const double station=i/24.;
            for(double sign:{-1.,1.})for(int j=0;j<3;++j){
                const auto base=panel(station,.858-j*.013,.006);
                const auto tip=panel(station+sign*(.012-.0027*j),.871-.014*j,.006);
                cut.rod(base,tip,.00133,trim);
            }
            cut.rod(panel(station,.872,.006),panel(station,.794,.006),.00141,trim);
        }
        const V gem=panel(.5,.652,.013);
        cut.pad(gem,p.chest,.014,.012,.014,{0x81a788,.38f,.3f},1.,10);
        for(double sign:{-1.,1.}){
            auto facing=[&](double u,double v,double extra){
                const double a=sign*(.026+u*(1.54-.24*v)+.281*v)-.087*(1.-v);
                const double h=.997-(.482-.259*u)*v;
                const V chest=block.around(a,h,.034+extra)+bind.axes0.z*(.009*(1.-v));
                const double ease=smooth((u-.56)/.44);
                const V fold=panel(sign>0.?1.:0.,v,extra);
                return tailoring::between(chest,fold,ease)+p.chest.z*(.047*std::sin(ease*pi)*scale);
            };
            cut.cut(fine?18:10,11,fabric,[&](double u,double v){return facing(u,v,.0);},false);
            cut.cut(15,2,hem,[&](double u,double v){return facing(u,.933+.032*v,.003);},false);
        }
        const auto pin=block.around(-.074,.867,.055);
        if(fine){
            auto star=[&](double u,double v){return block.around(-.648+u,.688+.36*v,.045);};
            for(int i=0;i<8;++i){
                const double a=i*pi*.25,r=i%2?.098:.165;
                cut.cut(2,3,trim,[&](double u,double v){
                    double width=(u-.5)*.094*(1.02-v);
                    return star(r*v*std::cos(a)-width*std::sin(a),r*v*std::sin(a)+width*std::cos(a));
                },false);
            }
        }
        cut.pad(pin,p.chest,.023,.009,.025,trim,.71,11);
        cut.pad(pin+p.chest.y*.007,p.chest,.014,.007,.017,{0x437464,.38f,.35f},.7,10);
    }
    void breastplate(const Bodice& shirt){
        const Finish silver{0x9593a4,.335f,.78f},blued{0x50485e,.43f,.53f};
        const Finish white{0xb6b0b5,.32f,.74f};
        // Fit the rigid shell over the gambeson. The front and back
        // rise to the collar, cutting away from each armhole independently.
        // One meridian per strip of the cuirass. All courses use the
        // same armhole boundary and the same station on the gambeson.
        constexpr int columns=56;
        const int n=fine?columns:32,rows=fine?19:13;
        struct Meridian {double side,front,u,top,ridge;};
        std::array<Meridian,columns+1> form;
        for(int j=0;j<=n;j++){
            const double a=(double(j)/n-.5)*2.*pi,x=std::sin(a),y=std::cos(a);
            const double u=std::atan2(std::abs(x),std::abs(y))/(pi*.5);
            const double carve=smooth((u-.455)/.519);
            const double top=.921-.435*carve+.052*std::pow(x,2.)-.028*std::max(0.,y);
            form[j]={x>=0.?1.:-1.,y>=0.?1.:-1.,u,top,std::exp(-98.*a*a)*.023};
        }
        const tailoring::Cutter::Patch harness{cut.mesh,cut.mesh.vertices.size(),n,rows};
        cut.cut(n,rows,silver,[&](double u,double v){
            const auto& meridian=form[int(u*n+.5)];
            const double crest=std::sin(v*pi);
            const double flare=.008+.009*crest+meridian.ridge*crest;
            const double shingle=.0065*std::sin(v*6.*pi+.45)*smooth((.58-v)/.24);
            const V point=shirt.part(meridian.side,meridian.front,meridian.u,.016+(meridian.top-.016)*v,.018+flare+shingle);
            return point+bind.axes0.z*(.008*smooth((v-.76)/.24));
        });
        // This cut winds from the centre back towards the wearer's
        // left. Negative normal offset is the exterior of the breast.
        auto face=[&](double u,double v,double relief){return harness.at(u,v,-relief);};
        // Rolled collar and lower lames follow the same arris. Gold
        // follows the finished metal edge rather than a straight torso belt.
        for(int j=0;j<4;++j){
            auto roll=[&](double u,double t,double extra){
                const double a=(u-.5)*2.*pi;
                const double point=std::max(.0,std::cos(a));
                const double base=j<3?.101+.138*j+.12*std::abs(std::sin(a))*point:.955;
                return face(u,base+.019*t,.0025+extra);
            };
            cut.cut(n,1,blued,[&](double u,double v){return roll(u,v,.0);});
            cut.cut(n,1,j==3?trim:white,[&](double u,double v){return roll(u,1.+v,.002);});
        }
        for(double side:{-1.,1.}){
            for(int tier=0;tier<3;++tier){
                auto blade=[&](double u,double v,double extra){
                    const double x=.5+side*(.003+v*(.115-.014*tier));
                    const double extent=.414+.118*tier+.176*std::sin(v*pi*.75);
                    return face(x,extent+.041*u*std::sin(pi*v)+.005*u,.004+extra);
                };
                cut.cut(2,14,blued,[&](double u,double v){return blade(u,v,.0);},false);
                cut.cut(1,14,trim,[&](double u,double v){return blade(.31+.30*u,v,.0025);},false);
            }
        }
        // A chased centre rib divides two sets of upturned leaves.
        cut.palmette([&](double u,double v){return face(.5+.045*u,.649+.281*v,.007);},cut.brass);
        for(double side:{-1.,1.}){
            cut.cut(1,10,cut.brass,[&](double u,double v){
                return face(.5+side*(.002+.0018*u),.177+.52*v,.006);
            },false);
            cut.sprig([&](double u,double v){
                return face(.5+side*(.023+.143*v+.038*u),.868+.034*std::sin(pi*v)+.149*u,.005);
            },9,cut.brass);
        }
        for(double side:{-1.,1.}){
            const V buckle=face(.5+side*.116,.837,.006);
            const V stud=cut.shoulderStud[side>0.];
            const V band=unit(cross(stud-buckle,bind.axes0.y));
            auto attachment=[&](double u,double v,double lift){
                const double swell=.012*std::sin(pi*v);
                return tailoring::between(buckle,stud,v)+bind.axes0.y*(swell+lift)+band*((u-.5)*.018);
            };
            cut.cut(2,6,cut.dark,[&](double u,double v){return attachment(u,v,.0);},false);
            for(double a:{.046,.888})cut.cut(1,5,trim,[&](double u,double v){
                return attachment(a+.066*u,v,.0013);
            },false);
            for(V bolt:{buckle,stud})cut.stud(bolt,bind.axes0.y,.0052*scale,cut.brass);
        }
        const V pin=face(.586,.934,.011);
        cut.pad(pin,p.chest,.029,.018,.029,trim,.77,11);
        cut.pad(pin+p.chest.y*.014,p.chest,.016,.009,.018,{0x577296,.29f,.55f},.83,9);
        for(int j=0;j<8;++j){
            const double a=2*pi*j/8.;
            V axis=p.chest.x*std::cos(a)+p.chest.z*std::sin(a);
            cut.rod(pin+p.chest.y*.009+axis*.02,pin+p.chest.y*.009+axis*(j%2?.033:.048),.003,trim);
        }
        const V side=cut.shoulderStud[1]+bind.axes0.world({.029,.011,-.016});
        for(int row=0;row<2;++row){
            auto link=[&](double t){
                const double curve=std::sin(pi*t);
                return tailoring::between(pin,side,t)+bind.axes0.world({.022*curve,(.082+.017*row)*curve,
                    -(.083+.047*row)*curve});
            };
            // Sweep one continuous cord through the clasp. Alternating
            // twists pick up the light without gaps between cylinders.
            cut.cut(6,fine?37:20,cut.brass,[&](double u,double v){
                const auto frame=tailoring::orient(link(v+.001)-link(v-.001),bind.axes0.y);
                const double a=2.*pi*u,r=.0035+.00072*std::cos(2.*a+37.*pi*v);
                return link(v)+frame.world({r*std::cos(a),r*std::sin(a),0.});
            });
        }
    }
    void apronDress(Bodice& shirt){
        const bool apron=id==Local::Potter||id==Local::Smith;
        auto chart=[&](double angle,double v,double extra){
            const double x=std::sin(angle),y=std::cos(angle);
            const double u=std::atan2(std::abs(x),std::abs(y))/(pi*.5);
            // At the shoulder turn the tape across the actual seam. Its
            // two runs keep their lateral station through the turn.
            const double column=u+(.602-u)*.48*smooth((v-.65)/.35);
            const auto a=shirt.part(x>=0.?1.:-1.,y>=0.?1.:-1.,column,v,extra);
            return a+bind.axes0.z*(extra*.50*smooth((v-.745)/.21));
        };
        if(apron){
            Finish leather{m.sash,.61f,0,Fibre::Leather};
            auto bib=[&](double u,double t,double f){return chart((u-.5)*(1.55-.627*t),t*.635,.012+f);};
            cut.cut(20,14,leather,[&](double u,double v){return bib(u,v,.0);},false);
            cut.cut(20,2,cut.dark,[&](double u,double v){return bib(u,.946+.054*v,.002);},false);
            for(double side:{-1.,1.}){
                auto suspender=[&](double u,double t){
                    double a=side*(.385+.488*t+.163*(u-.5));
                    return chart(a,.611+.389*t,.005+.012*(1.-smooth((t-.16)/.74)));
                };
                cut.cut(4,17,leather,suspender,false);
                auto buckle=suspender(.5,.078);
                cut.pad(buckle,p.chest,.012,.005,.016,trim,.41,10);
                cut.pad(buckle+p.chest.y*.004,p.chest,.008,.002,.012,cut.dark,.57,8);
                cut.pad(buckle+p.chest.y*.007,p.chest,.004,.002,.004,trim,.82,7);
            }
            if(id==Local::Smith){
                auto pocket=[&](double u,double v,double rise){
                    return bib(.152+.246*u,.291+.53*v,.004+rise+.004*std::sin(u*pi)*v);
                };
                cut.cut(8,6,cut.dark,[&](double u,double v){return pocket(u,v,0.);},false);
                cut.cut(8,1,trim,[&](double u,double v){return pocket(u,.901+.033*v,.002);},false);
                for(double edge:{.1,.9})cut.pad(pocket(edge,.86,.002),p.chest,.005,.003,.005,trim,1.,7);
            }
            for(int j=0;j<16;++j)cut.rod(bib(.07+.055*j,.962,.004),bib(.099+.055*j,.962,.004),.00086,trim);
        }
        if(apron){
            // Continue each shoulder strip over the same shoulder seam
            // to a real belt anchor. The smith wears a crossed back.
            const bool crossed=id==Local::Smith;
            const Finish rawhide{m.sash,.65f,0,Fibre::Leather};
            for(double side:{-1.,1.}){
                auto strap=[&](double u,double t,double extra){
                    double f=crossed?1.525*t-.652:.585+.288*t;
                    const double a=pi-side*(f+.163*(u-.5));
                    return chart(a,.037+.963*t,.005+extra+(side>0.?0.:.002)*(1.-t));
                };
                cut.cut(4,21,rawhide,[&](double u,double t){return strap(u,t,.0);},false);
                for(double edge:{.08,.92})cut.cut(1,18,cut.dark,[&](double u,double t){return strap(edge+.037*u,t,.002);},false);
                // Both straps arrive at the same point on the shoulder
                // seam. The keeper closes over them at that station.
                if(fine){
                    auto loop=[&](double u,double v){
                        return strap(.5+(u-.5)*1.25,.875+.044*v,.006);
                    };
                    cut.cut(5,3,cut.dark,loop,false);
                    for(double h:{0.,1.})cut.rod(loop(.0,h),loop(1.,h),.0017,trim);
                }
                cut.pad(strap(.5,.056,.003),p.chest,.008,.004,.008,trim,1.,8);
            }
            if(crossed){
                // Locate the keeper at the crossing of the two drawn
                // straps. Follow the back slope when the wearer leans.
                constexpr double along=.652/1.525,height=.037+.963*along;
                const double top=.005+.002*(1.-along);
                const V seat=chart(pi,height,top);
                const V across=unit(chart(pi-.02,height,top)-chart(pi+.02,height,top));
                const V vertical=unit(chart(pi,height+.012,top)-chart(pi,height-.012,top));
                const Basis buckle=tailoring::orient(vertical,across);
                const V ring=seat-buckle.y*(.0075*scale);
                cut.pad(ring,buckle,.029,.009,.033,cut.dark,.4,8);
                cut.pad(ring-buckle.y*(.009*scale),buckle,.009,.004,.009,trim,.7,8);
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
                    const auto end=cut.draped(side>0.?wear::Piece::RightTie:wear::Piece::LeftTie,
                        {4,8,.034},[&](double u,double t,double){
                            return centre+p.pelvis.world({side*(.014+.074*t+.029*(u-.5)),
                                -.009-.075*std::sin(t*1.65)-.006*std::sin(11.*t),-.234*t-.02*t*side})*scale;
                        });
                    cut.cut(4,17,rawhide,[&](double u,double t){return end(u,t,0.);},false);
                    cut.pad(centre+p.pelvis.x*(.043*side),p.pelvis,.05,.016,.025,rawhide,.62,10);
                }
                cut.pad(centre-p.pelvis.y*.009,p.pelvis,.024,.024,.021,cut.dark,.51,8);
            }
        }
    }
    void carrier(Bodice& block){
        const bool post=id==Local::Courier;
        const Finish leather{cut.workwear->body,.66f,0,Fibre::Leather};
        for(double side:{-1.,1.})for(double face:{-1.,1.}){
            auto panel=[&](double u,double t,double lift){
                const double taper=smooth((t-.37)/.25);
                const double curve=1.-.187*taper;
                const double top=post?.757:.852;
                const double height=t*top;
                const double f=face>0.?(post?.068:.197)*smooth((height-.44)/.33):.0;
                return block.part(side,face,f+(curve-f)*u,height,.012+lift);
            };
            cut.cut(fine?9:6,10,leather,[&](double u,double v){return panel(u,v,0.);},false);
            cut.cut(1,10,cut.dark,[&](double u,double v){return panel(.021*u,v,.001);},false);
            if(!post||fine){
                cut.cut(1,10,cut.dark,[&](double u,double v){return panel(.58+.013*u,v,.001);},false);
                cut.cut(1,9,trim,[&](double u,double v){return panel(.971+.014*u,v,.002);},false);
            }
        }
        for(int j=0;j<4;++j){
            auto button=block.part(1.,1.,.014,.145+.119*j,.015);
            cut.pad(button,bind.axes0,.0058,.0045,.0058,trim,.75,7);
        }
        auto strap=[&](double u,double v,double extra){
            const double angle=-1.21+2.08*v+.29*(u-.5);
            return block.around(angle,.04+.81*v,.023+extra);
        };
        cut.cut(5,19,cut.hide,[&](double u,double v){return strap(u,v,0.);},false);
        for(double edge:{.091,.909})cut.cut(1,19,trim,[&](double u,double v){return strap(edge+.021*u,v,.0018);},false);
        for(double edge:{.04,.96})cut.rod(strap(edge,.365,.006),strap(edge,.503,.006),.0033,trim);
        for(double h:{.365,.503})cut.rod(strap(.04,h,.006),strap(.96,h,.006),.0033,trim);
        if(post){
            const V centre=cut.mail.p;
            const Basis mount=cut.mail.r;
            // A keeper on the belt carries the letter, and flexes while
            // the moving hem lifts it. Neither tab floats off the waist.
            for(double sign:{-.046,.046}){
                V base=centre+mount.world({sign,.002,.025})*scale;
                V inside=base-mount.y*(dot(mount.y,base-p.waist)-.103*scale)+mount.z*(.014*scale);
                cut.cut(1,4,cut.hide,[&](double u,double v){
                    const auto bow=mount.z*(.012*std::sin(pi*v));
                    return tailoring::between(inside,base,v)+bow+mount.x*((u-.5)*.017*scale);
                },false);
            }
            const auto mailIndex=cut.mesh.indices.size();
            cut.pad(centre,mount,.067,.008,.044,{0xf1d9af,.84f},.28,10);
            for(double i:{-1.,1.})cut.rod(centre+mount.world({.061*i,.009,.038})*scale,
                centre+mount.y*.009,.00143,{0xb39c72,.64f});
            cut.pad(centre+mount.y*.011,mount,.011,.004,.011,{0x862b20,.48f},1.,9);
            cut.record(tailoring::Cut::Letter,mailIndex);
        }
    }
    void sash(){
        // The two ribbon tails share the waist knot and follow the outer
        // left hip. The second tail rests on the first, with a shorter drop.
        const Finish silk{0x872d3d,.53f,0,Fibre::Satin};
        const V knot=p.waist+p.pelvis.world({-.125,.101,.001})*scale;
        for(int i=0;i<2;++i){
            auto bow=[&](double u,double v,double lift){
                const double width=.063-.018*i;
                const double fold=std::sin(u*pi)*(.007+.003*std::sin(v*11.));
                const double side=-.132-.081*smooth(v*1.86)-.034*i*v+width*(u-.5);
                const double drop=(.424-.166*i)*v+.027*(u-.5)*v;
                const V end=p.waist+p.pelvis.world({side,.135+.109*smooth(v*2.9)+fold+
                    lift+.018*i-.014*std::sin(v*5.),-drop})*scale;
                return tailoring::between(knot,end,smooth((v+.018)/.165));
            };
            auto panel=cut.draped(i?wear::Piece::RightTie:wear::Piece::LeftTie,{5,9,.057},bow);
            cut.cut(4,fine?16:9,silk,[&](double u,double v){return panel(u,v,.0);},false);
            cut.cut(4,1,trim,[&](double u,double v){return panel(u,.942+.015*v,.002);},false);
        }
        cut.pad(knot,p.pelvis,.039,.022,.04,trim,.71,10);
        cut.pad(knot+p.pelvis.y*.016,p.pelvis,.024,.014,.028,{0x8a2c37,.42f},.86,9);
    }
    void longSleeves(){
        const Finish silk{cut.workwear->sleeve,.56f,0,Fibre::Satin},facing{0x5b7a82,.66f,0,Fibre::Twill};
        for(int j:{0,1}){
            V wrist=p.wrist[j],elbow=p.elbow[j],shoulder=p.shoulder[j];
            const double sign=j?1.:-1.;
            const V out=p.chest.x*sign;
            const V roll=unit(wrist-elbow);
            auto panel=[&](double u,double v,double face,double extra){
                // Hang both sides from the curved underside of the forearm.
                // The width falls under gravity as the hand turns the bottle.
                const double station=.159+1.186*u;
                const V origin=station<=1.?tailoring::between(wrist,elbow,station):
                    tailoring::between(elbow,shoulder,station-1.);
                const double fold=.021*std::sin(17.*u+1.6*v)+.0065*std::sin(34.*u-2.6*v);
                const double cowl=.014*std::sin(pi*v)*std::sin(3.*pi*u+.4);
                const double taper=smooth(u);
                const double height=.623-.38*taper+.098*std::sin(2.*pi*u-.52)+.022*std::sin(4.*pi*u+.67);
                const double release=smooth(v/.28);
                // A dropped sleeve retains an open mouth, a fold at the
                // turned hem, and air between the shell and the lining.
                const double fan=std::sin(v*pi);
                const double mouth=.0046+.0033*(1.-smooth(u/.22))+.005*fan;
                const double thickness=(.036+(mouth-.036)*release)*face;
                V cloth=origin+(out*(thickness+fold*(.31+.69*v)+.038*release+.029*fan+extra)+
                    p.chest.y*((.122-u*.242)*v+.018*fold+cowl)-
                    Z*(.025+v*height+.018*fan))*scale;
                const auto q=p.pelvis.local(cloth-p.waist)/scale;
                const double h=smooth((.18-q.z)/.32);
                const double side=.198+.128*h;
                const double depth=.146+.104*h;
                const double limit=side*std::sqrt(std::max(0.,1.-(q.y*q.y)/(depth*depth)));
                const double push=std::max(0.,limit+.026-(q.x*sign-thickness-extra-fold))*smooth(v/.268);
                return cloth+p.pelvis.x*(push*sign*scale)+roll*((.5-u)*.026*v*scale);
            };
            const auto piece=j?wear::Piece::RightDrop:wear::Piece::LeftDrop;
            auto support=[&](double u){
                const double station=.159+1.186*u;
                return cut.travel(j?wear::Piece::RightArm:wear::Piece::LeftArm,
                                  .75,1.-station/2.32);
            };
            if(cut.motion)cut.motion->solve(piece,{13,10,.079},[&](double u,double v){
                return panel(u,v,0.,0.)+support(u);
            });
            auto point=[&](double u,double v,double face,double extra){
                const V delta=cut.travel(piece,u,v);
                const V base=panel(u,v,face,extra)+support(u);
                // The inside ply may ride along the hip, never into it.
                const V q=p.pelvis.local(base+delta-p.waist)/scale;
                const double h=smooth((.18-q.z)/.32);
                const double depth=.146+.104*h;
                const double side=(.198+.128*h)*std::sqrt(std::max(0.,1.-q.y*q.y/(depth*depth)));
                const double push=std::max(0.,side+.005-q.x*sign)*smooth(v/.268);
                return base+delta+p.pelvis.x*(sign*push*scale);
            };
            for(double layer:{-1.,1.}){
                const auto dye=layer>0.?silk:Finish{0x9aafaf,.66f,0,Fibre::Satin};
                cut.cut(fine?26:16,fine?17:11,dye,[&](double u,double v){return point(u,v,layer,0);},false);
                cut.cut(22,2,facing,[&](double u,double v){return point(u,.968+.032*v,layer,.002*layer);},false);
                cut.cut(22,1,trim,[&](double u,double v){return point(u,.967+.006*v,layer,.0028*layer);},false);
            }
            for(double edge:{0.,1.})cut.cut(2,13,silk,[&](double u,double v){
                return point(edge,v,2.*u-1.,-.003*std::sin(pi*u));
            },false);
            cut.cut(22,2,facing,[&](double u,double v){return point(u,1.,2.*v-1.,.002*(2.*v-1.))-Z*(.004*std::sin(v*pi));},false);
            for(double station:{.021,.761}){
                auto border=[&](double u,double v,double over){return point(station+.154*u,v,1.,.003+over);};
                cut.cut(5,fine?17:9,facing,[&](double u,double v){return border(u,v,.0);},false);
                for(double edge:{.07,.94})cut.cut(1,13,trim,[&](double u,double v){return border(edge+.027*u,v,.002);},false);
                if(fine)cut.sprig([&](double u,double v){return border(.50+u,.959-.871*v,.0035);},12,trim,1.38);
            }
        }
    }
    void make(wear::CourierMantle* saved=nullptr,V wind={},double rain=0.,const FaceBase* owner=nullptr){
        Bodice shirt(cut,bind,id);
        shirt.shirt();
        cut.dress();neck(owner);
        switch(id){
        case Local::Orchard:
            shirt.vest({cut.workwear->body,.76f},trim,{0x213024,.7f});
            shirt.pointCollar({0xe8d6c4,.79f},{0xbda480,.76f},trim,true);
            return;
        case Local::Potter:
            shirt.wrapNeck({0x213e41,.68f},{0xe6d5b5,.79f},trim);
            apronDress(shirt);return;
        case Local::Smith:
            shirt.pointCollar({0x6d2432,.76f},{0xd4b897,.63f},trim,false);
            apronDress(shirt);return;
        case Local::Herbalist:
            shirt.vest({0x455879,.77f},trim,{0x98b8b7,.83f});
            shirt.wrapNeck({0x738f9e,.7f},{0xe5dcc6,.8f},trim);
            longSleeves();return;
        case Local::Bard:
            shirt.vest({0x55344f,.75f},trim,{0x372131,.70f});
            shirt.pointCollar({0xe4cecb,.8f},{0x94746f,.7f},trim,true);
            sash();return;
        case Local::Warden:
            shirt.standing(outer,cut.dark,trim);breastplate(shirt);mantle(shirt);return;
        case Local::Scout:
            carrier(shirt);shirt.standing(outer,{0x6e3025,.7f},trim);mantle(shirt);return;
        case Local::Courier:
            carrier(shirt);break;
        }
        // Pose-only visitors get a fresh fitting. A live resident keeps one
        // state across views and LOD changes, separate from the GM controls.
        wear::CourierMantle fitting;
        auto& mantle=saved?*saved:fitting;
        if(mantle.advance(p,time,wind,rain))CourierDress(cut,mantle).make();
    }
};
}
