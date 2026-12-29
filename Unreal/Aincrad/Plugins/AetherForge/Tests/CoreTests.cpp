#include "af/GeoSynth.h"
#include "af/TextureRecipe.h"
#include "af/Api.h"
#include "Bust.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>
#include <algorithm>
using namespace af;
static int failures;
#define CHECK(...) do { if(!(__VA_ARGS__)){std::fprintf(stderr,"%s:%d %s\n",__FILE__,__LINE__,#__VA_ARGS__);++failures;} } while(false)
static void topology() {
    MeshBuffer m;
    for(V3 p: {V3{0,0,0},V3{1,0,0},V3{0,1,0},V3{0,0,1}}) m.vertex(p,{0,0,1},0,0,0);
    m.tri(0,2,1); m.tri(0,1,3); m.tri(0,3,2); m.tri(1,2,3);
    auto t=audit(m); CHECK(t.closed()); CHECK(t.components==1); CHECK(t.euler==2);
    m.tri(0,2,1); t=audit(m); CHECK(t.nonManifold==3); CHECK(!t.closed());
    m.indices.resize(9); t=audit(m); CHECK(t.boundary==3); CHECK(!t.closed());
    m.tri(1,3,2); t=audit(m); CHECK(t.reversed==3);
    m.indices.resize(9); m.tri(1,2,3);
    for(V3 p:{V3{-1,0,0},V3{0,-1,0},V3{0,0,-1}}) m.vertex(p,{0,0,-1},0,0,0);
    m.tri(0,4,5); m.tri(0,6,4); m.tri(0,5,6); m.tri(4,6,5);
    t=audit(m); CHECK(t.bowties==1); CHECK(!t.closed());
    m.tri(2,2,1); CHECK(audit(m).degenerate>0);
    m.tri(1,2,76543); CHECK(audit(m).invalid>0);
}
static void fields(Jobs& jobs) {
    SDFExpr f; f.twist(.21f).bend(.19f).sphere({.1f,0,0},.84f)
        .box({-.21f,.26f,.12f},{.38f,.41f,.55f},.1f).unite(.18f).end().end();
    for(V3 p: {V3{.22f,.33f,.99f},V3{-.54f,.59f,.58f},V3{.15f,.8f,-.07f}}){
        V3 d{};
        for(int k=0;k<3;++k){
            V3 h{}; h[k]=.0005f;
            d[k]=(f.sample(p+h).d-f.sample(p-h).d)*1000;
        }
        CHECK(length(f.sample(p).g-d)<.003f);
    }
    SDFExpr tube;
    tube.tube({-1,0,0},{0,1,0},{1,1,0},{2,0,0},.25f,.09f,12,false);
    CHECK(tube.sample({.5f,.75f,0}).d<-.1f);
    SDFExpr b;b.box({0,0,0},{.79f,.88f,.94f},.08f);
    CHECK(std::abs(b.sample({.79f,0,0}).d)<1e-5f);
    GeoRecipe r(AssetKind::Character,901);r.solid(1,b,{0,0,0},1.24f,64,.065f);
    Geometry g; g.build(r,jobs); auto t=audit(g.mesh);
    CHECK(t.closed()); CHECK(t.euler==2); CHECK(g.stats.merged>0); CHECK(g.stats.pruned>0);
    CHECK(g.stats.sampled<65u*65u*65u); CHECK(g.stats.arenaBytes>0);
    for(size_t i=0;i<g.mesh.size();++i) CHECK(std::abs(b.sample(g.mesh.pos(i)).d)<.023f);
    const Bone bs[]={{{0,0,0},{0,0,1},.13f},{{2,0,0},{2,0,1},.13f}};
    auto w=weights({0,0,.45f},bs,.3f);
    CHECK(w.index[0]==0 && w.value[0]>.9f); CHECK(std::abs(w.sum()-1)<1e-5f);
}
static void textures(Jobs& jobs) {
    auto r=TextureRecipe::surface(AssetKind::Monster,0xf034456789abcdefULL);
    for(float y:{-.715f,.0f,.0625f,.482f,.85f,1.f})
        for(float x:{-.75f,.0f,.3125f,.9f,1.f}) {
            auto p=evaluate(r,x,y);
            CHECK(std::abs(p-evaluate(r,x+1,y-2))<.00025f);
            CHECK(std::abs(p-evaluate(r,x-2,y+1))<.00025f);
        }
    Texture a,b; a.generate(r,131,127,jobs,Backend::Scalar);
    b.generate(r,131,127,jobs,Backend::Native);
    CHECK(a.height==b.height);
    CHECK(a.albedo==b.albedo);CHECK(a.normal==b.normal); CHECK(a.roughness==b.roughness); CHECK(a.ao==b.ao);
    CHECK(a.checkMaterial().ok()); CHECK(a.bytes()>=131*127*14);
    auto old=b.digest(); b.generate(r,131,127,jobs);CHECK(!b.changed && old==b.digest());
    r.tint.x*=.64f; b.generate(r,131,127,jobs); CHECK(b.changed && !b.resampled && b.digest()!=old);
    a.generate(r,131,127,jobs); CHECK(a.digest()==b.digest());
    r.seed^=1ull<<42; b.generate(r,131,127,jobs);CHECK(b.resampled && a.height!=b.height);
    auto bytes=encode(r); CHECK(bytes.size()<32768); TextureRecipe copy; CHECK(decode(bytes,copy));
    a.generate(copy,131,127,jobs);CHECK(a.digest()==b.digest());
    bytes[8]^=1; CHECK(!decode(bytes,copy));
    std::vector<uint8_t> ref(87*81*3);
    for(size_t i=0;i<ref.size();++i) ref[i]=uint8_t((i*187u+i/99)%231);
    CHECK(r.learn(ref,87,81)); CHECK(!r.learn({},87,81));
    r.patchMix=.8f; auto patch=encode(r); CHECK(patch.size()<32768);CHECK(decode(patch,copy));
    a.generate(r,131,127,jobs); b.generate(copy,131,127,jobs);CHECK(a.digest()==b.digest());
    CHECK(a.checkMaterial().ok()); CHECK(std::abs(evaluate(r,.25f,.5f)-evaluate(r,1.25f,-.5f))<1.e-5f);
    auto s=substrate({.98f,1.2f,-.2f},.0f,.73f,.76f);
    for(int i=0;i<3;++i) CHECK(s.diffuse[i]>=0 && s.f0[i]>=0 && s.diffuse[i]+s.f0[i]<=1.00001f);
    float ramp[]={.1f,.2f,.3f,.1f,.2f,.3f,.1f,.2f,.3f};
    CHECK(scharr(ramp,3,3,1,1,1).x<0);
    float down[]={.1f,.1f,.1f,.2f,.2f,.2f,.3f,.3f,.3f};
    CHECK(scharr(down,3,3,1,1,1).y<0);
}
int main(){
    Jobs jobs(4),one(1);
    Arena a(4096); auto* v=a.take<float>(256); CHECK(v && (uintptr_t(v)%64==0)); CHECK(a.peak()==1024);
    CHECK(!a.take<float>(10000)); a.reset(); CHECK(a.take<float>(1)==v);
    std::array<std::atomic<int>,2017> calls{};
    for(int j=0;j<6;j++)jobs.run(calls.size(),[&](size_t i){calls[i].fetch_add(1);});
    for(auto& n:calls)CHECK(n==6);
    topology(); fields(jobs); textures(jobs);
    auto r=example::bust(0x71728394abcde047ULL); auto bytes=encode(r); CHECK(bytes.size()<32768);
    GeoRecipe copy; CHECK(decode(bytes,copy)); CHECK(encode(copy)==bytes);
    auto corrupt=bytes; corrupt.back()^=2; CHECK(!decode(corrupt,copy));
    Geometry g,c; g.build(r,jobs); auto t=audit(g.mesh); CHECK(t.closed()); CHECK(g.mesh.faces()>=250000);
    CHECK(g.mesh.bytes()<(256u<<20)); c.build(copy,one); CHECK(g.mesh.digest()==c.mesh.digest());
    g.build(r,jobs); CHECK(g.stats.rebuilt==0);
    auto altered=example::bust(r.seed,1.08f);g.build(altered,jobs);
    CHECK(g.stats.rebuilt>0 && g.stats.rebuilt<altered.parts.size());
    c.build(altered,one); CHECK(c.mesh.digest()==g.mesh.digest());
    auto budget=example::bust(r.seed,1,true,example::gameDetail);
    Geometry lod;CHECK(lod.build(budget,jobs));CHECK(audit(lod.mesh).closed());
    CHECK(lod.mesh.faces()>=250000&&lod.mesh.faces()<260000);
    CHECK(!g.layoutChanged&&!g.dirty.empty());
    CHECK(g.build(r,jobs));CHECK(!g.layoutChanged);
    CHECK(g.build(budget,jobs));CHECK(g.layoutChanged&&g.mesh.digest()==lod.mesh.digest());
    auto bare=example::bust(r.seed,1,false);
    Geometry plain;CHECK(plain.build(bare,jobs));CHECK(audit(plain.mesh).closed());
    auto changed=example::bust(r.seed+1);CHECK(c.build(changed,jobs));
    Geometry full;CHECK(full.build(changed,one));CHECK(full.mesh.digest()==c.mesh.digest());
    std::printf("tests=%s failures=%d vertices=%zu faces=%zu open=%u nonmanifold=%u bowties=%u degenerate=%u recipe=%zu\n",
        failures?"FAIL":"PASS",failures,g.mesh.size(),g.mesh.faces(),t.boundary,t.nonManifold,t.bowties,t.degenerate,bytes.size());
    return failures?1:0;
}
