#pragma once
#include "Core.h"
namespace af {
struct FieldSample {float d;V3 g;};
enum class SdfOp:uint8_t {Sphere,Ellipsoid,Box,ConeSegment,Union,Intersection,Difference,Twist,Bend,End};
struct SDFExpr {
    static constexpr unsigned limit=128;
    std::vector<SdfOp> op;
    std::vector<float> ax,ay,az,bx,by,bz,r,s;
    SDFExpr& instruction(SdfOp code,V3 a={},V3 b={},float k=0,float q=0);
    SDFExpr& sphere(V3 p,float radius);
    SDFExpr& ellipsoid(V3 p,V3 radii);
    SDFExpr& box(V3 p,V3 halfSize,float bevel);
    SDFExpr& tube(V3 a,V3 b,V3 c,V3 d,float startRadius,float endRadius,int pieces,bool catmull);
    SDFExpr& unite(float blend=0);
    SDFExpr& intersect(float blend=0);
    SDFExpr& subtract(float blend=0);
    SDFExpr& twist(float radiansPerUnit);
    SDFExpr& bend(float radiansPerUnit);
    SDFExpr& end();
    bool valid()const;
    float lipschitz(float maxRadius) const;
    FieldSample sample(V3 p)const;
};
}
