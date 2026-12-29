#include "af/GeoSynth.h"
#include "af/TextureRecipe.h"
#include "Bust.h"
#include <cstdio>
#include <limits>
#define ASSERT_OK(...) do{if(!(__VA_ARGS__)){std::fprintf(stderr,"failure line %d: %s\n",__LINE__,#__VA_ARGS__);return 1;}}while(false)
int main(){
    using namespace af;
    Jobs many(6),one(1);
    NodeGraph graph;
    auto a=graph.add(NodeOp::Voronoi,3);
    auto b=graph.add(NodeOp::Simplex,6);
    auto c=graph.add(NodeOp::Mix,1,.2f,0,a,b);
    auto d=graph.add(NodeOp::Multiply,1,1.f,0,b,c);
    graph.clear();ASSERT_OK(graph.set(a,1,.23f));ASSERT_OK(graph.dirty==((1u<<a)|(1u<<c)|(1u<<d)));
    ASSERT_OK(graph.add(NodeOp::Add,1,1,0,a,31)==NodeGraph::none);
    auto source=TextureRecipe::surface(AssetKind::Monster,0xbe917004127abcd4ull);
    std::array<uint8_t,3072> ref{};
    for(size_t k=0;k<ref.size();++k)ref[k]=uint8_t(hash64(k));
    ASSERT_OK(source.learn(ref,32,32));source.patchMix=.43f;
    Texture v,s;
    for(float zoom:{.53f,1.f,1.375f,2.021f}){
        source.zoom=zoom;
        for(auto wh:{std::pair{1,1},std::pair{2,7},std::pair{17,3},std::pair{113,131}}){
            ASSERT_OK(s.generate(source,wh.first,wh.second,one,Backend::Scalar));
            ASSERT_OK(v.generate(source,wh.first,wh.second,many,Backend::Native));
            ASSERT_OK(v.digest()==s.digest()&&v.checkMaterial().ok());
        }
        for(int j=-11;j<=11;++j){
            float x=j/32.f;
            ASSERT_OK(evaluate(source,x,.09375f)==evaluate(source,x+1,-.90625f));
            float eps=1.f/1048576;
            ASSERT_OK(std::abs(evaluate(source,x,eps)-evaluate(source,x,1-eps))<.003f);
        }
    }
    source.graph=graph;source.zoom=1.05f;
    ASSERT_OK(s.generate(source,131,131,one,Backend::Scalar));
    ASSERT_OK(v.generate(source,131,131,many)&&v.digest()==s.digest());
    source.graph={};source.graph.add(NodeOp::Patch,1);source.patchMix=0;
    ASSERT_OK(v.generate(source,137,67,many)&&v.checkMaterial().ok());
    auto packet=encode(source);TextureRecipe decoded;
    for(size_t i=0;i<packet.size();i+=117)ASSERT_OK(!decode({packet.data(),i},decoded));
    source.zoom=std::numeric_limits<float>::quiet_NaN();ASSERT_OK(!source.valid());
    SDFExpr malformed;malformed.unite(.5f);
    ASSERT_OK(!malformed.valid());
    SDFExpr field;field.sphere({0,0,0},1).sphere({0,0,0},.5f).subtract(.05f)
        .box({0,0,0},{2,2,2},.2f).intersect(.09f);
    ASSERT_OK(field.valid()&&field.sample({0,0,0}).d>0&&field.sample({0,0,.78f}).d<0);
    SDFExpr curve;curve.tube({-1,0,0},{0,1,0},{1,1,0},{2,0,0},.2f,.1f,10,true);
    ASSERT_OK(curve.sample({0,1,0}).d<0);
    GeoRecipe hollow(AssetKind::Monster,369);hollow.solid(1,field,{},1.41f,64,.05f);
    Geometry solid;ASSERT_OK(solid.build(hollow,many));auto topo=audit(solid.mesh);
    ASSERT_OK(topo.closed()&&topo.components==2);
    Geometry hot,full;
    auto refBare=example::bust(17,1,false);
    ASSERT_OK(full.build(refBare,many));
    auto face=full.mesh;
    for(float length:{.65f,.75f,1.f,1.25f,1.28f}){
        auto r=example::bust(17,length);
        ASSERT_OK(hot.build(r,many));full=Geometry{};ASSERT_OK(full.build(r,one));
        ASSERT_OK(hot.mesh.digest()==full.mesh.digest());
        ASSERT_OK(audit(hot.mesh).closed());ASSERT_OK(encode(r).size()<32000);
        const size_t n=refBare.parts[0].sides*((refBare.parts[0].sections.size()-1)*refBare.parts[0].steps+1)+2;
        for(size_t i=0;i<n;++i)ASSERT_OK(af::length(face.pos(i)-hot.mesh.pos(i))==0);
    }
    auto r=example::bust(17,1);
    r.parts[0].sections[4].ry*=.98f;
    ASSERT_OK(hot.build(r,many));full=Geometry{};ASSERT_OK(full.build(r,one));ASSERT_OK(hot.mesh.digest()==full.mesh.digest());
    r.parts.back().material=17;ASSERT_OK(hot.build(r,many));ASSERT_OK(hot.layoutChanged);
    auto bytes=encode(r);GeoRecipe copy;ASSERT_OK(decode(bytes,copy)&&encode(copy)==bytes);
    std::printf("PASS graph, patches, scalar/SIMD tails, periodic zoom, shell, bare face and 5 hair settings\n");
}
