// Execute FieldPawn's unmodified event consumer at both platform settings.
#include "Endpoint.h"
#include <set>

int main(){
    int tested=0;
    std::cout<<"cue,id,inPond,shared,desktop,vision,vision_no_legacy,vision_no_regular,vision_no_banks,desktop_no_legacy,desktop_no_regular,desktop_no_banks\n";
    auto trial=[&](Sound cue,int id,V position,field::Element element=field::Element::Physical){
        field::Session s;s.emit(cue,position,.65,id,element);
        std::cout<<field::cueName(cue)<<','<<id<<','<<field::inPond(position)<<','<<(element!=field::Element::Physical);
        for(int mode=0;mode<8;mode++){
            const bool desktop=mode==0 || mode>=5;
            const int bank=mode>=5?mode-3:mode;
            Endpoint p(bank<3,bank!=2 && bank!=4);
            if(desktop)for(int i=0;i<int(p.ImpactLibrary.size());i++)
                if(!field::audio::sharedImpact(i))p.ImpactLibrary[i]=nullptr;
            for(int pass=0;pass<2;pass++)if(desktop)p.regular(s);else p.vision(s);
            assert(p.calls.size()<=1 && p.Heard==s.serial);
            if(bank==4)assert(p.calls.empty());
            if(!p.calls.empty())assert(p.calls.at(s.serial).spatial==(cue!=Sound::Enter && cue!=Sound::Reveal && cue!=Sound::Dismiss && cue!=Sound::Touch));
            std::cout<<','<<p.calls[s.serial].name;tested++;
        }
        std::cout<<'\n';
    };
    for(int i=0;i<=int(Sound::Foot);i++)trial(Sound(i),27,{});
    trial(Sound::Hit,-11,{});trial(Sound::Rumble,4,{});trial(Sound::Splash,9,{-5.54,3.9,0});
    trial(Sound::Miss,0,{});trial(Sound::Edge,104,{});trial(Sound::Timber,55,{});
    trial(Sound::Swipe,-8,{},field::Element::Cleave);trial(Sound::Arc,8,{},field::Element::Cleave);
    trial(Sound::Wind,5,{},field::Element::Vortex);trial(Sound::Rumble,5,{},field::Element::Vortex);
    std::cerr<<tested<<" branch and availability cases\n";
    for(const auto& group:field::audio::families){
        if(!group.files[1])continue;
        for(bool vision:{false,true})for(int missing=-1;missing<3;missing++){
            Endpoint p;field::Session s;
            if(missing>=0)p.Library[int(group.cue)*field::audio::width+missing]=nullptr;
            std::set<std::string> unique,round;
            std::string last;
            for(int i=0;i<45;i++){
                s.emit(group.cue,{},.8,27);
                if(vision)p.vision(s);else p.regular(s);
                auto take=p.calls.at(s.serial).name;
                assert(take!=last);
                unique.insert(take);last=take;
                assert(round.insert(take).second);
                if(round.size()==(missing<0?3:2))round.clear();
                for(int j=0;j<=i%3;j++)s.emit(Sound::Foot,{},.1);
            }
            assert(unique.size()==(missing<0?3:2));
        }
    }
    for(bool breakWood:{false,true}){
        field::Session s;
        const auto first=std::find_if(s.sim.blocks.begin(),s.sim.blocks.end(),[](const auto& b){return b.material==field::Material::Oak;});
        assert(first!=s.sim.blocks.end());
        const int id=int(first-s.sim.blocks.begin());
        first->integrity=breakWood?.01:10.;
        const auto pos=first->position;
        s.area(field::Element::Physical,pos,.1,.5,field::Y,id);
        assert(first->free==breakWood);
        assert(s.events.size()==1 && s.events.front().cue==Sound::Timber && s.events.front().id==id);
        Endpoint p;p.vision(s);assert(p.calls.size()==1 && p.calls.begin()->second.name=="timber");
    }
    std::cerr<<"Single wood impact on intact and broken boxes\n";
    std::cerr<<"No adjacent repeated takes, including single missing variant\n";
}
