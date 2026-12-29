#include "Courier.h"
#include "af/CharacterAdjuster.h"
#include "GuideFibres.h"
#include "CourierMaps.h"
#include "RoomMesh.h"
#include "ContactMap.h"
#include <iostream>
#include <sstream>
#include "af/Render.h"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string_view>
#include <unordered_set>

namespace {
int usage(){
    std::fprintf(stderr,"af_character --out DIR [--height-mm 1623] [--span-mm 1622] [--hip-ratio 0.529] [--frame 1] [--jaw 1] [--pupil-mm 58] [--ear-scale 1] [--ear-out 1] [--brow-peak 0] [--chest 1] [--soft 1] [--tail 1] [--wear base|full] [--hair on|off] [--tier preview|studio] [--mood 0] [--seed UINT64]\n");
    return 64;
}
template<class T>bool number(std::string_view s,T& value){
    auto [at,ec]=std::from_chars(s.data(),s.data()+s.size(),value);
    return ec==std::errc{}&&at==s.data()+s.size();
}
}
int main(int argc,char**argv){
    using namespace af;
    example::Courier c;
    CharacterAdjuster editor;
    auto& body=editor.body;
    std::string dest;
    float detail=1;float& mood=editor.mood;
    std::unordered_set<std::string_view> seen;
    if(argc%2!=1)return usage();
    for(int i=1;i<argc;i+=2){
        std::string_view k=argv[i],v=argv[i+1];
        if(!seen.insert(k).second)return usage();
        if(k=="--out")dest=v;
        else if(k=="--wear"&&(v=="full"||v=="base"))body.dressed=v=="full";
        else if(k=="--hair"&&(v=="on"||v=="off"))c.hair=v=="on";
        else if(k=="--tier"&&(v=="studio"||v=="preview"))detail=v=="studio"?1.f:example::Courier::preview;
        else if(k=="--seed"&&number(v,c.seed))continue;
        else{
            float value;
            if(!k.starts_with("--")||!number(v,value)||!editor.assign(k.substr(2),value))return usage();
        }
    }
    if(dest.empty()||!editor.valid())return usage();
    c.body=body;c.ponytail=editor.tail;
    if(!seen.contains("--hair"))c.hair=body.dressed;
    auto r=c.build(detail);
    if(!r.valid())return usage();
    auto packet=encode(r);GeoRecipe decoded;
    if(packet.empty()||!decode(packet,decoded)||encode(decoded)!=packet)return 65;
    Geometry g;Jobs jobs;
    auto time=std::chrono::steady_clock::now();
    if(!g.build(decoded,jobs))return 1;
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-time).count();
    auto& mesh=g.mesh;
    if(dest=="-"){
        if(!review::writeRoom(std::cout,mesh,body))return 73;
        std::ostringstream fibres(std::ios::binary);
        if(!review::fibres(fibres,decoded,mesh))return 73;
        auto hair=fibres.str();
        std::cout.write(hair.data(),std::streamsize(hair.size()));
        if(body.dressed&&!review::streamTwill(std::cout,decoded))return 73;
        return std::cout?0:73;
    }
    std::error_code ec;std::filesystem::create_directories(dest,ec);if(ec)return 73;
    std::string base=dest+"/A02";
    if(!body.dressed&&!review::contactMap(base+".sites",mesh,body))return 73;
    if(mood!=0){Expression e;e.bind(mesh);e.evaluate(mood,mesh);}
    auto check=audit(mesh);
    const auto& head=decoded.parts[0];
    size_t headCount=head.sides*((head.sections.size()-1)*head.steps+1)+2-size_t(decoded.joinedNeck());
    float floor=1.e8f,skull=-1.e8f,low=1.e8f,high=-1.e8f;
    for(size_t j=0;j<mesh.size();++j){
        V3 b=body.worldCm(mesh.pos(j));mesh.x[j]=b.x;mesh.y[j]=b.y;mesh.z[j]=b.z;
        if(j<headCount)skull=std::max(skull,b.z*10);
        low=std::min(low,b.x*10);high=std::max(high,b.x*10);floor=std::min(floor,b.z*10);
    }
    std::printf("T-pose %.2f ms  pts=%zu tris=%zu packet=%zu open=%u nonmanifold=%u reversed=%u bowties=%u degenerates=%u invalid=%u\n",
        ms,mesh.size(),mesh.faces(),packet.size(),check.boundary,check.nonManifold,check.reversed,check.bowties,check.degenerate,check.invalid);
    std::printf("height=%.3f span=%.3f floor=%.3f shoulder=%.2f hip=%.2f knee=%.2f wrist=%.2f\n",
        skull,high-low,floor,body.shoulder(),body.hip(),body.knee(),body.wrist());
    if(!check.closed()||std::abs(skull-body.heightMm)>.5f||std::abs(floor)>.5f||std::abs(high-low-body.spanMm)>.5f)return 1;
    if(!writeOBJ(base+".obj",mesh)||!writeBytes(base+".afg",packet)||!review::finishFile(base+".afc",mesh)||
       !review::fibres(dest+"/hair.afh",decoded,mesh)||(body.dressed&&!review::fabricMaps(dest+"/",r)))return 73;
    std::ofstream f(base+".json");
    f<<std::setprecision(9)<<"{\n \"character\": \"A02\", \"pose\": \"T\", \"unit\": \"mm\",\n"
     <<" \"heightMm\": "<<body.heightMm<<", \"spanMm\": "<<body.spanMm<<", \"hipRatio\": "<<body.hipRatio
     <<", \"frame\": "<<body.frame<<", \"jaw\": "<<body.jaw<<", \"pupilMm\": "<<body.pupilMm<<", \"chest\": "<<body.chest<<", \"soft\": "<<body.subcutis<<", \"mood\": "<<mood<<", \"tail\": "<<c.ponytail<<", \"hair\": "<<(c.hair?"true":"false")
     <<", \"wear\": \""<<(body.dressed?"full":"base")<<"\", \"seed\": \""<<c.seed<<"\",\n"
     <<" \"earScale\": "<<body.earScale<<", \"earProjection\": "<<body.earProjection<<", \"browPeakMm\": "<<body.browPeakMm<<",\n"
     <<" \"motion\": {\"compliance\": "<<editor.compliance<<", \"damping\": "<<editor.damping<<", \"support\": "<<editor.support
     <<", \"pressMm\": "<<editor.pressMm<<", \"pitchDeg\": "<<editor.pitchDeg<<", \"ipdMm\": "<<editor.ipdMm<<"},\n"
     <<" \"objUnit\": \"cm\", \"contactSites\": "<<(body.dressed?"null":"\"A02.sites\"")<<",\n"
     <<" \"jointsMm\": {\"hipZ\": "<<body.hip()<<", \"kneeZ\": "<<body.knee()<<", \"armZ\": "<<body.shoulder()
     <<", \"shoulderX\": "<<body.reach(117.57f)<<", \"elbowX\": "<<body.elbow()<<", \"wristX\": "<<body.wrist()<<"},\n"
     <<" \"measuredMm\": {\"crownZ\": "<<skull<<", \"floorZ\": "<<floor<<", \"span\": "<<high-low<<"},\n"
     <<" \"vertices\": "<<mesh.size()<<", \"triangles\": "<<mesh.faces()<<", \"recipeBytes\": "<<packet.size()<<"\n}\n";
    return f?0:73;
}
