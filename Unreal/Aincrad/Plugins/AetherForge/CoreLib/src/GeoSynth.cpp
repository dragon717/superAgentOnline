#include "GeometryPrivate.h"
#include "af/Figure.h"
#include "af/Auricle.h"
namespace af {
namespace {
Part& addPart(GeoRecipe& recipe,Shape shape,uint8_t mat,int sides,int steps){
    auto& p=recipe.parts.emplace_back();p.shape=shape;p.material=mat;
    p.sides=uint16_t(std::clamp(sides,0,65535));p.steps=uint16_t(std::clamp(steps,0,65535));return p;
}
uint64_t fingerprint(const Part& p){
    uint64_t h=hash64((uint64_t(p.shape)<<48)|(uint64_t(p.sides)<<32)|(uint64_t(p.steps)<<8)|p.material);
    for(auto q:{p.a,p.b,p.c,p.d,p.shellCenter,p.shellRadius})h=digestBytes(&q,sizeof(q),h);
    float controls[]{p.radius,p.tip,p.aspect,p.roll,p.extra,p.spread,float(p.children)};
    h=digestBytes(controls,sizeof(controls),h);h=digestVec(p.sections,h);h=digestVec(p.profile,h);
    h=digestVec(p.details,h);h=digestBytes(&p.anchor,sizeof(p.anchor),h);
    const auto& f=p.field;h=digestVec(f.op,h);
    for(auto* col:{&f.ax,&f.ay,&f.az,&f.bx,&f.by,&f.bz,&f.r,&f.s})h=digestVec(*col,h);
    return h;
}
// Zipper two closed loops of unequal sampling density. The head favours
// the ear and the face, while the shoulder yoke is sampled uniformly. Both
// loops start at the front midline and advance by actual azimuth.
void joinCervicalRings(MeshBuffer& m,int sides,uint32_t rim,int count){
    int i=0,j=0;
    auto upper=[&](int k){return uint32_t(k%sides);};
    auto lower=[&](int k){return rim+uint32_t((count+count/2-k)%count);};
    auto phase=[&](int k){return k==sides?2*pi:Auricle::meridian(k,sides)+.5f*pi;};
    while(i<sides||j<count){
        if(j==count||(i<sides&&phase(i+1)<(j+1)*2*pi/count)){
            m.tri(lower(j),upper(i+1),upper(i));++i;
        }else{
            m.tri(lower(j),lower(j+1),upper(i));++j;
        }
    }
}
bool coordOK(V3 p){return finite(p)&&std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})<1.e5f;}
}
GeoRecipe& GeoRecipe::capelet(float scale,float rise,int res){
    auto& c=addPart(*this,Shape::Capelet,8,res,res);c.radius=scale;c.tip=rise;
    c.extra=4.f;return *this;
}
GeoRecipe& GeoRecipe::solid(uint8_t mat,const SDFExpr& sdf,V3 center,float radius,int res,float tol){
    auto& p=addPart(*this,Shape::Solid,mat,res,0);p.field=sdf;p.a=center;p.radius=radius;p.tip=tol;return *this;
}
GeoRecipe& GeoRecipe::loft(uint8_t mat,std::initializer_list<Section> rings,int sides,int intervals){
    auto& p=addPart(*this,Shape::Loft,mat,sides,intervals);p.sections=rings;return *this;
}
GeoRecipe& GeoRecipe::lathe(uint8_t mat,V3 origin,V3 axis,std::initializer_list<Profile> rings,int sides){
    auto& p=addPart(*this,Shape::Lathe,mat,sides,0);p.a=origin;p.b=axis;p.profile=rings;return *this;
}
GeoRecipe& GeoRecipe::oval(uint8_t mat,V3 center,V3 radii,int sides,int steps,float tilt){
    auto& p=addPart(*this,Shape::Oval,mat,sides,steps);p.a=center;p.b=radii;p.roll=tilt;return *this;
}
GeoRecipe& GeoRecipe::sweep(uint8_t mat,V3 a,V3 b,V3 c,V3 d,float radius,float tip,float aspect,
                            int sides,int steps,float twist,bool cat){
    auto& p=addPart(*this,Shape::Sweep,mat,sides,steps);p.a=a;p.b=b;p.c=c;p.d=d;
    p.radius=radius;p.tip=tip;p.aspect=aspect;p.roll=twist;p.extra=cat?1:0;return *this;
}
GeoRecipe& GeoRecipe::spline(uint8_t mat,std::initializer_list<Knot> knots,V3 across,int sides,int steps,float roll){
    auto& p=addPart(*this,Shape::Sweep,mat,sides,steps);
    p.roll=roll;p.b=across;p.radius=1;p.tip=1;
    for(auto k:knots)p.sections.push_back({k.point.z,k.width,k.depth,k.point.y,k.point.x});
    if(p.sections.size()>=2){p.a=knots.begin()->point;p.d=(knots.end()-1)->point;}
    return *this;
}
GeoRecipe& GeoRecipe::cap(uint8_t mat,V3 center,V3 radii,float fringe,float nape,int sides,int steps){
    auto& p=addPart(*this,Shape::Cap,mat,sides,steps);p.a=center;p.b=radii;p.radius=fringe;p.tip=nape;return *this;
}
GeoRecipe& GeoRecipe::ring(uint8_t mat,V3 center,V3 axis,float major,float minor,int sides,int steps){
    auto& p=addPart(*this,Shape::Ring,mat,sides,steps);p.a=center;p.b=axis;p.radius=major;p.tip=minor;return *this;
}
GeoRecipe& GeoRecipe::band(uint8_t mat,V3 center,V3 span,std::initializer_list<Profile> knots,int sides,int segments){
    auto& p=addPart(*this,Shape::Band,mat,sides,segments);p.a=center;p.b=span;p.profile=knots;return *this;
}
GeoRecipe& GeoRecipe::sculpt(std::initializer_list<Relief> details){
    if(!parts.empty()&&(parts.back().shape==Shape::Loft||parts.back().shape==Shape::Oval))parts.back().details=details;
    return *this;
}
GeoRecipe& GeoRecipe::adhere(unsigned id,float taper){
    if(!parts.empty()){
        auto& p=parts.back();
        p.anchor=id<parts.size()?int16_t(id):-2;
        if(p.shape==Shape::Oval)p.radius=taper;
    }
    return *this;
}
GeoRecipe& GeoRecipe::wisps(int count,float spread){
    if(!parts.empty()&&parts.back().shape==Shape::Sweep){
        auto& p=parts.back();p.children=uint8_t(std::clamp(count,0,12));p.spread=spread;
    }
    return *this;
}
GeoRecipe& GeoRecipe::comb(V3 center,V3 radii){
    if(!parts.empty()&&parts.back().shape==Shape::Sweep){parts.back().shellCenter=center;parts.back().shellRadius=radii;}
    return *this;
}
GeoRecipe& GeoRecipe::project(const SDFExpr& field,float taper){
    if(!parts.empty()&&(parts.back().shape==Shape::Oval||parts.back().shape==Shape::Sweep)){
        auto& p=parts.back();p.field=field;if(p.shape==Shape::Oval)p.radius=taper;
    }
    return *this;
}
void GeoRecipe::tessellate(float ratio){
    if(!std::isfinite(ratio)||ratio<=0||ratio>1||ratio==1)return;
    for(auto& p:parts)if(p.shape!=Shape::Solid){
        p.sides=uint16_t(std::max(5,int(p.sides*ratio+.5f)));
        if(p.steps>0)p.steps=uint16_t(std::max(3,int(p.steps*ratio+.5f)));
    }
}
bool GeoRecipe::valid()const{
    if(!allowed(owner)||parts.empty()||parts.size()>1024)return false;
    size_t vertices=0;
    for(const auto& p:parts){
        if(!coordOK(p.a)||!coordOK(p.b)||!coordOK(p.c)||!coordOK(p.d)||!coordOK({p.radius,p.tip,p.aspect})||
            !coordOK({p.roll,p.extra,0})||p.sides<3||p.sides>512||p.steps>512)return false;
        if(p.children>12||!std::isfinite(p.spread)||p.spread<0||p.spread>4||(p.children&&p.shape!=Shape::Sweep))return false;
        vertices+=p.children*6*(p.steps+1);
        if(p.anchor < -1 || (p.anchor>=0 && (size_t(p.anchor)>=size_t(&p-parts.data()) ||
           parts[size_t(p.anchor)].shape!=Shape::Loft||!(p.shape==Shape::Sweep||p.shape==Shape::Oval||p.shape==Shape::Band))))return false;
        if(p.details.size()>128||(!p.details.empty()&&p.shape!=Shape::Loft&&p.shape!=Shape::Oval))return false;
        for(auto d:p.details)if(!coordOK({d.cx,d.cz,d.amount})||!coordOK({d.sigmaX,d.sigmaZ,0})||std::min(d.sigmaX,d.sigmaZ)<=.0001f)return false;
        if(!p.field.op.empty()&&!p.field.valid())return false;
        if(!coordOK(p.shellRadius)||!coordOK(p.shellCenter))return false;
        if(p.shellRadius.x!=0&&std::min({p.shellRadius.x,p.shellRadius.y,p.shellRadius.z})<=.001f)return false;
        unsigned steps=p.steps;
        switch(p.shape){
        case Shape::Figure:
            if(owner!=AssetKind::Character||p.sides!=p.steps||p.steps<8||p.steps>48||
               (p.b.y!=0&&p.b.y!=1)||!Figure::from(p).valid())return false;
            vertices+=250000;break;
        case Shape::Capelet:
            if(owner!=AssetKind::Character||p.extra!=4.f||p.radius<.6f||p.radius>1.4f||(p.a.x!=0&&(p.a.x<.87f||p.a.x>1.16f))||p.tip<.038f||p.tip>.061f||
               (p.a.y!=0&&(p.a.y<.55f||p.a.y>1.35f))||(p.a.z!=0&&(p.a.z<.6f||p.a.z>1.45f))||
               (p.b.x!=0&&(p.b.x<.68f||p.b.x>1.58f))||
               p.steps<8||p.steps>64||p.steps!=p.sides)return false;
            vertices+=140000;break;
        case Shape::Solid:
            if(p.sides<16||p.sides>256||!std::has_single_bit(p.sides)||p.radius<.0001f||p.tip<0||p.tip>.5f||!p.field.valid())return false;
            steps=8*p.sides;break;
        case Shape::Sweep:
            if(p.sections.size()==1||p.sections.size()>128)return false;
            for(auto l:p.sections)if(!coordOK({l.cx,l.cy,l.z})||!coordOK({l.rx,l.ry,0})||l.rx<=0||l.ry<=0)return false;
            if(p.radius<=0||p.tip<=0||p.aspect<=0||p.steps<2||dot(p.d-p.a,p.d-p.a)<1.e-10f)return false;
            break;
        case Shape::Cap:case Shape::Oval:
            if(std::min({p.b.x,p.b.y,p.b.z})<=0||p.steps<3)return false;
            if(p.shape==Shape::Cap){if(p.radius<=0||p.tip<=0||p.radius>=pi||p.tip>=pi)return false;steps=2*p.steps+1;}
            break;
        case Shape::Loft:
            if(!p.profile.empty()){
                if(p.profile.size()!=4&&p.profile.size()!=6&&p.profile.size()!=8)return false;
                if(p.profile.size()>=6&&(p.profile[4].radius<.3f||p.profile[5].radius<=.01f||p.sides<32))return false;
                if(p.profile.size()==8&&(p.profile[6].radius<=.01f||p.profile[7].radius<=p.profile[3].radius))return false;
                for(auto value:p.profile)if(!coordOK({value.radius,value.axial,0}))return false;
                if(p.profile[0].radius<=.01f||p.profile[1].axial<=.01f||p.profile[3].radius<=.01f||p.profile[3].axial<=0)return false;
            }
            if(p.sections.size()<2||p.sections.size()>128||!p.steps)return false;
            for(size_t i=0;i<p.sections.size();++i){
                auto a=p.sections[i];
                if(!coordOK({a.rx,a.ry,a.z})||!coordOK({a.cx,a.cy,0})||a.rx<=0||a.ry<=0||
                    (i&&p.sections[i-1].z>=a.z))return false;
            }
            steps*=unsigned(p.sections.size()-1);break;
        case Shape::Lathe:
            if(p.profile.size()<2||p.profile.size()>128||length(p.b)<1.e-6f)return false;
            for(auto q:p.profile)if(!coordOK({q.radius,q.axial,0})||q.radius<=0)return false;
            steps=unsigned(p.profile.size());break;
        case Shape::Band:
            if(p.b.x<=0||p.b.y<=0||p.b.z<=0||p.profile.size()<2||p.profile.size()>128||p.steps<4)return false;
            for(auto q:p.profile)if(!coordOK({q.radius,q.axial,0})||q.radius<=0)return false;
            break;
        case Shape::Ring:if(p.radius<=p.tip||p.tip<=0||p.steps<3||length(p.b)<1.e-6f)return false;break;
        default:return false;
        }
        vertices+=size_t(steps+2)*p.sides;if(vertices>4000000)return false;
    }
    return true;
}
bool Geometry::build(const GeoRecipe& recipe,Jobs& jobs){
    stats={};dirty.clear();layoutChanged=false;
    if(!recipe.valid())return false;
    const size_t n=recipe.parts.size();bool full=cache.size()!=n;
    const bool join=recipe.joinedNeck();
    // The courier recipe places its fitted yoke immediately before the
    // dressed figure. Couple those two cache entries without invalidating
    // the head, hair or standalone capelets.
    auto fitted=[&](size_t i){
        return i+1<n && recipe.parts[i].shape==Shape::Capelet && recipe.parts[i].a.x>0 &&
               recipe.parts[i+1].shape==Shape::Figure && recipe.parts[i+1].b.y==1.f;
    };
    std::vector<Entry> next(n);std::vector<MeshBuffer> result(n);
    std::vector<size_t> touched; touched.reserve(n);
    for(size_t i=0;i<n;++i){
        next[i].hash=hash64(fingerprint(recipe.parts[i])^uint64_t(recipe.owner));
        if(join&&(i==0||i==n-1))next[i].hash=hash64(next[i].hash^0x4e45434bu);
        if(recipe.parts[i].children)next[i].hash=hash64(next[i].hash^recipe.seed^uint64_t(i));
        if(recipe.parts[i].anchor>=0)next[i].hash=hash64(next[i].hash^next[recipe.parts[i].anchor].hash);
        if(fitted(i))next[i].hash=hash64(next[i].hash^fingerprint(recipe.parts[i+1]));
        if(i&&fitted(i-1))next[i].hash=hash64(next[i-1].hash^0x44524553534ull);
        if(!full&&next[i].hash==cache[i].hash){next[i]=cache[i];continue;}
        touched.push_back(i);
    }
    stats.rebuilt=touched.size();if(touched.empty())return true;
    for(size_t i:touched)if(recipe.parts[i].shape==Shape::Solid){
        result[i]=contour(recipe.parts[i],jobs,stats);
    }
    jobs.run(touched.size(),[&](size_t k){
        size_t i=touched[k];
        if(recipe.parts[i].shape==Shape::Capelet){
            if(!fitted(i))result[i]=tailored(recipe.parts[i]);
            return;
        }
        if(i&&fitted(i-1)){
            Dressing fit;
            result[i]=figureMesh(recipe.parts[i],nullptr,nullptr,&fit);
            result[i-1]=tailored(recipe.parts[i-1],&fit);
            return;
        }
        if(recipe.parts[i].shape==Shape::Figure){
            bool open=join&&i==n-1;
            result[i]=figureMesh(recipe.parts[i],open?&next[i].rim:nullptr,open?&next[i].rings:nullptr);return;
        }
        if(recipe.parts[i].shape!=Shape::Solid)result[i]=surface(recipe.parts[i],recipe.parts[i].anchor>=0?&recipe.parts[recipe.parts[i].anchor]:nullptr,hash64(recipe.seed^uint64_t(i)),join&&i==0);
    });
    bool reflow=full;
    for(size_t i:touched){
        if(!result[i].size()||!result[i].faces()||stats.rejected)return false;
        next[i].size=result[i].size();next[i].count=result[i].indices.size();
        if(full||next[i].size!=cache[i].size||next[i].count!=cache[i].count||
            next[i].rim!=cache[i].rim||next[i].rings!=cache[i].rings)reflow=true;
    }
    size_t points=0,index=0;
    for(auto& e:next){e.first=points;e.index=index;points+=e.size;index+=e.count;}
    if(!reflow){
        for(size_t i:touched){
            const auto& e=next[i];const auto& part=result[i];
            if(!layoutChanged){
                layoutChanged=!std::equal(part.material.begin(),part.material.end(),mesh.material.begin()+e.first)||
                    !std::equal(part.u.begin(),part.u.end(),mesh.u.begin()+e.first)||
                    !std::equal(part.v.begin(),part.v.end(),mesh.v.begin()+e.first);
                for(size_t k=0;!layoutChanged&&k<e.count;++k)layoutChanged=mesh.indices[e.index+k]!=part.indices[k]+e.first;
            }
            if(!dirty.empty()&&dirty.back().vertex+dirty.back().vertices==e.first){
                dirty.back().vertices+=e.size;dirty.back().triangles+=e.count/3;
            }else dirty.push_back({e.first,e.size,e.index/3,e.count/3});
            mesh.replace(e.first,e.index,part);
        }
    }else{
        layoutChanged=true;
        dirty.push_back({0,points,0,index/3});
        MeshBuffer out;out.reserve(points,index/3);
        for(size_t i=0;i<n;++i){
            if(result[i].size()){out.append(result[i]);continue;}
            const auto& e=cache[i];auto to=uint32_t(out.size());
            for(size_t j=e.first;j<e.first+e.size;++j){
                out.vertex(mesh.pos(j),mesh.normal(j),mesh.material[j],mesh.u[j],mesh.v[j],mesh.curvature[j]);
                out.finish.back()=mesh.finish[j];
            }
            for(size_t j=e.index;j<e.index+e.count;++j)out.indices.push_back(uint32_t(mesh.indices[j]-e.first)+to);
        }
        if(join){
            const auto& body=next.back();
            joinCervicalRings(out,recipe.parts.front().sides,uint32_t(body.first)+body.rim,int(body.rings));
            dirty.back().triangles=out.faces();
        }
        mesh=std::move(out);
    }
    mesh.owner=recipe.owner;cache=std::move(next);return true;
}
}
