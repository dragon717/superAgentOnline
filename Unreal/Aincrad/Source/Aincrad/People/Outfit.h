#pragma once
#include "People/Performance.h"
#include "People/GarmentSupport.h"
#include "Wear/Panel.h"
#include "../../../Plugins/AetherForge/CoreLib/include/af/Workwear.h"

namespace ain::people::tailoring {
using Fibre=ClothFinish;
struct Finish {
    uint32_t rgb;
    float rough=.8f,metal=0;
    Fibre fibre=Fibre::None;
};
inline V between(V a,V b,double f){return a+(b-a)*f;}
inline Basis orient(V z,V right){
    z=unit(z);
    V y=unit(cross(z,right));
    if(length(y)<.5)y=unit(cross(z,std::abs(z.y)<.8?Y:X));
    return {cross(y,z),y,z};
}
inline uint32_t tint(uint32_t c,double f){
    auto channel=[&](int n){return uint32_t(std::min(255.,double(c>>n&255)*f+.5))<<n;};
    return channel(16)|channel(8)|channel(0);
}
// Optional cut ranges into the final indexed mesh. Used by the fitting
// checks without adding any attributes to a rendered vertex.
enum class Cut:uint8_t { Jacket, Bag, Legs, Soles, Hips, Letter, Hands, Apron, Boots, Count };
struct CutSpan { Cut cut;size_t first,end; };
using CutList=std::vector<CutSpan>;
struct Cutter {
    Mesh& mesh;
    const BodyPose& p;
    int role;
    bool fine;
    double s;
    Finish hide{0x603e2d,.59f,0,Fibre::Leather},dark{0x392922,.65f,0,Fibre::Leather},
           welt{0x956641,.54f,0,Fibre::Braid},steel{0x889095,.36f,.88f,Fibre::Metal},
           brass{0xb4945c,.42f,.8f,Fibre::Metal},iron{0x485158,.45f,.74f,Fibre::Metal},
           wool{0x202d39,.86f,0,Fibre::Wool},shirt{0xbba37b,.79f,0,Fibre::Plain},
           skirt{0x32625e,.75f,0,Fibre::Twill};
    bool bespoke=false,withApron=true,withPouch=true;
    uint32_t courierSkin=0;
    const af::garment::Workwear* workwear=nullptr;
    bool vambraces=false;
    bool openRobe=false,planted=false,drapedShoulder=false,returnStride=false;
    double groundZ=0.,capHeight=0.;
    double soleAdjustment[2]{};
    Basis clavicle{};
    const Pose* soundboard=nullptr;
    wear::Panels* motion=nullptr;
    using Piece=wear::Piece;
    V travel(Piece key,double u,double v)const{return motion?motion->sample(key,u,v):V{};}
    // Fit once in sewing coordinates. Extra lift is a second ply of the
    // same moving surface, and never creates a second simulation.
    template<class Form>auto draped(Piece key,wear::PanelFit fit,Form form,bool reverse=false){
        if(motion)motion->solve(key,fit,[&](double u,double v){return form(u,reverse?1.-v:v,0.);});
        return [this,form,key,reverse](double u,double v,double lift){
            return form(u,v,lift)+travel(key,u,reverse?1.-v:v);
        };
    }
    // Keep the working forearm on the string side. The turn of a loose
    // sleeve compresses over the rim before it hangs down past the bowl.
    V overStrings(V cloth)const{
        if(!soundboard)return cloth;
        const V q=soundboard->local(cloth);
        if(q.y<-.035||q.y>.096)return cloth;
        const double edge=std::hypot(q.x/.166,q.z/.195);
        if(edge>1.42)return cloth;
        const double face=.081+.010*smooth((.072-std::abs(q.x))/.043);
        const double support=face-.162*smooth((edge-1.101)/.315);
        return cloth+soundboard->r.y*std::max(0.,support-q.y);
    }
    // Each open armscye is the ordered stitch line already emitted by the
    // two bodice panels. 0 is the underarm; the opposite index is the apex.
    struct Armscye {
        std::array<uint32_t,24> stitches{},outer{};
        int n=0,first=0,direction=1;
        std::array<double,24> intake{};
        double length=0.,flatLength=0.;
        int slot(int j)const{return (first+direction*j+2*n)%n;}
    };
    Armscye opening[2]{};
    V fittedWaist{};
    // Measured semi-axes in metres. The visitor without a fitting card
    // keeps the stock vambrace and shoulder harness.
    double forearmSize=0.,bicepSize=0.;
    V shoulderStud[2]{},capeAnchor[2]{};
    // The top of each tasset is fastened under the lower belt edge.
    // Keep the same datum for the straps, front closure and the plate.
    V waistBelt(double a,double t,double extra)const{
        const double offset=.015+.007*(1.-t)+extra;
        return p.waist+p.pelvis.world({std::cos(a)*(fittedWaist.x+.017+offset),
            std::sin(a)*(fittedWaist.y+.022+offset),.051*(t-.55)+.006*std::cos(a)})*s;
    }
    Pose mail{};
    CutList* list=nullptr;
    void record(Cut panel,size_t first)const{
        if(list)list->push_back({panel,first,mesh.indices.size()});
    }
    V underYoke(int side,V point)const{
        if(!courierSkin)return point;
        // Fit the shirt inside the same shoulder capsule that carries the
        // simulated cape. Keep its seam and the first sleeve rows together.
        const V from=p.shoulder[side],span=p.elbow[side]-from;
        const double t=sat(dot(point-from,span)/std::max(1.e-9,dot(span,span)));
        const V delta=point-from-span*t;
        const double r=(.054-.006*t)*s,d=length(delta);
        if(d<r)return point;
        const double amount=1.-smooth((t-.54)/.38);
        return point-delta*((d-r)*amount/d);
    }
    void setSleeve(const Armscye& hole){
        if(!hole.n)return;
        // The sleeve is a UV chart of its own. Sew the rim to the actual
        // shirt vertices, keeping the interior ring and its own grain.
        const uint32_t start=uint32_t(mesh.vertices.size())-hole.n-1;
        for(size_t k=mesh.indices.size()-6*hole.n;k<mesh.indices.size();++k){
            auto& index=mesh.indices[k];
            if(index>=start)index=hole.stitches[hole.slot(int(index-start))];
        }
        mesh.vertices.resize(start);
    }
    void finish(Vertex& v,Finish mat)const{
        v.finish=mat.fibre==Fibre::None&&mat.metal>.42f?Fibre::Metal:mat.fibre;
        if(motion&&v.finish!=Fibre::None)v.damp=uint8_t(255.*sat(motion->rain)+.5);
    }
    // Tangents from the actual cut include pleats and folds. Average the duplicate UV seam.
    template<class F> void cut(int n,int m,Finish mat,F point,bool wrap=true){
        const auto first=uint32_t(mesh.vertices.size());
        const size_t index=mesh.indices.size();
        mesh.indices.resize(index+size_t(n)*m*6);
        auto* triangles=mesh.indices.data()+index;
        auto at=[&](int i,int j)->Vertex&{return mesh.vertices[first+i+j*(n+1)];};
        for(int j=0;j<=m;++j)for(int i=0;i<=n;++i){
            V a=point(double(i)/n,double(j)/m);
            double u=i?at(i-1,j).u+length(a-at(i-1,j).position):0;
            double v=j?at(i,j-1).v+length(a-at(i,j-1).position):0;
            // Keep yarn frequency out of the coarse mesh. The pixel
            // footprint and the actual grain are available in the shader.
            const bool dyed=mat.fibre!=Fibre::None;
            const double fade=dyed?1.:1.+.038*std::sin(39*u+13*v)*std::cos(20*v)+.022*std::cos(81*v-31*u);
            const double scuff=!dyed&&mat.rough<.7f?std::max(0.,cos(95*u+63*v)*sin(37*v)-.67):0;
            mesh.add({a,{},u,v,dyed?mat.rgb:tint(mat.rgb,fade+scuff*.19),float(mat.rough+scuff*.12),mat.metal});
            finish(mesh.vertices.back(),mat);
            if(i&&j){
                const uint32_t d=first+i+j*(n+1);
                triangles[0]=d-n-2;triangles[1]=d-n-1;triangles[2]=d;
                triangles[3]=d-n-2;triangles[4]=d;triangles[5]=d-1;
                triangles+=6;
            }
        }
        for(int j=0;j<=m;++j){
            auto* row=&at(0,j);
            const auto* below=j?row-(n+1):row;
            const auto* above=j<m?row+n+1:row;
            for(int i=0;i<=n;++i){
                const V du=row[i==n?(wrap?1:n):i+1].position-row[i?i-1:(wrap?n-1:0)].position;
                row[i].normal=unit(cross(du,above[i].position-below[i].position));
            }
        }
    }
    // Sample the actual sewn triangles, using Mesh::quad's diagonal.
    // An applique must follow both the solver and subsequent contact
    // corrections. Index the mesh so appending thread can reallocate it.
    struct Patch {
        const Mesh& surface;
        size_t first;
        int across,down;
        V at(double u,double v,double lift)const{
            const double a=sat(u)*across,b=sat(v)*down;
            const int i=std::min(int(a),across-1),j=std::min(int(b),down-1);
            const double x=a-i,y=b-j;
            auto sample=[&](int du,int dv){
                const auto& q=surface.vertices[first+(j+dv)*(across+1)+i+du];
                return q.position+q.normal*lift;
            };
            return sample(0,0)*(1.-std::max(x,y))+sample(1,1)*std::min(x,y)+
                (x>y?sample(1,0):sample(0,1))*std::abs(x-y);
        }
    };
    // Mirrored, tapered leaves with a central spine. Width and length
    // are expressed on the local cut so the mark follows its grading.
    template<class Surface>void palmette(Surface at,Finish thread){
        cut(1,5,thread,[&](double u,double v){return at((u-.5)*(.12-.083*v),v);},false);
        for(double side:{-1.,1.})for(int j=0;j<3;++j){
            cut(1,5,thread,[&](double u,double v){
                const double taper=std::sin(pi*v),length0=.94-.243*j;
                const double arc=.026+v*length0+.18*std::sin(pi*v);
                return at(side*(arc+(.029+.286*taper)*(u-.5)),.023+.222*j+.412*v-.134*taper);
            },false);
        }
    }
    // A peened rivet is seated in its plate. Keep the edge, chamfer
    // and crown, with the shank enclosed by the metal beneath it.
    void stud(V at,V axis,double radius,Finish material){
        const Basis frame=orient(axis,p.chest.x);
        const auto n=uint32_t(mesh.vertices.size());
        auto vertex=[&](V pos,V normal,double u,double v){
            mesh.add({pos,normal,u,v,material.rgb,material.rough,material.metal});
            finish(mesh.vertices.back(),material);
        };
        vertex(at+frame.z*(radius*.52),frame.z,0.,0.);
        const int sides=fine?8:6;
        for(int k=0;k<sides;k++){
            const V ray=frame.world(radial(2.*pi*k/sides));
            const uint32_t j=n+1+2*k,j1=n+1+2*((k+1)%sides);
            vertex(at+(ray*.79+frame.z*.38)*radius,unit(ray*.55+frame.z),radius,k*radius);
            vertex(at+(ray-frame.z*.27)*radius,ray,2.*radius,k*radius);
            mesh.tri(n,j,j1);mesh.quad(j,j+1,j1+1,j1);
        }
    }
    // Closed rolled borders, rivets, buckles and the satchel share this rounded section.
    void pad(V c,Basis b,double x,double y,double z,Finish mat,double power=1,int n=8){
        if(mat.fibre==Fibre::Braid&&mat.metal>.35f)mat.fibre=Fibre::Metal;
        auto shape=[&](double a){
            const double h=std::abs(a)<1e-9?0.:std::abs(a);
            return std::copysign(power==1.?h:std::pow(h,power),a);
        };
        // Compute the two axes of the profile independently. A rib
        // repeats for every latitude and a latitude for every rib.
        std::array<V,5> height{};
        for(int j=0;j<=4;j++){
            const double h=(j*.25-.5)*3.139;
            height[j]={shape(cos(h)),z*shape(sin(h)),0.};
        }
        constexpr int rows=32;
        std::array<V,rows+1> ring;
        auto horizontal=[&](double u){
            const double a=2.*pi*u;
            return V{x*shape(cos(a)),y*shape(sin(a)),0.};
        };
        if(n<=rows)for(int i=0;i<=n;i++)ring[i]=horizontal(double(i)/n);
        cut(n,4,mat,[&](double u,double v){
            const auto& h=height[int(v*4.)];
            const V r=n<=rows?ring[int(u*n+.5)]:horizontal(u);
            return c+b.world({r.x*h.x,r.y*h.x,h.y})*s;
        });
    }
    void rod(V a,V b,double r,Finish f){
        Basis frame=orient(b-a,p.chest.x);
        cut(6,1,f,[&](double u,double v){return between(a,b,v)+frame.world(radial(u*2*pi))*(r*s);});
    }
    // A leaf, stem and two sprays are laid directly on the sampled
    // panel. The same pattern is transported by a sash, sleeve or skirt.
    template<class Track>void sprig(Track at,int leaves,Finish thread,double width=1.){
        cut(1,leaves*2,thread,[&](double u,double v){
            return at(((u-.5)*.027+.03*std::sin(v*2.*pi))*width,v);
        },false);
        for(int k=0;k<leaves;k++){
            const double sign=k%2?1.:-1.;
            cut(1,4,thread,[&](double u,double v){
                const double h=(k+.11+.82*v)/leaves;
                const double a=std::sin(pi*v);
                const double sweep=sign*(.039+.157*v+.015*a);
                return at((sweep+.03*std::sin(h*2.*pi)+(u-.5)*(.069*a+.006))*width,h);
            },false);
        }
    }
    static double pouchStation(bool post){return post?pi+.814:2.66;}
    static Pose pouchFrame(const BodyPose& pose,double width,double depth,bool post){
        const double a=pouchStation(post),volume=post?1.39:1.;
        const Basis axes=pose.pelvis;
        const Basis local{axes.x*std::sin(a)-axes.y*std::cos(a),axes.x*std::cos(a)+axes.y*std::sin(a),axes.z};
        // Measure the pouch from its inner face. The same stand-off is
        // consumed by the gripping hand and the cut, including in a gale.
        const V belt=pose.waist+axes.world({std::cos(a)*(width+.017),std::sin(a)*(depth+.022),
                          -.051*.55+.006*std::cos(a)-(post?.037:.052)*volume})*pose.scale;
        const double offset=(.038*volume+(post?.010:.024))*pose.scale;
        return {belt+local.y*offset,local};
    }
    void dress(){
        bool lady=role==1,smith=role==2,guard=!role;
        if(!bespoke){
            if(lady)wool=shirt;
            if(smith){wool={0x776955};hide={0x54392a,.68f};}
        }
        const Basis C=p.chest,P=p.pelvis;
        int N=fine?40:(lady?20:16),L=fine?18:(lady?11:8);
        // Natural waist is the datum shared by the coat, apron and belt.
        V W=p.waist;
        double width=opening[0].n?fittedWaist.x:lady?.136:smith?.174:.154;
        double depth=opening[0].n?fittedWaist.y:lady?.099:smith?.126:.111;
        auto unbound=[&](double a,double t,double offset){
            double x=cos(a),y=sin(a),h=smooth(t*2.2);
            V center=between(W,p.neck,t);
            double chest=sin(pi*t), shoulder=smooth((t-.5)/.29);
            double rx=width+.021*chest+.031*shoulder;
            double ry=depth+.013*chest+.003*shoulder;
            if(lady)ry+=.017*std::max(0.,y)*exp(-35*(t-.58)*(t-.58));
            double taper=smooth((t-.665)/.335);
            rx+=(.080-rx)*taper;ry+=(.069-ry)*taper;
            double d=offset+(.005*sin(9*a+t*4)+.004*sin(15*a-3*t)+.006*sin(32*t+3*sin(3*a)))*(.31+.69*(1-h));
            if(!guard){
                // Sloped shoulder and a curved armscye under the sleeve head.
                rx+=.021*exp(-95*(t-.789)*(t-.789))*x*x;
                ry-=.008*exp(-35*(t-.821)*(t-.821));
                d+=.004*sin(8*a-11*t)*sin(t*pi);
                d+=.006*sin(12*a+4*sin(t*5))*exp(-28*(t-.22)*(t-.22));
            }
            V local{x*(rx+d),y*(ry+d),-.024*x*x*taper};
            if(!guard)local.z+=.017*x*x*exp(-58*(t-.77)*(t-.77));
            return center+between(P.world(local),C.world(local),h)*s;
        };
        if(!bespoke&&motion)motion->solve(Piece::Bodice,{12,7,.004,true,true},
            [&](double u,double v){return unbound(2.*pi*u,1.-v,0.);});
        auto body=[&](double a,double t,double offset){
            const auto point=unbound(a,t,offset);
            return bespoke?point:point+travel(Piece::Bodice,a/(2.*pi),1.-t);
        };
        if(!bespoke)standardUpper(body,N,C,guard,lady,smith);
        lower(body,guard,lady,smith,N,L,C,P,W,width,depth);
    }
    template<class Surface>void standardUpper(Surface body,int N,Basis C,bool guard,bool lady,bool smith){
        cut(N,fine?24:8,wool,[&](double u,double t){return body(2*pi*u,guard?t*.934:t*.855,0);});
        auto strip=[&](double start,double end,double half,Finish mat,double lift){
            cut(fine?6:2,fine?16:8,mat,[&](double u,double t){
                if(!guard)t*=.855;
                double a=start+(end-start)*t+(2*u-1)*half;
                return body(a,t,lift+.003*sin(pi*u));
            },false);
        };
        strip(pi*.5,pi*.5,.066,guard?Finish{0x303e47}:dark,.003);
        if(guard){
            strip(2.62,.56,.143,hide,.01);
            strip(3.66,5.72,.143,hide,.01);
            for(double edge:{-.121,.121}){
                strip(2.62+edge,.56+edge,.007,welt,.014);
                strip(3.66+edge,5.72+edge,.007,welt,.014);
            }
        }
        if(smith){
            strip(.71,1.04,.13,dark,.006);strip(2.43,2.10,.13,dark,.006);
            cut(14,8,hide,[&](double u,double v){return body(pi*.5+(u-.5)*(2.25-v),v*.715,.012);},false);
        }
        if(fine){
            // Top-stitch on the doublet placket and the shoulder strap.
            for(int j=0;j<28;++j){
                double t=.026+j*.029;
                auto seam=[&](double h){
                    double a=guard?2.62-2.06*h+.096:pi*.5+.048;
                    return body(a,h,guard?.016:.007);
                };
                rod(seam(t),seam(t+.014),.00094,guard?welt:Finish{0xc3a377});
            }
            if(guard){
                for(double t:{.32,.41}){
                    double a=2.62-2.06*t;
                    rod(body(a-.14,t-.017,.017),body(a+.14,t+.017,.017),.0035,brass);
                }
                for(double side:{-1.,1.}){
                    double a=2.62+side*.14;
                    rod(body(a-2.06*.32,.32-.017*side,.017),body(a-2.06*.41,.41-.017*side,.017),.0028,brass);
                }
            }
            if(smith)for(double side:{-1.,1.})
                pad(body(pi*.5+side*.46,.68,.018),C,.01,.006,.01,brass);
        }
        if(fine&&!smith)for(int j=1;j<=6;++j){
            double t=j*.126;
            pad(body(1.58,t,.009),C,.006,.004,.006,guard?brass:dark);
        }
        // Bias-wrapped cowl. The lower edge droops over the sternum.
        // The neck cut is in skull space. Fold the standing collar back inside it.
        auto collar=[&](double a,double v){
            double x=cos(a),y=sin(a),front=std::max(0.,y);
            double radius=lady?.063:guard?.067:.082;
            double rim=smooth((v-.69)/.31);
            double h=.009*sin(3*a+.5)+.004*sin(6*a+2*v);
            V bottom=body(a,.789-.045*front,-.003);
            if(!guard)bottom=body(a,.855,0);
            double r=radius+(guard?0.:.021*std::max(0.,-y)*sin(pi*v))+.005*sin(4*a+v)+.007*sin(v*pi)-.027*rim;
            V rolled=p.eyes+p.skull.world({r*x,-.088+(r-.004)*y,-(guard?.152:.133)-.011*front+.008*sin(v*pi)+h*.42-.024*rim})*s;
            double f=std::min(v/.75,1.);
            V crown=body(a,.943,.001)+C.z*(.005*s);
            if(!guard)crown=crown+C.world({.033*x,-.031*std::max(0.,-y),0})*s;
            return between(between(bottom,crown,f),between(crown,rolled,f),f);
        };
        cut(N,fine?14:6,guard?Finish{0x51473a}:wool,[&](double u,double v){return collar(2*pi*u,v);});
        if(fine&&!guard){
            cut(N,2,lady?Finish{0x8a704e}:dark,[&](double u,double v){
                return collar(2*pi*u,.621+.022*v)+C.world(radial(2*pi*u))*(.0015*s);
            });
        }
        if(!guard){
            // Reinforced shoulder seams are sewn along the bias toward the sleeve heads.
            if(fine)for(double side:{-1.,1.}){
                cut(2,14,lady?Finish{0x978262}:Finish{0x574634},[&](double u,double v){
                    double a=(side>0?0.:pi)+(.043*u-.021)+.19*sin(pi*v);
                    return body(a,.736+.171*v,.003);
                },false);
            }
        }
        if(guard){
            // A single bias-cut wrap. The throat follows the head, the trailing end
            // is anchored below the left clavicle. Diagonal folds converge at the tuck.
            auto scarf=[&](double a,double t){
                double x=cos(a),y=sin(a),front=std::max(0.,y);
                double tuck=exp(-9*(1-cos(a-2.42)));
                double v=smooth((t-.74)/.26),b=smooth(t/.19);
                double h=(t-.11)/.72;
                double path=h+.132*sin(a*2+.2)+.22*x+.053*cos(a*3-4*h);
                double pleat=(.009*sin(path*17)+.003*sin(32*path+.7)+.003*sin(a*9+t*5))*(1-.65*tuck)*(1-.95*smooth((t-.63)/.19));
                double r=.162-.058*t+.022*sin(t*pi)+pleat-.021*tuck-.032*(1-b)-.049*v;
                r-=.009*front*smooth((t-.52)/.3);
                // Pinched folds running from the tuck toward the opposite shoulder.
                double crease=t-.62-.115*x-.052*sin(3*a);
                r+=front*(.009*exp(-420*crease*crease)-.010*exp(-780*(crease-.062)*(crease-.062)));
                double z=-.078+.147*t-.083*front*front*(1-t)-.041*x*(1-t)+.012*sin(3*a+t*3)
                      -.028*tuck-.020*v+.015*(1-b);
                V low=p.neck+C.world({x*r,y*r*.96,z})*s;
                V high=p.eyes+p.skull.world({x*r,-.082+y*r*.95,-.10-.035*front-.011*x-.033*v+pleat*.4-.012*std::max(0.,-y)})*s;
                return between(low,high,smooth((t-.52)/.32));
            };
            if(motion)motion->solve(Piece::Cape,{12,7,.011,true},
                [&](double u,double v){return scarf(2.*pi*u,1.-v);});
            auto wrap=[&](double a,double t){return scarf(a,t)+travel(Piece::Cape,a/(2.*pi),1.-t);};
            cut(fine?52:20,fine?26:9,Finish{0x6e6050,.92f},[&](double u,double t){return wrap(2*pi*u,t);});
            cut(fine?52:20,1,Finish{0x574939,.91f},[&](double u,double v){
                double a=2*pi*u;
                return between(wrap(a,.827),p.eyes+p.skull.world({.039*cos(a),-.084+.035*sin(a),-.134})*s,v);
            });
        }
    }
    // Leave the letter hand clear. All three turns are cut around the
    // forearm, sharing its twist and the sleeve's longitudinal gathers.
    template<class Sleeve>void rolledSleeve(Sleeve sleeve,const Basis& cuff,V wrist,V elbow,int side){
        const int n=fine?20:16;
        auto skin=[&](double a,double t){
            const double rise=smooth((t-.045)/.69);
            const double r=.028+.020*rise+.0018*std::cos(2.*a-.24);
            return between(wrist,elbow,t)+cuff.world({r*std::cos(a),r*.88*std::sin(a),0})*s;
        };
        auto line=[&](double a){return (workwear?1.-workwear->roll:.47)+.032*std::cos(a+.57)+.013*std::sin(3.*a);};
        auto rolledEnd=[&](double a){return line(a)+.202+.018*std::cos(2.*a);};
        cut(n,23,wool,[&](double u,double v){
            const double a=u*2.*pi,t=rolledEnd(a)+(2.32-rolledEnd(a))*v;
            const double folds=.0058*std::sin(37.*t+2.2*std::sin(3.*a+t))+
                               .0034*std::sin(57.*t+3.9*std::sin(2.*a));
            const double gathering=folds*smooth(v/.08)*std::exp(-12.*(t-.89)*(t-.89));
            const V point=sleeve(a,t,gathering);
            return t<1.12?point:underYoke(side,point);
        });
        setSleeve(opening[side]);
        // One continuous turn from the under-facing to the upper sleeve.
        // Changing the spacing around the wrist staggers the three folds.
        const auto turns=[&](double a,double v){
            const double arch=std::sin(pi*v);
            const double t=line(a)+(rolledEnd(a)-line(a))*v+.024*arch*std::sin(2.*a+5.*v);
            const double phase=3.*v+arch*(.136*std::sin(a*2.+v*3.)+.068*std::cos(3.*a+1.3));
            const double ridges=.0038*std::sin(3.*a+4.8*v)+.0021*std::sin(7.*a+3.*v);
            const double lip=(.009+.003*std::cos(4.*a-3.*v))*(.5-.5*std::cos(2.*pi*phase));
            return sleeve(a,t,lip+.003*(v-1.)+ridges*arch)-Z*(.004*s*arch);
        };
        const Finish cuffDye{0xe6d0b3,.77f,0,Fibre::Plain};
        cut(n,18,cuffDye,[&](double u,double v){return turns(2.*pi*u,v);});
        cut(n,3,{tint(cuffDye.rgb,.86),.85f,0,Fibre::Plain},[&](double u,double v){
            const double a=u*2.*pi,t=line(a);
            const double underside=.082*(1.-v)-.021*std::sin(pi*v);
            return between(skin(a,t),turns(a,0.),v)+cuff.z*(length(elbow-wrist)*underside);
        });
    }
    // Split the visible skirt at the stitched seams. The lower braids,
    // turned edges and lapped steel tassets ride the same moving doublet.
    static constexpr double plateStand=.014,lap=.004,fluteDepth=.004;
    static constexpr double tassetAllowance=plateStand+2.*lap+fluteDepth+.004+.004;
    void tassets(const Patch& panel){
        const Finish blue{0x243050,.74f,0,Fibre::Brocade};
        const Finish braid{workwear->trim,.48f,.19f,Fibre::Braid};
        for(int k=0;k<8;k++){
            const int rib=fine?5:3;
            auto piece=[&](double u,double v,double relief){
                const double fold=.058*(1.-v)*(1.-v);
                const double x=(k+fold+u*(1.-2.*fold))/8.;
                const double y=.024+.916*v+.027*std::pow(2.*u-1.,2.)*(1.-v);
                return panel.at(x,y,(.003+.007*std::sin(pi*u)*(1.-v)+relief)*s);
            };
            cut(rib,fine?9:6,blue,[&](double u,double v){return piece(u,v,0.);},false);
            for(double edge:{0.,.972})cut(1,8,braid,[&](double u,double v){
                return piece(edge+u*.028,v,.0015);
            },false);
            for(double h:{.008,.061})cut(rib,1,braid,[&](double u,double v){
                return piece(u,h+.012*v,.0018);
            },false);
            palmette([&](double u,double v){return piece(.5+.248*u,.076+.257*v,.0025);},braid);
        }
        for(double side:{-1.,1.}){
            const int width=fine?15:9;
            for(int layer=0;layer<3;layer++){
                auto lamella=[&](double u,double v,double extra){
                    const double arch=std::sin(pi*u);
                    const double a=.108+.255*u+.012*layer+.025*(1.-arch)*(.5-u)+.021*(1.-v);
                    const double base=.279+layer*.178+.153*arch-.047*std::cos(pi*u);
                    const double raise=plateStand+lap*layer+fluteDepth*arch+.004*(1.-v);
                    const double turn=side>0.?a:1.-a;
                    const V shell=panel.at(turn,base+.232*v,(raise+extra)*s);
                    if(layer!=2)return shell;
                    const V seam=waistBelt(.5*pi+2.*pi*turn,.19,-.003+extra);
                    return between(shell,seam,smooth((v-.34)/.66));
                };
                cut(width,4,layer==2?steel:iron,[&](double u,double v){return lamella(u,v,0.);},false);
                cut(width,1,brass,[&](double u,double v){return lamella(u,.062*v,.0015);},false);
                cut(width,1,dark,[&](double u,double v){return lamella(u,0.,-.009*v);},false);
                for(double edge:{0.,1.})cut(1,4,iron,[&](double u,double v){
                    return lamella(edge,v,-.011*u);
                },false);
                for(double u:{.062,.909}){
                    const V bolt=lamella(u,.36,0.);
                    stud(bolt,lamella(u,.36,.01)-bolt,.004*s,brass);
                }
            }
        }
    }
    template<class Surface>void lower(Surface body,bool guard,bool lady,bool smith,int N,int L,Basis C,Basis P,V W,double width,double depth){
        const bool gown=lady&&(!workwear||!workwear->rolled());
        const auto coatStart=mesh.vertices.size();
        GarmentSupport legs;
        const double motionWeight=smooth(p.stride/.29);
        if(workwear&&motionWeight>0.&&(gown||openRobe||withApron))legs.bind(p,guard,returnStride);
        const Finish pants{workwear?workwear->trouser:0x403b37u,.83f,0,Fibre::Twill};
        const Finish leather=workwear?Finish{workwear->leather,.59f,0,Fibre::Leather}:dark;
        // Linen breeches continue over the hips and meet the waistband under the coat.
        const auto hipIndex=mesh.indices.size();
        cut(N,6,pants,[&](double u,double v){
            double a=2*pi*u,r=.002+.998*std::min(1.,sqrt(v*3.8));
            // Gather the underlayer into the skirt waistband. Keep the
            // full hip section below the yoke instead of cutting it away.
            const double gather=workwear||courierSkin?smooth((v-.24)/.69):0.;
            const double rx=.161+(width-.009-.161)*gather;
            const double ry=.103+(depth-.009-.103)*gather;
            return between(p.hip-P.z*(.069*s),W,v)+P.world({rx*r*cos(a),ry*r*sin(a),0})*s;
        });
        record(Cut::Hips,hipIndex);
        auto hem=[&](double a,double t,double extra){
            double x=cos(a),y=sin(a),f=1-t;
            double reach=std::max(.01,length(p.hip-W)/s);
            double forwardLean=std::max(0.,dot(unit(p.knee[0]-p.thigh[0]),P.y)*(.5-.5*x))+
                          std::max(0.,dot(unit(p.knee[1]-p.thigh[1]),P.y)*(.5+.5*x));
            double lift=guard?.06*forwardLean*std::max(0.,y):0.;
            double drop=f*((workwear?workwear->hem*.001/s:reach+(lady?.75:smith?.35:.37))-lift);
            double d=drop-reach;
            double pleat=(.019*sin(10*a+2*f)+.013*sin(15*a-f)+.005*sin(6*a))*f;
            double rx=width+.066*smooth(drop/.18)+(lady?.082:.043)*f+extra+pleat;
            double ry=depth+.051*smooth(drop/.18)+(lady?.085:.051)*f+extra+pleat;
            // Place each continuous dress section around BOTH moving legs.
            // Projecting individual vertices to the closest knee can fold
            // neighbouring vertices onto opposite sides of the same joint.
            if(workwear&&(gown||openRobe)){
                const double waist=smooth(drop/.25);
                const double wave=(.008*std::sin(13.*a-1.2*f)+.006*std::sin(8.*a+.7*f))*f;
                V core=between(W,p.hip,sat(drop/reach));
                const double down=std::max(0.,drop-reach)*s;
                auto at=[&](int j){
                    const V hip=P.local(p.thigh[j]-p.hip),knee=P.local(p.knee[j]-p.hip);
                    const V ankle=P.local(p.ankle[j]-p.hip);
                    const V first=between(hip,knee,sat((hip.z+down)/std::max(.055,hip.z-knee.z)));
                    const V next=between(knee,ankle,sat((knee.z+down)/std::max(.055,knee.z-ankle.z)));
                    return between(first,next,smooth((down+knee.z+.092)/.184));
                };
                const V left=at(0),right=at(1);
                const double influence=smooth((drop-reach+.095)/.203);
                // Support of a rounded segment in the horizontal plane.
                // The smooth choice of end keeps the centre-front seam
                // continuous when the two knees exchange the lead.
                const V difference=(right-left)*.5;
                const double along=std::tanh((difference.x*x+difference.y*y)/(.095*s));
                const V support=(left+right)*.5+difference*along;
                const double air=.117+.032*f;
                rx=(width+.072*waist)*(1.-influence)+air*influence+wave+extra;
                ry=depth+.064*waist+.023*f+wave*.8+extra;
                core=core+P.world({support.x*influence,support.y*influence,-down});
                const double level=.011*f*(std::sin(a*5)+.38*std::sin(11*a+1.5*f));
                return core+P.world({x*rx,y*ry,level})*s;
            }
            double weight=smooth(.5+x*1.1);
            V center=between(W,p.hip,sat(drop/reach));
            if(d>0){
                auto deflect=[&](int i){
                    V upper=p.knee[i]-p.thigh[i],lower=p.ankle[i]-p.knee[i];
                    double u=d*s/length(upper);
                    double bend=std::max(0.,(d*s-length(upper))/length(lower));
                    V articulated=upper*std::min(u,1.)+lower*bend;
                    if(lady){
                        double mix=.5*(u+bend);
                        return between((upper+lower)*(mix*.70),articulated,.48);
                    }
                    return guard?between(-P.z*d,articulated,.76):articulated;
                };
                center=center+between(deflect(0),deflect(1),weight);
            }
            if(lady)center=center-P.z*(.014*f);
            double notch=guard?(.075*pow(std::max(0.,y),24)+.052*pow(std::max(0.,-y),14))*f*f:0;
            V fabric=center+P.world({rx*x,ry*y,notch+f*(.012*sin(5*a)+.006*sin(9*a))})*s;
            if(guard||smith)for(int side=0;side<2;++side){
                V leg=p.knee[side]-p.thigh[side];
                double along=sat(dot(fabric-p.thigh[side],leg)/dot(leg,leg));
                V delta=fabric-(p.thigh[side]+leg*along);
                double dist=length(delta)/s;
                double clearance=.106+.009*(1-along)+.021*smooth((along-.67)/.33)+extra;
                if(dist<clearance)fabric=fabric+unit(delta)*((clearance-dist)*s);
            }
            return fabric;
        };
        int sections=fine?56:(lady?28:20);
        auto cuffHeight=[&](int leg){
            return std::clamp((workwear->boot*.001-.087*s)/length(p.knee[leg]-p.ankle[leg]),.21,.895);
        };
        auto trouserRadius=[&](double a,double t,double cuff){
            const double lower=t+1.-cuff;
            const double allowance=workwear->ease*.001;
            const double body=smooth((t+.35)/1.32);
            const double crush=std::exp(-std::pow((lower-.119)/.104,2));
            const double ripple=(.0034+.0035*crush)*std::sin(t*33.+2.5*std::sin(a*3.+t))
                +.0027*std::cos(a*7.+t*5.)+.0021*std::sin(a*4.-t*12.);
            const double width=(lady?.056:.063)+.023*body+allowance*(.29+.44*crush)+ripple;
            const double tuck=.043+(.01*cuff);
            const double seat=smooth((t-.722)/.271);
            const double r=tuck+(width-tuck)*smooth((lower+.052)/.145)-.021*seat;
            return r;
        };
        // A short coat rises over the leading thigh before swinging out
        // from the hip. Clear the whole tapered section, not just the
        // perpendicular measured at the starting point of the cloth.
        struct Support { V centre;double radius; };
        std::array<Support,22> hemStops{};
        if(workwear)for(int k:{0,1}){
            const V leg=p.knee[k]-p.thigh[k];
            const double cuff=cuffHeight(k);
            for(int j=0;j<=10;++j){
                const double t=.056*j;
                const double radius=trouserRadius(0.,1.-t,cuff);
                const double armour=guard?.108*smooth((.61-t)/.105):0.;
                hemStops[k*11+j]={p.thigh[k]+leg*t,std::max(radius*1.079+.009,armour)+.017};
            }
        }
        auto overLegs=[&](V fabric,double angle,double air){
            const V outward=P.world({std::cos(angle),std::sin(angle),0.});
            const double side=std::cos(angle);
            const V leading=between(unit(p.knee[0]-p.thigh[0]),unit(p.knee[1]-p.thigh[1]),smooth(.5+side));
            const double lift=smooth((dot(leading,outward)-.24)/.67)*smooth((dot(leading,P.z)+.95)/.82);
            const V axis=unit(outward+P.z*(1.94*lift));
            double reach=0.;
            for(const auto& leg:hemStops){
                const V delta=fabric-leg.centre;
                const double along=dot(axis,delta);
                const double r=(leg.radius+air)*s;
                const double gap=r*r-dot(delta,delta)+along*along;
                if(gap>0.)reach=std::max(reach,std::sqrt(gap)-along);
            }
            V result=fabric+axis*reach;
            if(motionWeight>0.&&!gown&&!openRobe){
                const V local=P.local(result-W);
                const double high=smooth((-local.z-.027*s)/(.070*s));
                const double out=1./std::sqrt(std::max(.00001,
                    std::pow(local.x/(.197*s),2.)+std::pow(local.y/(.151*s),2.)));
                if(out>1.)result=result+P.world({local.x,local.y,0.})*((out-1.)*high*motionWeight);
            }
            return result;
        };
        // A hip-length arming doublet, with a separate hanging back panel.
        // The fronts terminate above hip flexion. The leg defences articulate with the thighs.
        auto unlined=[&](double u,double v,double extra){
            double f=1-v,a=pi*.5+2*pi*u+(.111-.222*u)*f;
            double x=cos(a),y=sin(a);
            double rise=std::max(0.,y)*(.010+.033*std::max(0.,dot(unit(p.knee[x>0]-p.thigh[x>0]),P.y)));
            double fold=f*(.005*sin(10*a+f)+.003*sin(17*a-2*f))+extra;
            const double reach=std::max(.025,length(p.hip-W)/s);
            const double drop=workwear?std::min(workwear->hem*.001/s,.325):reach;
            V centre=between(W,p.hip,std::min(1.,drop*f/reach));
            if(drop*f>reach){
                const V left=unit(p.knee[0]-p.thigh[0]),right=unit(p.knee[1]-p.thigh[1]);
                centre=centre+between(left,right,smooth(.5+x))*(s*(drop*f-reach));
            }
            double radius=width+.029*f,front=depth+.032*f;
            if(workwear){
                // Size the jacket around the moving upper thigh instead
                // of ending a waist-sized tube inside both trouser legs.
                const double across=length(p.thigh[1]-p.thigh[0])*.5/s;
                const double leg=(lady?.081:.088)+.0004*workwear->ease;
                const double highHip=smooth((drop*f-.009)/(.91*reach));
                const double tuck=opening[0].n?.024*smooth((reach+.128-drop*f)/.102):0.;
                radius=std::max(radius,width+highHip*(across+leg+.016-tuck-width));
                front=std::max(front,depth+highHip*.048);
            }
            const double notch=opening[0].n&&withPouch?.058*std::pow(std::abs(y),14)*f*f:0.;
            const V cloth=centre+P.world({x*(radius+fold),y*(front+fold),f*(rise-.012+.007*sin(4*a))+notch})*s;
            return cloth;
        };
        const size_t jacketBegin=mesh.vertices.size();
        if(!gown&&!openRobe){
            const auto skirtPanel=draped(Piece::Skirt,{13,6,.006},unlined,true);
            auto jacket=[&](double u,double v,double extra){
                const auto pt=skirtPanel(u,v,extra);
                const double a=pi*.5+2.*pi*u+(.111-.222*u)*(1.-v);
                return workwear?overLegs(pt,a,extra):pt;
            };
            const Finish jacketDye=workwear?Finish{workwear->body,.79f,0,Fibre::Twill}:wool;
            const int around=workwear?40:N;
            const auto jacketIndex=mesh.indices.size();
            const auto seam=mesh.vertices.size();
            cut(around,workwear||fine?9:5,guard&&workwear?dark:jacketDye,[&](double u,double v){return jacket(u,v,0);},false);
            cut(around,2,dark,[&](double u,double v){return jacket(u,.066*v,.002);},false);
            cut(around,1,dark,[&](double u,double v){return jacket(u,.026*(1-v),-.009*(1-v));},false);
            if(opening[0].n&&withPouch)cut(around,1,welt,[&](double u,double v){return jacket(u,.078+.017*v,.0035);},false);
            for(double j:{.0,.982})cut(2,6,hide,[&](double u,double v){return jacket(j+.018*u,v,.003);},false);
            if(guard&&workwear)tassets({mesh,seam,around,9});
            record(Cut::Jacket,jacketIndex);
        }
        if(guard){
            auto back=[&](double u,double v,double off){
                double x=2*u-1,f=1-v;
                if(workwear){
                    // Attach the rear flap to the finished coat, including
                    // thigh clearance. Let its own NeDO hem continue below.
                    const Patch coat{mesh,jacketBegin,40,9};
                    const double u0=.5+x*(.093+.018*f);
                    const double row=.945-1.277*f;
                    const double wave=.007*std::sin(12.*x+f)*f;
                    const V edge=coat.at(u0,std::max(0.,row),(.025+wave+off)*s);
                    const double extra=std::max(0.,-row);
                    return edge+P.world({.025*x,-.035,-.292+.043*x*x})*(s*extra);
                }
                double ripple=.014*sin(12*x+f)+.008*sin(21*x-2*f);
                double sweep=std::max(0.,-dot(unit(p.knee[x>0]-p.thigh[x>0]),P.y));
                return between(W,p.hip,std::min(1.,f*3))+P.world({x*(.147+.052*f),
                    -.111-.063*f+.043*x*x+f*ripple-off-.19*sweep*f*f,
                    -.274*smooth((f-.32)/.68)+f*(.062*x*x+.016*sin(6*x))})*s;
            };
            const auto tail=draped(Piece::Back,{9,8,.039},back,true);
            cut(fine?30:12,fine?14:6,wool,[&](double u,double v){return tail(u,v,0);},false);
            cut(fine?30:12,2,dark,[&](double u,double v){return tail(u,.058*v,.002);},false);
        }else{
            if(workwear&&(gown||openRobe)){
                const Finish edge{workwear->trim,.52f,.23f,Fibre::Braid};
                const Finish facing{workwear->body,openRobe?.61f:.72f,0,openRobe?Fibre::Brocade:Fibre::Twill};
                const int cross=44,down=18;
                auto resting=[&](double u,double v,double lift){
                    const double slit=openRobe?.045+.442*smooth((v-.12)/.86):0.;
                    const double a=pi*.5+slit+u*(2.*pi-2.*slit);
                    const double h=v-(openRobe?.056*v*v*std::pow(std::max(0.,std::sin(a)),3.):0.);
                    V free=hem(a,1.-h,lift);
                    if(legs.ready){
                        const double drop=workwear->hem*.001*h;
                        const double reach=smooth(drop/(.172*s));
                        const double flatZ=W.z-drop+(.006*std::cos(9.*a)+.018*std::sin(4.*a))*h*s;
                        free.z+=(flatZ-free.z)*reach*motionWeight;
                        free=legs.skirt(free,a,motionWeight*smooth(drop/(.107*s)),lift);
                    }
                    if(!planted&&!returnStride)return free;
                    // During a stride the pelvis rolls faster than a long
                    // hem can follow. Fan the surplus length out along the
                    // ground before the panel is relaxed. Include the full
                    // NeDO displacement budget below the turned edge.
                    constexpr double play=.023;
                    const double room=free.z-groundZ-play-.007*s;
                    if(room>.093*s)return free;
                    const double contact=.093*s;
                    const double liftZ=room< -contact?-room:.25*(contact-room)*(contact-room)/contact;
                    const auto out=unit(flat(P.world(radial(a))));
                    return free+Z*liftZ+out*(liftZ*.62);
                };
                LengthTable fabric;
                fabric.measure([&](double u,double v){return resting(u,v,0.);},workwear->hem*.00106,motionWeight);
                auto shell=[&](double u,double v,double lift){return resting(u,fabric.sample(u,v),lift);};
                const auto loose=draped(Piece::Skirt,{16,10,.023,gown},shell);
                auto panel=[&](double u,double v,double lift){
                    const V point=loose(u,v,lift);
                    const double slit=openRobe?.045+.442*smooth((v-.12)/.86):0.;
                    return overLegs(point,pi*.5+slit+u*(2.*pi-2.*slit),lift);
                };
                // Full underskirt and two individually turned front facings
                // for the apothecary. A musician's coat is split in front.
                const auto jacketIndex=mesh.indices.size();
                if(gown){
                    cut(cross,down,wool,[&](double u,double v){return panel(u,v,.0);});
                    cut(cross,1,edge,[&](double u,double v){return panel(u,.951+.009*v,.003);});
                }else{
                    cut(cross,down,facing,[&](double u,double v){return panel(u,v,.0);},false);
                    cut(cross,2,edge,[&](double u,double v){return panel(u,.963+.018*v,.004);},false);
                    cut(cross,1,dark,[&](double u,double v){return panel(u,1.,-.011*v);},false);
                }
                for(double sign:{1.,-1.}){
                    auto front=[&](double u,double v,double lift){
                        const double x=gown?.027+.176*u+.009*v:.134*u;
                        const double drop=gown?v*(.907-.023*u):v;
                        return panel(sign>0.?x:1.-x,drop,(gown?.009:0.)+lift);
                    };
                    if(gown){
                        cut(12,down,facing,[&](double u,double v){return front(u,v,0.);},false);
                        cut(8,2,edge,[&](double u,double v){return front(u,.973+.017*v,.003);},false);
                        cut(1,down,edge,[&](double u,double v){return front(.951+.018*u,v,.003);},false);
                    }
                    cut(1,down,edge,[&](double u,double v){return front(.032+.027*u,v,.004);},false);
                    {
                        if(fine)cut(1,down,edge,[&](double u,double v){return front(.102+.012*u,v,.003);},false);
                        sprig([&](double u,double v){return front(.347+u,.92-.77*v,.006);},14,edge,.85);
                        sprig([&](double u,double v){
                            const double x=.418+.028*u+.015*v;
                            return panel(sign>0.?x:1.-x,.923-.669*v,.006);
                        },12,edge,4.25);
                    }
                }
                record(Cut::Jacket,jacketIndex);
            }else if(gown){
                auto full=draped(Piece::Skirt,{16,10,.023,true},
                    [&](double u,double v,double lift){return hem(2.*pi*u,v,lift);},true);
                cut(sections,fine?16:7,skirt,[&](double u,double v){return full(u,v,0.);});
                cut(sections,2,Finish{0x224542},[&](double u,double v){return full(u,.032*v,.003);});
            }
            if(withApron){
            auto bib=[&](double u,double v,double off){
                double x=1-2*u,f=1-v;
                if(gown)return hem(pi*.5-x*(1.16-.3*f),.146+.854*v,.015+off);
                double a=x*1.18,round=smooth(f*3.9);
                double ripple=(.009*sin(8*x+f*2)+.005*sin(13*x-3*f)+.003*sin(f*27+3*x))*round;
                double advance=std::max(0.,dot(unit(p.knee[x>0]-p.thigh[x>0]),P.y));
                const double span=(workwear&&lady)?.166:.184;
                const double length0=(workwear&&lady)?.464:.505;
                const V ready=W+P.world({sin(a)*(span+.029*round)+.015*f,
                   .144*cos(a)+round*(.047+.032*x*x)+ripple+off+.29*f*f*advance,
                   -length0*f+f*(.036*x*x+.009*sin(x*5)+.011*x)})*s;
                return legs.bib(ready,.047+off,motionWeight*smooth(f/.18));
            };
            // The apron is carried by the front of the already sewn coat,
            // including its turned hem. Stamp that surface in pelvis space
            // once, then sample the same depth for pockets and stitching.
            constexpr int nx=23,nz=19;
            double support[nz][nx]{};
            auto cell=[&](double x,double z){
                return V{sat(.5+x/.54)*(nx-1),sat(-z/.425)*(nz-1),0.};
            };
            for(auto j=coatStart;j<mesh.vertices.size();++j){
                const V pt=P.local(mesh.vertices[j].position-W)/s;
                if(pt.y<=0.||pt.z<-.419)continue;
                const V uv=cell(pt.x,pt.z);
                const int a=std::min(nx-2,int(uv.x)),b=std::min(nz-2,int(uv.y));
                // The turned hem crosses grid cells between its two
                // endpoints. Carry its support to the neighbouring cell
                // as well, so a coarse apron face cannot cut the fold.
                for(int r=std::max(0,b-1);r<=std::min(nz-1,b+2);++r)
                    for(int l=std::max(0,a-1);l<=std::min(nx-1,a+2);++l){
                        const double gap=(r<b||r>b+1||l<a||l>a+1)?.004:0.;
                        support[r][l]=std::max(support[r][l],pt.y-gap);
                    }
            }
            LengthTable leatherLength;
            leatherLength.measure([&](double u,double v){return bib(u,1.-v,.0);},(lady?.506:.554)*s,motionWeight);
            auto field=[&](double u,double v,double lift){return bib(u,1.-leatherLength.sample(u,1.-v),lift);};
            const auto freeApron=draped(Piece::Apron,{9,9,.021},field,true);
            auto apron=[&](double u,double v,double off){
                const V base=freeApron(u,v,off);
                const V q=P.local(base-W)/s,uv=cell(q.x,q.z);
                const int a=std::min(nx-2,int(uv.x)),b=std::min(nz-2,int(uv.y));
                auto row=[&](int j){
                    return support[j][a]+(support[j][a+1]-support[j][a])*(uv.x-a);
                };
                const double depth=row(b)+(row(b+1)-row(b))*(uv.y-b)+.006+off;
                const double reach=std::max(.0,-q.z);
                const double lip=(smith?.030:.018)*motionWeight*smooth(reach/.135);
                const double seam=(smith?.010:.003)*(1.-smooth(reach/.12));
                const V supported=base+P.y*(s*std::max(0.,depth-q.y+lip+seam));
                return legs.bib(supported,.038+off,motionWeight*smooth((1.-v)/.18));
            };
            const auto apronIndex=mesh.indices.size();
            int strips=fine?32:24;
            cut(strips,fine?21:14,hide,[&](double u,double v){return apron(u,v,0);},false);
            cut(strips,2,dark,[&](double u,double v){return apron(u,.025*v,.002);},false);
            cut(strips,1,dark,[&](double u,double v){return apron(u,0,(v-1)*.006);},false);
            for(double edge:{0.,1.}){
                cut(2,fine?21:9,dark,[&](double u,double v){return apron(edge+.019*(u-edge),v,.002);},false);
                cut(1,fine?21:9,dark,[&](double u,double v){return apron(edge,v,-.006*std::abs(edge-u));},false);
            }
            if(workwear&&lady){
                auto pocket=[&](double u,double v,double lift){
                    const double round=smooth(v/.24);
                    return apron(.50+(u-.5)*(.231+.202*round),.382+.341*v+.035*std::abs(u-.5),
                        lift+.004+.010*std::sin(pi*u)*v);
                };
                cut(15,10,hide,[&](double u,double v){return pocket(u,v,.0);},false);
                cut(15,2,dark,[&](double u,double v){return pocket(u,.872+.128*v,.002);},false);
                for(double edge:{.0,.984})cut(1,9,welt,[&](double u,double v){return pocket(edge+.016*u,v,.002);},false);
                cut(15,1,welt,[&](double u,double v){return pocket(u,.931+.024*v,.003);},false);
            }
            if(lady){
                // This stitch row defines the apron silhouette on a stride.
                for(int j=0;j<36;++j)rod(apron(.028+j*.026,.046,.0025),apron(.041+j*.026,.046,.0025),.00091,welt);
            }
            if(fine&&smith){
                // Patch pocket follows the apron instead of hanging from the belt.
                cut(13,8,dark,[&](double u,double v){return apron(.17+.34*u,.38+.287*v+.016*u,.004+.009*sin(pi*u)*v);},false);
                cut(13,2,welt,[&](double u,double v){return apron(.17+.34*u,.65+.015*v+.016*u,.005+.009*sin(pi*u));},false);
                for(double u:{.19,.49})pad(apron(u,.638+.016*u,.009),P,.006,.004,.006,brass);
            }
            record(Cut::Apron,apronIndex);
            }
        }
        // Tied sashes use two bias folds. The turned hem, cord and pin
        // follow one surface between the sewn upper and lower waist edges.
        const bool sash=workwear&&(gown||openRobe);
        const Finish silk{openRobe?0x812d41u:0x596581u,.55f,0,Fibre::Satin};
        const auto strap=sash?silk:dark;
        auto waist=[&](double a,double t,double off){
            const double wrap=sash?(.004*std::cos(3.*pi*t+.94*std::sin(a))+.005):0.;
            if(guard&&workwear)return waistBelt(a,t,off);
            const double widthZ=sash?(openRobe?.092:.082):.051;
            const double slope=sash?.011*std::cos(a-.52):.006*std::cos(a);
            return W+P.world({std::cos(a)*(width+.017+off+wrap),std::sin(a)*(depth+.022+off+wrap),
                             widthZ*(t-.55)+slope})*s;
        };
        if(sash&&motion)motion->solve(Piece::Sash,{12,5,.003,true,true},
            [&](double u,double v){return waist(2.*pi*u,v,0.);});
        auto belt=[&](double a,double t,double off){
            const V at=waist(a,t,off);
            return sash?at+travel(Piece::Sash,a/(2.*pi),t):at;
        };
        cut(N,sash?7:3,strap,[&](double u,double t){return belt(u*2*pi,t,0);});
        for(int edge=0;edge<2;++edge)cut(N,2,strap,[&](double u,double v){
            double a=u*2*pi;
            V anchor=edge?body(a,.058,-.012):gown?hem(a,.963,-.012):unlined((a-pi*.5)/(2*pi),.83,-.01);
            return between(belt(a,edge,0),anchor,edge?v:1-v);
        });
        for(double h:{.04,.91})cut(N,1,welt,[&](double u,double t){return belt(u*2*pi,h+(sash?.021:.044)*t,.002);});
        if(sash){
            const Finish fold{tint(silk.rgb,.78),.65f,0,Fibre::Satin};
            cut(N,2,fold,[&](double u,double v){
                const double a=u*2*pi;
                const double t=.483+.19*std::sin(a+.19)+v*.086;
                return belt(a,t,.004+.001*std::sin(v*pi));
            });
            if(gown){
                const V knot=belt(pi*.5,.5,.011);
                for(int j=0;j<6;++j){
                    const V petal=P.world({std::cos(pi*j/3.),0.,std::sin(pi*j/3.)});
                    pad(knot+petal*(s*.018),orient(petal,P.x),.009,.009,.017,brass,.86,6);
                }
                pad(knot+P.y*(.008*s),P,.013,.012,.015,{0x6fae9c,.28f,.17f,Fibre::Glaze},.85,10);
            }
        }else{
            if(fine){
                for(double a:{.22,.85,2.25,3.53,5.18}){
                    cut(4,4,hide,[&](double u,double t){return belt(a+(u-.5)*.104,t*1.2-.1,.005+.002*sin(u*pi));},false);
                    if(guard&&workwear)stud(belt(a,.77,.007),P.world(radial(a)),.0042*s,brass);
                    else pad(belt(a,.77,.008),P,.004,.004,.004,brass);
                }
                for(double a:{1.11,1.23,1.35}){
                    if(guard&&workwear)stud(belt(a,.48,.0006),P.world(radial(a)),.0038*s,Finish{0x17110e});
                    else pad(belt(a,.48,.001),P,.004,.003,.004,Finish{0x17110e});
                }
            }
            V buckle=belt(pi*.5,.5,.003);
            pad(buckle-P.y*(.004*s),P,.044,.007,.027,hide,.4);
            for(double sign:{-1.,1.}){
                V side=P.x*(.038*s),up=P.z*(.025*s);
                rod(buckle+side*sign-up,buckle+side*sign+up,.004,brass);
                rod(buckle+up*sign-side,buckle+up*sign+side,.004,brass);
            }
            rod(buckle-P.x*(s*.04),buckle+P.x*(s*.009),.003,brass);
        }
        if(courierSkin){
            // The post flap is fixed to the outer belt. Read its actual
            // support plane after draping, including the raised thigh.
            const double bearing=.649;
            const auto radial0=P.world({std::sin(bearing),std::cos(bearing),0.});
            const auto across=unit(cross(radial0,P.z));
            // The lower corner swings away on the two leather keepers.
            // Lifting the fastener and the paper as one object prevents
            // a rising knee from entering at the open edge of the coat.
            const V leg=unit(p.knee[1]-p.thigh[1]);
            const double lifted=smooth((dot(leg,P.z)+.66)/.73)*smooth(dot(leg,P.y)/.65);
            const double turn=.82*lifted;
            const auto n=radial0*std::cos(turn)+P.z*std::sin(turn);
            const auto up=unit(cross(across,n)+across*.176);
            mail.r={unit(cross(n,up)),n,up};
            mail.p=W+radial0*(.141*s)-up*(.035*s)+P.z*(lifted*.034*s);
            double offset=.004*s;
            for(size_t j=jacketBegin;j<mesh.vertices.size();++j){
                const auto q=mail.local(mesh.vertices[j].position);
                if(std::abs(q.x)<.082*s&&std::abs(q.z)<.061*s)offset=std::max(offset,q.y);
            }
            for(const auto& stop:hemStops){
                const auto q=mail.local(stop.centre);
                const double dx=std::max(0.,std::abs(q.x)-.067*s);
                const double dz=std::max(0.,std::abs(q.z)-.044*s);
                const double r=(stop.radius-.008)*s,clear=r*r-dx*dx-dz*dz;
                if(clear>0.)offset=std::max(offset,q.y+std::sqrt(clear));
            }
            mail.p=mail.p+n*(offset+.011*s);
        }
        if(withPouch){
        const auto bagIndex=mesh.indices.size();
        const double ba=pouchStation(courierSkin!=0);
        Pose mount=pouchFrame(p,width,depth,courierSkin!=0);
        if(courierSkin||returnStride||motionWeight>0.){
            double support=0.;
            for(size_t j=jacketBegin;j<mesh.vertices.size();++j){
                const auto q=mount.local(mesh.vertices[j].position);
                if(std::abs(q.x)<.123*s&&std::abs(q.z)<.100*s)
                    support=std::max(support,q.y+(courierSkin?.057:.046)*s);
            }
            mount.p=mount.p+mount.r.y*(support*(courierSkin||returnStride?1.:motionWeight));
        }
        const Basis bagB=mount.r;
        const double volume=courierSkin?1.39:1.;
        const V bag=mount.p;
        if(courierSkin){
            // Return two leather tabs over the belt. The upper end of the
            // shoulder strap passes under this same belt station.
            for(double side:{-1.,1.}){
                auto tab=[&](double u,double t){
                    const double a=ba-side*.255-.142*(u-.5);
                    const auto top=belt(a,.85,.004);
                    const auto bottom=bag+bagB.world({side*.041+.019*(u-.5),.035,.027})*(volume*s);
                    return between(top,bottom,t)+bagB.y*(.012*s*std::sin(pi*t));
                };
                cut(4,7,hide,tab,false);
                cut(4,7,dark,[&](double u,double t){return tab(1.-u,t)-P.z*(.004*s);},false);
                for(double u:{0.,1.})for(int j=0;j<5;++j)
                    rod(tab(u,j*.2),tab(u,(j+1)*.2),.0021,dark);
                for(double v:{.12,.85})pad(tab(.5,v)+bagB.y*(.0015*s),bagB,.0041,.0023,.0041,welt,.98,8);
            }
        }
        pad(bag,bagB,.079*volume,.038*volume,.065*volume,hide,.48,12);
        pad(bag+bagB.world({0,.029,.023})*(volume*s),bagB,.08*volume,.018*volume,.036*volume,dark,.48,12);
        if(fine){
            pad(bag+bagB.world({0,.048,.005})*(volume*s),bagB,.013*volume,.005,.039*volume,hide,.52);
            for(int j=-5;j<=5;++j){
                V a=bag+bagB.world({.011*j,.046,-.004+.00038*j*j})*(volume*s);
                rod(a,a+bagB.x*(s*.006),.0011,welt);
            }
        }
        pad(bag+bagB.y*(.054*s*volume),bagB,.009*volume,.005,.009*volume,brass);
        record(Cut::Bag,bagIndex);
        }
        for(int i=0;i<2;++i){

            V A=p.ankle[i],K=p.knee[i],H=p.thigh[i],S=p.shoulder[i],E=p.elbow[i],R=p.wrist[i];
            Basis calf=orient(K-A,P.x),thigh=orient(H-K,calf.x);
            Basis foot;
            foot.y=unit(p.toe[i]-A+calf.z*(.076*s));
            foot.x=unit(cross(foot.y,calf.z));foot.z=cross(foot.x,foot.y);
            if(returnStride){
                foot.y=unit(p.toe[i]-A);foot.x=unit(cross(foot.y,Z));foot.z=cross(foot.x,foot.y);
            }
            if(planted){
                foot.y=unit(flat(p.toe[i]-A));foot.x=unit(cross(foot.y,Z));foot.z=Z;
            }
            const double soleDepth=planted?(A.z-groundZ-.00045)/s:.087+soleAdjustment[i];
            // A continuous folded knee insert keeps the boot mouth closed at full flexion.
            if(!gown&&!workwear)pad(K,orient(calf.z+thigh.z,calf.x),.067,.072,.076,Finish{0x413a33},.88,fine?14:8);
            // Last narrows at the arch and widens across the metatarsals.
            auto shoe=[&](double u,double t,bool sole){
                double a=2*pi*u,b=sin(a),x=cos(a);
                double h=(sole?.024*t:.022+.095*t*(.7-.46*b));
                double round=sole?1.:1-.13*t*t-.81*pow(t,6);
                double y=.055+.134*b*round-.057*pow(t,3)*(!sole);
                const double crown=planted||returnStride?(soleDepth-.087)*t*(!sole):0.;
                return A+foot.world({x*(.058+.009*b-.009*cos(5*b))*round,y,h-soleDepth+crown})*s;
            };
            const auto soleIndex=mesh.indices.size();
            cut(L,2,Finish{0x251e19},[&](double u,double t){return shoe(u,t,true);});
            cut(L,6,leather,[&](double u,double t){return shoe(u,t,false);});
            cut(L,1,dark,[&](double u,double t){return between(A-foot.z*(s*soleDepth),shoe(u,0,true),.001+.999*t);});
            record(Cut::Soles,soleIndex);
            if(!gown&&!workwear){
                const auto leg=draped(i?Piece::RightLeg:Piece::LeftLeg,{6,7,.004,true,true},
                    [&](double u,double t,double){
                        const double a=u*2*pi,r=.063+.016*t+.006*sin(4*t)+.003*sin(19*t+3*sin(a));
                        const Basis trouser=orient(between(calf.z,thigh.z,smooth(t*4)),thigh.x);
                        return between(K,H,t*1.01-.04)+trouser.world({r*cos(a),1.1*r*sin(a),0})*s;
                    });
                cut(L,12,Finish{0x403b37},[&](double u,double t){return leg(u,t,0.);});
            }
            if(guard&&!workwear){
                // Three overlapped, leather-backed tassets sit on each moving thigh.
                for(int row=0;row<3;++row){
                    auto defence=[&](double u,double v,double lift){
                        double t=.48+row*.142+.182*v;
                        double a=pi*(u*1.03-.015)+(i?-.54:.54);
                        double r=.087+.004*row-.004*v+lift;
                        return between(K,H,t)+thigh.world({r*cos(a),r*1.06*sin(a),.019*(1-sin(pi*u))})*s;
                    };
                    cut(L,fine?4:2,row==2?wool:Finish{0x28333b,.66f},[&](double u,double v){return defence(u,v,0);},false);
                    if(fine){
                        cut(L,1,dark,[&](double u,double v){return defence(u,.088*v,.001);},false);
                        for(double u:{.14,.86})pad(defence(u,.24,.002),thigh,.004,.004,.004,brass);
                    }
                }
            }
            auto boot=[&](double a,double t,double off){
                double r=.052+.021*sin(3.1*t)+.012*t+.004*sin(28*t+2*sin(a))*(1-t)+off;
                return between(A,K,t)+calf.world({r*cos(a),r*1.09*sin(a)-.008*sin(t*pi),0})*s;
            };
            if(workwear){
                // Locate the turn-over on the articulated calf by its real
                // boot height. The breeches go inside it, not through it.
                const double cuff=cuffHeight(i);
                double height0=-1.,t0=0.,crush=0.;
                V centre;
                Basis bend;
                auto trouser=[&](double a,double v){
                    if(height0!=v){
                        height0=v;t0=(cuff-.068-1.)*(1.-v)+.994*v;
                        bend=orient(unit(between(calf.z,thigh.z,smooth((t0+.175)/.37))),calf.x);
                        centre=t0<=0.?between(K,A,-t0):between(K,H,t0);
                        crush=std::exp(-std::pow((t0+1.-cuff-.119)/.104,2));
                    }
                    const double r=trouserRadius(a,t0,cuff);
                    return centre+bend.world({r*std::cos(a),r*1.079*std::sin(a)-.004*crush,0})*s;
                };
                const auto legPiece=i?Piece::RightLeg:Piece::LeftLeg;
                if(motion)motion->solve(legPiece,{6,7,.004,true,true},
                    [&](double u,double v){return trouser(u*2.*pi,1.-v);});
                auto hose=[&](double a,double v){
                    return trouser(a,v)+travel(legPiece,a/(2.*pi),1.-v);
                };
                const auto legIndex=mesh.indices.size();
                cut(18,22,pants,[&](double u,double v){return hose(u*2*pi,v);});
                record(Cut::Legs,legIndex);
                // Anchor stitching and buckles to the same shell at both
                // distances. Smooth the vamp transition below the shin.
                const auto bootIndex=mesh.indices.size();
                cut(L,fine?12:7,leather,[&](double u,double t){
                    return boot(u*2*pi,t*(cuff+.048)-.048,0.);
                });
                cut(L,2,dark,[&](double u,double t){return boot(u*2*pi,cuff+.012*t,.002-.024*t);});
                const int straps=workwear->boot>330.?3:2;
                for(int band=0;band<straps;++band){
                    const double h=band==0?.066:band==1?cuff-.068:cuff-.197;
                    cut(L,3,hide,[&](double u,double t){return boot(u*2*pi,h+t*.057,.004+.003*std::sin(t*pi));});
                    if(fine){
                        const double a=i?.68:2.46;
                        for(double dh:{.004,.055})rod(boot(a-.15,h+dh,.010),boot(a+.15,h+dh,.010),.002,brass);
                        for(double da:{-.15,.15})rod(boot(a+da,h+.004,.010),boot(a+da,h+.055,.010),.002,brass);
                    }
                }
                if(guard){
                    // The greave hangs below the moving knee cop. Keep
                    // the closure at the back, on the same tapered boot.
                    auto greave=[&](double u,double v,double relief){
                        const double ridge=std::sin(pi*u),tip=std::pow(ridge,8.);
                        const double t=.143-.069*tip+(.674+.122*tip)*v;
                        const double flute=.006*std::pow(ridge,18.)+.003*std::sin(3.*pi*u);
                        return boot(.368+(pi-.736)*u,t*cuff,.013+flute+relief);
                    };
                    const int plates=fine?12:9;
                    cut(plates,9,Finish{0x413445,.52f,.25f,Fibre::Leather},
                        [&](double u,double v){return greave(u,v,0.);},false);
                    for(double t:{0.,.965})cut(plates,1,brass,[&](double u,double v){
                        return greave(u,t+.035*v,.0015);
                    },false);
                    for(double u:{.013,.964})cut(1,9,steel,[&](double a,double t){
                        return greave(u+.023*a,t,.0015);
                    },false);
                    palmette([&](double u,double v){return greave(.5+.164*u,.922-.326*v,.0026);},Finish{0xad895a,.47f,.37f,Fibre::Braid});
                }
                if(fine)cut(2,10,hide,[&](double u,double t){return boot(4.68+u*.085,.015+t*(cuff-.029),.002);},false);
                record(Cut::Boots,bootIndex);
            }else{
                cut(L,10,dark,[&](double u,double t){return boot(u*2*pi,t*(lady?.54:1.01)-.08,0);});
                for(double h:{.11,.73,.845})if(!lady||h<.4)cut(L,3,hide,[&](double u,double t){return boot(u*2*pi,h+t*.076,.004+.003*sin(t*pi));});
                if(fine&&!lady){
                    for(double h:{.11,.73}){
                        double a=i?.68:2.46;
                        for(double dh:{.008,.066})rod(boot(a-.17,h+dh,.009),boot(a+.17,h+dh,.009),.0022,brass);
                        for(double da:{-.17,.17})rod(boot(a+da,h+.008,.009),boot(a+da,h+.066,.009),.0022,brass);
                    }
                    cut(2,12,hide,[&](double u,double t){return boot(4.68+u*.085,.12+.74*t,.002);},false);
                }
            }
            if(guard){
                Basis knee=orient(calf.z+thigh.z,calf.x);
                auto poleyn=[&](double u,double t,double lift){
                    double a=pi*(u*1.08-.04),ridge=std::max(0.,1-std::abs(u-.5)*8);
                    double y=sin(a),x=cos(a),flare=sin(t*pi);
                    return K+knee.world({x*(.069+.014*flare),.012+y*(.061+.016*flare+lift+.016*ridge),
                        (t-.5)*(.118+.059*y)+.009*x*(i?1:-1)})*s;
                };
                cut(L,6,iron,[&](double u,double t){return poleyn(u,t,0);},false);
                for(double z:{0.,.945})cut(L,2,steel,[&](double u,double t){return poleyn(u,z+.055*t,.002);},false);
                if(workwear){
                    for(double side:{-1.,1.})cut(2,9,brass,[&](double u,double v){
                        return poleyn(.5+side*(.283*v+.016*u),.61+.193*std::sin(3.*v)-.13*v,.003);
                    },false);
                    stud(poleyn(.5,.634,.002),knee.y,.008*s,brass);
                }
                if(fine){
                    for(double u:{.12,.88}){
                        if(workwear){
                            const V bolt=poleyn(u,.53,0.);
                            stud(bolt,bolt-K,.0048*s,brass);
                        }else pad(poleyn(u,.53,.003),knee,.005,.005,.005,brass);
                    }
                    for(int j=0;j<2;++j)cut(L,3,j?iron:steel,[&](double u,double t){
                        return poleyn(u,.02+.16*t,.003)-calf.z*(s*(.037-.014*j));
                    },false);
                }
            }
            V fore=unit(E-R),upper=unit(S-E);
            Basis arm=orient(upper,C.x);
            auto& hole=opening[i];
            if(hole.n){
                // Sew the notch once. Derive the sleeve frame by parallel
                // transport from the fixed shoulder station. Rounding a
                // moving angle here would jump a whole stitch mid-reach.
                hole.first=i?hole.n/2:0;
                hole.direction=i?-1:1;
                const V in=clavicle.x*(i?-1.:1.),ray=clavicle.z*(i?1.:-1.);
                const V rotation=cross(in,upper);
                const V from=ray+cross(rotation,ray)+cross(rotation,cross(rotation,ray))/std::max(.0001,1.+dot(in,upper));
                arm=orient(upper,from);
                // Walk the stitch line, then distribute the flat cap's
                // excess above its two notches, sparing the apex itself.
                double sum=0.;
                for(int a=0;a<hole.n;a++){
                    const int b=(a+1)%hole.n;
                    const double ds=length(mesh.vertices[hole.stitches[a]].position-
                                           mesh.vertices[hole.stitches[b]].position);
                    const double height=.5-.5*std::cos((a+.5)*2.*pi/hole.n);
                    const double uptake=smooth((height-.43)/.34)*(1.-smooth((height-.884)/.102));
                    hole.length+=ds;hole.intake[a]=ds*uptake;sum+=hole.intake[a];
                }
                const double ease=workwear->capEase*.001;
                const double share=ease/std::max(1.e-8,sum);
                for(int a=0;a<hole.n;a++)hole.intake[a]*=share;
                hole.flatLength=hole.length+ease;
            }
            V axis=cross(upper,fore);
            V transported=arm.x+cross(axis,arm.x)+cross(axis,cross(axis,arm.x))/std::max(.0001,1+dot(upper,fore));
            Basis cuff=orient(fore,transported);
            // At strong wrist flexion the radial lip can reach the base
            // of the thumb. Cut that side back along the forearm, blending
            // into the sleeve without moving the wrist or the fingers.
            auto wristFacing=[&](V radial,double t){
                if(!workwear||t>.63)return V{};
                const V hand=unit(p.fingers[i]);
                const double over=std::max(0.,dot(radial,hand)-.0014*s);
                const double slide=over/std::max(.37,-dot(fore,hand));
                return fore*(slide*smooth((.63-t)/.52));
            };
            // Ring stations repeat for every angle of a round sleeve.
            // Reuse the frame for this station only. The next arm or
            // pose starts with a fresh cache, including bent elbows.
            struct Ring {
                double mark=-100.,q=0.,width=0.,crease=0.,gain=0.,radius=0.;
                V center;
                Basis basis;
            } station;
            auto fitRing=[&](double t){
                double q=smooth((t-.79)/.42);
                double along=bespoke && t>1.88?1.88+.177*smooth((t-1.88)/.44):t;
                V center=t<1?between(R,E,t):between(E,S,along-1);
                double w=lady?.90:smith?1.02:.98;
                if(openRobe){
                    // A bishop sleeve releases into a full forearm, then
                    // gathers into a fitted band. Round the line through the
                    // elbow instead of intersecting two straight cylinders.
                    w+=.242*std::sin(pi*smooth((t-.086)/1.35));
                    w+=.116*std::exp(-33.*(t-.29)*(t-.29));
                    const double bend=sat((t-.72)/.56);
                    const V from=between(R,E,.72),to=between(E,S,.28);
                    if(t>.72&&t<1.28)center=between(between(from,E,bend),between(E,to,bend),bend);
                    center=center-Z*(.011*s*std::sin(pi*smooth((t-.15)/1.24)));
                }
                double r=t<1?.041+.021*sin(t*2.66):.052+.023*smooth((t-1)/.84);
                r+=.006*exp(-42*(t-1.59)*(t-1.59))+.006*exp(-60*(t-.75)*(t-.75));
                if(lady)r+=.013*exp(-18*(t-.51)*(t-.51))+.007*exp(-20*(t-1.83)*(t-1.83));
                const double crease=exp(-9*(t-1)*(t-1));
                if(guard&&workwear){
                    const double wrist=forearmSize*.588+.003;
                    const double elbow=forearmSize+.004;
                    const double sleeveRadius=wrist+(elbow-wrist)*smooth(t/.74)+.002*std::sin(pi*t);
                    r=r+(sleeveRadius/s-r)*(1.-smooth((t-.72)/.37));
                }
                const Basis frame=orient(unit(between(fore,upper,q)),between(cuff.x,arm.x,q));
                center=center+((p.neck-S)*(bespoke?.37:.50)-C.z*(.012*s))*smooth((t-1.80)/.52);
                station={t,q,w,crease,sin(3.*t),r,center,frame};
            };
            auto clothArm=[&](double a,double t,double off){
                if(station.mark!=t)fitRing(t);
                const double q=station.q,crease=station.crease;
                double r=station.radius;
                double wrinkle=.0038*sin(7*a+t*4)+.002*sin(12*a+t*7)+
                    (.002+.004*crease)*sin(23*t+2.4*sin(2*a+t)+i)+.002*crease*sin(47*t+sin(3*a))
                    +.005*sin(5*a+t*7)*station.gain;
                if(workwear)wrinkle*=.55;
                r=(r+wrinkle*(t<1?.47:1))*station.width+off;
                if(openRobe){
                    const V away=unit(R+S-E*2.);
                    const V ray=between(cuff.x,arm.x,q)*cos(a)+between(cuff.y,arm.y,q)*sin(a);
                    const double inside=smooth((dot(away,ray)+.33)/1.2);
                    const double bent=.5-.5*dot(upper,fore);
                    const double pull=std::exp(-41.*(t-.358)*(t-.358))*smooth((t-.168)/.138);
                    const double compression=std::exp(-26.*(t-.991)*(t-.991));
                    r+=pull*(.0077*std::cos(8.*a+1.1*t)+.0041*std::sin(5.*a-3.*t));
                    r+=compression*(.003+.017*inside*bent)*std::cos(37.*t+2.6*std::sin(a+.36));
                    r-=.012*inside*bent*compression;
                }
                if(bespoke)r*=1.-(guard?.164:.266)*smooth((t-1.1)/.7);
                if(t>1.94)r*=sqrt(std::max(.0001,1-pow((t-1.94)/.38,2)));
                const V radial=station.basis.world({r*cos(a)*.96,r*sin(a)*(1+.085*station.gain),0})*s;
                if(hole.n && t>1.49){
                    const double v=sat((t-1.49)/.83);
                    const int k=hole.slot(int(std::round(a*hole.n/(2.*pi))));
                    const V seam=mesh.vertices[hole.stitches[k]].position;
                    // The sleeve cap goes over the humeral head. Below
                    // the notches its two ends simply meet at the armpit.
                    const V side=clavicle.x*(i?1.:-1.);
                    const double top=smooth((dot(seam-S,clavicle.z)+.103)/.13);
                    const double bell=std::sin(pi*v);
                    const V start=between(E,S,.49)+radial;
                    const double crimp=hole.intake[k]+hole.intake[(k+hole.n-1)%hole.n];
                    const V fullness=side*(.042+crimp*(.9+.54*std::cos(a*5.)))+
                        clavicle.z*(.021*top);
                    const V radius=unit(seam-S);
                    const V control=S+fullness*top+radius*(.032*s);
                    const V sweep=between(between(start,control,v),between(control,seam,v),v);
                    return sweep+radial*(bell*.148)+side*(.0014*bell*std::sin(7.*a+3.*v));
                }
                return station.center+radial+wristFacing(radial,t);
            };
            const auto armPiece=i?Piece::RightArm:Piece::LeftArm;
            if(motion)motion->solve(armPiece,{8,9,openRobe?.011:.006,true,true},
                [&](double u,double v){
                    // The control sleeve always has the same cap even
                    // when the armscye uses a different number of stitches.
                    const double a=u*2.*pi,t=2.32*(1.-v);
                    if(t<=1.49)return clothArm(a,t,0.);
                    const V seam=S+arm.world({.062*std::cos(a),.063*std::sin(a),0.})*s;
                    return between(clothArm(a,1.49,0.),seam,(t-1.49)/.83);
                });
            auto sleeve=[&](double a,double t,double off){
                const V cloth=clothArm(a,t,off)+travel(armPiece,a/(2.*pi),1.-t/2.32);
                return i&&soundboard?overStrings(cloth):cloth;
            };
            if(workwear&&workwear->rolled()){
                rolledSleeve(sleeve,cuff,R,E,i);
                if(drapedShoulder){
                    auto cap=[&](double u,double v,double lift){
                        const double a=u*pi*2.;
                        const V base=sleeve(a,1.411+.909*v,.006+lift);
                        const V centre=between(E,S,.411+.589*v);
                        return base+unit(base-centre)*((.009+.014*std::sin(v*pi)+lift)*s);
                    };
                    cut(L,10,skirt,[&](double u,double v){return cap(u,v,0.);});
                    cut(L,2,brass,[&](double u,double v){return cap(u,.027+.036*v,.002);});
                }
                if(vambraces){
                    auto guardFace=[&](double u,double v,double extra){
                        const double a=u*2.*pi,t=.046+.648*v;
                        const double r=.036+.019*v+.002*std::sin(pi*4.*v)+extra;
                        const V radial=cuff.world({r*std::cos(a),r*.97*std::sin(a),0})*s;
                        return between(R,E,t)+radial+wristFacing(radial,t);
                    };
                    cut(L,8,leather,[&](double u,double v){return guardFace(u,v,0.);});
                    for(double h:{.014,.831})cut(L,2,hide,[&](double u,double v){return guardFace(u,h+.112*v,.004);});
                    if(fine)for(int j=0;j<5;++j){
                       const double v=.136*j+.13;
                       rod(guardFace(.69,v,.004),guardFace(.81,v+.121,.004),.0019,welt);
                    }
                }
                continue;
            }
            cut(hole.n?hole.n:(fine?L:14),fine?30:20,wool,[&](double u,double t){return sleeve(2*pi*u,t*2.25+.07,0);});
            setSleeve(hole);
            auto binding=[&](double lo,double hi,Finish f,double extra){
                const int rows=guard&&workwear&&hi-lo<.14?2:openRobe||fine?4:2;
                cut(openRobe?18:L,rows,f,[&](double u,double t){return sleeve(2*pi*u,lo+(hi-lo)*t,extra+.003*sin(pi*t));});
            };
            binding(.026,.19,hide,.005);
            cut(L,3,dark,[&](double u,double v){
                const double inside=guard&&workwear?-.012:-.019;
                return sleeve(2*pi*u,.026+.021*(1-v),inside*(1-v)+.005*v);
            });
            // The two raised lips of a cuff remain visible at a distance.
            for(double h:{.046,.16})binding(h,h+.009,welt,.008);
            if(fine){
                cut(2,26,guard?Finish{0x161f28}:Finish{0x856b4a},[&](double u,double v){
                    return sleeve(4.58+.16*v+.039*u,.2+1.79*v,.0015);
                },false);
            }
            if(openRobe){
                // The dark oversleeve and its braid share a cut edge.
                // Turn the facing back to the gathered white lining.
                auto cap=[&](double u,double v,double extra){
                    const double a=u*2.*pi;
                    const double under=smooth((-dot(clavicle.z,arm.world({cos(a),sin(a),0.}))+.07)/.92);
                    const double lo=1.328-.076*under;
                    const double t=lo+(2.32-lo)*v;
                    const V center=between(E,S,sat(t-1.));
                    const V base=sleeve(a,t,.004+.002*std::cos(v*pi));
                    const V n=unit(base-center);
                    const V side=clavicle.x*(i?1.:-1.);
                    const V top=side*(-.018+.039*under)+clavicle.z*.006;
                    const double lift=.012+.017*under+.004*std::cos(v*pi);
                    return base+n*((lift+extra)*s)+top*smooth((v-.78)/.22)+
                        side*(.012*under*smooth((v-.62)/.31))-clavicle.z*(.009*under*v);
                };
                cut(hole.n,fine?10:7,skirt,[&](double u,double v){return cap(u,v,0.);});
                const auto first=uint32_t(mesh.vertices.size())-hole.n-1;
                for(int j=0;j<hole.n;++j)hole.outer[hole.slot(j)]=first+j;
                for(double h:{.023,.135})cut(hole.n,1,welt,[&](double u,double v){
                    return cap(u,h+.021*v,.0028);
                });
                cut(hole.n,2,skirt,[&](double u,double v){
                    return cap(u,.014*(1.-v),-.029*v);
                });
            }
            if(!lady&&!openRobe){
                binding(.185,.79,hide,.005);
                for(double h:{.22,.63})binding(h,h+.086,dark,guard&&workwear?.008:.011);
                if(guard&&!workwear&&fine){
                    for(double h:{.24,.58})for(double a:{.6,1.6,2.6}){
                        pad(sleeve(a+(i?pi:0),h,.021),cuff,.004,.004,.004,steel);
                    }
                }
                if(guard&&workwear){
                    auto plate=[&](double u,double t,double extra){
                        const double peak=std::sin(pi*u);
                        const double h=.133-.044*peak+t*(.564+.178*peak);
                        const double flute=.006*std::exp(-76.*(u-.5)*(u-.5));
                        return sleeve(2*pi*(.025+.481*u)+(i?pi:0),h,.017+flute+extra);
                    };
                    cut(fine?16:10,9,steel,[&](double u,double v){return plate(u,v,0.);},false);
                    for(double edge:{0.,.968})cut(fine?16:10,1,brass,[&](double u,double v){
                        return plate(u,edge+.032*v,.0017);},false);
                    for(double edge:{0.,.973})cut(1,8,iron,[&](double u,double v){
                        return plate(edge+.027*u,v,.002);},false);
                    palmette([&](double u,double v){return plate(.5+.178*u,.223+.535*v,.003);},brass);
                    for(double h:{.229,.78})for(double u:{.095,.905}){
                        const V mount=plate(u,h,.0);
                        stud(mount,plate(u,h,.01)-mount,.0039*s,brass);
                    }
                }else if(guard)cut(L,6,iron,[&](double u,double t){
                    return sleeve(2*pi*(.05+.46*u)+(i?pi:0),.17+t*(.52+.11*sin(pi*u)),.019);
                },false);
            }
            if(guard){
                // Shingled spaulder, pinned above the padded shoulder.
                const Basis armour=orient(upper,clavicle.x);
                for(int k=0;k<3;++k){
                    auto plate=[&](double u,double t,double extra){
                        double a=pi*(u-.5)*1.18+(i?0:pi),h=1.46+.19*k+.25*t;
                        double r=.094+.004*k-.009*t+.005*std::exp(-40*t)+extra;
                        if(workwear){
                            const double centre=std::sin(pi*u);
                            h=1.564+.142*k+.214*t+.038*(1.-centre);
                            r=(bicepSize+.022)/s+.006*k-.007*t+.004*std::exp(-36.*t)+extra;
                            r+=.0012*std::cos(6.*pi*u)*centre+.0007*std::cos(10.*pi*u);
                        }
                        const V mount=between(E,S,h-1)+clavicle.z*((workwear?.028:.047)*smooth((h-1.57)/.54));
                        return mount+(p.neck-S)*(.185*smooth((h-1.86)/.23))+armour.world({r*cos(a),r*sin(a),0})*s;
                    };
                    if(k==2){
                        auto crown=[&](double u,double v){
                            const V rim=plate(u,1.,0.);
                            if(!workwear){
                                V root=between(S,p.neck,.432)+clavicle.z*(capHeight+.008);
                                return between(rim,root,v*.995)+clavicle.z*(.034*s*std::sin(v*pi));
                            }
                            const double wing=(2.*u-1.)*(i?1.:-1.);
                            const V saddle=between(S,p.neck,.362)+clavicle.world({
                                (i?1.:-1.)*.02*wing*wing,.056*wing,capHeight-.004-.032*wing*wing});
                            const double q=.26*v+.74*smooth(v);
                            // Crown clearance for the raised sleeve cap.
                            const double ease=.010*std::sin(v*pi);
                            return between(rim,saddle,q)+clavicle.world({
                                0.,ease*wing,(.020+ease)*s*std::sin(v*pi)});
                        };
                        const int rows=fine?8:5;
                        cut(L,rows,steel,crown,false);
                        if(workwear){
                            shoulderStud[i]=plate(i?.875:.125,.58,.0046);
                            if(i){
                                capeAnchor[0]=crown(.107,.64)-clavicle.y*(.010*s);
                                capeAnchor[1]=plate(.225,.62,.011);
                            }
                            const V lining=between(S,E,.121)+clavicle.x*(i?.046:-.046);
                            cut(L,2,iron,[&](double u,double v){
                                const V start=between(plate(u,1.,0.),crown(u,1.),v);
                                return between(start,lining,v);
                            },false);
                            for(double end:{0.,1.})cut(1,rows,steel,[&](double t,double v){
                                return between(crown(end,v),lining,t);
                            },false);
                            cut(L,1,iron,[&](double u,double t){
                                return between(crown(u,1.),lining,t);
                            },false);
                        }
                    }
                    const Patch outside{mesh,mesh.vertices.size(),L,4};
                    cut(L,4,k==2?steel:iron,[&](double u,double t){return plate(u,t,0);},false);
                    cut(L,1,brass,[&](double u,double t){
                        return workwear?outside.at(u,.073*t,.0014):plate(u,.074*t,.001);
                    },false);
                    if(workwear){
                        // The three lames have turned edges. Where a lifted
                        // arm exposes their underside, show the backing and
                        // a continuous return to the articulated metal.
                        cut(L,2,iron,[&](double u,double v){return plate(u,v,-.007);},false);
                        cut(L,2,brass,[&](double u,double v){
                            return plate(u,0.,.001-.008*v)-upper*(.0027*s*std::sin(v*pi));
                        },false);
                        for(double edge:{0.,1.})cut(1,4,steel,[&](double u,double v){
                            return plate(edge,v,-.007*u);
                        },false);
                    }
                    if(workwear){
                        for(double edge:{.022,.959})cut(1,5,brass,[&](double u,double v){
                            return outside.at(edge+.019*u,v,.0018);
                        },false);
                    }
                    if(fine)for(double u:{.17,.83}){
                        if(workwear){
                            const V bolt=plate(u,.35,0.);
                            stud(bolt,plate(u,.35,.01)-bolt,.0049*s,brass);
                        }else pad(plate(u,.35,.001),arm,.005,.005,.005,brass);
                    }
                }
            }
        }
    }
};
} // namespace ain::people::tailoring
namespace ain::people {
inline void outfit(Mesh& out,const BodyPose& p,int variant,bool detailed,wear::Panels* motion=nullptr){
    tailoring::Cutter value{out,p,variant,detailed,p.scale};
    value.motion=motion;value.dress();
}
}
