// A measurement fixture, not a second model. Call the same idle generator
// as the game and sample the back over the forelegs without bristles.
#include "Pelt.h"
#include <fstream>
#include <iostream>
#include <algorithm>

int main(int argc,char** argv){
    using namespace ain;
    using namespace ain::play;
    if(argc!=2)return 2;
    Model model;
    Boar animal;
    animal.p={}; animal.facing={0.,1.,0.};
    boarPose(model,animal,0.,{0.,2.,1.62});
    PigFrame frame;
    const StepShift step(-8.42);
    const Pivot pivot=visiblePivot(animal);
    if(movingPace(animal)!=Pace::Stand || pivot.angle!=0.)return 3;
    frame.rig=support(Pace::Stand,0.,0.,0.,step.offsets,step.transfer,&animal.track,&pivot);
    V mark{};
    for(int k=0;k<=192;++k){
        const V v=peltPosition(frame,.12+.27*k/192.,pi*.5);
        if(v.z>mark.z)mark=v;
    }
    const double withers=mark.z;
    std::ofstream out(argv[1],std::ios::binary);
    const double xyzMark[]={mark.x,mark.y,mark.z};
    out.write(reinterpret_cast<const char*>(xyzMark),sizeof(xyzMark));
    size_t count=0;
    for(const auto& part:model.w.parts)for(const auto& tri:part.tris){
        const double xyz[]={tri.a.x,tri.a.y,tri.a.z,tri.b.x,tri.b.y,tri.b.z,tri.c.x,tri.c.y,tri.c.z};
        out.write((const char*)xyz,sizeof(xyz));++count;
    }
    std::cout<<"Standing Bristleback, body shoulder height (m) "<<withers<<", triangles "<<count<<"\n";
    return count>0 && out.good()?0:1;
}
