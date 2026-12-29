#include "af/GeoSynth.h"
#include "af/TextureRecipe.h"
namespace af {
namespace {
constexpr size_t maxPacket=32767;
struct Writer {
    std::vector<uint8_t> data;
    void byte(uint8_t x){data.push_back(x);}
    void word(unsigned x){byte(uint8_t(x));byte(uint8_t(x>>8));}
    void bits(uint64_t v,int count){for(int k=0;k<count;++k)byte(uint8_t(v>>(k*8)));}
    void scalar(float n){bits(std::bit_cast<uint32_t>(n),4);}
    void vec(V3 p){scalar(p.x);scalar(p.y);scalar(p.z);}
    Writer(uint8_t type,AssetKind owner,uint64_t seed){
        data.reserve(1024);byte('A');byte('F');byte(type);byte(2);byte(uint8_t(owner));bits(seed,8);
    }
    std::vector<uint8_t> finish(){
        if(data.size()+8>maxPacket)return {};
        bits(digestVec(data),8);return std::move(data);
    }
};
struct Reader {
    std::span<const uint8_t> data;
    size_t index{};
    bool ok{};
    uint8_t byte(){
        if(index>=data.size()){ok=false;return 0;}
        return data[index++];
    }
    unsigned word(){unsigned n=byte();return n|(unsigned(byte())<<8);}
    uint64_t bits(int size){uint64_t v=0;for(int k=0;k<size;++k)v|=uint64_t(byte())<<(k*8);return v;}
    float scalar(){return std::bit_cast<float>(uint32_t(bits(4)));}
    V3 vec(){return {scalar(),scalar(),scalar()};}
    Reader(std::span<const uint8_t> bytes,uint8_t type):data(bytes){
        if(data.size()<20||data.size()>maxPacket)return;
        ok=true;index=data.size()-8;
        auto expected=digestBytes(data.data(),index);if(bits(8)!=expected){ok=false;return;}
        data=data.first(data.size()-8);index=0;
        ok=byte()=='A'&&byte()=='F'&&byte()==type&&byte()==2;
    }
    bool done()const{return ok&&index==data.size();}
};
}
std::vector<uint8_t> encode(const GeoRecipe& r){
    if(!r.valid())return {};
    Writer w('G',r.owner,r.seed);w.word(unsigned(r.parts.size()));
    for(auto& p:r.parts){
        w.byte(uint8_t(p.shape));w.byte(p.material);w.word(p.sides);w.word(p.steps);
        const float terms[]{p.a.x,p.a.y,p.a.z,p.b.x,p.b.y,p.b.z,p.c.x,p.c.y,p.c.z,p.d.x,p.d.y,p.d.z,
            p.shellCenter.x,p.shellCenter.y,p.shellCenter.z,p.shellRadius.x,p.shellRadius.y,p.shellRadius.z,
            p.radius,p.tip,p.aspect,p.roll,p.extra};
        uint32_t flags=0;
        for(unsigned k=0;k<23;++k)if(std::bit_cast<uint32_t>(terms[k])!=std::bit_cast<uint32_t>(k==20?1.f:0.f))flags|=1u<<k;
        if(p.children)flags|=1u<<23;
        w.bits(flags,3);
        if(p.children){w.byte(p.children);w.scalar(p.spread);}
        for(unsigned k=0;k<23;++k)if(flags&(1u<<k))w.scalar(terms[k]);
        w.word(unsigned(p.anchor+1));w.byte(uint8_t(p.details.size()));
        for(auto d:p.details){w.scalar(d.cx);w.scalar(d.cz);w.scalar(d.sigmaX);w.scalar(d.sigmaZ);w.scalar(d.amount);}
        w.word(unsigned(p.sections.size()));w.word(unsigned(p.profile.size()));w.word(unsigned(p.field.op.size()));
        for(auto l:p.sections){w.scalar(l.z);w.scalar(l.rx);w.scalar(l.ry);w.scalar(l.cy);w.scalar(l.cx);}
        for(auto l:p.profile){w.scalar(l.radius);w.scalar(l.axial);}
        const auto& e=p.field;
        for(size_t i=0;i<e.op.size();++i){
            w.byte(uint8_t(e.op[i]));w.vec({e.ax[i],e.ay[i],e.az[i]});w.vec({e.bx[i],e.by[i],e.bz[i]});w.scalar(e.r[i]);w.scalar(e.s[i]);
        }
        if(w.data.size()>maxPacket)return {};
    }
    return w.finish();
}
bool decode(std::span<const uint8_t> bytes,GeoRecipe& out){
    Reader r(bytes,'G');if(!r.ok)return false;
    auto owner=AssetKind(r.byte());if(!allowed(owner))return false;
    GeoRecipe temp(owner,r.bits(8));auto count=r.word();if(count>1024)return false;
    temp.parts.reserve(count);
    for(unsigned n=0;n<count;++n){
        auto& p=temp.parts.emplace_back();
        p.shape=Shape(r.byte());p.material=r.byte();p.sides=uint16_t(r.word());p.steps=uint16_t(r.word());
        float* terms[]{&p.a.x,&p.a.y,&p.a.z,&p.b.x,&p.b.y,&p.b.z,&p.c.x,&p.c.y,&p.c.z,&p.d.x,&p.d.y,&p.d.z,
            &p.shellCenter.x,&p.shellCenter.y,&p.shellCenter.z,&p.shellRadius.x,&p.shellRadius.y,&p.shellRadius.z,
            &p.radius,&p.tip,&p.aspect,&p.roll,&p.extra};
        uint32_t flags=uint32_t(r.bits(3));if(flags>>23){p.children=r.byte();p.spread=r.scalar();if(!p.children||p.children>12)return false;}
        for(unsigned k=0;k<23;++k)if(flags&(1u<<k))*terms[k]=r.scalar();
        auto ref=r.word();if(ref>n)return false;p.anchor=int16_t(int(ref)-1);auto nd=r.byte();if(nd>128)return false;
        for(unsigned j=0;j<nd;++j)p.details.push_back({r.scalar(),r.scalar(),r.scalar(),r.scalar(),r.scalar()});
        auto ns=r.word(),np=r.word(),nf=r.word();if(!r.ok||ns>128||np>128||nf>SDFExpr::limit)return false;
        for(unsigned j=0;j<ns;++j)p.sections.push_back({r.scalar(),r.scalar(),r.scalar(),r.scalar(),r.scalar()});
        for(unsigned j=0;j<np;++j)p.profile.push_back({r.scalar(),r.scalar()});
        for(unsigned j=0;j<nf;++j){
            auto op=SdfOp(r.byte());auto a=r.vec(),b=r.vec();float k=r.scalar(),q=r.scalar();
            p.field.instruction(op,a,b,k,q);
        }
        if(!r.ok)return false;
    }
    if(!r.done()||!temp.valid())return false;
    out=std::move(temp);return true;
}
std::vector<uint8_t> encode(const TextureRecipe& r){
    if(!r.valid())return {};
    Writer w('T',r.owner,r.seed);w.vec(r.tint);
    for(float q:{r.contrast,r.relief,r.roughness,r.metallic,r.patchMix,r.zoom})w.scalar(q);
    auto& g=r.graph;w.byte(g.size);
    for(unsigned i=0;i<g.size;++i){
        w.byte(uint8_t(g.op[i]));w.byte(g.left[i]);w.byte(g.right[i]);w.word(g.period[i]);w.scalar(g.scale[i]);w.scalar(g.bias[i]);
    }
    w.byte(r.patches.ready);
    if(r.patches.ready){
        for(auto a:r.patches.rgb)w.byte(a);
        for(auto* row:{&r.patches.mean,&r.patches.deviation,&r.patches.angle})for(float f:*row)w.scalar(f);
    }
    return w.finish();
}
bool decode(std::span<const uint8_t> bytes,TextureRecipe& out){
    Reader rd(bytes,'T');if(!rd.ok)return false;
    TextureRecipe r;r.owner=AssetKind(rd.byte());if(!allowed(r.owner))return false;
    r.seed=rd.bits(8);r.tint=rd.vec();
    r.contrast=rd.scalar();r.relief=rd.scalar();r.roughness=rd.scalar();r.metallic=rd.scalar();r.patchMix=rd.scalar();r.zoom=rd.scalar();
    auto n=rd.byte();if(!n||n>NodeGraph::capacity)return false;
    for(unsigned i=0;i<n;++i){
        NodeOp kind=NodeOp(rd.byte());auto a=rd.byte(),b=rd.byte();int period=int(rd.word());
        float gain=rd.scalar(),bias=rd.scalar();
        if(r.graph.add(kind,period,gain,bias,a,b)==NodeGraph::none)return false;
    }
    auto active=rd.byte();if(active>1)return false;
    r.patches.ready=active!=0;
    if(r.patches.ready){
        for(auto& a:r.patches.rgb)a=rd.byte();
        for(auto* row:{&r.patches.mean,&r.patches.deviation,&r.patches.angle})for(float& f:*row)f=rd.scalar();
    }
    if(!rd.done()||!r.valid())return false;
    out=std::move(r);return true;
}
}
