#include "GeometryPrivate.h"
#include "af/Figure.h"

namespace af {
namespace {
// Positive Y points forward while drafting. Surface geometry uses the same
// landmark solution for sleeves, hands, boots, coat, belt and mail satchel.
enum Fabric : uint8_t {
    Skin=0, Jersey=29, Binding, Linen, Wine, Madder, Calfskin, DarkLeather,
    Brass, Edge, Paper, Slip, Seal, Hose, Thread, Nail, Sole, Insets, CapePanel, Overskirt, SkirtTrim, SkirtHem, CapePiping, CapeTrim
};
float falloff(float x){return std::exp(-x*x);}
float power(float v,float n){return std::copysign(std::pow(std::abs(v),n),v);}
struct Station {float s,w,d,x,y;};
// Directional support of the layer underneath a garment. Sample in
// world mm after stature, soft tissue and bone-width changes. A small
// vertical neighbourhood covers the faces joining consecutive body rings.
struct SectionSupport {
    static constexpr int directions=72,levels=56;
    std::array<std::array<float,directions>,levels> depth{};
    float base=0,step=1;
    template<class Layer,class Project>void measure(const MeshBuffer& mesh,const Figure& figure,Layer layer,float low,float high,Project project){
        base=low;step=(levels-1)/(high-low);
        std::array<V3,directions> axis;
        for(int j=0;j<directions;++j){
            float a=2*pi*j/directions;
            axis[j]={std::cos(a),std::sin(a),0};
        }
        for(size_t i=0;i<mesh.size();++i)if(layer(mesh.material[i])){
            auto p=figure.worldCm(mesh.pos(i))*10;
            auto q=project(V3{p.x,-p.y,p.z});
            int k=int(std::round((q.z-base)*step));
            if(k<0||k>=levels)continue;
            for(int j=0;j<directions;j++)
                depth[k][j]=std::max(depth[k][j],q.x*axis[j].x+q.y*axis[j].y);
        }
        // The preview may have fewer longitudinal rings than sample bins.
        // Fill only bounded gaps between real observations.
        int last=-1;
        for(int i=0;i<levels;i++){
            if(*std::max_element(depth[i].begin(),depth[i].end())==0)continue;
            if(last>=0)for(int k=last+1;k<i;k++)for(int j=0;j<directions;j++)
                depth[k][j]=lerp(depth[last][j],depth[i][j],float(k-last)/(i-last));
            last=i;
        }
    }
    float reach(float a,float z)const{
        float h=(z-base)*step;
        if(h<0||h>levels-1)return 0;
        float az=(a/(2*pi)-std::floor(a/(2*pi)))*directions;
        int i=std::min(int(az),directions-1),j=(i+1)%directions;
        auto band=[&](int k){
            float r=0;
            for(int t=std::max(k-2,0);t<=std::min(k+2,levels-1);t++)
                r=std::max(r,lerp(depth[t][i],depth[t][j],az-i));
            return r;
        };
        int k=int(h);
        return lerp(band(k),band(k+1),h-k);
    }
};
float give(float delta,float radius){
    if(delta>=radius)return delta;
    if(delta<=-radius)return 0;
    return (delta+radius)*(delta+radius)/(4*radius);
}
struct Cut {
    Figure f;
    float quality;
    MeshBuffer out;
    Dressing support;
    uint32_t *neckRim=nullptr,*neckCount=nullptr;
    explicit Cut(const Part& p):f(Figure::from(p)),quality(p.steps/48.f){
        out.owner=AssetKind::Character;out.reserve(f.dressed?140000:89000,f.dressed?280000:178000);
    }
    int res(int n,int floor=5)const{return std::max(floor,int(n*quality+.5f));}
    template<class F>void solid(uint8_t id,int rows,int sides,F sample,bool loop=false){
        rows=res(rows,4);sides=4*((res(sides,8)+2)/4);
        const int start=int(out.size()),index=int(out.indices.size());
        const int count=rows+(loop?0:1);
        V3 caps[2]{};
        for(int i=0;i<count;++i){
            float t=float(i)/rows;
            for(int j=0;j<sides;++j){
                float u=float(j)/sides;
                V3 point=f.localCm(sample(t,2*pi*u));
                out.vertex(point,{0,0,1},id,u,t);
                if(i==0)caps[0]+=point/float(sides);
                if(i==rows)caps[1]+=point/float(sides);
            }
        }
        for(int i=0;i<rows;++i)for(int j=0;j<sides;++j){
            int k=(j+1)%sides,a=start+i*sides,b=start+((i+1)%count)*sides;
            out.tri(a+j,a+k,b+k);out.tri(a+j,b+k,b+j);
        }
        if(!loop){
            int bottom=out.vertex(caps[0],{0,0,1},id,.5f,0),top=out.vertex(caps[1],{0,0,1},id,.5f,1);
            int last=start+rows*sides;
            for(int j=0;j<sides;++j){
                int k=(j+1)%sides;
                out.tri(bottom,start+k,start+j);out.tri(top,last+j,last+k);
            }
        }
        orient(start,index);
    }
    // A garment has two sides and a narrow return along its hem. Connecting
    // a non-planar hem to one centre vertex produces a fan of false creases.
    template<class F>void textile(uint8_t mat,int cols,int rows,F surf,bool wrap=false,int minRows=8){
        cols=res(cols,10);rows=res(rows,minRows);
        int start=int(out.size()),index=int(out.indices.size()),stride=cols+(wrap?0:1);
        int plane=(rows+1)*stride;
        for(int wall=0;wall<2;++wall)for(int j=0;j<=rows;++j)for(int i=0;i<stride;++i){
            float a=float(i)/cols,t=float(j)/rows;
            V3 q=surf(a,t,wall?-.91f:.91f);out.vertex(f.localCm(q),{0,0,1},mat,a,t);
        }
        auto quad=[&](int a,int b,int c,int d){out.tri(a,b,c);out.tri(a,c,d);};
        for(int j=0;j<rows;++j)for(int i=0;i<cols;++i){
            int a=start+j*stride+i,b=start+j*stride+(i+1)%stride,c=b+stride,d=a+stride;
            quad(a,b,c,d);quad(a+plane,d+plane,c+plane,b+plane);
            if(j==0)quad(a,a+plane,b+plane,b);
            if(j+1==rows)quad(d,c,c+plane,d+plane);
            if(!wrap&&i==0)quad(a,d,d+plane,a+plane);
            if(!wrap&&i+1==cols)quad(b,b+plane,c+plane,c);
        }
        orient(start,index);
    }
    void orient(int start,int index){
        // Mirrored limbs have opposite parameter orientation. Resolve once
        // per closed component, then differentiate the actual laid-out mesh.
        const V3 o=out.pos(start);double volume=0;
        for(size_t i=index;i<out.indices.size();i+=3){
            V3 a=out.pos(out.indices[i])-o,b=out.pos(out.indices[i+1])-o,c=out.pos(out.indices[i+2])-o;
            volume+=dot(a,cross(b,c));
        }
        for(size_t i=start;i<out.size();++i)out.nz[i]=0;
        for(size_t i=index;i<out.indices.size();i+=3){
            auto* ids=&out.indices[i];
            if(volume<0)std::swap(ids[1],ids[2]);
            V3 a=out.pos(ids[0]);
            V3 n=cross(out.pos(ids[1])-a,out.pos(ids[2])-a);
            for(int k=0;k<3;++k){
                int j=ids[k];out.nx[j]+=n.x;out.ny[j]+=n.y;out.nz[j]+=n.z;
            }
        }
        for(size_t i=start;i<out.size();++i){
            V3 n=unit(out.normal(i));out.nx[i]=n.x;out.ny[i]=n.y;out.nz[i]=n.z;
        }
    }
    template<class F>void tube(uint8_t mat,int steps,int sides,F curve,float r,float depth=1,bool loop=false,V3 across={0,0,1}){
        V3 p{},a{},b{};float last=-1;
        solid(mat,steps,sides,[&](float t,float angle){
            if(t!=last){
                float t0=loop?t-.0005f:sat(t-.0005f),t1=loop?t+.0005f:sat(t+.0005f);
                auto dir=unit(curve(t1)-curve(t0));
                a=unit(across-dir*dot(dir,across),{1,0,0});b=cross(dir,a);
                p=curve(t);last=t;
            }
            return p+a*(r*std::cos(angle))+b*(r*depth*std::sin(angle));
        },loop);
    }
    static Station at(std::initializer_list<Station> keys,float u){
        const int segments=int(keys.size())-1;
        const float v=sat(u)*segments;
        const int k=std::min(segments-1,int(v));float t=v-k;
        auto knot=[&](int i){return keys.begin()[std::clamp(i,0,segments)];};
        const auto x=knot(k),y=knot(k+1);
        auto eval=[&](float Station::*q){
            const float from=x.*q,to=y.*q;
            float prev=knot(k-1).*q,next=knot(k+2).*q;
            float d=to-from,l=from-prev,r=next-to;
            float m0=d*l>0?2*d*l/(l+d):0,m1=d*r>0?2*d*r/(r+d):0;
            return from+t*(m0+t*(3*d-2*m0-m1+t*(m0+m1-2*d)));
        };
        return {lerp(x.s,y.s,t),eval(&Station::w),eval(&Station::d),eval(&Station::x),eval(&Station::y)};
    }
    template<class F>void loft(uint8_t mat,int steps,int n,std::initializer_list<Station> keys,F contour){
        solid(mat,steps,n,[&](float u,float a){return contour(at(keys,u),a);});
    }
    void bead(uint8_t mat,V3 p,V3 radii,int n=16){
        solid(mat,n,n+4,[&](float t,float a){
            float b=(t-.5f)*3.093f,co=std::cos(b);
            return p+V3{co*std::cos(a),co*std::sin(a),std::sin(b)}*radii;
        });
    }
    void arm(float sign){
        float z=f.shoulder();
        SectionSupport sleeve;
        sleeve.measure(out,f,[](uint8_t m){return m==Linen;},f.reach(260),f.reach(655),
                       [&](V3 p){return V3{p.y+17,p.z-z+2,p.x*sign};});
        auto band=[&](uint8_t mat,float at,float w,float d,float h,float cy=-17.f){
            textile(mat,36,3,[&](float u,float v,float wall){
                float a=2*pi*u,round=wall*.67f+.35f*std::sin(pi*v);
                const float x=f.reach(at+(2*v-1)*w);
                if(at==389){
                    const float rad=sleeve.reach(a,x)+2.35f+round;
                    return V3{sign*x,cy+rad*std::cos(a),z-2+rad*std::sin(a)};
                }
                return V3{sign*x,cy+(d+round)*std::cos(a),z-2+(h+round)*std::sin(a)};
            },true,1);
        };
        band(DarkLeather,578,44,37,34,-21);
        band(Calfskin,576,36,39,36,-21);
        for(float k:{543.f,609.f})band(Brass,k,2.2f,40.8f,37.8f,-21);
        band(Wine,632,10,32,28);
        band(Thread,638,1.6f,33.8f,29.8f);
        band(Wine,389,8,53,53);
        for(int j=0;j<3;++j)bead(Brass,{sign*f.reach(559+17*j),18.1f,z-1},{2.8f,1.5f,2.8f},10);
    }
    void hand(float sign){
        float w=f.wrist(),z=f.shoulder();
        auto handPoint=[&](Station q,float a){
            return V3{sign*(w+q.s),q.x+q.w*std::cos(a),z+q.y+q.d*std::sin(a)};
        };
        if(f.dressed)loft(Skin,35,38,{
            {-26,19,15,-16,-3},{0,22,15.5f,-16,-3},{19,27,14.2f,-15,-4},
            {33,32,14.3f,-15,-5},{48,35.8f,13.1f,-16,-5.2f},{64,37,11.8f,-16,-5},
            {76,35,9.5f,-16,-5},{83,31,7.5f,-15,-5},{87,24,4,-15,-5}
        },handPoint);
        const float lengths[]={152.f,Figure::hand,156.9f,137.6f};
        for(int j=0;j<4;++j){
            const float end=lengths[j],base=8.7f-16.6f*j,tip=base+(1.f-j)*9.16f;
            const float r=8.46f-(j==3?1.57f:j==2?.72f:0.f);
            auto y=[&](float t){return lerp(base,tip,t);};
            loft(Skin,31,18,{
                {69,r,r*.93f,y(0),-5},{81,r*.97f,r,y(.12f),-4.4f},{.5f*(end+69),r*.81f,r*.87f,y(.49f),-4},
                {end-32,r*.86f,r*.88f,y(.61f),-3.5f},{end-19,r*.745f,r*.72f,y(.79f),-3.4f},
                {end-7,r*.696f,r*.681f,y(.95f),-3.26f},{end-2,r*.513f,r*.47f,tip,-3.44f},
                {end,.54f,.51f,tip,-3.47f}
            },handPoint);
            bead(Nail,{sign*(w+end-9),y(.943f),z-3.2f+r*.663f},{6.24f,r*.518f,.85f},12);
        }
        loft(Skin,31,24,{{12,9,8,2,-6},{24,12.5f,12,9,-8.5f},{39,13,12,17,-11.5f},
            {56,10.75f,10.5f,30,-14.8f},{74,8.3f,8.56f,39,-16.4f},
            {87,8.25f,7.6f,44,-16.8f},{94,4.3f,4.1f,46,-16.7f},{95.9f,.5f,.48f,46,-16.8f}},handPoint);
        bead(Nail,{sign*(w+84.5f),46,z-10.f},{6.8f,4.3f,1.3f},12);
    }
    using Loop=std::vector<uint32_t>;
    void join(const Loop& a,const Loop& b){
        for(size_t j=0;j<a.size();++j){
            auto k=(j+1)%a.size();
            out.tri(a[j],a[k],b[k]);out.tri(a[j],b[k],b[j]);
        }
    }
    void close(const Loop& a,uint8_t mat){
        V3 centre{};
        for(auto id:a)centre+=out.pos(id)/float(a.size());
        auto end=out.vertex(centre,{0,0,1},mat,.5f,1);
        for(size_t j=0;j<a.size();++j)out.tri(end,a[j],a[(j+1)%a.size()]);
    }
    // Connect the pelvis directly to the trunk. Two holes in the thoracic
    // grid are continued out through the deltoid and the palms. No jersey,
    // waistband, collar, wrist binding, trousers or boot geometry is emitted.
    // The waist crosses an otherwise independent pelvis and rib-cage grid.
    // Use one differentiable waist profile on both sides of that edge.
    Station waistSection(Station q)const{
        float h=q.s,w=1-smooth((h-1057.f)/94.f);
        q.w=lerp(q.w,108.5f+52.f*falloff((h-817.f)/160.f)+3.1f*falloff((h-932)/42),w);
        q.d=lerp(q.d,84.f+26.f*falloff((h-833)/137),w);
        q.y=lerp(q.y,15.5f+16.f*falloff((h-993)/119),w);
        return q;
    }
    float abdomen(float x,float z,float front)const{
        return smooth(front*2)*(5.4f*falloff(x/58.f)*falloff((z-944)/66)-
               2.2f*falloff(x/9)*falloff((z-1036)/64)-2.5f*falloff(x/5)*falloff((z-993)/5));
    }
    void upperBody(const Loop& pelvis){
        const int n=int(pelvis.size()),half=std::max(4,n/9),span=2*half;
        const int low=res(43,18),high=low+span,top=high+res(16,9);
        const int holes[]={n/4,3*n/4};
        const bool attached=neckRim||f.dressed;
        const uint8_t material=f.dressed?Linen:Skin;
        int skinStart=int(out.size());
        std::vector<Loop> rows(top+1,Loop(n));
        rows[0]=pelvis;
        auto hole=[&](int r,int j,bool cell){
            if(r<low+!cell||r>=high)return false;
            for(int center:holes)if(j>=center-half+!cell&&j<center+half)return true;
            return false;
        };
        for(int i=1;i<=top;++i){
            Station q;
            if(i<=low)q=at({{992,128,87,0,34},{1028,115,88,0,33},{1062,110,87,0,29},
                {1107,112,84,0,24},{1149,118,83,0,19},{1178,126,85,0,16},
                {1206,135,86,0,13},{1240,141,84,0,8}},float(i)/low);
            else if(i<=high)q=at({{1240,141,84,0,8},{1266,148,78,0,-1},
                {1302,151,69,0,-9},{1324,146,63,0,-11},{1344,128,55,0,-10}},float(i-low)/span);
            else if(attached)q=at({{1344,128,55,0,-10},{1348,100,51,0,-10},{1351,77,47,0,-11},
                       {1353,64,45,0,-11.5f},{1355,58,44,0,-12}},float(i-high)/(top-high));
            else q=at({{1344,128,55,0,-10},{1351,95,51,0,-10},{1358,70,47,0,-11},
                       {1365,56,44,0,-11},{1375,51,42,0,-10},{1383,47,39,0,-9}},float(i-high)/(top-high));
            q=waistSection(q);
            for(int j=0;j<n;++j){
                if(hole(i,j,false))continue;
                float a=2*pi*j/n,c=std::sin(a),s=-std::cos(a);
                float extra=f.softAllowance(q.s),x=(q.w+extra)*c;
                float d=q.y+(q.d+extra)*s+f.ribEase(x,q.s,s)+abdomen(x,q.s,s);
                // Serratus anterior and pectoral fold merge into the axillary rim.
                d+=smooth(2*s)*falloff((std::abs(x)-95)/36)*falloff((q.s-1246)/32)*5.8f;
                d-=smooth(2*s)*falloff(x/14)*falloff((q.s-1266)/47)*2.7f;
                float clavicle=falloff((q.s-1335+std::abs(x)*.087f)/7.7f)*smooth(s*2.1f);
                d+=3.65f*clavicle-4.7f*falloff(x/11)*falloff((q.s-1341)/12);
                d-=smooth(-s*2.2f)*(6*falloff((q.s-1262)/62)*falloff((std::abs(x)-69)/44)
                                    -2.7f*falloff(x/15)*falloff((q.s-1178)/146));
                float scale=lerp(f.frame,1.f,smooth((q.s-1303)/(attached?50.f:63.f)));
                float trapezius=smooth((q.s-1268.f)/66.f)*smooth((1355.f-q.s)/9.f);
                float slope=trapezius*(4.f-12.8f*smooth((std::abs(x)-57)/61));
                V3 v=f.localCm({x*scale,d*scale,f.z(q.s)+slope});
                rows[i][j]=out.vertex(v,{0,0,1},material,float(j)/n,float(i)/top);
            }
            for(int j=0;j<n;++j){
                if(hole(i-1,j,true))continue;
                int k=(j+1)%n;
                auto& r=rows[i-1];auto& u=rows[i];
                out.tri(r[j],r[k],u[k]);out.tri(r[j],u[k],u[j]);
            }
        }
        if(neckRim){*neckRim=rows.back().front();*neckCount=uint32_t(n);}
        else close(rows.back(),material);
        for(int h:holes){
            const float sign=h==holes[0]?1.f:-1.f;
            Loop rim;
            for(int j=h-half;j<h+half;++j)rim.push_back(rows[low][j]);
            for(int j=low;j<high;++j)rim.push_back(rows[j][h+half]);
            for(int j=h+half;j>h-half;--j)rim.push_back(rows[high][j]);
            for(int j=high;j>low;--j)rim.push_back(rows[j][h-half]);
            Loop prior=rim,ring(rim.size());
            const int shoulderRings=res(18,9),armRings=res(87,43);
            for(int i=1;i<=shoulderRings+armRings;++i){
                const float t=sat(float(i)/shoulderRings);
                Station q=at({{183,38,39,-17,-4},{221,32,33,-19,-6},{269,33,34,-18,-6},
                    {307,35,34,-17,-6},{353,29,29,-15,-5},{390,25,26,-16,-4},
                    {416,30,31,-18,-4},{445,32,34,-21,-4},{487,29,30,-21,-4},
                    {528,26,27,-22,-4},{570,24,24,-22,-3},{606,22,20,-19,-2},
                    {632,21,18,-17,-1},{646.25f,22,15.5f,-16,-3},{665.25f,27,14,-15,-4},
                    {679.25f,32,14,-15,-5},{694.25f,35.8f,13,-16,-5.2f},{710.25f,37,11.8f,-16,-5},
                    {722.25f,35,9.5f,-16,-5},{729.25f,31,7.5f,-15,-5},{733.25f,24,4,-15,-5}},
                    float(i-shoulderRings)/armRings);
                // Stop cloth at the wrist. Keep the entire armhole and
                // deltoid sampling, including the axillary transition.
                if(f.dressed&&q.s>646.25f)break;
                if(f.dressed&&quality<.75f&&q.s>230&&q.s<600&&i%2)continue;
                for(int j=0;j<int(rim.size());++j){
                    float a=2*pi*float(j-half)/rim.size()-pi*.5f;
                    float c=std::cos(a)*sign,s=std::sin(a);
                    float width=lerp(f.frame,1.f,smooth((q.s-390)/242));
                    float soft=(f.subcutis-1)*4.2f*falloff((q.s-249)/161);
                    float y=q.x+(q.w*width+soft)*c-4.2f*falloff((q.s-392)/16)*falloff((c+1)*2.5f);
                    float cap=falloff((q.s-168)/51);
                    float triceps=falloff((q.s-262)/51);
                    float z=f.shoulder()+q.y+(q.d*width+soft)*s+cap*(3.38f+6.5f*s)-1.93f*triceps*smooth(-s);
                    y+=c*(cap*3.8f+2.4f*triceps);
                    V3 p=f.localCm({sign*f.reach(q.s),y,z});
                    if(t<1){
                        auto anchor=out.pos(rim[j]);
                        p=lerp(anchor,p,t);
                        const float roll=std::sin(pi*t);
                        p.y-=c*roll*.306f;p.z+=roll*(.18f+.55f*s);
                    }
                    ring[j]=out.vertex(p,{0,0,1},material,float(j)/rim.size(),float(i)/(shoulderRings+armRings));
                }
                join(prior,ring);prior.swap(ring);
            }
            close(prior,material);
        }
        // Fair the deltoid over the sewn edges, retaining the elbow landmarks.
        const int end=int(out.size());
        std::vector<V3> sum(end-skinStart);
        std::vector<int> cnt(end-skinStart);
        std::vector<std::pair<uint32_t,uint32_t>> links;
        for(size_t k=0;k<out.indices.size();k+=3)for(int i=0;i<3;++i){
            int a=out.indices[k+i],b=out.indices[k+(i+1)%3];
            if(a<skinStart||b<skinStart)continue;
            auto p=out.pos(a);
            if(std::abs(p.x)<5||std::abs(p.x)>22||p.z<0||p.z>14.2f)continue;
            links.push_back({a,b});cnt[a-skinStart]++;
        }
        for(int step=0;step<(quality>.8f?13:4);++step){
            std::fill(sum.begin(),sum.end(),V3{});
            for(auto [a,b]:links)sum[a-skinStart]+=out.pos(b);
            for(int i=skinStart;i<end;++i)if(int k=cnt[i-skinStart]){
                auto v=out.pos(i);float x=std::abs(v.x);
                float mix=.61f*smooth((x-5)/4)*smooth((22-x)/5)*smooth((v.z-.2f)/3.4f)*smooth((14.1f-v.z)/2);
                v=lerp(v,sum[i-skinStart]/float(k),mix);
                out.x[i]=v.x;out.y[i]=v.y;out.z[i]=v.z;
            }
        }
    }
    // The shirt is draped over the same fair surface that defines the
    // undressed torso. Both sleeves grow from the armholes, eliminating
    // the second, unrelated armpit contour of a capped sleeve tube.
    void blouse(size_t start){
        for(size_t i=start;i<out.size();++i){
            V3 q=out.pos(i),n=out.normal(i);
            const float x=std::abs(q.x)*10.f;
            const float u=sat((x-f.reach(117.57f))/(f.wrist()-f.reach(117.57f)));
            const float along=117.57f+u*(646.25f-117.57f);
            const float arm=smooth((along-167)/82.f);
            const float phase=std::atan2(n.z,n.y);
            const float fold=std::sin(along*.138f+3*n.y)+.44f*std::sin(along*.223f+4*n.z);
            const float creases=fold*2.67f*(falloff((along-386)/61)+falloff((along-513)/62));
            const float ripple=1.73f*std::sin(along*.079f+phase*3)*falloff((along-282)/117);
            float loose=6.8f+9.2f*falloff((along-367)/122)+5.7f*falloff((along-483)/74)+creases+ripple;
            loose=lerp(loose,3.2f,smooth((along-493)/39));
            const float z=f.worldCm(q).z*10;
            float ease=3.6f+1.18f*std::sin(3.7f*n.y+n.x+z*.14f)*falloff((z-f.z(1088))/81);
            ease=lerp(ease,loose,arm);
            V3 target=q+n*(ease*.1f);
            const int bin=int(std::round(target.x))+30;
            if(bin>0&&bin<60)for(int j=bin-1;j<=bin+1;j++)
                support.crown[j]=std::max(support.crown[j],target.z*10.f);
            out.x[i]=target.x;out.y[i]=target.y;out.z[i]=target.z;
            out.nx[i]=out.ny[i]=0;
        }
    }
    void lowerBody(){
        // A bifurcating pelvis (also used by the breeches). Each leg ends in a D loop. Its
        // medial saddle uses the SAME vertices as the opposite leg. The two
        // outer arcs then become one ring around the pelvis and waist.
        const int start=int(out.size()),index=int(out.indices.size());
        const uint8_t mat=f.dressed?Hose:Skin;
        const int sides=8*std::max(4,res(9)),arc=3*sides/4,rows=res(108,34);
        using Ring=std::vector<uint32_t>;
        Ring seam(sides),waist(2*arc);
        auto bridge=[&](const Ring& a,const Ring& b,bool flip){
            for(size_t j=0;j<a.size();++j){
                auto k=(j+1)%a.size();
                auto l=flip?k:j,r=flip?j:k;
                out.tri(a[l],a[r],b[r]);out.tri(a[l],b[r],b[l]);
            }
        };
        for(int side=0;side<2;++side){
            float sign=side?-1.f:1.f;
            Ring prev(sides),ring(sides);
            // Continue the shin rings down the instep. The same ring at
            // 89 mm carries both surfaces, so there are no end caps at the ankle.
            const int soleRows=f.dressed?0:res(46,19);
            for(int i=-soleRows;i<=rows;++i){
                float v=float(i)/rows;
                Station q=i<0?at({
                    {0,23,89,88,55},{3,30,95,88,55},{9,34,99,88,54},
                    {15,35,100,88,55},{23,35,96,88,51},{31,33,86,88,43},
                    {39,32,72,88,29},{49,31,61,88,20},{61,30,51,88,11},
                    {75,29,46,88,5},{89,28,43,88,3}
                },1+float(i)/soleRows):at({
                    {89,28,43,88,3},{111,28,40,88,0},{154,31,38,89,-4},
                    {203,36,41,89,-7},{262,45,47,89,-9},{310,48,50,88,-7},
                    {352,47,50,89,-4},{397,44,48,87,3},{432,47,50,87,12},
                    {452,49,52,87,14},{483,51,54,86,18},{529,52,56,85,22},
                    {577,59,63,86,26},{641,67,72,88,30},{704,74,76,89,31},
                    {747,77,88,88,23},{776,78,99,85,18},{805,79,107,82,16},{834,79,109.96f,81,18.18f}
                },v);
                V3 cap{};
                for(int j=0;j<sides;++j){
                    bool medial=j==0||j>=arc;
                    if(i==rows&&side&&medial){ring[j]=seam[j];continue;}
                    float a=2*pi*(j-.5f*arc)/sides,c=std::cos(a),s=std::sin(a);
                    float patella=falloff((q.s-454)/27)*falloff((s-1)/.332f);
                    float back=falloff((q.s-438)/21)*falloff((s+1)/.46f);
                    float shin=falloff((q.s-305)/127)*falloff((s-1)/.155f);
                    float quad=falloff((q.s-703)/88)*falloff((s-1)/.4f);
                    float x=q.x+q.w*c;
                    // The medial calf starts lower. Tibial crest remains
                    // anterior and the Achilles insertion is narrow.
                    float inside=falloff((q.s-268)/50),outside=falloff((q.s-335)/59);
                    x+=c*((c<0?inside:outside)*4.1f-2.9f*falloff((q.s-164)/39));
                    x+=c*(3.5f*falloff((q.s-641)/93)-2.1f*falloff((q.s-470)/42));
                    x+=1.9f*falloff((q.s-415)/48)+2.6f*falloff((q.s-345)/91)*smooth(c);
                    float d=q.y+q.d*s+5.2f*patella+3.4f*back+3.1f*shin+4.6f*quad;
                    float blend=smooth((q.s-659)/175);
                    float soft=f.softAllowance(q.s);
                    float u=j<=arc?float(j)/arc:float(j-arc)/(sides-arc);
                    float sx=medial?0.f:(q.w+q.x)*std::sin(pi*u);
                    float sd=j<=arc?-std::cos(pi*u):std::cos(pi*u);
                    float gusset=j>arc?std::sin(pi*u):0;
                    float hipDepth=q.d*sd+q.y-8.9f*falloff((sx-71)/55)*smooth(-sd*2.38f);
                    hipDepth+=abdomen(sx,q.s,sd);
                    x=lerp(x+soft*c,sx*(1+soft/(q.w+q.x)),blend);d=lerp(d+soft*s,hipDepth+soft*sd,blend);
                    // The cleft narrows to the shared saddle only on its
                    // last ring. Soft-tissue growth must not turn the inner
                    // thigh through the sagittal plane before that join.
                    if(q.s>500&&q.s<834){
                        float gap=7.f*(1.f-std::exp((q.s-834.f)/16.f));
                        x+=give(gap-x,.52f*gap);
                    }
                    float z=q.s-54*blend*gusset*gusset;
                    float k=lerp(1.f,f.frame,smooth((q.s-99)/260.f));
                    if(q.s<154){
                        float fan=1+.47f*smooth((d-52)/79)*smooth((43-q.s)/29)-.16f*smooth(-d/35)*smooth((89-q.s)/46);
                        float bone=3.56f*falloff((q.s-69+7.2f*c)/11)*falloff((s+.18f)/.47f);
                        x+=.106f*d*smooth((109-q.s)/48)+(q.w*(fan-1)+bone)*c;
                        z+=8.2f*falloff((d-63)/32)*smooth((-c+.35f)*1.37f)*smooth((42-q.s)/33);
                        d-=2.6f*falloff((q.s-98)/32)*falloff((s+1)/.123f);
                    }
                    V3 vtx=f.localCm({sign*(x*k+88*(f.frame-k)),d*k,f.z(z)});
                    ring[j]=out.vertex(vtx,{0,0,1},mat,float(j)/sides,.77f*(i+soleRows)/(rows+soleRows));
                    if(i==rows&&medial)seam[j]=ring[j];
                    if(i==-soleRows)cap+=vtx/float(sides);
                }
                if(i>-soleRows)bridge(prev,ring,side!=0);
                else{
                    auto vtx=out.vertex(cap,{0,0,1},mat,.5f,0);
                    for(int j=0;j<sides;++j){
                        int k=(j+1)%sides;out.tri(vtx,side?ring[j]:ring[k],side?ring[k]:ring[j]);
                    }
                }
                prev.swap(ring);
            }
            for(int j=0;j<=arc;++j)waist[side?(2*arc-j)%(2*arc):j]=prev[j];
        }
        int upper=res(27,12);
        Ring ring(2*arc);
        for(int i=1;i<=upper;++i){
            float t=float(i)/upper;
            auto q=at({{834,159,108,0,16},{874,153,108,0,20},{924,146,103,0,29},
                {960,141,96,0,33},{992,128,87,0,34}},t);
            q=waistSection(q);
            for(int j=0;j<2*arc;++j){
                float a=pi*j/arc,extra=f.softAllowance(q.s),x=(q.w+extra)*std::sin(a),s=-std::cos(a);
                float d=q.y+(q.d+extra)*s-8.9f*falloff((std::abs(x)-71)/55)*smooth(-s*2.38f)*(1-smooth(t));
                d+=abdomen(x,q.s,s);
                V3 v=f.localCm({x*f.frame,d*f.frame,f.z(q.s)});
                ring[j]=out.vertex(v,{0,0,1},mat,float(j)/(2*arc),.77f+.23f*t);
            }
            bridge(waist,ring,false);
            waist.swap(ring);
        }
        {
            // The angular coordinate changes from a leg loop to a hemipelvis
            // at the saddle. Fair the whole transition in 3D before normals,
            // with fixed boundaries at the thigh and at the waist.
            const int end=int(out.size());
            std::vector<int> degree(end);
            std::vector<V3> sum(end);
            std::vector<float> amount(end);
            std::vector<std::pair<int,int>> links;
            for(int id=start;id<end;++id){
                float z=f.worldCm(out.pos(id)).z*10.f;
                amount[id]=smooth((z-f.z(648))/(f.z(759)-f.z(648)))*
                           smooth((f.z(991)-z)/(f.z(991)-f.z(900)));
            }
            for(size_t j=index;j<out.indices.size();j+=3)for(int k=0;k<3;++k){
                int a=out.indices[j+k],b=out.indices[j+(k+1)%3];
                if(amount[a]<=0)continue;
                links.emplace_back(a,b);++degree[a];
            }
            for(int pass=0;pass<(quality>.75f?15:4);++pass){
                std::fill(sum.begin(),sum.end(),V3{});
                for(auto [a,b]:links)sum[a]+=out.pos(b);
                for(int id=start;id<end;++id)if(degree[id]){
                    V3 p=lerp(out.pos(id),sum[id]/float(degree[id]),.48f*amount[id]);
                    out.x[id]=p.x;out.y[id]=p.y;out.z[id]=p.z;
                }
            }
        }
        // Keep a single common waist ring under the belt. Two overlapping
        // disks at this junction would slice through the wearer.
        const auto upperStart=out.size();
        upperBody(waist);
        orient(start,index);
        if(f.dressed){
            // Construct the hosiery from the finished leg, including the
            // smoothed crotch and the soft-tissue contours. The knee crease
            // only consumes ease; it cannot indent the underlying skin.
            for(size_t id=start;id<upperStart;++id){
                V3 q=out.pos(id),n=out.normal(id);
                const float height=f.worldCm(q).z*10;
                const float knee=(height-f.z(431))/(f.z(460)-f.z(431));
                const float fold=1.19f*std::sin(knee*4.32f+2.7f*n.x)*falloff(knee)*smooth((n.y+.24f)/1.1f);
                const float ease=1.55f+.62f*falloff(knee)+fold;
                // On the medial walls neither leg can spend the space
                // already needed by the other half of the gusset.
                V3 move=n*(.1f*ease);
                if(q.x*move.x<0&&std::abs(move.x)>.5f*std::abs(q.x))move.x=-.5f*q.x;
                V3 cover=q+move;
                out.x[id]=cover.x;out.y[id]=cover.y;out.z[id]=cover.z;
                out.nx[id]=out.ny[id]=0;
            }
            blouse(upperStart);
            orient(start,index);
        }
    }
    void feet(float sign){
        const float x=sign*88*f.frame;
        auto section=[&](Station q,float a){
            float d=q.s,c=std::cos(a),s=std::sin(a);
            float spread=sign*(.087f*d+q.x);
            return V3{x+spread+q.w*c,d,q.y+q.d*s};
        };
        if(!f.dressed){
            // The metatarsal pad is part of lowerBody().
            for(int i=0;i<5;++i){
                float toe=193.f-i*6.73f,base=141.4f-i*2.39f,r=10.4f-i*.95f;
                float at=-25.3f+i*17.4f;
                loft(Skin,17,16,{{base,6,7,at,10},{base+8,r,r,at,10.9f},
                    {toe-8,r*.909f,r*.95f,at+1.6f,11.2f},{toe-3,r*.65f,r*.692f,at+1.8f,11.39f},
                    {toe,.57f,.58f,at+1.8f,11.5f}},section);
            }
            return;
        }
        // Sole, welt, vamp, arch and shaft. Sole is tangent to Z=0.
        auto sole=[&](uint8_t m,float z,float h,float width){
            loft(m,40,32,{{-59,4,2,0,z},{-52,25,h*.88f,0,z},{-31,35,h,0,z},
               {30,36,h,0,z},{88,39,h,1,z+3.6f},{133,48,h,2,z+2.2f},
               {171,46,h,0,z+2.3f},{201,30,h,0,z+6},{210,5,2,0,z+9}},
                [&](Station q,float a){
                    float d=std::sin(a),c=std::cos(a);
                    return V3{x+sign*.08f*q.s+width*q.w*power(c,.46f),q.s,q.y+q.d*power(d,.36f)};
                });
        };
        sole(Sole,6.3f,6.3f,1);sole(Edge,13.2f,2.7f,1.018f);
        loft(DarkLeather,46,44,{{-55,4,9,0,33},{-47,28,28,0,37},{-24,35,42,0,51},
            {14,36,44,0,54},{61,38,33,0,46},{98,42,27,2,39},{148,46,22,1,35},
            {178,41,20,1,35},{204,24,12,0,31},{208,5,4,0,30}},section);
        SectionSupport shin;
        shin.measure(out,f,[](uint8_t m){return m==Hose;},f.z(60),f.z(290),[&](V3 p){
            return V3{p.x-x,p.y+5,p.x*sign>0?p.z:-100.f};
        });
        auto shaft=[&](float h,float a,float offset){
            float co=std::cos(a),si=std::sin(a);
            float fold=falloff((h-117)/37)*2.44f*std::sin(h*.19f+2.9f*co);
            const float ankle=smooth((h-30)/43),widen=smooth((h-138)/112);
            float w=30+5*ankle+14*widen+fold,d=39+13*ankle+2*widen+fold;
            float z=f.z(h);
            float ease=give(shin.reach(a,z)+4.5f-(w*co*co+d*si*si),4.f);
            return V3{x+(w+ease+offset)*co,-5+(d+ease+offset)*si,z};
        };
        textile(Calfskin,40,32,[&](float u,float t,float wall){return shaft(30+220*t,u*2*pi,wall);},true);
        for(float h:{98.f,204.f,238.f}){
            textile(h<230?DarkLeather:Wine,40,3,[&](float u,float t,float wall){
                return shaft(h-10+20*t,2*pi*u,3.25f+wall);
            },true,1);
            tube(Brass,42,8,[&](float t){return shaft(h+6,2*pi*t,4.8f);},1.4f,1,true);
            bead(Brass,shaft(h,sign>0?0.f:pi,4.6f),{2.6f,10,7},12);
        }
        for(int j=0;j<5;++j)for(float side:{-1.f,1.f}){
            tube(Thread,11,7,[&](float t){
                return V3{x+side*16.f*(t*2-1),45.6f+3.f*std::sin(t*pi)+side*.66f,f.z(113+16.4f*(j+t))};
            },1.53f,1,false,{0,1,0});
        }
    }
    SectionSupport hips;
    V3 skirt(float t,float a)const{
        float s=std::sin(a),c=std::cos(a);
        float pleat=std::cos(14*a+.51f*std::sin(3*a)+t*.93f);
        float b=std::sin(a*7+t*.8f);
        float wave=(10.6f*pleat+8.9f*b)*std::pow(t,1.37f)
            +4.1f*std::sin(20*a+1.32f*t)*smooth(t*2);
        float hem=634+22*std::sin(3*a+.9f)+12*std::sin(5*a)-36*c+6*pleat;
        float ease=f.softAllowance(1036+(hem-1036)*t);
        float w=127+87*std::pow(t,.95f)+ease,d=101+70*t+ease;
        float height=f.z(1036+(hem-1036)*t);
        // Pleats can consume the available ease. Only take up extra cloth
        // where that fold would fall inside the seated hip contour.
        const float required=hips.reach(a,height);
        const float rest=(w*c*c+d*s*s+wave)*f.frame;
        const float lift=give(required+6.f-rest,8.f);
        return {((w+wave)*f.frame+lift)*c,31*f.frame+((d+wave)*f.frame+lift)*s,height};
    }
    void coat(){
        hips.measure(out,f,[](uint8_t m){return m==Hose;},f.z(440),f.z(1060),
                     [&](V3 p){return p-V3{0,31*f.frame,0};});
        // A waistcoat and a belt are open at both ends. Turn each lip
        // onto its lining instead of capping it with a disk through the torso.
        textile(Wine,72,27,[&](float u,float t,float wall){
            const float armhole=smooth((std::abs(std::cos(2*pi*u))-.48f)/.27f);
            auto q=at({{1044,131,104,0,30},{1062,126,103,0,30},{1087,124,102,0,28},
                       {1156,133,103,0,23},{1204,144,106,0,17},{1248,159,99,0,8},
                       {1271,164,90,0,-2}},t*(1.f-.267f*armhole));
            float a=2*pi*u,extra=f.softAllowance(q.s)+wall;
            float x=(q.w+extra)*std::cos(a),s=std::sin(a);
            const float scapula=6.5f*smooth(-s*2)*smooth((q.s-1204)/52);
            const float armEase=4.f*smooth((std::abs(x)-56)/27)*smooth((q.s-1160)/50)*smooth(s*3);
            return V3{f.frame*x,f.frame*(q.y+(q.d+extra)*s+f.ribEase(x,q.s,s)+armEase-scapula),f.z(q.s)};
        },true);
        textile(Madder,152,52,[&](float u,float t,float thickness){
            float a=2*pi*u;
            return skirt(t,a)+V3{std::cos(a),std::sin(a),0}*thickness;
        },true);
        // An overlapping front apron hangs from the cinch. Both the piping
        // and the lining return follow the same asymmetric pattern edges.
        auto overlap=[&](float u,float v,float side){
            float a=.245f+u*2.41f+.064f*std::sin(2.93f*v);
            float t=v*(.811f+.041f*std::sin(5*u));
            auto q=skirt(t,a);
            // A turned facing needs extra stand-off as the wave amplitude
            // grows near the bottom. Leave the sewn waist unchanged.
            float lift=side+6.f+4.2f*std::sin(pi*v)+.63f*std::cos(11*a+1.7f*v)
                       +3.5f*smooth((v-.72f)/.28f);
            return q+V3{std::cos(a),std::sin(a),0}*lift;
        };
        textile(Overskirt,88,38,overlap);
        tube(SkirtTrim,82,8,[&](float u){return overlap(u,1,1.68f);},1.8f,1,false,{0,0,1});
        for(float border:{0.f,1.f})tube(SkirtTrim,46,8,[&](float t){return overlap(border,t,1.4f);},1.66f,1,false,{0,1,0});
        for(float t:{.951f,.988f}){
            tube(t>.96f?SkirtTrim:SkirtHem,128,8,[&](float u){auto p=skirt(t,u*2*pi);p.x*=1.019f;p.y=31.f*f.frame+(p.y-31.f*f.frame)*1.025f;return p;},t>.96f?2.1f:3.4f,1,true);
        }
        for(float sign:{-1.f,1.f}){
            tube(SkirtTrim,47,8,[&](float u){
                return overlap(.54f+sign*(.113f-.032f*u+.032f*std::sin(3.3f*u)),u,1.69f);
            },1.62f,1,false,{1,0,0});
        }
        // The longer rear panel is a doubled textile shell, not a solid cone.
        auto cape=[&](float u,float t,float side){
            float c=2*u-1;
            float fold=(13*std::sin(11*c+.63f*t)+8*std::sin(6*c-.36f*t))*(.38f+.62f*t);
            float opening=smooth((t-.38f)/.62f);
            float w=122+81*t+37*opening+8.f*std::sin(1.7f*pi*t);
            float trail=111+13*smooth(t/.38f)+40*smooth((t-.35f)/.32f)+53*opening;
            float spread=smooth((t-.27f)/.30f);
            fold*=.2f+.8f*spread;
            fold+=opening*(11*std::sin(8*c-1.72f*t)+5*std::sin(16*c+3.5f*t));
            return V3{w*c*f.frame,(-trail+(18+12*spread)*c*c+fold+side)*f.frame,
               f.z(1304-(644-83*c*c+19*std::cos(8*c))*t+5*std::sin(4*c)*t)};
        };
        textile(CapePanel,78,56,cape);
        for(float edge:{0.f,1.f}){
            tube(CapePiping,60,8,[&](float t){return cape(edge,t,0);},2.05f,1,false,{1,0,0});
        }
        tube(CapeTrim,94,8,[&](float u){return cape(u,1,0);},2.31f,1,false,{0,1,0});
        SectionSupport waist;
        waist.measure(out,f,[](uint8_t m){
            return m==Madder||m==Wine||m==Overskirt||m==SkirtTrim;
        },f.z(797),f.z(1227),[&](V3 p){return p-V3{0,30*f.frame,0};});
        auto belt=[&](float a,float height,float wall){
            float z=f.z(height+5*std::cos(a));
            float rad=waist.reach(a,z)+wall+3.7f;
            return V3{rad*std::cos(a),30*f.frame+rad*std::sin(a),z};
        };
        for(float level:{1014.f,1048.f}){
            textile(level>1030?DarkLeather:Calfskin,72,3,[&](float u,float t,float wall){
                return belt(2*pi*u,level+34*(t-.5f),wall);
            },true,1);
        }
        // Sample the actual outer surface in the strap's oblique chart.
        // A single depth chosen for every body leaves a gap at the waist
        // and embeds the other end in the shoulder. Each of the rails
        // spans a different part of the vest and both raised belt edges.
        constexpr int along=Dressing::segments,across=8;
        float contact[along+1][across+1]{};
        auto toRail=[&](unsigned index){
            V3 q=f.worldCm(out.pos(index))*10;
            float datum=f.z(1235);
            float h=q.z>datum?1235+q.z-datum:1235+(q.z-datum)*(1235-858.49f)/(datum-f.hip());
            float x=q.x/f.frame;
            constexpr float slope=8.3f/13.4f;
            float t=(1302-h-slope*(x-85))/(367+238*slope);
            return V3{t*along,(x-85+238*t+16)*(across/32.f),-q.y};
        };
        for(size_t k=0;k<out.indices.size();k+=3){
            const auto first=out.indices[k];
            const auto mat=out.material[first];
            if(mat!=Linen&&mat!=Wine&&mat!=Madder&&mat!=Overskirt&&mat!=Calfskin&&mat!=DarkLeather)continue;
            auto a=toRail(first),b=toRail(out.indices[k+1]),c=toRail(out.indices[k+2]);
            if(std::max({a.z,b.z,c.z})<0)continue;
            const int i0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
            const int i1=std::min(along,int(std::floor(std::max({a.x,b.x,c.x}))));
            const int j0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
            const int j1=std::min(across,int(std::floor(std::max({a.y,b.y,c.y}))));
            if(i0>i1||j0>j1)continue;
            const auto e=b-a,g=c-a;
            float det=e.x*g.y-e.y*g.x;
            if(std::abs(det)<1.e-7f)continue;
            for(int i=i0;i<=i1;i++)for(int j=j0;j<=j1;j++){
                float u=((i-a.x)*g.y-(j-a.y)*g.x)/det;
                float v=(e.x*(j-a.y)-e.y*(i-a.x))/det;
                if(u>=-.0001f&&v>=-.0001f&&u+v<1.0001f)
                    contact[i][j]=std::max(contact[i][j],a.z+e.z*u+g.z*v);
            }
        }
        auto& route=support.strap;
        for(int i=0;i<=along;i++){
            const float t=i/float(along);
            float surface=*std::max_element(contact[i],contact[i]+across+1);
            float mount=lerp(64.f,156.f,smooth((t-.74f)/.26f))*f.frame;
            route[i]=std::max(surface+3*f.frame+1.6f,mount);
        }
        // Bridge concave areas of the chest and the waist with a taut
        // leather band. Only increase the local lower bound, never shrink it.
        for(int pass=0;pass<36;pass++){
            for(int k=1;k<along;k++){
                int i=pass&1?along-k:k;
                route[i]=std::max(route[i],.5f*(route[i-1]+route[i+1]));
            }
        }
        auto strap=[&](float t,float a){
            float x=85-238*t,z=1302-367*t;
            const float y=support.depth(t);
            return V3{(x+13.4f*std::cos(a))*f.frame,y+3*power(std::sin(a),.38f)*f.frame,f.z(z-8.3f*std::cos(a))};
        };
        solid(DarkLeather,58,22,strap);
        for(float a:{0.f,pi}){
            tube(Edge,38,7,[&](float t){auto q=strap(t,a);q.y+=1;return q;},1.11f,1,false,{0,1,0});
        }
        for(float t:{.405f,.517f}){
            auto c=strap(t,pi*.5f);c.y+=2.34f;
            tube(Brass,30,8,[&](float u){
                float x=16.7f*power(std::cos(2*pi*u),.21f),v=8.2f*power(std::sin(2*pi*u),.23f);
                return c+V3{.851f*x+.525f*v,0,-.525f*x+.851f*v};
            },1.68f,1,true,{0,1,0});
        }
        auto buckle=[&](V3 p,float width,float height){
            tube(Brass,30,8,[&](float t){return p+V3{width*power(std::cos(2*pi*t),.34f),0,height*power(std::sin(2*pi*t),.34f)};},2.61f,1,true,{0,1,0});
        };
        buckle(belt(.5f*pi,1048,5.f),21,14);
        // Rounded box gussets, flap, piping, paired belts, rolled dispatch.
        // The bag's inner wall sits tangent to the occupied skirt rather
        // than pointing straight forward through the side of the dress.
        const V3 lateral{.72f,.693974f,0},front{-lateral.y,lateral.x,0};
        const float tilt=.18f;
        const V3 face=unit(front+V3{0,0,tilt}),up=cross(lateral,face);
        const V3 pivot{0,31*f.frame,f.z(906)};
        float depth=0;
        for(size_t i=0;i<out.size();++i){
            const auto part=out.material[i];
            if(part!=Madder&&part!=Overskirt&&part!=SkirtTrim)continue;
            auto q=f.worldCm(out.pos(i))*10;
            V3 delta=V3{q.x,-q.y,q.z}-pivot;
            if(std::abs(dot(delta,lateral))<99&&std::abs(dot(delta,up))<104)
                depth=std::max(depth,dot(delta,face));
        }
        const V3 centre=pivot+front*((depth+41+11)/dot(front,face));
        const int firstBag=int(out.size());
        const float bx=0,by=0,bz=0;
        auto pack=[&](uint8_t mat,float dx,float dy,float dz,float width,float depth,float height){
            solid(mat,20,44,[&](float t,float a){
                float h=2*t-1,bulge=std::pow(std::max(.002f,1-h*h*h*h*h*h),.174f);
                return V3{bx+dx+bulge*width*power(std::cos(a),.42f),by+dy+bulge*depth*power(std::sin(a),.42f),bz+dz+height*h};
            });
        };
        pack(DarkLeather,0,0,0,88,41,82);
        pack(Calfskin,0,32,-25,82,10,49);
        pack(Calfskin,0,27,35,89,20,47);
        for(float s:{-1.f,1.f}){
            pack(DarkLeather,s*54,45,1,9,3,62);
            buckle({bx+s*54,by+50,bz-8},10,12);
            bead(Brass,{bx+s*54,by+51,bz+41},{3.6f,2,3.6f},10);
        }
        tube(Paper,8,26,[&](float t){return V3{bx-32-21*t,by-15,bz+51+90*t};},18.7f,1,false,{0,1,0});
        // A raised folded envelope and an inset running stitch on the flap.
        for(float side:{-1.f,1.f}){
            tube(Edge,21,7,[&](float t){return V3{bx+side*71*t,by+47.2f,bz+15+41*t};},1.76f,1,false,{0,1,0});
        }
        bead(Brass,{bx,by+48,bz+8},{15,4,15},22);
        bead(Seal,{bx,by+51,bz+8},{11,3.4f,11},16);
        for(int j=0;j<5;++j){
            float a=j*2*pi/5;
            tube(Brass,9,8,[&](float t){
                return V3{bx+std::cos(a)*7*t,by+54.6f,bz+8+std::sin(a)*7*t};
            },.86f,1,false,{0,1,0});
        }
        auto turn=[&](V3 p){return lateral*p.x-face*p.y+up*p.z;};
        for(size_t i=firstBag;i<out.size();i++){
            auto q=centre+turn(f.worldCm(out.pos(i))*10.f);
            auto p=f.localCm(q),n=turn(out.normal(i));
            out.x[i]=p.x;out.y[i]=p.y;out.z[i]=p.z;
            out.nx[i]=n.x;out.ny[i]=-n.y;out.nz[i]=n.z;
        }
    }
    MeshBuffer build(){
        lowerBody();
        for(float s:{-1.f,1.f}){if(f.dressed)arm(s);hand(s);feet(s);}
        if(f.dressed)coat();
        return std::move(out);
    }
};
}
MeshBuffer figureMesh(const Part& p,uint32_t* rim,uint32_t* count,Dressing* fit){
    Cut cut(p);cut.neckRim=rim;cut.neckCount=count;auto mesh=cut.build();
    if(fit)*fit=cut.support;
    return mesh;
}
}
