#include "TextureRows.inl"
namespace af {
namespace texture {
Plan compile(const TextureRecipe& r){
    Plan p{};p.count=r.graph.size;p.patch=r.patches.ready&&r.patchMix>0;
    for(int i=0;i<p.count;++i){
        auto& g=r.graph;float frequency=std::max(1.f,g.period[i]*r.zoom);
        auto k=hash64(r.seed^(0x632be59bd9b4e019ull*uint64_t(i+1)));
        p.steps[i]={g.op[i],g.left[i],g.right[i],int(frequency),smooth(frequency-std::floor(frequency)),g.scale[i],g.bias[i],uint32_t(k)^uint32_t(k>>32)};
        if(g.op[i]==NodeOp::Patch)p.patch=true;
    }
    return p;
}
void scalarRows(Target& target,int first,int end,Scratch& scratch){Field<Scalar>::rows(target,first,end,scratch);}
V3 patch(const PatchBook& book,float u,float v,int n,uint32_t salt){
    // Four overlapping random windows with a partition of unity. All addresses are periodic.
    float x=u*n,y=v*n;
    int ix=int(x),iy=int(y);float ax=x-ix,ay=y-iy,wx=smooth(ax),wy=smooth(ay);
    V3 out{};
    for(int j=0;j<2;++j)for(int i=0;i<2;++i){
        uint32_t h=lattice(unsigned((ix+i)%n),unsigned((iy+j)%n),salt);
        unsigned block=h&(PatchBook::count-1);
        constexpr int edge=PatchBook::edge;
        float su=(ax-i)*.5f,sv=(ay-j)*.5f;
        if(h&32u)su=-su;
        if(h&64u)sv=-sv;
        if(h&128u)std::swap(su,sv);
        float px=(su+.5f)*(edge-1),py=(sv+.5f)*(edge-1);
        unsigned qx=std::min(unsigned(px),unsigned(edge-2)),qy=std::min(unsigned(py),unsigned(edge-2));
        auto sample=[&](unsigned a,unsigned b){
            const uint8_t* p=book.rgb.data()+3*(block*edge*edge+b*edge+a);
            return V3{float(p[0]),float(p[1]),float(p[2])}*(1.f/255);
        };
        auto a=lerp(sample(qx,qy),sample(qx+1,qy),px-qx);
        auto b=lerp(sample(qx,qy+1),sample(qx+1,qy+1),px-qx);
        auto col=lerp(a,b,py-qy);
        const float weight=(i?wx:1-wx)*(j?wy:1-wy);
        out+=col*weight;
    }
    return out;
}
}
TextureRecipe TextureRecipe::surface(AssetKind kind,uint64_t seedValue){
    TextureRecipe r;r.owner=kind;r.seed=seedValue;
    if(!allowed(kind))return r;
    auto& g=r.graph;
    if(kind==AssetKind::Character){
        r.tint={.73f,.413f,.133f};r.roughness=.31f;r.metallic=.78f;r.relief=.0041f;
        auto metal=g.add(NodeOp::Simplex,14,.039f,.648f);
        auto hammered=g.add(NodeOp::Gabor,67,.031f);
        auto patina=g.add(NodeOp::Add,1,1,0,metal,hammered);
        auto cuts=g.add(NodeOp::Scratch,24,-.061f);
        auto worn=g.add(NodeOp::Add,1,1,0,patina,cuts);
        auto polish=g.add(NodeOp::Brush,676,.016f);
        g.add(NodeOp::Add,1,1,0,worn,polish);return r;
    }
    auto base=g.add(NodeOp::Voronoi,8);
    auto chips=g.add(NodeOp::Simplex,38,.079f);
    auto slab=g.add(NodeOp::Add,1,1,0,base,chips);
    auto etched=g.add(NodeOp::Erode,27,1,0,slab);
    auto eddy=g.add(NodeOp::Curl,13,.041f);
    auto flow=g.add(NodeOp::Add,1,1,0,etched,eddy);
    auto pores=g.add(NodeOp::Gabor,91,.022f);
    auto grain=g.add(NodeOp::Add,1,1,0,flow,pores);
    auto cuts=g.add(NodeOp::Scratch,31,-.048f);
    auto worn=g.add(NodeOp::Add,1,1,0,grain,cuts);
    auto brushed=g.add(NodeOp::Brush,898,.0026f);
    g.add(NodeOp::Add,1,1,0,worn,brushed);
    return r;
}
bool TextureRecipe::learn(std::span<const uint8_t> rgb,unsigned w,unsigned h){
    constexpr unsigned edge=PatchBook::edge;
    if(!allowed(owner)||w<edge||h<edge||w>65536||h>65536||rgb.size()!=size_t(w)*h*3)return false;
    std::array<uint8_t,256> linear{};
    for(int i=0;i<256;++i){
        float x=i/255.f;
        linear[i]=uint8_t(.5f+255*(x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f)));
    }
    // Pick a representative local structure in each stratum, preserving both quiet and busy tiles.
    for(unsigned k=0;k<PatchBook::count;++k){
        float best=-1;unsigned bx=0,by=0;
        for(unsigned candidate=0;candidate<6;++candidate){
            auto random=hash64(seed+6*k+candidate);
            unsigned x=((k%4)*1024+unsigned(random&1023))*(w-edge)/4096;
            unsigned y=((k/4)*1024+unsigned((random>>10)&1023))*(h-edge)/4096;
            float score=0;
            for(unsigned dy=0;dy<edge-1;dy+=2)for(unsigned dx=0;dx<edge-1;dx+=2){
                const auto* p=rgb.data()+3*(size_t(y+dy)*w+x+dx);
                score+=float(std::abs(int(p[1])-int(p[4]))+std::abs(int(p[1])-int(p[3*w+1])));
            }
            if(score>best){best=score;bx=x;by=y;}
            if((k%4)==0)break;
        }
        float lum[edge*edge],mean=0,square=0,gxx=0,gyy=0,gxy=0;
        for(unsigned j=0;j<edge;++j)for(unsigned i=0;i<edge;++i){
            unsigned offset=j*edge+i;
            auto* q=patches.rgb.data()+3*(k*edge*edge+offset);
            auto* s=rgb.data()+3*(size_t(by+j)*w+bx+i);
            for(int c=0;c<3;++c)q[c]=linear[s[c]];
            float l=(.2126f*q[0]+.7152f*q[1]+.0722f*q[2])/255;
            lum[offset]=l;mean+=l;square+=l*l;
            if(i&&j){
                float dx=l-lum[offset-1],dy=l-lum[offset-edge];
                gxx+=dx*dx;gyy+=dy*dy;gxy+=dx*dy;
            }
        }
        mean/=edge*edge;patches.mean[k]=mean;
        patches.deviation[k]=std::sqrt(std::max(0.f,square/(edge*edge)-mean*mean));
        patches.angle[k]=.5f*std::atan2(2*gxy,gxx-gyy);
    }
    patches.ready=true;return true;
}
bool TextureRecipe::valid()const{
    if(!allowed(owner)||!graph.valid()||!finite(tint)||std::min({tint.x,tint.y,tint.z})<0||std::max({tint.x,tint.y,tint.z})>1||
       !finite({contrast,relief,roughness})||!finite({metallic,patchMix,zoom})||
       contrast<0||contrast>8||relief<0||relief>1||roughness<0||roughness>1||metallic<0||metallic>1||
       patchMix<0||patchMix>1||zoom<.025f||zoom>32)return false;
    if(!patches.ready){
        if(patchMix>0)return false;
        for(int i=0;i<graph.size;++i)if(graph.op[i]==NodeOp::Patch)return false;
    }else for(unsigned i=0;i<PatchBook::count;++i){
        float l=patches.mean[i],d=patches.deviation[i],a=patches.angle[i];
        if(!finite({l,d,a})||l<0||l>1||d<0||d>1||std::abs(a)>pi)return false;
    }
    return true;
}
float evaluate(const TextureRecipe& r,float u,float v){
    if(!r.valid()||!std::isfinite(u)||!std::isfinite(v))return 0;
    auto plan=texture::compile(r);u-=std::floor(u);v-=std::floor(v);
    float lum=.5f;
    if(plan.patch){
        auto p=texture::patch(r.patches,u,v,std::clamp(int(16*r.zoom),1,1024),plan.steps[0].salt^0x729bd3adu);
        lum=dot(p,{.2126f,.7152f,.0722f});
    }
    float h=texture::Field<texture::Scalar>::run(plan,u,v,lum);
    h=.5f+(h-.5f)*r.contrast;
    return sat(lerp(h,lum,r.patchMix));
}
Slab substrate(V3 base,float metal,float spec,float rough){
    Slab out{};metal=sat(metal);
    for(int c=0;c<3;++c){
        float a=std::clamp(base[c],.025f,.88f);
        float f=lerp(.08f*sat(spec),a,metal);
        out.f0[c]=f;out.diffuse[c]=(1-metal)*a*(1-f);
    }
    out.roughness=std::clamp(rough,.045f,1.f);return out;
}
namespace {
struct Derivatives{float x,y,lap;};
inline Derivatives derivatives(const float* a,const float* b,const float* c,int i,int left,int right){
    float dx=3*(a[right]-a[left])+10*(b[right]-b[left])+3*(c[right]-c[left]);
    float dy=3*(c[left]-a[left])+10*(c[i]-a[i])+3*(c[right]-a[right]);
    return {dx*(1.f/32),dy*(1.f/32),(a[i]+c[i]+b[left]+b[right])*.25f-b[i]};
}
inline uint32_t byteChannel(float v){return uint32_t(sat(v)*255+.5f);}
inline uint32_t rgb8(V3 v){return byteChannel(v.x)|(byteChannel(v.y)<<8)|(byteChannel(v.z)<<16)|0xff000000u;}
inline V3 unpack(uint32_t q){return V3{float(q&255),float((q>>8)&255),float((q>>16)&255)}*(1.f/255);}
}
V3 scharr(const float* f,int w,int h,int x,int y,float strength){
    if(!f||w<1||h<1||unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h))return {0,0,1};
    auto row=[&](int k){return f+size_t((y+h+k)%h)*w;};
    auto d=derivatives(row(-1),row(0),row(1),x,(x+w-1)%w,(x+1)%w);
    return unit({-d.x*strength*w,-d.y*strength*h,1});
}
void texture::resolve(Texture& m,const TextureRecipe& r,int y0,int y1,const float* pr,const float* pg,const float* pb,bool colorOnly){
    const int w=m.width,h=m.rows;
    for(int y=y0;y<y1;++y){
        const auto* a=m.height.data()+size_t(y?y-1:h-1)*w;
        const auto* b=m.height.data()+size_t(y)*w;
        const auto* c=m.height.data()+size_t(y+1==h?0:y+1)*w;
        for(int x=0;x<w;++x){
            const size_t i=size_t(y)*w+x;
            float relief=b[x];
            V3 base=r.tint*(.29f+1.06f*relief);
            if(pr)base=lerp(base,{pr[i],pg[i],pb[i]},r.patchMix);
            for(int j=0;j<3;++j)base[j]=std::clamp(base[j],.025f,.88f);
            m.albedo[i]=rgb8(base);
            if(colorOnly)continue;
            auto d=derivatives(a,b,c,x,x>0?x-1:w-1,x==w-1?0:x+1);
            V3 n=unit({-d.x*r.relief*w,-d.y*r.relief*h,1});
            m.normal[i]=rgb8(n*.5f+V3{.5f,.5f,.5f});
            m.roughness[i]=uint8_t(byteChannel(std::clamp(r.roughness+(.55f-relief)*.37f+(1-n.z)*.08f,.045f,1.f)));
            m.ao[i]=uint8_t(byteChannel(1-sat(d.lap*32)*.62f-.28f*sat((.48f-relief)*3)));
        }
    }
}
bool available(Backend b){return b==Backend::Native||b==Backend::Scalar||(b==Backend::Avx2&&texture::hasAvx2());}
const char* backendName(Backend b){
    if(b==Backend::Scalar)return "scalar";
    if(texture::hasAvx2())return "avx2x8";
    if(b==Backend::Avx2)return "unavailable";
    return texture::hasNeon()?"neonx4":"scalar";
}
bool Texture::generate(const TextureRecipe& recipe,int w,int h,Jobs& jobs,Backend backend){
    changed=false;resampled=false;
    if(!available(backend)||!recipe.valid()||w<1||h<1||w>8192||h>8192||uint64_t(w)*h>33554432)return false;
    auto plan=texture::compile(recipe);
    auto field=recipe;field.tint={};field.roughness=field.relief=field.metallic=0;
    auto bytesField=encode(field);if(bytesField.empty())return false;
    auto key=digestVec(bytesField),finish=digestVec(encode(recipe));
    bool resize=w!=width||h!=rows;
    resampled=resize||key!=fieldKey||backend!=lastBackend;
    if(!resampled&&finish==shadeKey)return true;
    changed=true;
    const bool colorOnly=!resampled&&last.roughness==recipe.roughness&&last.relief==recipe.relief;
    auto all=size_t(w)*h;
    height.resize(all);normal.resize(all);albedo.resize(all);roughness.resize(all);ao.resize(all);
    auto ensure=[&](std::vector<float>& v){if(plan.patch)v.resize(all);else if(v.capacity())std::vector<float>().swap(v);};
    ensure(patchR);ensure(patchG);ensure(patchB);
    width=w;rows=h;
    float* pr=plan.patch?patchR.data():nullptr;
    texture::Target target{recipe,plan,*this,pr,patchG.data(),patchB.data()};
    int tiles=(h+7)/8;
    if(resampled){
        Arena arena(size_t(tiles)*sizeof(texture::Scratch));
        auto* temp=arena.take<texture::Scratch>(tiles);
        auto rowsFn=backend==Backend::Scalar?texture::scalarRows:texture::hasAvx2()?texture::avxRows:
                    texture::hasNeon()?texture::neonRows:texture::scalarRows;
        jobs.run(size_t(tiles),[&](size_t k){int first=int(k)*8;rowsFn(target,first,std::min(first+8,h),temp[k]);});
    }
    jobs.run(size_t(tiles),[&](size_t k){
        int first=int(k)*8;texture::resolve(*this,recipe,first,std::min(first+8,h),pr,patchG.data(),patchB.data(),colorOnly);
    });
    last=recipe;last.graph.clear();fieldKey=key;shadeKey=finish;lastBackend=backend;
    return true;
}
size_t Texture::bytes()const{
    return sizeof(float)*(height.capacity()+patchR.capacity()+patchG.capacity()+patchB.capacity())+
        4*(normal.capacity()+albedo.capacity())+ao.capacity()+roughness.capacity();
}
uint64_t Texture::digest()const{
    return digestVec(ao,digestVec(roughness,digestVec(normal,digestVec(albedo,digestVec(height)))));
}
MaterialCheck Texture::checkMaterial()const{
    MaterialCheck report;
    size_t n=height.size();if(!n||n!=size_t(width)*rows||albedo.size()!=n||normal.size()!=n||roughness.size()!=n||ao.size()!=n){
        report.pbr=1;return report;
    }
    for(size_t i=0;i<n;++i){
        auto color=unpack(albedo[i]);auto slab=substrate(color,last.metallic,.5f,roughness[i]/255.f);
        if(!std::isfinite(height[i])||height[i]<0||height[i]>1||roughness[i]<11)++report.pbr;
        for(int j=0;j<3;++j)if(color[j]<.021f||color[j]>.883f||slab.diffuse[j]+slab.f0[j]>1.00001f)++report.pbr;
        auto d=unpack(normal[i])*2-V3{1,1,1};
        if(d.z<0||std::abs(dot(d,d)-1)>.016f)++report.normals;
    }
    for(int axis=0;axis<2;++axis)for(int k=0;k<(axis?width:rows);++k){
        const float u=axis?(k+.5f)/width:0,v=axis?0:(k+.5f)/rows;
        if(std::abs(evaluate(last,u,v)-evaluate(last,u+(axis?0:1),v+(axis?1:0)))>1.e-5f)++report.wrap;
        for(int edge=0;edge<2;++edge){
            int x=axis?k:edge*(width-1),y=axis?edge*(rows-1):k;
            auto expected=scharr(height.data(),width,rows,x,y,last.relief);
            if(normal[size_t(y)*width+x]!=rgb8(expected*.5f+V3{.5f,.5f,.5f}))++report.wrap;
        }
    }
    return report;
}
}
