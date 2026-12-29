#include "Tide/Islands.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
using namespace ain;
using namespace ain::tide;
int main(){
    Encounter e;e.recordHistory=false;
    std::vector<State> poses;
    Order order;
    order.foot=approach;order.foot.z=bed(approach);
    order.eye=order.foot+up*eyeHeight;
    for(int i=0;i<=1440;i++){
        if(i%60==0 || i==520 || i==585)poses.push_back(e.s);
        e.advance(order);
    }
    size_t total=0,deforming=0,triangles=0;
    double peak=0.;
    for(int id=0;id<2;++id){
        std::ifstream file(id?"Art/Tide/B.mesh":"Art/Tide/A.mesh",std::ios::binary);
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(file),{});
        rig::Mesh asset;
        assert(asset.load(bytes.data(),bytes.size()));
        auto parts=rig::splitRigid(asset);
        std::vector<std::array<uint32_t,3>> generated,originals;
        const auto& a=asset.indices;
        for(size_t i=0;i<a.size();i+=3)originals.push_back({a[i],a[i+1],a[i+2]});
        total+=asset.v.size();deforming+=parts[0].originals.size();triangles+=originals.size();
        for(auto& part:parts){
            for(size_t i=0;i<part.indices.size();i+=3){
                std::array<uint32_t,3> tri{};
                for(int j=0;j<3;j++)tri[j]=part.originals.at(part.indices[i+j]);
                generated.push_back(tri);
            }
            if(part.bone<0 || part.originals.empty())continue;
            for(const auto& current:poses){
                rig::Pose pose(current.beasts[id],current.time());
                const auto& tr=pose.maps[part.bone];
                assert(std::abs(length(tr.x)-1.)<1.e-8 && std::abs(length(tr.y)-1.)<1.e-8);
                assert(length(cross(tr.x,tr.y)-tr.z)<1.e-8);
                for(auto index:part.originals){
                    auto& v=asset.v[index];
                    V p,n;v.evaluate(pose,p,n);
                    V q=rig::point(tr,{v.p[0],v.p[1],v.p[2]});
                    peak=std::max(peak,length(p-q));
                    assert(length(n-unit(rig::direction(tr,{v.n[0],v.n[1],v.n[2]})))<1.e-6);
                }
            }
        }
        std::sort(generated.begin(),generated.end());std::sort(originals.begin(),originals.end());
        assert(generated==originals);
    }
    assert(peak<.0001 && deforming<total*.5);
    std::printf("PASS triangles=%zu poses=%zu authored=%zu deforming=%zu reduced=%.2f%% peak_mm=%.6f\n",
        triangles,poses.size(),total,deforming,100.*(total-deforming)/total,peak*1000.);
}
