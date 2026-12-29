#pragma once
#include "SDFExpr.h"
#include "MeshBuffer.h"
namespace af {
struct Knot { V3 point;float width,depth; };
struct Section {float z,rx,ry,cy=0,cx=0;};
struct Profile {float radius,axial;};
// A symmetric, compactly described height detail on the front half of a loft.
struct Relief {float cx,cz,sigmaX,sigmaZ,amount;};
enum class Shape:uint8_t { Solid,Loft,Lathe,Sweep,Oval,Cap,Ring,Band,Capelet,Figure };
struct Part {
    Shape shape{};
    uint8_t material{};
    uint16_t sides{},steps{};
    V3 a{},b{},c{},d{},shellCenter{},shellRadius{};
    float radius{},tip{},aspect{1},roll{},extra{};
    uint8_t children{};float spread{};
    int16_t anchor{-1};
    std::vector<Relief> details;
    std::vector<Section> sections;
    std::vector<Profile> profile;
    SDFExpr field;
};
struct GeoRecipe {
    AssetKind owner{AssetKind::Unknown};
    uint64_t seed{1};
    std::vector<Part> parts;
    GeoRecipe()=default;
    explicit GeoRecipe(AssetKind kind,uint64_t seedValue=1):owner(kind),seed(seedValue){}
    GeoRecipe& capelet(float wearerScale,float claspRise,int resolution=48);
    GeoRecipe& solid(uint8_t mat,const SDFExpr& sdf,V3 center,float radius,int resolution,float tolerance);
    GeoRecipe& loft(uint8_t mat,std::initializer_list<Section> rings,int sides=96,int intervals=8);
    GeoRecipe& lathe(uint8_t mat,V3 p,V3 axis,std::initializer_list<Profile> rings,int sides=80);
    GeoRecipe& oval(uint8_t mat,V3 p,V3 radii,int sides=48,int steps=26,float roll=0);
    GeoRecipe& sweep(uint8_t mat,V3 p,V3 q,V3 r,V3 end,float rootRadius,float endRadius,float aspect=1,
                     int sides=16,int steps=30,float twist=0,bool catmull=false);
    GeoRecipe& spline(uint8_t mat,std::initializer_list<Knot> knots,V3 across,int sides=12,int steps=44,float roll=0);
    GeoRecipe& cap(uint8_t mat,V3 p,V3 radii,float fringe,float nape,int sides=96,int steps=44);
    GeoRecipe& ring(uint8_t mat,V3 p,V3 axis,float major,float minor,int sides=80,int steps=16);
    GeoRecipe& band(uint8_t mat,V3 center,V3 span,std::initializer_list<Profile> knots,int sides=24,int segments=60);
    GeoRecipe& sculpt(std::initializer_list<Relief> details);
    GeoRecipe& adhere(unsigned part,float taper=0);
    GeoRecipe& wisps(int count,float spread);
    GeoRecipe& comb(V3 center,V3 radii);
    GeoRecipe& project(const SDFExpr& field,float cornerTaper=0);
    void tessellate(float ratio);
    // Only an explicitly paired, uncovered figure may share its last
    // cervical ring with a portrait. Standalone components stay closed.
    bool joinedNeck()const{
        return parts.size()>1&&parts.front().shape==Shape::Loft&&parts.front().profile.size()==8&&
               parts.back().shape==Shape::Figure&&parts.back().b.y==0&&parts.back().d.x==1;
    }
    bool valid()const;
};
struct BuildStats {
    size_t sampled{},pruned{},merged{},arenaBytes{},rebuilt{},active{},rejected{};
};
struct Geometry {
    MeshBuffer mesh;
    BuildStats stats;
    struct Range {size_t vertex,vertices,triangle,triangles;};
    std::vector<Range> dirty;
    bool layoutChanged{};
    bool build(const GeoRecipe& r,Jobs& jobs);
private:
    struct Entry {uint64_t hash{};size_t first{},index{},size{},count{};uint32_t rim{},rings{};};
    std::vector<Entry> cache;
};
std::vector<uint8_t> encode(const GeoRecipe&);
bool decode(std::span<const uint8_t>,GeoRecipe&);
}
