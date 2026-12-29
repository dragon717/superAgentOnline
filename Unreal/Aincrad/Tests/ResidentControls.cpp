#include "Play/Interface.h"
#include "Play/InkPlan.h"
#include "People/TownLife.h"
#include <cassert>
#include <iostream>
#include <fstream>
using namespace ain;
using namespace ain::play;

template<class T>bool loadResident(const char* key,T& asset){
    std::ifstream f(std::string("Art/People/")+key+".bin",std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    return f&&asset.load(bytes.data(),bytes.size());
}
int main(){
    portrait::State untouched;
    assert(untouched.value[portrait::Hold]==0&&untouched.value[portrait::Stiffness]>0);
    untouched.hairstyle(portrait::Firm);assert(untouched.value[portrait::Hold]==94);
    untouched.hairstyle(portrait::Original);assert(untouched.value[portrait::Hold]==0);
    untouched.hairstyle(portrait::Airy);untouched.restore();
    assert(untouched.value[portrait::Hold]==0);
    Session s;Interface ui;
    s.mode=Entry::Field;s.page=Page::Hidden;s.gmOpen=true;ui.gmTab=3;
    ui.draw(s);s.elapsed+=1.;ui.draw(s);
    auto panel=[&](int id){
        for(int i=0;i<ui.count;i++)if(ui.panels[i].id==id)return ui.panels[i];
        assert(false);return Pane{};
    };
    auto tap=[&](int id){
        auto p=panel(id);const V at=ui.position(id,p.x,p.y);
        assert(ui.selectRay(s.head(),unit(at-s.head()))==id);
        assert(ui.selectTip(at)==id);
#if SAO_SPATIAL_UI
        assert(ui.adjust(id));
#else
        Command c;assert(ui.accept(c,id,InputType::Desktop,s.elapsed));
#endif
        s.elapsed+=.25;ui.draw(s);
    };
    tap(132);assert(ui.gmTab==7 && ui.count<=int(ui.panels.size()));
    for(int j=0;j<8;j++)assert(portrait::roster[j]==int(people::town::castOrder[j]));
    for(const int key:{133,134,135,142,143,144,145})tap(key);
    const int actor=ui.residents.target;
    for(int group=0;group<portrait::groups;group++){
        tap(group<6?136+group:140+group);
        for(int j=0;j<5;j++){
            int id=121+j,k=group*5+j;const auto a=panel(id);
            for(double frac:{0.,.25,.72,1.}){
                V p=ui.position(id,a.x+(2*frac-1)*a.rail.half,a.y+a.rail.y);
                assert(ui.selectRay(s.head(),unit(p-s.head()))==id);
                Command cmd;
#if SAO_SPATIAL_UI
                assert(ui.beginSlider(0,3,id));
                assert(ui.slide(cmd,p));ui.endMove();
#else
                assert(ui.pointerSlider(cmd,s.head(),unit(p-s.head()),true,true));
                ui.pointerSlider(cmd,s.head(),{},false,false);
#endif
                assert(cmd.order==Order::None);
                auto expected=portrait::channels[k].toggle?double(frac>=.5):frac;
                assert(std::abs(ui.residents.current().fraction(k)-expected)<.016);
                s.elapsed+=.22;ui.draw(s);
            }
            tap(106+2*j);tap(107+2*j);
        }
    }
    tap(142);assert(ui.residents.current().style==1);
    tap(143);assert(!ui.residents.current().value[portrait::Dynamics]);
    tap(143);assert(ui.residents.current().value[portrait::Dynamics]);
    tap(144);assert(!ui.residents.current().solveHair()&&ui.residents.current().value[portrait::Hold]==0);
    tap(138);
    assert(!ui.settingsRevision && ui.settings.roughness==.5 && ui.settings.occlusion==1.);
    for(int i=0;i<8;i++)if(i!=actor)assert(!ui.residents.actors[i].revision);
    tap(134);assert(!ui.residents.current().manual);tap(133);assert(ui.residents.target==actor);
    tap(145);assert(!ui.residents.current().manual);
    tap(79);assert(ui.gmTab==surfaceTab);tap(107);assert(ui.settings.roughness>.5);
    tap(132);tap(142);assert(ui.residents.current().mood==portrait::Smile);tap(144);
    const auto priorSettings=ui.settingsRevision;tap(168);assert(ui.gmTab==Interface::sculptTab);
    assert(ui.residents.target==actor);
    for(int i=0;i<5;++i){
        tap(170+i);
        for(int page=0;page<ui.formPages();++page){
            assert(ui.formPage==page);
            for(int j=0;j<5;++j){
                const int k=ui.formIndex(j);
                if(k<0){for(int l=0;l<ui.count;++l)assert(ui.panels[l].id!=121+j);continue;}
                const auto& spec=afedit::rows[k];const int id=121+j;
                for(double t:{0.,.37,1.}){
                    const auto a=panel(id);
                    V p=ui.position(id,a.x+(2*t-1)*a.rail.half,a.y+a.rail.y);
                    assert(ui.selectRay(s.head(),unit(p-s.head()))==id);
                    Command cmd;
#if SAO_SPATIAL_UI
                    assert(ui.beginSlider(0,3,id));assert(ui.slide(cmd,p));ui.endMove();
#else
                    assert(ui.pointerSlider(cmd,s.head(),unit(p-s.head()),true,true));
                    ui.pointerSlider(cmd,s.head(),{},false,false);
#endif
                    const double tolerance=.51*spec.step/(spec.hi-spec.lo);
                    assert(std::abs(ui.gmLevel(id)-t)<=tolerance);
                    assert(cmd.order==Order::None);
                    s.elapsed+=.1;ui.draw(s);
                }
                tap(106+j*2);tap(107+j*2);
                assert(ui.residents.current().form.value(actor,k)==spec.hi);
            }
            tap(176);
        }
        tap(175);assert(ui.formPage==ui.formPages()-1);
        assert(ui.residents.current().form.active());
        tap(177);assert(!ui.residents.current().form.active());
    }
    tap(170);tap(106);
    tap(134);assert(!ui.residents.current().form.active());
    tap(132);tap(168);tap(133);assert(ui.residents.current().form.active());
    tap(178);assert(!ui.residents.current().form.active()&&ui.settingsRevision==priorSettings);
    tap(81);assert(ui.gmTab==giantTab);
    people::town::ResidentHeads heads;assert(loadResident("ResidentHeads",heads));
    portrait::Controls state;
    auto measure=[&](int i){
        people::Mesh mesh;people::BodyPose b;
        auto role=people::town::Local(i);
        heads.models[i].apply(mesh,role,b,1.32,.45,{0,1,0},0.,state.at(i));
        double sum=0;
        for(size_t k=0;k<mesh.vertices.size();++k){
            auto& v=mesh.vertices[k];assert(std::isfinite(length(v.normal)+length(v.position)));
            sum+=dot(v.position,V{1.17,-.46,.89})*(1.+k%31);
        }
        return sum;
    };
    double original[8];for(int i=0;i<8;++i)original[i]=measure(i);
    // One colored layer must travel with the swept geometry on both LODs.
    // Sampling emitted vertices catches cases where only the slider moved.
    double maxSlip=0;int layers=0;
    for(int i=0;i<8;++i)for(bool fine:{true,false}){
        const auto& face=heads.models[i];
        const auto& part=face.detail[fine?0:1].face;
        auto render=[&](const portrait::State& pose){
            people::Mesh mesh;people::BodyPose body;
            face.apply(mesh,people::town::Local(i),body,1.,0.,{0.,1.,0.},0.,&pose,fine);
            return mesh;
        };
        portrait::State edit;edit.pose(portrait::Neutral);
        auto base=render(edit);
        edit.sculpt(i,int(afedit::Key::browPeak),1.);
        auto raised=render(edit);
        afedit::Field field(face.proportions,&edit.form,i,&face.browSurface);
        int lifted=0,vacated=0,arrived=0;
        for(size_t j=0;j<part.points.size();++j){
            const auto& q=part.points[j];const auto& chart=part.chart[j];
            auto p=q.point();afedit::vec3 local(float(p.x),float(p.y),float(p.z));
            if(q.kind==3){
                if(raised.vertices[j].position.z-base.vertices[j].position.z>.0003)++lifted;
                auto x=afedit::scalar(chart.data[4]),y=afedit::scalar(chart.data[5]),z0=afedit::scalar(chart.data[6]);
                auto d=field.evaluate(chart,{x,y,z0});
                auto gap=(y+d.y-field.skinY(x+d.x,z0+d.z))-(y-field.skinY(x,z0));
                maxSlip=std::max(maxSlip,std::abs(double(gap)));
            }else if(q.kind==0){
                auto old=base.vertices[j].color,next=raised.vertices[j].color;
                auto shift0=field.rootLayer(chart,local,{});
                if(shift0.x<-.12f&&next>old)++vacated;
                if(shift0.x> .12f&&next<old)++arrived;
            }
        }
        assert(lifted>0&&vacated>0&&arrived>0);
        edit.resetForm();auto reset=render(edit);
        for(size_t j=0;j<part.points.size();++j){
            assert(base.vertices[j].color==reset.vertices[j].color);
            assert(length(base.vertices[j].position-reset.vertices[j].position)<1.e-9);
        }
        ++layers;
    }
    assert(maxSlip<.001);
    std::cout<<"PASS registered brow pigment on "<<layers<<" resident LODs, support slip "<<maxSlip<<" mm\n";
    int changes=0;
    for(int i=0;i<8;++i){
        auto& person=state.actors[i];
        for(int k=0;k<afedit::count;++k){
            const auto& range=afedit::rows[k];
            const bool left=2*range.seed[i]>range.lo+range.hi;
            person.sculpt(i,k,left?0.:1.);
            const double value=measure(i);
            if(std::abs(value-original[i])<1.e-8){
                std::cerr<<"no native deformation: actor="<<i<<" field="<<range.id<<"\n";
                std::abort();
            }
            person.resetForm();++changes;
        }
        assert(measure(i)==original[i]);
    }
    std::cout<<"AF materialized "<<changes<<" shape controls, restore exact\n";
    int total=0;
    for(int i=0;i<8;++i){
        state.choose(i);auto& current=state.current();
        current.pose(portrait::Neutral);const auto centre=measure(i);
        for(int k=0;k<portrait::Pigment;k++){
            current.pose(0);current.set(k,80);
            assert(std::abs(measure(i)-centre)>1.e-6);++total;
        }
        for(int n=0;n<8;++n)if(n!=i)assert(measure(n)==original[n]);
        current.pose(-1);assert(measure(i)==original[i]);
    }
    std::cout<<"PASS resident GM, spatial="<<SAO_SPATIAL_UI<<", 160 rail positions, 8 identities, "<<total<<" face/iris movements, independent neighbours, natural restore\n";
}
