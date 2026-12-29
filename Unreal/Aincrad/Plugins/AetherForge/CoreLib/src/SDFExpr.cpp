#include "af/SDFExpr.h"
namespace af {
SDFExpr& SDFExpr::instruction(SdfOp code,V3 a,V3 b,float k,float q){
    op.push_back(code);ax.push_back(a.x);ay.push_back(a.y);az.push_back(a.z);
    bx.push_back(b.x);by.push_back(b.y);bz.push_back(b.z);r.push_back(k);s.push_back(q);return *this;
}
SDFExpr& SDFExpr::sphere(V3 p,float radius){return instruction(SdfOp::Sphere,p,{},radius);}
SDFExpr& SDFExpr::box(V3 p,V3 b,float bevel){return instruction(SdfOp::Box,p,b,bevel);}
SDFExpr& SDFExpr::ellipsoid(V3 p,V3 b){return instruction(SdfOp::Ellipsoid,p,b);}
SDFExpr& SDFExpr::unite(float k){return instruction(SdfOp::Union,{},{},k);}
SDFExpr& SDFExpr::intersect(float k){return instruction(SdfOp::Intersection,{},{},k);}
SDFExpr& SDFExpr::subtract(float k){return instruction(SdfOp::Difference,{},{},k);}
SDFExpr& SDFExpr::twist(float k){return instruction(SdfOp::Twist,{},{},k);}
SDFExpr& SDFExpr::bend(float k){return instruction(SdfOp::Bend,{},{},k);}
SDFExpr& SDFExpr::end(){return instruction(SdfOp::End);}
SDFExpr& SDFExpr::tube(V3 a,V3 b,V3 c,V3 d,float base,float tip,int pieces,bool cat){
    pieces=std::clamp(pieces,1,48);V3 last=cubic(a,b,c,d,0,cat);float prev=base;
    for(int i=1;i<=pieces;++i){
        float t=float(i)/pieces;V3 p=cubic(a,b,c,d,t,cat);float next=lerp(base,tip,t);
        instruction(SdfOp::ConeSegment,last,p,prev,next);
        if(i>1)unite();
        last=p;prev=next;
    }
    return *this;
}
bool SDFExpr::valid()const{
    const auto n=op.size();if(n==0||n>limit||ax.size()!=n||ay.size()!=n||az.size()!=n||bx.size()!=n||
        by.size()!=n||bz.size()!=n||r.size()!=n||s.size()!=n)return false;
    unsigned stack=0,level=0,starts[9]{};
    for(unsigned i=0;i<n;++i){
        if(!finite({ax[i],ay[i],az[i]})||!finite({bx[i],by[i],bz[i]})||!std::isfinite(r[i])||!std::isfinite(s[i]))return false;
        if(std::max({std::abs(ax[i]),std::abs(ay[i]),std::abs(az[i]),std::abs(bx[i]),std::abs(by[i]),std::abs(bz[i]),std::abs(r[i]),std::abs(s[i])})>1.e5f)return false;
        switch(op[i]){
        case SdfOp::Sphere:if(r[i]<=0)return false;++stack;break;
        case SdfOp::Ellipsoid:if(std::min({bx[i],by[i],bz[i]})<=1.e-6f)return false;++stack;break;
        case SdfOp::Box:if(r[i]<0||r[i]>std::min({bx[i],by[i],bz[i]}))return false;++stack;break;
        case SdfOp::ConeSegment:if(std::min(r[i],s[i])<=0)return false;++stack;break;
        case SdfOp::Union:case SdfOp::Intersection:case SdfOp::Difference:
            if(r[i]<0||stack<starts[level]+2)return false;--stack;break;
        case SdfOp::Twist:case SdfOp::Bend:if(level>=8)return false;starts[++level]=stack;break;
        case SdfOp::End:if(!level||stack!=starts[level]+1)return false;--level;break;
        default:return false;
        }
        if(stack>32)return false;
    }
    return stack==1&&level==0;
}
float SDFExpr::lipschitz(float radius)const{
    float scale=1;
    for(size_t i=0;i<op.size();++i)if(op[i]==SdfOp::Twist||op[i]==SdfOp::Bend)
        scale*=1+std::abs(r[i])*radius;
    return scale;
}
namespace {
FieldSample roundedBox(V3 v,V3 b,float k){
    V3 w{std::abs(v.x)-b.x+k,std::abs(v.y)-b.y+k,std::abs(v.z)-b.z+k};
    V3 g{std::max(0.f,w.x),std::max(0.f,w.y),std::max(0.f,w.z)};
    float l=length(g);int m=w.y>w.x?1:0;if(w.z>w[m])m=2;
    if(l>1.e-12f)g=g/l;else {g={};g[m]=1;}
    return {l+std::min(0.f,w[m])-k,{std::copysign(g.x,v.x),std::copysign(g.y,v.y),std::copysign(g.z,v.z)}};
}
FieldSample segment(V3 v,V3 axis,float a,float b){
    const float l=length(axis),dr=b-a;
    if(l<std::abs(dr)+1.e-7f){if(b>a)v=v-axis;return {length(v)-std::max(a,b),unit(v)};}
    V3 t=axis/l;float along=dot(v,t),radial=length(v-t*along);
    float u=sat((along+dr*radial/std::sqrt(std::max(1.e-14f,l*l-dr*dr)))/l);
    V3 n=v-axis*u;
    return {length(n)-lerp(a,b,u),unit(n)};
}
FieldSample smoothMin(FieldSample a,FieldSample b,float k){
    if(k<=0)return a.d<b.d?a:b;
    float h=sat(.5f+.5f*(b.d-a.d)/k);
    return {lerp(b.d,a.d,h)-k*h*(1-h),lerp(b.g,a.g,h)};
}
FieldSample negate(FieldSample a){return {-a.d,-a.g};}
}
// Coordinates are rotated by an angle depending on z (twist) or x (bend).
// Reverse-mode multiplication by each saved Jacobian includes d(angle)/dx.
FieldSample SDFExpr::sample(V3 p)const{
    struct Frame {V3 previous;float c,s,k;bool bend;};
    Frame frames[8];FieldSample stack[32];unsigned n=0,level=0;
    for(size_t i=0;i<op.size();++i){
        const V3 a{ax[i],ay[i],az[i]},b{bx[i],by[i],bz[i]};const float k=r[i];
        switch(op[i]){
        case SdfOp::Sphere:{auto v=p-a;stack[n++]={length(v)-k,unit(v)};break;}
        case SdfOp::Ellipsoid:{
            V3 inv{1/b.x,1/b.y,1/b.z},q=(p-a)*inv;const float m=std::min({b.x,b.y,b.z});
            stack[n++]={(length(q)-1)*m,unit(q)*inv*m};break;}
        case SdfOp::Box:stack[n++]=roundedBox(p-a,b,k);break;
        case SdfOp::ConeSegment:stack[n++]=segment(p-a,b-a,k,s[i]);break;
        case SdfOp::Union:case SdfOp::Intersection:case SdfOp::Difference:{
            FieldSample right=stack[--n],left=stack[n-1];
            if(op[i]==SdfOp::Union)stack[n-1]=smoothMin(left,right,k);
            else stack[n-1]=negate(smoothMin(negate(left),op[i]==SdfOp::Difference?right:negate(right),k));
            break;}
        case SdfOp::Bend:case SdfOp::Twist:{
            bool bend=op[i]==SdfOp::Bend;float angle=k*(bend?p.x:p.z);
            float co=std::cos(angle),si=std::sin(angle);
            frames[level++]={p,co,si,k,bend};
            if(bend)p={p.x*co-p.z*si,p.y,p.x*si+p.z*co};
            else p={p.x*co-p.y*si,p.x*si+p.y*co,p.z};
            break;}
        case SdfOp::End:{
            const auto& w=frames[--level];auto& g=stack[n-1].g;
            if(w.bend)g={w.c*g.x+w.s*g.z+w.k*(p.x*g.z-p.z*g.x),g.y,-w.s*g.x+w.c*g.z};
            else g={w.c*g.x+w.s*g.y,-w.s*g.x+w.c*g.y,g.z+w.k*(p.x*g.y-p.y*g.x)};
            p=w.previous;break;}
        }
    }
    return n==1?stack[0]:FieldSample{1.e10f,{}};
}
}
