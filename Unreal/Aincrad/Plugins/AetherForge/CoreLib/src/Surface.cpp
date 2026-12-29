#include "GeometryPrivate.h"
#include "af/PortraitFinish.h"
#include "af/Auricle.h"
namespace af {
namespace {
V3 transverse(V3 t){return unit(cross(std::abs(t.z)<.90f?V3{0,0,1}:V3{0,1,0},t));}
Section rawSection(const Part& p,int i,float u){
    const auto& seq=p.sections;int n=int(seq.size())-1;

    auto a=seq[std::max(0,i-1)],b=seq[i],c=seq[i+1],d=seq[std::min(n,i+2)];
    if(p.profile.size()==8){
        // Keep the two sagittal curves independent through the chin undercut.
        // Interpolating the radius and centre separately can ring on the nape.
        for(auto* q:{&a,&b,&c,&d}){
            float v=q->cy+q->ry;
            q->ry-=q->cy;q->cy=v;
        }
    }
    auto shape=[&](float Section::* key){
        auto value=[&](Section e){return e.*key;};
        float span=c.z-b.z,slope=value(c)-value(b);
        float prev=i?(value(b)-value(a))*span/(b.z-a.z):slope;
        float next=i+1<n?(value(d)-value(c))*span/(d.z-c.z):slope;
        float m0=prev*slope>0?2*prev*slope/(prev+slope):0,m1=next*slope>0?2*next*slope/(next+slope):0;
        return value(b)+u*(m0+u*(3*slope-2*m0-m1+u*(m0+m1-2*slope)));
    };
    float ry=shape(&Section::ry),cy=shape(&Section::cy);
    if(p.profile.size()==8){float back=cy;cy=.5f*(back-ry);ry=.5f*(back+ry);}
    return {lerp(b.z,c.z,u),shape(&Section::rx),ry,cy,shape(&Section::cx)};
}
Section lookupSection(const Part& p,int i,float u){
    auto value=rawSection(p,i,u);
    if(p.details.empty())return value;
    auto& seq=p.sections;
    float span=std::min({.69f,(value.z-seq.front().z)*.41f,(seq.back().z-value.z)*.41f});
    if(p.profile.size()==8)span*=smooth((value.z-p.profile[6].axial-1.43f)/1.76f);
    if(span<.004f)return value;
    auto at=[&](float h){
        int j=i;
        while(j>0&&seq[j].z>h)--j;
        while(j+2<int(seq.size())&&seq[j+1].z<h)++j;
        return rawSection(p,j,sat((h-seq[j].z)/(seq[j+1].z-seq[j].z)));
    };
    auto smoothY=[&](float Section::*k,auto a,auto b,auto c,auto d){
        return .3f*(value.*k)+.24f*((a.*k)+(b.*k))+.11f*((c.*k)+(d.*k));
    };
    auto a=at(value.z-span*.5f),b=at(value.z+span*.5f),c=at(value.z-span),d=at(value.z+span);
    value.cy=smoothY(&Section::cy,a,b,c,d);
    value.ry=smoothY(&Section::ry,a,b,c,d);
    value.rx=smoothY(&Section::rx,a,b,c,d);
    return value;
}
Section interpolate(const Part& p,int r){
    int i=std::min(r/p.steps,int(p.sections.size())-2);
    float u=float(r-i*p.steps)/p.steps;
    if(Auricle::enabled(p)){
        const auto& seq=p.sections;
        const float z=p.profile[4].axial,extent=p.profile[4].radius*1.38f;
        int a=0,b=int(seq.size())-1;
        while(a+1<b&&seq[a+1].z<z-extent)++a;
        while(b>a+1&&seq[b-1].z>z+extent)--b;
        if(i>=a&&i<b){
            // Do not let widely spaced temple sections undersample the ear.
            float even=lerp(seq[a].z,seq[b].z,(i-a+u)/(b-a));
            float target=lerp(lerp(seq[i].z,seq[i+1].z,u),even,.69f);
            while(i>a&&seq[i].z>target)--i;
            while(i+1<b&&seq[i+1].z<target)++i;
            u=sat((target-seq[i].z)/(seq[i+1].z-seq[i].z));
        }
    }
    return lookupSection(p,i,u);
}
float detail(const Part& p,float x,float z){
    float sum=0;
    for(auto b:p.details){
        float dx=(std::abs(x)-b.cx)/b.sigmaX,dz=(z-b.cz)/b.sigmaZ;
        float t=dx*dx+dz*dz;
        if(t<32)sum+=b.amount*std::exp(-.5f*t);
    }
    if(hasPortrait(p))sum+=PortraitProfile(p).depth(x,z);
    return sum;
}
float sampleLoft(const Part& p,float x,float z){
    auto& seq=p.sections;
    auto it=std::upper_bound(seq.begin(),seq.end(),z,[](float z0,Section sec){return z0<sec.z;});
    int i=std::clamp(int(it-seq.begin())-1,0,int(seq.size())-2);
    Section s=lookupSection(p,i,sat((z-seq[i].z)/(seq[i+1].z-seq[i].z)));
    float u=(x-s.cx)/s.rx,forward=std::sqrt(std::max(0.f,1-u*u));
    float y=s.cy-s.ry*forward-detail(p,x-s.cx,z)*smooth(forward*2.1f);
    if(p.profile.size()==8)y=-PortraitProfile(p).socket(x-s.cx,z,-y);
    return y;
}
void connect(MeshBuffer& out,uint32_t a,uint32_t b,int n){
    for(int j=0;j<n;++j){int k=(j+1)%n;out.tri(a+j,a+k,b+k);out.tri(a+j,b+k,b+j);}
}
}
MeshBuffer surface(const Part& p,const Part* anchor,uint64_t seed,bool omitBase){
    MeshBuffer out;const int sides=p.sides;
    const bool optical=anchor&&hasPortrait(*anchor)&&p.shape==Shape::Oval&&p.material==4;
    const bool globe=optical&&anchor->profile.size()==8;
    int rings=p.steps+1;const bool closed=p.shape==Shape::Ring;
    if(p.shape==Shape::Loft)rings=int(p.sections.size()-1)*p.steps+1;
    if(p.shape==Shape::Lathe)rings=int(p.profile.size());
    if(p.shape==Shape::Oval)rings=p.steps-1;
    if(p.shape==Shape::Cap)rings=p.steps*2;
    if(closed)rings=p.steps;
    const int fibers=p.children;
    const int intervals=std::min(24,p.steps*2/3);
    out.reserve(rings*sides+2+fibers*((intervals+1)*5+2),rings*sides*2+fibers*(intervals+1)*10);
    std::array<float,512> co{},si{};
    for(int j=0;j<sides;++j){
        float theta=2*pi*j/sides;
        if(Auricle::enabled(p)){
            theta=Auricle::meridian(j,sides);
        }else if(hasPortrait(p))theta-=.56f*std::cos(theta);
        co[j]=std::cos(theta);si[j]=std::sin(theta);
    }
    V3 start{},end{},startNormal{},endNormal{},t=unit(p.b),x=transverse(t),y=cross(t,x);
    const bool cat=p.extra>.5f;
    const bool comb=p.shellRadius.x>0;
    auto spline=[&](float u,bool width){
        int count=int(p.sections.size());float v=u*(count-1);int j=std::min(count-2,int(v));
        auto get=[&](int k){
            auto q=p.sections[std::clamp(k,0,count-1)];
            return width?V3{q.rx,q.ry,0}:V3{q.cx,q.cy,q.z};
        };
        return cubic(get(j-1),get(j),get(j+1),get(j+2),v-j,true);
    };
    auto path=[&](float u){
        if(!p.sections.empty())return spline(u,false);
        auto point=cubic(p.a,p.b,p.c,p.d,u,cat);
        if(comb){
            V3 v=point-p.shellCenter,r=p.shellRadius;
            V3 q{v.x/r.x,v.y/r.y,v.z/r.z};
            point=p.shellCenter+unit(q)*r*(.78f+.22f*smooth(u*4.7f));
        }
        return point;
    };
    auto tilt=[&](V3 v){V3 q{v.x*std::cos(p.roll)-v.z*std::sin(p.roll),v.y,
                                            v.z*std::cos(p.roll)+v.x*std::sin(p.roll)};
        return V3{q.x*std::cos(p.extra)-q.y*std::sin(p.extra),q.x*std::sin(p.extra)+q.y*std::cos(p.extra),q.z};};
    for(int i=0;i<rings;++i){
        const float u=closed?float(i)/rings:float(i)/(rings-1);
        float texV=(i+1.f)/(rings+1.f);
        V3 center=p.a;float rx=1,ry=1;V3 axisX{1,0,0},axisY{0,1,0},axisZ{0,0,1};
        switch(p.shape){
        case Shape::Loft:{
            Section l=interpolate(p,i);
            center={l.cx,l.cy,l.z};rx=l.rx;ry=l.ry;break;}
        case Shape::Lathe:{
            auto profile=p.profile[i];center=p.a+t*profile.axial;rx=ry=profile.radius;
            axisX=x;axisY=y;axisZ=t;break;}
        case Shape::Oval:{
            float a=pi*(texV-.5f);
            if(globe){
                // Polar rings travel around the optical axis. Concentrating
                // meridians at the limbus keeps the pupil round at low LOD.
                const float latitude=1-texV;
                a=pi*(.5f-latitude*(.266f+.734f*latitude));
                axisX={1,0,0};axisY={0,0,1};axisZ={0,-1,0};
            }else{axisX=tilt(axisX);axisY=tilt(axisY);axisZ=tilt(axisZ);}
            rx=std::cos(a)*p.b.x;ry=std::cos(a)*p.b.y;
            center=p.a+axisZ*(std::sin(a)*p.b.z);break;}
        case Shape::Sweep:{
            center=path(u);
            t=unit(path(std::min(u+.001f,1.f))-path(std::max(u-.001f,0.f)),unit(p.d-p.a));
            if(!i){
                V3 initial=p.sections.empty()?V3{1,0,0}:p.b;
                x=unit(initial-t*dot(initial,t),transverse(t));
            }
            x=comb?unit(cross(center-p.shellCenter,t),transverse(t)):unit(x-t*dot(x,t),transverse(t));
            y=cross(t,x);
            float spin=p.roll*u;
            axisX=x*std::cos(spin)+y*std::sin(spin);axisY=cross(t,axisX);axisZ=t;
            rx=lerp(p.radius,p.tip,u*u*(1.55f-.55f*u));
            if(fibers&&!comb&&p.sections.empty()&&p.radius>.39f){
                rx*=.14f+.94f*smooth(u*4.21f);
            }
            if(comb)rx*=.19f+.88f*std::sin(pi*std::pow(u,.665f));
            ry=rx*p.aspect;
            if(!p.sections.empty()){auto dims=spline(u,true);rx=std::max(.002f,dims.x);ry=std::max(.002f,dims.y);}
            break;}
        case Shape::Band:{
            float position=std::abs(2*u-1)*(p.profile.size()-1);
            int j=std::min(int(p.profile.size())-2,int(position));
            auto knot=[&](int k){auto q=p.profile[std::clamp(k,0,int(p.profile.size())-1)];return V3{q.radius,q.axial,0};};
            V3 q=cubic(knot(j-1),knot(j),knot(j+1),knot(j+2),position-j,true);
            float shape=std::max(.009f,q.x);
            center=p.a+V3{(2*u-1)*p.b.x,0,q.y*p.b.z};
            axisX={0,1,0};axisY={0,0,1};axisZ={1,0,0};
            rx=p.b.y*std::sqrt(shape);ry=p.b.z*shape;break;
        }
        case Shape::Cap:axisZ={0,0,1};break;
        case Shape::Ring:texV=u;break;
        case Shape::Figure:case Shape::Capelet:case Shape::Solid:return out;
        }

        if(!i){start=center;startNormal=-axisZ;}
        if(i==rings-1){end=center;endNormal=axisZ;}
        for(int j=0;j<sides;++j){
            V3 normal{},point{};
            if(closed){
                float b=2*pi*u;V3 radial=x*co[j]+y*si[j];normal=radial*std::cos(b)+t*std::sin(b);
                point=p.a+radial*p.radius+normal*p.tip;
            }else if(p.shape==Shape::Cap){
                const bool outer=i>=p.steps;
                const float arc=outer?float(rings-i)/p.steps:float(i+1)/p.steps;
                const float limit=lerp(p.radius,p.tip,smooth((si[j]+.91f)*.511f));
                float a=arc*(limit-.235f*std::exp(-12*si[j]*si[j])+.041f*std::sin(5*co[j])+.021f*std::sin(co[j]*13));
                float recess=1-.089f*smooth((arc-.72f)/.28f)*std::exp(-18*si[j]*si[j])-.18f*smooth((arc-.73f)/.27f)*smooth(-si[j]*1.17f);
                V3 q{std::sin(a)*co[j],std::sin(a)*si[j],std::cos(a)};
                point=p.a+(q*p.b)*((outer?1.f:.924f)*recess);
                normal=unit(V3{q.x/p.b.x,q.y/p.b.y,q.z/p.b.z})*(outer?1.f:-1.f);
            }else{
                point=center+axisX*(rx*co[j])+axisY*(ry*si[j]);
                normal=unit(axisX*(co[j]/rx)+axisY*(si[j]/ry));
                if(p.shape==Shape::Oval){
                    if(p.radius>0){
                        float f=dot(point-p.a,axisX)/p.b.x;
                        point=point-axisZ*(dot(point-p.a,axisZ)*p.radius*f*f);
                    }
                    V3 q=point-p.a;
                    normal=unit(axisX*(dot(q,axisX)/(p.b.x*p.b.x))+axisY*(dot(q,axisY)/(p.b.y*p.b.y))+
                                axisZ*(dot(q,axisZ)/(p.b.z*p.b.z)));
                }
            }
            if(p.shape==Shape::Sweep&&fibers){
                const float a=2*pi*j/sides;
                point=center+(point-center)*(1+.069f*std::cos(5*a+u*2)+.041f*std::cos(3*a-u));
            }
            if(p.shape==Shape::Oval&&p.profile.size()==1){
                const float facing=p.a.x<0?-1.f:1.f;
                const V3 q=point-p.a;
                const float yy=dot(q,axisY),zz=dot(q,axisZ);
                float lateral=facing*dot(q,axisX);
                const float r=std::hypot((yy-.12f*zz)/p.b.y,zz/p.b.z);
                auto b=PortraitProfile::bump;
                float canal=b(yy,zz,-.47f,-.31f,.47f,.66f);
                float vault=b(yy,zz,.27f,.54f,1.09f,1.42f);
                float helix=PortraitProfile::bell((r-.81f)/.14f)*smooth((zz+1.91f)*1.4f);
                float crus=b(yy+.55f*zz,zz,.105f,.41f,.29f,1.12f);
                float tragus=b(yy,zz,-.862f,-.58f,.28f,.421f);
                float ear=-.685f*vault-.593f*canal+.218f*helix+.329f*crus+.253f*tragus;
                point+=axisX*(facing*smooth(lateral*3.1f)*ear);
            }
            if(p.shape==Shape::Oval&&!p.details.empty()){
                auto q=point-p.a;
                float side=p.a.x<0?-1.f:1.f;
                point.x+=side*detail(p,q.y,q.z)*smooth(side*q.x*2);
            }
            if(p.shape==Shape::Loft&&p.tip>0&&si[j]<0)point.z-=p.tip*si[j]*si[j]*u;
            if(Auricle::enabled(p)&&std::abs(co[j])>.56f){
                float scale=p.profile[4].radius/26.f;
                float cy=p.profile[5].axial,cz=p.profile[4].axial;
                float v=(point.z-cz)/(25.68f*scale);
                float up=v/1.54f;
                float ac=(cy-point.y)/scale-Auricle::offset(v);
                ac/=std::max(1.f,1.54f*Auricle::width(v));
                float r=std::sqrt(ac*ac+up*up);
                if(r<1.f){
                    V3 cartilage=Auricle::section(ac/std::max(.00001f,r),up/std::max(.00001f,r),r);
                    point.y=cy-cartilage.x*scale;point.z=cz+cartilage.y*scale;
                    const auto& seq=p.sections;
                    auto it=std::upper_bound(seq.begin(),seq.end(),point.z,[](float z0,Section sec){return z0<sec.z;});
                    int row=std::clamp(int(it-seq.begin())-1,0,int(seq.size())-2);
                    Section q=lookupSection(p,row,sat((point.z-seq[row].z)/(seq[row+1].z-seq[row].z)));
                    float a=(point.y-q.cy)/q.ry;
                    point.x=q.cx+std::copysign(q.rx*std::sqrt(std::max(0.f,1-a*a))+
                                 cartilage.z*(p.profile[5].radius/14.6f),co[j]);
                }
            }
            const float front=p.shape==Shape::Loft?(center.y-point.y)/ry:0.f;

            if(p.shape==Shape::Loft&&p.profile.size()==8&&center.z<p.profile[6].axial+3.79f){
                float originalHeight=point.z;
                PortraitProfile::jawAndNeck(p,point,-si[j],co[j],ry-center.y,ry+center.y);
                if(std::abs(originalHeight-point.z)>.001f){
                    const auto& seq=p.sections;
                    auto it=std::upper_bound(seq.begin(),seq.end(),point.z,[](float z0,Section sec){return z0<sec.z;});
                    int row=std::clamp(int(it-seq.begin())-1,0,int(seq.size())-2);
                    float lateral=lookupSection(p,row,sat((point.z-seq[row].z)/(seq[row+1].z-seq[row].z))).rx;
                    point.x+=co[j]*(lateral-rx);
                }
            }
            if(p.shape==Shape::Loft&&front>0&&!p.details.empty())
                point.y-=detail(p,point.x-center.x,point.z)*smooth(front*2.1f);
            uint8_t mat=p.material;
            if(hasPortrait(p)&&front>0){
                PortraitProfile profile(p);
                point.y=-profile.socket(point.x-center.x,point.z,-point.y);
                mat=profile.tint(point.x-center.x,point.z,mat);
            }
            if(globe&&point.y<p.a.y){
                PortraitProfile h(*anchor);
                float d=h.irisDistance(point.x,point.z);
                point.y-=h.cornea(d);
                if(d<h.iris)mat=5;
                if(d<h.iris*.482f)mat=6;
            }else if(optical&&!globe){
                PortraitProfile head(*anchor);
                auto lid=head.aperture(point.x);
                float radial=(point.z-p.a.z)/p.b.z;
                // At fixed x the latitude ring only covers +/-sqrt(1-x²).
                // Normalize it before mapping to the lid so the canthi are not pinched twice.
                float across=(std::abs(point.x)-head.eyeX)/head.eyeHalf;
                float span=std::sqrt(std::max(.0001f,1-across*across));
                point.z=lerp(lid.lower,lid.upper,sat((radial/span+1)*.5f));
                point.y=p.a.y+(point.y-p.a.y)*span;
                float r=head.irisDistance(point.x,point.z);
                if(r<head.iris)mat=5;
                if(r<head.iris*.482f)mat=6;
            }
            out.vertex(point,normal,mat,float(j)/sides,texV);
        }
        if(i)connect(out,(i-1)*sides,i*sides,sides);
    }
    if(hasPortrait(p)&&p.profile.size()==8){PortraitProfile::fairNeck(out,p,rings);PortraitProfile::mandibularAngle(out,p);}
    if(Auricle::enabled(p))Auricle::relax(out,p,rings);
    if(closed)connect(out,(rings-1)*sides,0,sides);
    else {
        if(p.shape==Shape::Oval){start=p.a+startNormal*p.b.z;end=p.a+endNormal*p.b.z;}
        if(p.shape==Shape::Cap){start=p.a+V3{0,0,p.b.z*.924f};end=p.a+V3{0,0,p.b.z};}
        if(globe)end.y-=PortraitProfile(*anchor).cornea(0);
        if(optical&&!globe){
            auto b=PortraitProfile(*anchor).aperture(p.a.x);
            start.z=b.lower;end.z=b.upper;
        }
        uint32_t first=omitBase?0:out.vertex(start,startNormal,p.material,.5f,0);
        uint32_t last=out.vertex(end,endNormal,p.material,.5f,1);
        int base=(rings-1)*sides;
        for(int j=0;j<sides;++j){
            const int k=(j+1)%sides;
            if(!omitBase)out.tri(first,k,j);
            out.tri(last,base+j,base+k);
        }
    }
    for(int i=0;i<rings;++i)for(int j=0;j<sides;++j){
        int k=i*sides+j;V3 n=out.normal(k);
        const int prev=i*sides+(j+sides-1)%sides,next=i*sides+(j+1)%sides;
        const int before=closed?(i+rings-1)%rings:std::max(i-1,0),after=closed?(i+1)%rings:std::min(i+1,rings-1);
        V3 du=out.pos(next)-out.pos(prev),dv=out.pos(after*sides+j)-out.pos(before*sides+j);
        if(!closed&&(p.shape!=Shape::Oval||p.anchor>=0||!p.details.empty()||p.radius>0||!p.profile.empty())){
            n=unit(cross(du,dv),n);
            out.nx[k]=n.x;out.ny[k]=n.y;out.nz[k]=n.z;
        }
        auto bend=[&](int a,int b){
            V3 d=out.pos(a)+out.pos(b)-out.pos(k)*2;
            float den=std::max(1.e-8f,dot(out.pos(a)-out.pos(b),out.pos(a)-out.pos(b)));
            return 4*std::abs(dot(d,n))/den;
        };
        out.curvature[k]=sat(.2f*(bend(prev,next)+(before!=i&&after!=i?bend(before*sides+j,after*sides+j):0)));
    }
    if(fibers&&p.shape==Shape::Sweep){
        // Anchor every child inside a guide cross section. Vary separation, curl and length along the guide.
        auto at=[&](int i,float angle){
            float f=(angle-std::floor(angle))*sides;
            int a=std::min(sides-1,int(f)),b=(a+1)%sides;
            return lerp(out.pos(i*sides+a),out.pos(i*sides+b),f-a);
        };
        auto onGuide=[&](float f,float angle,float offset){
            float fi=sat(f)*(rings-1);int i=std::min(int(fi),rings-2);
            V3 center=path(sat(f));
            auto surf=lerp(at(i,angle),at(i+1,angle),fi-i);
            return surf+unit(surf-center)*offset;
        };
        for(int j=0;j<fibers;++j){
            auto random=[&](int n){return float(hash64(seed+32*j+n)>>40)/16777216.f;};
            float theta=random(0),phase=2*pi*random(1),drift=(random(2)-.5f)*.27f;
            float beginAt=.015f*random(3),finish=.84f+.16f*random(4),width=.013f+.031f*random(5);
            uint32_t base=uint32_t(out.size());V3 initial{},terminal{},n0{},n1{},xFrame{};
            for(int q=0;q<=intervals;++q){
                float u=float(q)/intervals,pathT=lerp(beginAt,finish,u);
                float excess=(.11f+.91f*random(6))*p.spread;
                float curl=std::sin(u*(5+3*random(7))+phase);
                float ang=theta+drift*u+.026f*curl;
                float lift=lerp(-.09f,excess*(.57f+.46f*curl),smooth(4.3f*u));
                V3 center=onGuide(pathT,ang,lift);
                V3 dir=unit(onGuide(pathT+.007f,ang,lift)-onGuide(pathT-.007f,ang,lift),{0,0,-1});
                xFrame=q?unit(xFrame-dir*dot(dir,xFrame),transverse(dir)):transverse(dir);
                V3 side=cross(dir,xFrame);
                float radius=std::max(.0026f,width*(1-.94f*u*u));
                for(int k=0;k<5;++k){
                    auto v=xFrame*std::cos(2*pi*k/5)+side*std::sin(2*pi*k/5);
                    out.vertex(center+v*radius,v,p.material,float(k)/5,u);
                }
                if(q)connect(out,base+5*(q-1),base+5*q,5);
                else{initial=center;n0=-dir;}
                if(q==intervals){terminal=center;n1=dir;}
            }
            uint32_t head=out.vertex(initial,n0,p.material,.5f,0),tail=out.vertex(terminal,n1,p.material,.5f,1);
            for(int k=0;k<5;++k){
                int next=(k+1)%5;out.tri(head,base+next,base+k);
                out.tri(tail,base+intervals*5+k,base+intervals*5+next);
            }
        }
    }
    if(anchor&&!globe){
        for(size_t i=0;i<out.size();++i){
            V3 q=out.pos(i),g=out.normal(i);
            float h=.005f;
            float slopeX=(sampleLoft(*anchor,q.x+h,q.z)-sampleLoft(*anchor,q.x-h,q.z))/(2*h);
            float slopeZ=(sampleLoft(*anchor,q.x,q.z+h)-sampleLoft(*anchor,q.x,q.z-h))/(2*h);
            g=unit({g.x-slopeX*g.y,g.y,g.z-slopeZ*g.y});
            out.nx[i]=g.x;out.ny[i]=g.y;out.nz[i]=g.z;out.y[i]+=sampleLoft(*anchor,q.x,q.z);
        }
    }else if(!p.field.op.empty()){
        for(size_t i=0;i<out.size();++i){
            V3 q=out.pos(i);float l=-16.f,r=-.08f;
            for(int j=0;j<18;++j){
                float mid=(l+r)*.5f;
                if(p.field.sample({q.x,mid,q.z}).d<0)r=mid;else l=mid;
            }
            auto grad=p.field.sample({q.x,l,q.z}).g;
            V3 g=out.normal(i);
            if(std::abs(grad.y)>.001f)g=unit({g.x+grad.x/grad.y*g.y,g.y,g.z+grad.z/grad.y*g.y});
            out.nx[i]=g.x;out.ny[i]=g.y;out.nz[i]=g.z;out.y[i]+=l;
        }
    }
    if(hasPortrait(p)||optical){
        PortraitProfile profile(optical?*anchor:p);
        for(size_t j=0;j<out.size();++j)out.finish[j]=portraitFinish(profile,out.pos(j),optical);
    }
    return out;
}
}
