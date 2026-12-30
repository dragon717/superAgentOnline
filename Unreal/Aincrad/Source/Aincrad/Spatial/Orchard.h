#pragma once
#include "Space.h"

namespace ain::orchard {
// Reserve the market interval between the drain (.874) and lights (.895).
// Encode it inside the normal 0..1 tone so the region format is unchanged.
enum class Finish { Red, Ochre, Green, Peel, Stem, Leaf, Count };
constexpr double base=.876, step=.0028;
static_assert(base>.874&&base+step*int(Finish::Count)<.895);
inline double tone(Finish type,double light){
    return base+step*(int(type)+std::clamp(light,.025,.975));
}
inline bool fruit(double value){return value>=base&&value<base+int(Finish::Count)*step;}
inline Finish band(double value){return Finish(int((value-base)/step));}
struct Pigment {V linear;double rough;};
inline Pigment surface(double value){
    constexpr Pigment palette[]={
        {{.481,.045,.027},.46},{{.702,.226,.033},.59},{{.279,.367,.064},.53},
        {{.595,.424,.064},.57},{{.132,.061,.023},.84},{{.059,.156,.043},.72}};
    const double stripe=(value-base)/step;
    auto color=palette[int(stripe)];
    color.linear=color.linear*(.54+.94*(stripe-int(stripe)));
    return color;
}
} // namespace ain::orchard
