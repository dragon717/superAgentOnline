#pragma once
#include "People/Outfit.h"
#include "Wear/CourierMantle.h"
#include "Wear/A02/CourierBrooch.h"

namespace ain::people::town {
// Only the underlying panels are simulated. Borders, embroidery and hardware
// are sampled on that same surface in panel coordinates at both detail levels.
struct CourierDress {
    tailoring::Cutter& tool;
    const wear::CourierMantle& mantle;
    const a02::Trim trim;
    const double scale;
    using Finish=tailoring::Finish;
    using Fibre=ClothFinish;
    using Mark=a02::Mark;
    const Finish wool{a02::Trim::merlot,.87f,0,Fibre::Wool},inside{0x63281e,.82f,0,Fibre::Twill},
                 binding{a02::Trim::antique,.56f,.27f,Fibre::Braid},thread{a02::Trim::honey,.54f,.13f,Fibre::Braid};
    CourierDress(tailoring::Cutter& c,const wear::CourierMantle& cloth):
        tool(c),mantle(cloth),trim(cloth.paper),scale(cloth.shown.scale){}
    struct Track {V p,n;double width;};
    Track track(Mark m)const{
        const auto q=mantle.patch(m.panel,m.u,m.v);
        const auto sign=m.panel==0||m.panel==3?-1.:1.;
        const auto dir=mantle.shown.pose.r.world(unit(cross(q.du,q.dv))*sign);
        return {mantle.shown.world(q.p)+dir*(m.lift*scale),dir,m.width};
    }
    V layer(int panel,double u,double v,double lift)const{
        return track({panel,u,v,lift,0.}).p;
    }
    template<class Path>void strip(int steps,Finish mat,Path path){
        auto& mesh=tool.mesh;
        auto prev=path(0.),cur=prev;
        double arc=0.;
        for(int k=0;k<=steps;k++){
            const auto next=k==steps?cur:path((k+1.)/steps);
            const auto side=unit(cross(cur.n,next.p-prev.p));
            const double width=cur.width*scale;
            const V half=side*(.5*width);
            if(k)arc+=length(cur.p-prev.p);
            const bool raised=tool.fine && mat.metal>0.f;
            const double rim=raised?.42:0.;
            auto id=mesh.add({cur.p-half,unit(cur.n-side*rim),arc,0.,mat.rgb,mat.rough,mat.metal});
            if(raised){
                const double height=std::min(.00062*scale,.25*width);
                mesh.add({cur.p+cur.n*height,cur.n,arc,.5*width,mat.rgb,mat.rough,mat.metal});
            }
            mesh.add({cur.p+half,unit(cur.n+side*rim),arc,width,mat.rgb,mat.rough,mat.metal});
            for(size_t j=id;j<mesh.vertices.size();++j)tool.finish(mesh.vertices[j],mat);
            const uint32_t run=raised?3:2;
            if(k)for(uint32_t j=id;j<id+run-1;j++)mesh.quad(j-run,j,j+1,j+1-run);
            prev=cur;cur=next;
        }
    }
    template<class Path>void ribbon(int steps,Finish mat,Path path){
        strip(steps,mat,[&](double t){return track(path(t));});
    }
    // The two turned collar pieces sit on the pinned neckline. Their trim
    // follows the actual curved surface, with a physical width in metres.
    V world(a02::Point q)const{return mantle.shown.world({q.x,q.y,q.z});}
    void collar(int panelId,const a02::Brooch& shape){
        const auto root=trim.cut.clasp();
        const int n=tool.fine?24:12;
        // The upper return follows the aperture below the jaw. Fade that
        // translation towards the sewn seat and the fixed centre-front pin.
        const auto axis=mantle.shown.local(tool.p.eyes+tool.p.skull.world({0.,-.0775,-.112}));
        const bool reverse=panelId==0||panelId==3;
        for(bool fold:{false,true}){
            auto surface=[&](double u,double v){
                u=std::clamp(u,0.,1.);
                auto q=fold?shape.roll(panelId,u,v,root):shape.lining(panelId,u,v);
                const double along=trim.cut.rear(panelId)?1.:smooth(u/.72);
                const double weight=along*smooth((q.z-.035)/.042)*(fold?1.-smooth((v-.44)/.56):1.);
                const double lean=std::clamp(axis.x*.69,-.026,.026);
                const double give=smooth(.5+std::copysign(10.,lean)*q.x);
                q.x+=weight*lean*give;
                q.y+=weight*std::cos(u*pi*.5)*(trim.cut.rear(panelId)?-.004:.26*axis.y);
                return world(q);
            };
            Finish facing=fold?wool:Finish{a02::Trim::ivory,.78f,0,Fibre::Plain};
            const auto first=tool.mesh.vertices.size();
            const int rows=tool.fine?12:7;
            tool.cut(n,rows,facing,[&](double u,double v){
                return surface(reverse?1.-u:u,v);
            },false);
            // Stitch to the rendered triangles so that narrow threads
            // stay in contact even along the outer silhouette of the roll.
            auto stitch=[&](double u,double v,double width){
                double x=(reverse?1.-u:u)*n,y=v*rows;
                int i=std::min(n-1,int(x)),j=std::min(rows-1,int(y));
                x-=i;y-=j;
                auto start=first+j*(n+1)+i;
                const auto& a=tool.mesh.vertices[start];
                const auto& b=tool.mesh.vertices[start+(x>y?1:n+1)];
                const auto& c=tool.mesh.vertices[start+n+2];
                auto interpolate=[&](V h,V k,V l){
                    return h*(1.-std::max(x,y))+k*std::abs(x-y)+l*std::min(x,y);
                };
                V dir=unit(interpolate(a.normal,b.normal,c.normal));
                return Track{interpolate(a.position,b.position,c.position)+dir*((tool.fine?.00048:.00084)*scale),dir,width};
            };
            auto line=[&](double v,Finish mat,double width){
                strip(n,mat,[&](double u){return stitch(u,v,width);});
            };
            if(!fold){
                line(.033,{0xb59774,.73f},.0015);
                // Turn the off-white inset back towards the shirt. Looking
                // down through the neck opening should reveal the lining.
                tool.cut(n,5,{0xd8bea1,.83f},[&](double u,double t){
                    if(reverse)u=1.-u;
                    const double a=u*pi*.5,side=trim.cut.hand(panelId);
                    // Carry the lining around the flared AF section. The
                    // T-pose radius is measured on the bare neckline.
                    const auto& neck=dimensions[int(Local::Courier)];
                    const double depth=std::max(.046,neck.neckY*1.13+.005);
                    const double y=trim.cut.rear(panelId)?-depth:depth;
                    const V toe=mantle.shown.world({side*.054*std::sin(a)+.54*axis.x,
                                                    y*std::cos(a)+.004+.56*axis.y,.022});
                    if(t>.8){
                        const V bottom=mantle.shown.world({side*.059*std::sin(a)+.23*axis.x,
                                                          y*std::cos(a)+.002+.23*axis.y,.004});
                        return tailoring::between(toe,bottom,(t-.8)*5.);
                    }
                    const double turn=t*1.25;
                    return tailoring::between(surface(u,1.),toe,turn)+
                           tool.p.chest.z*(.007*scale*std::sin(pi*turn));
                },false);
                continue;
            }
            line(.072,binding,.0024);line(.874,binding,.0018);
            for(int k=0;k<shape.ornaments(panelId);k++){
                strip(tool.fine?44:32,thread,[&](double t){
                    const auto m=shape.ornament(panelId,k,t);
                    return stitch(m.u,m.v,m.width);
                });
            }
        }
        // The lower return follows the solved edge rather than hovering at
        // the rest height of the roll when the shoulders move independently.
        tool.cut(n,tool.fine?6:3,wool,[&](double u,double v){
            if(reverse)u=1.-u;
            const auto a=mantle.localSample(panelId,u,shape.seatV(panelId,u));
            return world(shape.seat(panelId,u,v,root,{a.x,a.y,a.z}));
        },false);
    }
    void panel(int which){
        const bool fine=tool.fine;
        const int n=fine?24:12,courses=fine?24:18;
        // Preserve the cuff-facing half of the arc when simplifying the cloth.
        auto row=[&](double v){return fine?v:std::min(v*1.5,(v*18.+6.)/24.);};
        const double half=.5*trim.cut.thickness;
        const bool reverse=which==0||which==3;
        // Reversing the UV axis on the lining would split a twisted
        // quad along the opposite diagonal. Use matching triangles, reverse
        // only their winding and keep a continuous normal over sewn edges.
        auto& mesh=tool.mesh;
        std::vector<Track> patches;
        patches.reserve((n+1)*(courses+1));
        auto outer=mesh.vertices.size(),first=mesh.indices.size();
        tool.cut(n,courses,wool,[&](double u,double v){
            auto q=track({which,u,row(v),half,0.});
            patches.push_back(q);return q.p;
        },false);
        auto inner=mesh.vertices.size(),second=mesh.indices.size();
        size_t index=0;
        tool.cut(n,courses,inside,[&](double,double){
            auto q=patches[index++];return q.p-q.n*(trim.cut.thickness*scale);
        },false);
        for(size_t k=0;k<patches.size();++k){
            mesh.vertices[outer+k].normal=patches[k].n;
            mesh.vertices[inner+k].normal=-patches[k].n;
        }
        for(size_t k=reverse?first:second;k<(reverse?second:mesh.indices.size());k+=3)
            std::swap(mesh.indices[k+1],mesh.indices[k+2]);
        for(double v:{0.,1.})tool.cut(n,1,wool,[&](double u,double s){
            return layer(which,u,v,half*(2.*s-1.));
        },false);
        if(!(which%2)){
            tool.cut(1,courses,wool,[&](double s,double v){return layer(which,0,row(v),half*(2.*s-1.));},false);
            ribbon(courses,binding,[&](double t){return Mark{which,0,row(t),half+.0007,.0028};});
            ribbon(n,{0xa23c2b,.67f},[&](double t){return trim.tail(which,t);});
            ribbon(3,binding,[&](double t){
                auto m=trim.tail(which,.93+.055*t);m.lift+=.0006;return m;
            });
        }
        for(int band:{0,1,2})ribbon(n,band==1?thread:binding,[&](double u){
            return trim.edge(which,u,band);
        });
        for(int k=0;k<trim.count(which);k++)ribbon(fine?54:24,thread,[&](double t){
            // Give most stitches to the curl at the tip of each motif.
            const double path=t<1./3.?1.68*t:.56+.66*(t-1./3.);
            return trim.scroll(which,k,path);
        });
    }
    void clasp(const a02::Brooch& shape){
        const auto root=trim.cut.clasp();
        const Basis frame=mantle.shown.pose.r;
        const V x=frame.x,front=frame.y;
        const V centre=world(shape.center(root))+front*(.001*scale);
        for(int side:{0,2}){
            strip(tool.fine?18:8,wool,[&](double t){
                return Track{world(shape.strap(root,side,t)),front,.006};
            });
            strip(tool.fine?28:14,binding,[&](double t){
                return Track{world(shape.frog(root,side,t)),front,.0028};
            });
        }
        const double r=trim.cut.broochDiameter*.5;
        tool.pad(centre,frame,r,.0035,r,{0xa67636,.36f,.76f},.97,tool.fine?18:10);
        tool.pad(centre+front*(.0032*scale),frame,.009,.002,.009,thread,.96,tool.fine?14:8);
        if(tool.fine){
            for(int j=0;j<8;j++){
                double a=j*pi/4.;
                V spoke=x*std::cos(a)+frame.z*std::sin(a);
                tool.rod(centre+(front*.0056+spoke*.002)*scale,centre+(front*.0046+spoke*.008)*scale,.00072,binding);
            }
        }
    }
    void make(){
        const a02::Brooch shape(trim.cut);
        for(int k=0;k<4;k++){panel(k);collar(k,shape);}
        clasp(shape);
    }
};
} // namespace ain::people::town
