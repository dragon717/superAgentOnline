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
static void movingTrim(const rig::Mesh& source,int id,const State& state){
    // Check the real articulated batch, after the rigid islands are removed.
    auto batch=rig::splitRigid(source)[0];rig::Mesh visible;
    for(auto index:batch.originals)visible.v.push_back(source.v[index]);
    visible.indices=std::move(batch.indices);
    rig::Trim trim;trim.bind(visible);
    if(id==1){assert(trim.cloth.empty());return;}
    const auto& actor=state.beasts[id];
    const rig::Pose reference(actor,state.time());
    const V wind=actor.side()*3.6+actor.axis*.37;
    for(int step=0;step<=60;++step)trim.advance(reference,step/60.,wind,.27);
    int counts[3]{};
    std::vector<V> delta(visible.v.size());std::vector<bool> changed(visible.v.size());
    double maximum=0.;
    for(auto& group:trim.cloth){
        using Sheet=rig::Trim::Sheet;
        ++counts[group.kind];
        assert(group.panel.steps==61&&group.panel.neural.accepted);
        unsigned anchored=0,free=0;
        double travel=0.;
        group.transfer([&](unsigned i,rig::Trim::Output result){
            assert(!changed[i]);
            changed[i]=true;delta[i]=result.offset;
            assert(std::isfinite(length(result.spin)));
            travel=std::max(travel,length(result.offset));
        });
        for(auto& mark:group.skin){
            if(mark.v==0){++anchored;assert(length(delta[mark.vertex])==0.);}
            else if(length(delta[mark.vertex])>.0001)++free;
        }
        std::printf("Tide %d anchor %u free %u delta %.2f mm\n",int(group.kind),anchored,free,1000.*travel);
        assert(anchored&&free&&travel>.001);
        maximum=std::max(travel,maximum);
        assert(travel<group.scale*group.panel.fit.play+.0001);
        for(auto k:group.skin)assert(group.kind==Sheet::Beard?
            visible.v[k.vertex].ids[0]==5:rig::ribbon(visible.v[k.vertex]));
    }
    assert(counts[0]==1&&counts[1]==6&&counts[2]==4);
    trim.advance(reference,1.,-wind,0.);
    for(auto& group:trim.cloth){
        assert(group.panel.steps==61);
        group.transfer([&](unsigned i,rig::Trim::Output result){assert(length(delta[i]-result.offset)<1.e-8);});
    }
    for(int frame=61;frame<=260;frame++)trim.advance(reference,frame/60.,{},.0);
    double released=0.;
    for(const auto& group:trim.cloth)group.transfer([&](unsigned,rig::Trim::Output result){
        released=std::max(released,length(result.offset));
    });
    assert(released<maximum*.6);
    trim.advance(reference,.03,{},0.);
    for(auto& group:trim.cloth)assert(group.panel.steps==1);
    trim.reset();
    for(auto& group:trim.cloth)assert(group.output.empty()&&group.panel.steps==0);
    std::printf("PASS attached beard, six pennants, four silk tabs, after gust %.2f mm\n",1000.*released);
}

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
        movingTrim(asset,id,poses[0]);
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
