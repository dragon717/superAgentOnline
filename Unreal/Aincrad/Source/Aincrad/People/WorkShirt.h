#pragma once
#include "People/TownStyle.h"
#include "Play/AF/ResidentWear.h"
namespace ain::people::town {
// Two front and two back panels. All measurements in the fit and sewing
// cards are in millimetres. Sample the finished stitch lines in metres.
struct Bodice {
    using Finish=tailoring::Finish;
    using Fibre=ClothFinish;
    using Cutter=tailoring::Cutter;
    Cutter& cut;
    const BodyPose& p;
    const ShoulderFrame& bind;
    const af::garment::Workwear& paper;
    const afedit::ResidentCard& card;
    double waistX,waistY,chestX,chestY,armDepth;
    static constexpr double throat=.375;
    static V waistSize(const afedit::ResidentCard& card,const af::garment::Workwear& paper){
        const double air=.74*paper.radialEase();
        return {card.fit.waist[0]*.0005+air,card.fit.waist[1]*.0005+air,0.};
    }
    Bodice(Cutter& c,const ShoulderFrame& b,Local actor):
        cut(c),p(c.p),bind(b),paper(*c.workwear),card(afedit::residents[int(actor)]){
        const auto& fit=card.fit;
        const double air=paper.radialEase();
        const V waist=waistSize(card,paper);
        waistX=waist.x;waistY=waist.y;
        chestX=fit.ribs[0]*.0005+air;
        chestY=fit.ribs[1]*.0005+air;
        armDepth=paper.armscye*.001-bind.fit.outer;
    }
    V waist(double side,double face,double u,double t,double out)const{
        const double a=u*pi*.5;
        const V from=p.waist+p.pelvis.world({side*std::sin(a)*(waistX+out),face*std::cos(a)*(waistY+out),0.});
        const double gather=.0026*std::cos(12.*u+3.*t)*std::sin(pi*t);
        const double depth=chestY*(face>0.?1.12:.94);
        const V to=bind.world({side*(chestX+out)*std::sin(a),
            .003+face*(depth+out)*std::cos(a),-armDepth+.008*std::cos(a)});
        const auto normal=bind.axes0.world({side*std::sin(a),face*std::cos(a),0.});
        return tailoring::between(from,to,t)+normal*(gather+.003*std::sin(pi*t));
    }
    V neckline(double side,double face,double fraction,double extra=0.)const{
        const double angle=fraction*pi*.5;
        const double x=side*std::sin(angle),y=face*std::cos(angle);
        const double front=std::max(y,0.);
        const double h=bind.fit.inner+.008-.036*front*front+.004*std::max(-y,0.);
        const V aim=bind.section(p,h,x,y);
        return aim+bind.axes0.world({x*(.009+extra),y*(.009+extra),extra*.46});
    }
    V shoulder(double side,double face,double u,double extra=0.)const{
        if(u<throat)return neckline(side,face,u/throat,extra);
        const double t=(u-throat)/(1.-throat);
        const V collar=neckline(side,face,1.,extra);
        const V tip=p.shoulder[side>0]+bind.axes0.world({side*.01,.002,bind.fit.outer+.006+extra});
        return tailoring::between(collar,tip,t)+bind.axes0.z*(.005*std::sin(t*pi));
    }
    V sleeveLine(double side,double face,double t,double out=0.)const{
        const double angle=t*pi,a=.5-.5*std::cos(angle);
        const V bottom=waist(side,face,1.,1.,out),top=shoulder(side,face,1.,out);
        const double height=std::sin(angle);
        const double width=std::clamp(.00051*card.fit.upperArm[1]+.023,.06,.094)+out;
        const double x=-(face>0.?.022:.011)*height*height;
        const V rim=tailoring::between(bottom,top,a)+bind.axes0.world({side*x,face*width*height,0.});
        return cut.underYoke(side>0.,rim);
    }
    // The sleeve head and both plies use this same armhole curve. A
    // sleeveless layer is bound independently just inside its cut edge.
    struct Line {V base,top;};
    Line section(double side,double face,double u,double out)const{
        return {waist(side,face,u,1.,out),shoulder(side,face,u,out)};
    }
    V curve(const Line& column,const Line& last,V seam,double face,double u,double t)const{
        const double a=.5-.5*std::cos(t*pi);
        const double blend=t+(a-t)*u*u;
        V point=tailoring::between(column.base,column.top,blend);
        const V chord=tailoring::between(last.base,last.top,blend);
        const double crown=std::sin(pi*t);
        point=point+(seam-chord)*std::pow(u,3.);
        return point+bind.axes0.y*(face*.011*crown*(1.-u));
    }
    V upper(double side,double face,double u,double t,double out=0.)const{
        return curve(section(side,face,u,out),section(side,face,1.,out),
                     sleeveLine(side,face,t,out),face,u,t);
    }
    // Coordinates common to the shirt, its folded placket and a separate
    // sleeveless outer pattern. The break is the underarm station.
    V flat(double side,double face,double u,double v,double out=0.)const{
        if(v<=.5)return waist(side,face,u,v*2.,out);
        return upper(side,face,u,v*2.-1.,out);
    }
    V part(double side,double face,double u,double v,double out=0.)const{
        const V base=flat(side,face,u,v,out);
        const double a=.25*side*(face>0.?u:2.-u);
        return base+cut.travel(wear::Piece::Bodice,a,1.-v);
    }
    V around(double angle,double v,double extra=0.)const{
        const double x=std::sin(angle),y=std::cos(angle);
        return part(x>=0.?1.:-1.,y>=0.?1.:-1.,std::atan2(std::abs(x),std::abs(y))/(pi*.5),v,extra);
    }
    void standing(Finish shell,Finish under,Finish trim){
        const double top=bind.size.collarStand;
        auto collar=[&](double side,double u,double v,double extra){
            const double a=pi*u,x=side*std::sin(a),y=std::cos(a);
            const double face=y>0.?1.:-1.;
            const V base=neckline(side,face,std::asin(std::abs(x))/(pi*.5));
            const double rise=top+(bind.size.collarFront-top)*std::pow(std::max(0.,y),5.);
            const V high=bind.section(p,rise,x,y)+bind.axes0.world({.009*x,.011*y,0.});
            const double turn=std::sin(pi*v)*.002+extra;
            return tailoring::between(base,high,v)+bind.axes0.world({x*turn,y*turn,0.});
        };
        for(double side:{-1.,1.}){
            const int n=cut.fine?22:15;
            cut.cut(n,6,shell,[&](double u,double v){return collar(side,u,v,.001);},false);
            cut.cut(n,2,under,[&](double u,double v){return collar(side,u,1.-.24*v,.001-.014*v);},false);
            cut.cut(n,1,trim,[&](double u,double v){return collar(side,u,.894+.064*v,.0023);},false);
            cut.cut(1,8,trim,[&](double u,double v){return collar(side,.014*u,v,.0027);},false);
            if(cut.fine)cut.sprig([&](double u,double v){return collar(side,.157+.43*u,.155+.604*v,.0028);},4,trim,.71);
        }
        auto clasp=collar(1.,0.,.43,.006);
        cut.pad(clasp,bind.axes0,.012,.006,.012,trim,.82,10);
        cut.pad(clasp+bind.axes0.y*.004,bind.axes0,.008,.004,.008,under,1.,8);
    }
    void pointCollar(Finish linen,Finish shadow,Finish trim,bool lace){
        linen.fibre=shadow.fibre=Fibre::Plain;
        const auto& size=bind.size;
        const int count=cut.fine?18:10;
        auto fold=[&](double side,double u,double v){
            const double a=.136+(pi-.136)*u;
            const double x=std::sin(a),y=std::cos(a);
            const double upper=bind.fit.inner+.038-.032*std::pow(std::max(0.,y),3.);
            const V base=neckline(side,y>0.?1.:-1.,std::asin(x)/(pi*.5));
            const V target=bind.section(p,upper,side*x,y)+bind.axes0.world({side*x*.008,y*.008,0.});
            return tailoring::between(base,target,v);
        };
        for(double side:{-1.,1.}){
            cut.cut(count,4,linen,[&](double u,double v){return fold(side,u,v);},false);
            auto edge=[&](double u,double v,double extra){
                const double a=.136+(pi-.136)*u,x=std::sin(a),y=std::cos(a);
                const V start=fold(side,u,1.);
                const double point=std::pow(1.-u,7.);
                const double depth=size.neckY+.044;
                const V fall=bind.world({side*((size.neckX+.034)*x+.049*point),
                    depth*y+.011+.024*point,bind.fit.inner-.007-(lace?.064:.048)*point+.004*x});
                const double sweep=smooth(u/.245);
                const V pointOnCloth=part(side,1.,.314+.286*sweep,
                    (lace?.818:.846)+.121*sweep,.013+.003*sweep);
                const V end=tailoring::between(pointOnCloth,fall,sweep);
                const V bloom=bind.axes0.world({side*x,y,.51})*(.008*std::sin(v*pi)+extra);
                return tailoring::between(start,end,v)+bloom;
            };
            cut.cut(count,6,linen,[&](double u,double v){return edge(u,v,0.);},false);
            cut.cut(count,1,shadow,[&](double u,double v){return edge(u,.948+.052*v,.001);},false);
            cut.cut(1,8,shadow,[&](double u,double v){return edge(.007*u,v,.0012);},false);
            cut.cut(count,1,shadow,[&](double u,double v){return edge(u,1.,.001-.004*v);},false);
            auto facing=[&](double u,double v,double out){
                const double base=lace?.616:.686;
                return part(side,1.,.028+u*.054+.104*v*v,base+(.993-base)*v,.002+out);
            };
            cut.cut(3,13,linen,[&](double u,double v){return facing(u,v,.002);},false);
            cut.cut(1,13,shadow,[&](double u,double v){return facing(.074*u,v,.003);},false);
            if(lace){
                for(int j=0;j<3;++j){
                    const double f=.21+j*.23;
                    const V eyelet=facing(.52,f,.006);
                    cut.pad(eyelet,bind.axes0,.0046,.0034,.0046,trim,.78,7);
                    const auto other=part(-side,1.,.055+.104*(f+.204)*(f+.204),.616+.377*(f+.204),.012);
                    cut.rod(eyelet,other,.00196,cut.dark);
                }
            }
        }
    }
    void vest(Finish dye,Finish trim,Finish binding){
        dye.fibre=cut.openRobe?Fibre::Brocade:Fibre::Twill;
        binding.fibre=Fibre::Braid;
        const int n=cut.fine?12:10,m=cut.fine?16:12;
        const double shoulderWidth=length(shoulder(1.,1.,1.)-shoulder(1.,1.,throat));
        const double facing=std::clamp(.001*paper.facing/shoulderWidth,.057,.22);
        const double depth=std::clamp(paper.opening*.001/length(p.waist-bind.root),.29,.54);
        // Two front edges turn from the button stand into the deep V.
        // The back remains continuous over both shoulder blades.
        auto point=[&](double side,double face,double u,double v,double extra){
            const double angle=face>0.?std::max(0.,(v-(1.-depth))/depth):0.;
            const double start=face>0.?(.37*angle+.042*angle*angle):0.;
            // Transfer waist suppression into the two darts, fading their
            // tips below the fullest part of the chest.
            const double dart=std::exp(-std::pow((u-.56-.065*v)/.073,2.))*
                (1.-smooth(v/.51))*.006;
            const double under=smooth((v-.474)/.246);
            const double end=cut.openRobe?1.:1.-(.166-.038*smooth((v-.8)/.2))*under;
            const double across=start+(end-start)*u;
            const double h=v-(cut.openRobe?.011:.029)*std::sin(v*pi)*u*u;
            const double edge=.0095+extra-dart;
            const V q=part(side,face,across,h,edge);
            const double overlap=face>0.?.009*(1.-smooth(angle/.34))*(1.-smooth(u/.23)):0.;
            const V bias=bind.axes0.world({-side*overlap,face*(side>0.?.002:.0)*(1.-v)*(1.-u),
                   (.003+extra)*smooth((v-.6)/.35)});
            return q+bias;
        };
        for(double side:{-1.,1.})for(double face:{-1.,1.}){
            const auto finish=face<0.?Finish{tailoring::tint(dye.rgb,.93),dye.rough,dye.metal,dye.fibre}:dye;
            cut.cut(n,m,finish,[&](double u,double v){return point(side,face,u,v,0.);},false);
            auto path=[&](double u,double v,double air){return point(side,face,u,v,air);};
            if(cut.openRobe){
                // Continue the facing to the actual outer sleeve rim,
                // around the full armscye and under the lifted elbow.
                const auto& opening=cut.opening[side>0.];
                cut.cut(opening.n/2,3,dye,[&](double u,double v){
                    const int k=int(u*opening.n*.5+.5);
                    const auto slot=face<0.?(opening.n-k)%opening.n:k;
                    const V sleeve=cut.mesh.vertices[opening.outer[slot]].position;
                    const V away=bind.axes0.world({side*.012,face*.007*std::sin(u*pi),-.007*(1.-u)});
                    const V fold=path(.96,.486+.514*u,.004);
                    return tailoring::between(fold,sleeve,v)+away*std::sin(v*pi);
                },false);
            }
            // Front fold or centre-back seam and the shaped facing at the armhole.
            cut.cut(2,m,binding,[&](double u,double v){return path(.043*u,v,.0015);},false);
            if(face>0.)cut.cut(1,m,trim,[&](double u,double v){return path(.066+.009*u,v,.002);},false);
            cut.cut(2,12,binding,[&](double u,double v){return path(1.-.236*facing*u,.433+.567*v,.001);},false);
            cut.cut(1,12,dye,[&](double u,double v){return path(1.,.433+.567*v,-std::max(.012,paper.allowance*.001)*u);},false);
            if(cut.fine){
                cut.cut(1,13,trim,[&](double u,double v){return path(.956+.007*u,.435+.565*v,.002);},false);
                auto stem=[&](double u,double v){
                    return path(.543+.055*v+.4*u,.089+.81*v,.003);
                };
                cut.sprig(stem,15,trim,1.);
                if(face>0.)cut.sprig([&](double u,double v){return path(.148+u*.44,.56+.393*v,.0037);},9,trim);
                cut.cut(1,10,binding,[&](double u,double v){return path(.534+.012*u+.033*v,.395*v,.001);},false);
            }
        }
        for(int i=0;i<3;++i){
            const double f=(1.-depth)*(.237+.286*i);
            const V at=point(1.,1.,.034,f,.004);
            cut.pad(at,bind.axes0,.009,.005,.009,trim,.74,10);
            cut.pad(at+bind.axes0.y*.003,bind.axes0,.004,.003,.004,{0xe6c88e,.42f,.65f},1.,8);
            cut.rod(at,point(-1.,1.,.166,f,.004),.00175,binding);
        }
        auto back=[&](double x,double h,double extra){return point(x<0.?-1.:1.,-1.,std::abs(x)*.876,.121+.086*h,extra);};
        cut.cut(18,3,dye,[&](double u,double v){return back(u*2.-1.,v,.006);},false);
        for(double x:{-.15,.15})cut.rod(back(x,-.084,.013),back(x,1.084,.013),.0024,trim);
        for(double h:{-.084,1.084})cut.rod(back(-.15,h,.013),back(.15,h,.013),.0024,trim);
    }
    void wrapNeck(Finish outer,Finish inner,Finish gold){
        outer.fibre=Fibre::Twill;inner.fibre=Fibre::Plain;
        auto edge=[&](double side,double u,double v,double air){
            const double arc=.378-.772*std::pow(v,1.11)+.155*(u-.5);
            const double x=side*arc;
            const double height=1.-.476*v;
            const double fold=(.008+(side>0.?.005:.0))*(1.-smooth((v-.49)/.19));
            return part(x>=0.?1.:-1.,1.,std::abs(x),height,air+fold+.0018);
        };
        auto back=[&](double side,double u,double t){
            const V start=neckline(side,-1.,u);
            const V upper=bind.section(p,bind.fit.inner+.039,side*std::sin(u*pi*.5),-std::cos(u*pi*.5));
            return tailoring::between(start,upper,t);
        };
        for(double side:{1.,-1.}){
            // The turn of the undershirt remains visible above the crossing.
            cut.cut(5,12,inner,[&](double u,double v){
                const double station=.331*std::pow(v,.79);
                return part(side,1.,station*u,.766+.234*v,.0032);
            },false);
            cut.cut(10,4,outer,[&](double u,double v){return back(side,u,v);},false);
            cut.cut(7,27,outer,[&](double u,double v){return edge(side,u,v,0.);},false);
            cut.cut(2,27,inner,[&](double u,double v){return edge(side,-.15+.197*u,v,.001);},false);
            for(double s:{.107,.849})cut.cut(1,27,gold,[&](double u,double v){return edge(side,s+.046*u,v,.002);},false);
            cut.cut(5,6,outer,[&](double u,double v){
                return tailoring::between(back(side,1.,u),edge(side,u,.073,0.),v);
            },false);
        }
    }
    void shirt(){
        if(cut.motion)cut.motion->solve(wear::Piece::Bodice,{12,7,.004,true,true},
            [&](double u,double v){
                const double x=std::sin(u*2.*pi),y=std::cos(u*2.*pi);
                const double column=std::atan2(std::abs(x),std::abs(y))/(pi*.5);
                return flat(x>0.?1.:-1.,y>0.?1.:-1.,column,1.-v);
            });
        cut.fittedWaist={waistX/cut.s,waistY/cut.s,0.};
        const int across=cut.fine&&!cut.openRobe?16:8,lower=cut.fine?8:6,cap=cut.fine?10:8;
        const int top=lower+cap,neck=int(throat*across);
        std::array<std::array<uint32_t,22>,2> centre{};
        auto& mesh=cut.mesh;
        const size_t start=mesh.vertices.size();
        for(int j:{0,1}){
            const double side=j?1.:-1.;
            auto& seam=cut.opening[j];seam.n=cap*2;
            std::array<uint32_t,20> shoulderSeam{},sideSeam{};
            for(int part=0;part<2;++part){
                const double face=part?-1.:1.;
                const bool reverse=side*face>0.;
                uint32_t previous[18]{};
                // A vertical cut has one shoulder and waist station. Each
                // horizontal cut has one armscye. Share them in this pose
                // only, so edited patterns and the next pose stay live.
                std::array<Line,17> lines;
                for(int column=0;column<=across;++column)
                    lines[column]=section(side,face,double(column)/across,0.);
                for(int row=0;row<=top;++row){
                    uint32_t prior=0,acrossOld=0;
                    const double t=row<=lower?.5*row/lower:.5+.5*(row-lower)/cap;
                    const V rim=row>lower?sleeveLine(side,face,t*2.-1.):V{};
                    for(int column=0;column<=across;++column){
                        const double u=double(column)/across;
                        uint32_t index;
                        if(j&&column==0)index=centre[part][row];
                        else if(part&&column==across&&row<=lower)index=sideSeam[row];
                        else if(part&&row==top&&column>=neck)index=shoulderSeam[column];
                        else{
                            const V rest=row<=lower?waist(side,face,u,t*2.,0.):
                                curve(lines[column],lines[across],rim,face,u,t*2.-1.);
                            const double a=.25*side*(face>0.?u:2.-u);
                            const V location=rest+cut.travel(wear::Piece::Bodice,a,1.-t);
                            const double shade=1.+.014*std::sin(18.*u+row*.56);
                            index=mesh.add({location,{},u*.245,.39*double(row)/top,
                                tailoring::tint(paper.sleeve,shade),cut.wool.rough});
                            cut.finish(mesh.vertices.back(),cut.wool);
                        }
                        if(!j&&column==0)centre[part][row]=index;
                        if(!part&&row==top)shoulderSeam[column]=index;
                        if(!part&&column==across&&row<=lower)sideSeam[row]=index;
                        if(column==across&&row>=lower){
                            int k=row-lower;
                            seam.stitches[part?(seam.n-k)%seam.n:k]=index;
                        }
                        if(column&&row){
                            uint32_t left=acrossOld,right=previous[column];
                            if(reverse)mesh.quad(left,prior,index,right);
                            else mesh.quad(left,right,index,prior);
                            auto normal=cross(mesh.vertices[right].position-mesh.vertices[left].position,
                                              mesh.vertices[prior].position-mesh.vertices[left].position);
                            if(reverse)normal=-normal;
                            for(auto z:{left,right,index,prior}){
                                auto& v=mesh.vertices[z];v.normal=v.normal+normal;
                            }
                        }
                        acrossOld=previous[column];prior=index;previous[column]=index;
                    }
                }
            }
        }
        for(size_t i=start;i<mesh.vertices.size();++i)mesh.vertices[i].normal=unit(mesh.vertices[i].normal);
    }
};
}
