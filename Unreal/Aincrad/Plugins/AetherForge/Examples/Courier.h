#pragma once
#include "Bust.h"
#include "af/Expression.h"

namespace af::example {
// Art-facing controls. Precise joint locations, cuts and tessellation stay
// internal. AFG stores the resulting declarative parts, not baked vertices.
struct Courier {
    static constexpr float preview=.405f;
    Figure body{};
    float ponytail=1.f;
    bool hair=true;
    uint64_t seed=0x8a575f0ab3f16c31ULL;
    GeoRecipe build(float density=1)const{
        if(!body.valid()||!(ponytail>=.65f&&ponytail<=1.28f)||!(density>=.40f&&density<=1))return {};
        return bust(seed,ponytail,hair,density,&body);
    }
};

// A live actor has a neutral mesh and one signed, pre-bound expression.
// Returning to neutral before a structural edit protects the incremental
// geometry cache from retaining an expression in untouched components.
class CourierInstance {
    Geometry geometry;
    Expression expression;
    float value=0;
public:
    bool prepare(const Courier& recipe,Jobs& jobs,float density=Courier::preview){
        auto parts=recipe.build(density);
        if(!parts.valid())return false;
        if(value&&!pose(0))return false;
        if(!geometry.build(parts,jobs))return false;
        if(geometry.stats.rebuilt)expression.bind(geometry.mesh);
        return true;
    }
    bool pose(float mood){
        if(!expression.evaluate(mood,geometry.mesh))return false;
        value=std::clamp(mood,-1.f,1.f);
        return true;
    }
    const MeshBuffer& mesh()const{return geometry.mesh;}
};
}
