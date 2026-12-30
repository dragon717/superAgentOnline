#include "Storm.h"
#include "Play.h"
#include "SpellAim.h"
#include "SpellWind.h"
#include "ResidentMarks.h"
#include "StormBreak.h"
#include "PlaneCut.h"
namespace ain::play {
namespace {
V aimDirection(const Session& s,const Command& c){
    if(c.hasRay && std::abs(length(c.ray)-1)<.1)return unit(c.ray);
    return s.aim();
}
V aimStart(const Session& s,const Command& c){
    if(c.hasRay && length(c.rayOrigin-s.head())<1.74)return c.rayOrigin;
    return s.head();
}
V castSource(const Session& s,const Command& intent){
    const auto& hand=s.hand[s.dominant];
    if(intent.physical && intent.gripped)return intent.muzzle;
    if(s.magic==5 && hand.valid && !hand.hasJoints && !hand.controller)
        return desktopStaffGrip(hand.grasp,s.dominant,s.attack.charge)+desktopStaffAxis(hand.grasp.r,s.dominant)*.436;
    if(s.magic==9){
        if(hand.valid)return hand.grasp.p+Z*.115;
        return s.head()+axes(s.player.yaw,s.player.pitch).world({.172,.51,-.112});
    }
    if(hand.valid)return hand.grasp.p;
    return s.head()+axes(s.player.yaw,s.player.pitch).world({.27,.46,-.20});
}
V target(const Session& s,V start,V dir,double reach){
    if(s.magic==5){
        V resident{};
        if(people::town::intercept(s,start,dir,s.trace(start,dir,reach).distance,resident))return resident;
    }
    if(s.useSpatialCombat)return spellAim(s,start,dir);
    Hit hit=s.trace(start,dir,reach);
    if(hit.kind!=Species::None)return hit.at;
    return flat(start+unit(flat(dir))*std::min(11.4,reach));
}
}
void Session::aggroBoar(){
    if(sim.boar.phase!=Phase::Graze)return;
    auto& b=sim.boar;b.phase=Phase::Approach;b.timer=.69;b.struck=false;
    if(length(flat(feet()-b.p))>.05)b.facing=unit(flat(feet()-b.p));
    emit(Sound::Alert,b.p,.56);
}
void Session::fistContact(V from,V to,double speed){
    auto& b=sim.boar;
    if(cooldown>0 || speed<.82 || speed>13. || !std::isfinite(speed) || !hasTracking ||
       !canPlay() || stopped || kept.fruit.hand==dominant ||
       attack.index>=0)return;
    const V travel=to-from;
    if(!(length(travel)>.0001 && length(travel)<.39 && length(to-head())<1.41))return;
    auto contact=trace(from,unit(travel),length(travel)+.065);
    if(contact.kind==Species::Solid || contact.kind==Species::Box || contact.kind==Species::Fruit){
        impactWorld(contact.at,travel,.34,.13+.29*sat(speed/6.));
        cooldown=.19;return;
    }
    if(b.phase==Phase::Down || b.phase==Phase::Lost)return;
    // Test the moving knuckles against the shoulder, cheek and snout. A
    // punch cannot reach across a wall or create a sword wound.
    const V front=unit(flat(b.facing));
    V impact{};double best=1.e6;
    for(int i=0;i<5;i++){
        const double offset[]={-.41,-.14,.17,.48,.70};
        const double height[]={.63,.71,.73,.67,.56};
        const double radius[]={.396,.453,.483,.378,.237};
        V centre=b.p+front*offset[i]+Z*height[i];
        V nearest=closest(centre,from,to);
        const double d=length(nearest-centre);
        if(d>radius[i]+.068 || d>best || dot(unit(travel),unit(centre-from))<-.04)continue;
        auto cover=trace(head(),nearest-head(),std::max(.02,length(nearest-head())-.04));
        if(cover.kind==Species::Ruin||cover.kind==Species::Wood||cover.kind==Species::Box||cover.kind==Species::Solid)continue;
        impact=nearest;best=d;
    }
    if(best>1.)return;
    aggroBoar();
    const double strength=sat((speed-.82)/3.7);
    const V push=length(flat(travel))>.001?unit(flat(travel)):unit(flat(b.p-feet()));
    wound(8.+12.*strength,b.p,.3,false,push*(.52+1.37*strength));
    b.stun=std::max(b.stun,.071+strength*.17);
    b.reaction=.47;b.force=.61+.32*strength;
    V side=cross(b.facing,Z);
    const double tangent=dot(push,side);
    b.sideImpulse=std::clamp(tangent*1.22+(dot(impact-b.p,side)>0?.51:-.51),-.98,.98);
    hitPause(impact,.024+.025*strength);cooldown=.285;
    for(auto it=events.rbegin();it!=events.rend() && elapsed-it->time<.001;++it){
        if(it->cue==Sound::Hit){it->pos=impact;it->dir=-unit(travel);it->id=-11;break;}
    }
}
void Session::physicalHit(V from,V to,double speed){
    if(cooldown>0 || speed<=1.55 || speed>18. || !canPlay() ||
        stopped || equipped!=Tool::Sword || kept.fruit.hand==dominant || attack.index>=0)return;
    const auto& grip=hand[dominant];
    V animal=sim.boar.p+Z*.714;
    // Hit the swept blade, including both ends of the shaft.
    const bool living=sim.boar.active() || sim.boar.phase==Phase::Graze;
    bool hit=living && length(closest(animal,from,to)-animal)<.76;
    Hit surface=trace(from,unit(to-from),length(to-from)+.041);
    if(grip.valid){
        V guard=grip.grasp.p;
        if(living && length(closest(animal,guard,to)-animal)<.51)hit=true;
        Hit shaft=trace(guard,unit(to-guard),length(to-guard)+.035);
        if(shaft.kind!=Species::None)surface=shaft;
    }
    if(surface.kind==Species::Solid || surface.kind==Species::Box || surface.kind==Species::Fruit){
        impactWorld(surface.at,to-from,.62,.19+sat(speed/7.)*.96);
        hitPause(surface.at,.041);cooldown=.26;
    }else if(surface.kind==Species::Ruin || surface.kind==Species::Wood){
        area(Element::Physical,surface.at,.68,sat(speed/7.),unit(to-from),surface.id);
        hitPause(surface.at,.054);cooldown=.37;
    }else if(surface.kind==Species::Splint){
        if(chop(surface.at,to-from,surface.id))hitPause(surface.at,.044);
        cooldown=.37;
    }else if(hit){
        aggroBoar();
        V contact=closest(animal,from,to);
        wound(27.,animal,.16,false,unit(flat(to-from))*.69);
        swordContact(contact,to-from,sat(speed/6.));
        cooldown=.37;
    }else if(surface.kind==Species::Water){
        sim.waterMotion.strike(surface.at,surfaceAt(surface.at),unit(to-from)*speed,.085,.95,ain::water::Cause::Blade,sim.now);
        emit(Sound::Splash,surface.at,.41);cooldown=.24;
    }
}
void Session::strikeMeteor(const Bolt& bolt){
    double span=length(bolt.end-bolt.start);
    Hit h=trace(bolt.start,bolt.end-bolt.start,span+.08);
    V p=h.kind==Species::None?bolt.end:h.at;
    area(Element::Meteor,p,2.5+.88*bolt.power,bolt.power,unit(bolt.end-bolt.start),bolt.index);
}
void Session::strikeBeat(int k){
    int index=attack.index;
    V dir=attack.direction;
    V at=attack.target;
    const double force=attack.charge;
    if(index==0){
        bool contact=false;
        auto& b=sim.boar;
        V sight=flat(b.p-feet());
        const double reach=2.80+sat(force)*.39;
        const double strength=std::max(.22,sat(force));
        V nearHead=head()-Z*.28;
        Hit h=trace(nearHead,unit(attack.cursor),reach);
        if(h.kind==Species::Splint)contact=chop(h.at,dir,h.id);
        if(h.kind==Species::Solid || h.kind==Species::Fruit || h.kind==Species::Box){
            impactWorld(h.at,dir,.77,.22+.92*strength);contact=true;
        }
        if(h.kind==Species::Wood || h.kind==Species::Ruin){
            area(Element::Physical,h.at,.76,strength,dir,h.id);
            contact=true;
        }
        if(b.active() && dot(unit(sight),dir)>=.30 && length(sight)<=reach && std::abs(b.p.z-feet().z)<1.68){
            Hit path=trace(nearHead,unit(b.p+Z*.7-nearHead),reach+.62);
            if(path.kind==Species::Boar){
                wound(force>.58?46.+force*22.:27.,b.p,.22,false,dir*(.89+force));
                swordContact(path.at,attack.firstRay,force);
                contact=true;
            }
        }
        if(h.kind==Species::Water){
            sim.waterMotion.strike(h.at,surfaceAt(h.at),dir*3.-Z*1.46,.16,.85,ain::water::Cause::Blade,sim.now);
            emit(Sound::Splash,h.at,.37);contact=true;
        }
        // The swing was heard at release. Keep the miss for gameplay and replay only.
        if(!contact)emit(Sound::Miss,nearHead+dir*.62,.48,index);
        return;
    }
    auto cue=[&](Sound type,double level){emit(type,at,level,index,art(index).element,dir);};
    const double priorHealth=sim.boar.hp;
    switch(index){
        case 1:
            area(Element::Gust,at+Z*.51,3.14,.2074,dir,101);
            wound(14.64,at,3.14);cue(Sound::Swipe,.73);break;
        case 2:
            area(Element::Gust,at+Z*.51,1.71,.34,dir,102);
            wound(24,at,1.71);cue(Sound::Arc,.81);break;
        case 3:
            area(Element::Gust,at,4.983,1.24,Z,103);
            wound(43.,at,4.46,false,dir*2.2);cue(Sound::Rumble,.85);break;
        case 4:
            if(k==0){area(Element::Physical,at,1.7,.23,Z,104);wound(11.,at,2.01);cue(Sound::Rumble,.35);}
            else {area(Element::Meteor,at,5.36,.82,Z,104);wound(36.,at,4.64,false,dir*3.8);}
            break;
        case 5:
            area(Element::Fire,at,2.34,.521,dir,105);wound(23.378,at,4.70);break;
        case 6:
            area(Element::Water,at,1.18+1.84*(.53+k*.27),.53+k*.27,dir,106);wound(16.,at,2.76);break;
        case 7:
            at=attack.origin+dir*(1.59+.73*k);
            area(Element::Frost,at,1.28,.72,dir,107);
            wound(5.3,at,1.18,true);break;
        default:break;
    }
    if(sim.boar.hp<priorHealth)swordContact(at+Z*.72,cross(dir,Z)*(k%2?-1.:1.),.74);
}
void Session::stepAttack(double dt){
    if(attack.index<0 || attack.tool!=Tool::Sword || attack.casting)return;
    const auto& spec=art(attack.index);
    attack.age+=dt;
    while(attack.nextBeat<spec.count && attack.age+1e-8>=spec.beats[attack.nextBeat]){
        strikeBeat(attack.nextBeat);
        ++attack.nextBeat;
    }
    if(attack.age>=spec.duration)attack={};
}
void Session::clearSpellMotion(){
    cutPause=0;
    auto clear=[](Sim& world){
        world.wells.clear();world.heldWell={};world.cleave={};world.wind={};
        for(auto& body:world.residents)body.wind={};
    };
    clear(sim);
    // A tracking interruption must not re-arm a delayed impulse on rewind.
    for(auto& frame:history)clear(frame.world);
}
void Session::attract(const Singularity& well,double dt){
    const double closing=sat(well.age/Singularity::collapse);
    const double radius=well.radius();
    const auto pull=[&](V p,V& velocity,V& spin,double mass){
        const V toward=well.center-p;
        const double dist=length(toward);
        if(dist>=10.6)return false;
        const V inward=unit(toward);
        // Spiral down to a finite orbit instead of bouncing through the centre
        // on every step. Collapse removes the orbit before the outward kick.
        const V round=unit(cross(inward,Z));
        const double orbit=radius*(1.04+.24*mass);
        const double radialSpeed=std::clamp((dist-orbit)*3.8,-3.,11.);
        const double speed=(1.-closing)*(1.3+2.4*smooth(well.held/.7));
        const V desired=inward*radialSpeed+round*speed;
        const double response=(2.4+closing*7.)*(1.-.76*dist/10.6)/std::max(.55,mass);
        velocity=clampLength(velocity+(desired-velocity)*(1.-std::exp(-dt*response))+Z*(9.81*dt),15.);
        spin=unit(cross(velocity,X)+Z*.44)*(1.2+1.5*closing);
        return true;
    };
    for(auto& b:sim.blocks){
        if(!b.free){
            double strength=1.-length(b.position-well.center)/10.6;
            if(strength<=0 || closing>0)continue;
            b.integrity-=dt*strength*3.5/std::max(.38,b.mass);
            if(b.integrity>0.)continue;
            b.free=true;
        }
        if(pull(b.position,b.velocity,b.spin,b.mass)){
            b.carrier=-1;
            b.resting=false;
            // Compress captured matter continuously as it approaches the
            // shadow. The same size drives drawing, contact and picking.
            const double d=length(b.position-well.center)/std::max(.08,well.fullRadius());
            b.scale=std::min(b.scale,.07+.93*smooth((d-.87)/1.32));
        }
    }
    for(auto& f:sim.breakage.pieces)if(pull(f.p,f.v,f.spin,.58))f.still=false;
    for(auto& f:sim.breakage.sections)if(pull(f.p,f.v,f.spin,std::clamp(f.radius,.48,2.)))f.resting=false;
    for(auto& f:sim.debris)if(pull(f.pos,f.vel,f.spin,f.mass))f.resting=false;
    for(int i=0;i<int(sim.residents.size());i++){
        auto& body=sim.residents[i];
        if(body.dead())continue;
        const V base=people::town::mark(*this,i);
        const V waist=base+Z*.87;
        const double distance=length(waist-well.center);
        if(distance>=10.6 || well.held<.1)continue;
        body.foot=base;body.displaced=body.airborne=true;
        body.lastPull=sim.now;body.source=well.center;
        // People are pulled by the same centre but follow a tighter orbit.
        const V inward=unit(well.center-waist);
        const double speed=std::clamp((distance-.44*radius)*3.5,-1.,10.2);
        const V flow=inward*speed+unit(cross(inward,Z))*((1.-closing)*1.83);
        body.velocity=body.velocity+(flow-body.velocity)*(1.-std::exp(-dt*(4.5+3.*closing)))+Z*(9.81*dt);
        if(distance<radius*1.47+.42 && sim.now-body.lastHit>.48)
            hurtResident(i,6.+5.*well.power(),well.center,{},Element::Vortex);
    }
    tearMatter(well,dt);
}
void Session::tearMatter(const Singularity& well,double dt){
    const double core=well.fullRadius();
    if(core<.22 || well.held<.4)return;
    const auto count=sim.blocks.size();
    // Leave room in the v6 block table for follow-up cuts in ejected debris.
    for(size_t i=0;i<count && sim.blocks.size()<121;i++){
        auto& b=sim.blocks[i];
        if(!b.free || b.resting || storm::isPlank(b) || length(b.cut)>.1)continue;
        const double relative=length(b.position-well.center)/core;
        if(relative>=1.86)continue;
        b.stress+=dt*(1.9-relative)*6.6/std::max(.45,b.mass);
        if(b.stress<1.)continue;
        if(b.material==Material::Oak && sim.blocks.size()>118)continue;
        if(storm::breakCrate(*this,int(i),b.position,Element::Vortex)){++kept.revision;continue;}
        // Break an actual stone across its moving local frame. Each half
        // survives the burst and can be picked, cut or rewound separately.
        V n=unit(b.basis().local(well.center-b.position)+radial(i*2.4)*.72+Z*.4);
        if(length(n)<.5)n=Z;
        const auto push=b.basis().world(n);
        slice::Mesh shell[2];
        if(b.material==Material::Clay){
            // The tidal plane passes through the local centre of the pot.
            const V dir=unit(cross(n,std::abs(n.z)<.9?Z:X)),edge=unit(cross(n,dir));
            const slice::Fan plane(-dir,unit(dir-edge),unit(dir+edge));
            V hit;
            if(!slice::bisect(Block::pottery(),plane,shell,hit))continue;
        }
        b.mass*=.5;b.cut=n;b.cutOffset=0.;b.cutTime=sim.now;b.integrity=0.;
        Block other=b;
        if(!shell[0].empty()){
            b.solid=std::make_shared<const slice::Mesh>(std::move(shell[0]));
            other.solid=std::make_shared<const slice::Mesh>(std::move(shell[1]));
        }
        b.velocity=b.velocity-push*1.44;b.position=b.position-push*.018;
        other.velocity=other.velocity+push*1.44;other.position=other.position+push*.018;
        other.cut=-n;other.spin=-other.spin;other.from=other.to=-1;
        if(sim.now-sim.breakage.lastFracture>.16){
            emit(Sound::Stone,b.position,.43,int(i),Element::Vortex);
            sim.breakage.lastFracture=sim.now;
        }
        sim.blocks.push_back(other);++kept.revision;
    }
}
void Session::hurtResident(int index,double amount,V from,V impulse,Element element){
    auto& body=sim.residents[index];
    if(body.dead() || !(amount>0.))return;
    if(!body.displaced)body.foot=people::town::mark(*this,index);
    body.displaced=true;body.source=from;
    body.health=std::max(0.,body.health-amount);
    if(length(impulse)>.01){
        body.velocity=body.velocity*.2+impulse;body.airborne=true;
    }
    if(body.dead()){
        body.velocity={};body.airborne=false;
        emit(Sound::Split,body.foot+Z*.9,.59,-200-index,element);
    }else if(sim.now-body.lastHit>.32)
        emit(Sound::Hurt,body.foot+Z*.89,std::clamp(amount*.026,.23,.57),index,element);
    body.lastHit=sim.now;++kept.revision;
}
void Session::stepResidents(double dt){
    for(int i=0;i<int(sim.residents.size());++i){
        auto& body=sim.residents[i];
        if(body.dead()){
            if(sim.now+1.e-8>=body.lastHit+ResidentBody::respawnDelay){
                body={};++kept.revision;
                const auto place=people::town::home(*this,i);
                body.foot=place;
                if(length(place-feet())<24.)emit(Sound::Restore,place+Z*1.12,.31,-200-i);
            }
            continue;
        }
        if(!body.displaced)continue;
        const V home=people::town::home(*this,i);
        if(body.airborne){
            body.velocity.z-=9.81*dt;
            body.foot=body.foot+body.velocity*dt;
            const double floor=itemFloor(body.foot);
            if(body.foot.z<=floor && body.velocity.z<=0. && !body.pulled(sim.now)){
                body.foot.z=floor;
                const double speed=-body.velocity.z;
                body.airborne=false;body.landed=sim.now;body.velocity={};
                if(speed>4.)hurtResident(i,std::min(12.,(speed-4.)*1.8),body.source,{},Element::Physical);
                emit(Sound::Foot,body.foot,.40);
            }
        }else if(!body.braced(sim.now)){
            const auto delta=home-body.foot;
            const double stride=(.57+.66*body.health/100.)*dt;
            if(length(flat(delta))<=stride){body.displaced=false;body.velocity={};++kept.revision;}
            else{
                body.velocity=unit(flat(delta))*(stride/dt);
                body.foot=body.foot+body.velocity*dt;
                body.foot.z=itemFloor(body.foot);
            }
        }
    }
}
void Session::stepWells(double dt){
    for(auto& well:sim.wells){
        const double old=well.age;
        well.age+=dt;
        if(old>=Singularity::collapse)continue;
        if(well.age+1.e-9<Singularity::collapse){attract(well,dt);continue;}
        well.age=std::max(well.age,Singularity::collapse);
        // Physics is reversible. Audio is emitted once, even across a rewind.
        if(well.id>lastBurst){
            lastBurst=well.id;
            emit(Sound::Rumble,well.center,.83,5,Element::Vortex);
        }
        area(Element::Vortex,well.center,10.,well.power(),Z,5);
        auto kick=[&](V p,V& velocity,bool& still){
            const V out=p-well.center;
            const double d=length(out);
            if(d>10.)return;
            velocity=velocity*.18+unit(out+Z*.28)*((7.+5.*well.power())*(1.-.067*d));
            still=false;
        };
        for(auto& f:sim.breakage.pieces)kick(f.p,f.v,f.still);
        for(auto& f:sim.breakage.sections)kick(f.p,f.v,f.resting);
        for(auto& f:sim.debris)kick(f.pos,f.vel,f.resting);
        for(int i=0;i<int(sim.residents.size());i++){
            if(sim.residents[i].dead())continue;
            const V out=people::town::mark(*this,i)+Z*.87-well.center;
            const double distance=length(out);
            if(distance>=10.)continue;
            const double force=(1.-distance*.076)*(.6+.4*well.power());
            V outward=unit(flat(out));
            if(length(outward)<.5)outward=radial(i*2.4);
            hurtResident(i,24.*force,well.center,(outward*5.7+Z*3.3)*force,Element::Vortex);
        }
    }
    sim.wells.erase(std::remove_if(sim.wells.begin(),sim.wells.end(),[](const Singularity& well){
        return well.age>=Singularity::collapse+Singularity::embers;
    }),sim.wells.end());
}
void Session::stepTools(const Command& cmd,double dt,bool edges){
    if(mode==Entry::Field && !stopped && !reversingTime() && cutPause<=0){
        sim.wind.endChannel();
        stepWorldMagic(dt);
    }
    V direction=aimDirection(*this,cmd),p=aimStart(*this,cmd);
    if(edges && cmd.cancel){cancel();return;}
    if(edges && cmd.choose>=0){
        cancel();
        if(cmd.book==Tool::Sword)technique=std::clamp(cmd.choose,0,8);
        if(cmd.book==Tool::Spell)magic=std::clamp(cmd.choose,0,9);
        equipped=cmd.book;page=Page::Hidden;
        if(!cmd.press)emit(Sound::Touch,head()+direction*.6,.29,cmd.choose);
    }
    if(!canPlay() || equipped==Tool::Palm || kept.fruit.hand==dominant || waitingRelease)return;
    bool rayCut=(equipped==Tool::Sword && technique==8) || (equipped==Tool::Spell && magic==8);
    if(rayCut && (cmd.physical || cmd.source==InputType::Desktop)){
        // One actual sweep defines a cutting plane through the selected ray.
        // No first press, second press, draw state or artificial time stop.
        const bool direct=cmd.physical?cmd.oneCut && cmd.gripped:cmd.press;
        if(edges && direct && cooldown<=0 && !stopped){
            const auto sweep=cmd.physical?cmd.cutAlong:axes(player.yaw,player.pitch).world({dominant==right?.36:-.36,0,-.094});
            V edge=sweep-direction*dot(sweep,direction);
            if(length(edge)>.015 && std::isfinite(dot(edge,edge))){
                const double width=std::clamp(.16+length(edge)*.38,.225,.54);
                edge=unit(edge);
                split(p,unit(direction-edge*width),unit(direction+edge*width),.43);
                emit(Sound::Swipe,cmd.physical?cmd.muzzle:castSource(*this,cmd),.65,-8,Element::Cleave,edge);
                cooldown=.38;
            }
        }
        return;
    }
    if(rayCut){
        if(edges && cmd.press){
            if(!attack.cutReady){
                attack={};attack.index=8;attack.tool=equipped;
                wasStopped=stopped;stopped=true;attack.cutReady=true;
                emit(Sound::Stop,head(),.57,8);return;
            }
            attack.drawing=true;attack.firstRay=direction;attack.origin=p;
            attack.current=direction;emit(Sound::Charge,p,.51,8);
        }
        if(attack.drawing)attack.current=direction;
        if(edges && cmd.release && attack.drawing){
            split(attack.origin,attack.firstRay,attack.current);
            stopped=wasStopped;attack={};
        }
        return;
    }
    if(edges && cmd.press && cooldown<=0 && attack.index<0 &&
       (!stopped || (equipped==Tool::Spell&&magic==7))){
        attack={};attack.index=equipped==Tool::Spell?magic:technique;attack.tool=equipped;
        attack.direction=unit(flat(direction));
        if(length(attack.direction)<.01)attack.direction=heading(player.yaw);
        attack.cursor=direction;
        attack.origin=feet();
        if(equipped==Tool::Sword){
            auto& spec=art(technique);
            V goal=attack.origin+attack.direction*spec.reach;
            Hit h=trace(feet()+Z*1.1,attack.direction,spec.reach);
            attack.target=h.kind==Species::None?goal:flat(h.at);
            attack.casting=technique==0;
            if(technique>0){
                cooldown=spec.duration;
                if(useSpatialCombat){
                    // Approach ends at the beat. The point of impact remains
                    // fixed in the world even if the player meets an obstacle.
                    constexpr double advance[]={0,.51,3.23,1.84,.57,2.19,1.18,1.35};
                    lunge=attack.direction*std::min(advance[technique],std::max(0.,length(flat(attack.target-feet()))-.51));
                    lungeSpan=std::max(.17,spec.beats[0]*.67);lungeAge=-spec.beats[0]*.31;
                    if(std::abs(dot(lunge,heading(player.yaw+pi*.5)))>1.10 || dot(lunge,heading(player.yaw))<-.93){
                        bodyMove=technique;bodyAge=0;bodySpan=spec.duration;
                        bodyStart=feet();bodyYaw=std::atan2(attack.direction.x,attack.direction.y);
                    }
                }
            }
            if(technique>0)emit(Sound::Charge,head()+direction*.61,.47,technique,spec.element);
        }else{
            attack.casting=true;
            attack.channel=cmd.guard;
            attack.origin=castSource(*this,cmd);
            attack.target=cmd.worldPin?cmd.pinnedTarget:target(*this,p,direction,spell(magic).reach);
            attack.current=attack.target;
            // Keep the anchor in the player's field of view at short range.
            // The original 6.3 m lift is retained for distant casts.
            if(magic==5){
                const double range=length(flat(attack.target-p));
                attack.lift=std::clamp(range*.14,.36,6.3);
                attack.magnification=std::clamp(range*.196,.15,4.1);
                // Establish a world plane once. Walking round or above the
                // lens then reveals the other face, without turning the disk.
                const double tilt=std::clamp(std::atan2(attack.target.z+attack.lift-p.z,range)+.106,-.68,.68);
                attack.direction=unit(Z-attack.direction*std::tan(tilt)-cross(attack.direction,Z)*.109);
            }
            emit(Sound::Charge,attack.target,.53,magic,spell(magic).element);
        }
    }
    if(attack.index<0 || !attack.casting)return;
    attack.charge+=dt;
    if(attack.tool==Tool::Spell)attack.origin=castSource(*this,cmd);
    if(attack.tool==Tool::Sword){
        if(edges && cmd.release){
            attack.casting=false;
            attack.charge=sat(attack.charge/1.14);
            attack.direction=unit(flat(direction));attack.cursor=direction;
            // Keep the same travel vector through contact, recoil and recovery.
            attack.firstRay=cross(attack.direction,Z)*(sim.boar.wounds%2==0?-1.:1.)-Z*.56;
            // 普通近战挥剑可砍击面前活树（蓄力>=0.55一刀断干，否则两刀砍倒），露出偏心年轮断面。
            for(auto& tr:sim.trees){
                if(tr.severed)continue;
                const V toTree=flat(tr.rootPos-feet());
                const double dist=length(toTree);
                if(dist>3.4 || (dist>.1 && dot(unit(toTree),attack.direction)<.32))continue;
                ++tr.hitCount;
                tr.stumpShake=1.0;
                emit(Sound::Timber,tr.rootPos+Z*1.1,.78,int(tr.treeId),Element::Physical,attack.direction);
                if(attack.charge>=.55 || tr.hitCount>=2){
                    flora::chopTree(tr,1.05,V{-attack.direction.x*.12,-attack.direction.y*.12,1.},attack.direction);
                }
                break;
            }
            cooldown=.42;
            emit(Sound::Swipe,head()+direction*.79,.60+.21*attack.charge,0,Element::Physical,direction);
        }
        return;
    }
    const Skill& skill=spell(magic);
    Element e=skill.element;
    double power=sat(attack.charge/1.25);
    attack.cursor=direction;
    V latest=e==Element::Vortex?attack.target:cmd.worldPin?cmd.pinnedTarget:target(*this,p,direction,skill.reach);
    if(cmd.worldPin && e==Element::Meteor){
        attack.target=attack.current=latest;
        if(length(flat(direction))>.04)attack.direction=unit(flat(direction));
    }
    // Speech previews can light the staff, but an interim transcript must
    // never alter the world. Continuous gestures retain their own controls.
    if(cmd.source==InputType::Voice && !cmd.release)return;
    if(e==Element::Time && cmd.source==InputType::Voice){
        if(edges && cmd.release){
            stopped=!stopped;attack={};rewindClock=0;
            emit(stopped?Sound::Stop:Sound::Restore,head(),.57);
        }
        return;
    }
    if(e==Element::Time){
        if(attack.charge>=.32){
            if(!attack.nextBeat){emit(Sound::Rewind,head(),.47);++attack.nextBeat;}
            rewindClock-=dt;
            if(rewindClock<=0 && !history.empty()){
                auto& prior=history.back();
                // Only free motion rewinds. Never restore eaten flesh, inventory
                // ownership or a second copy of a claimed reward.
                if(prior.loose && !kept.fruit.stowed && kept.fruit.hand<0){
                    kept.fruit.pose=prior.loosePose;kept.fruit.v=prior.looseVelocity;
                    kept.fruit.settled=prior.settled;
                }
                sim=std::move(prior.world);history.pop_back();
                rewindClock=.055;
            }
        }
        if(edges && cmd.release){
            stopped=attack.charge<.32?!stopped:false;attack={};rewindClock=0;
            emit(stopped?Sound::Stop:Sound::Restore,head(),.57);
        }
        return;
    }
    if(e==Element::Tornado)attack.current=attack.current+(latest-attack.current)*(1-std::exp(-dt*4.));
    else if(e!=Element::Meteor && e!=Element::Vortex)attack.current=latest;
    if(e==Element::Vortex || e==Element::Tornado){
        V focus=e==Element::Vortex?attack.well().center:airflow::grounded(*this,attack.current);
        const double radius=airflow::reach(attack.charge);
        sim.wind.inward=e==Element::Vortex;
        if(e==Element::Tornado){sim.wind.funnel=focus;sim.wind.charge=attack.charge;}
        if(attack.charge>.35 && attack.charge<1.08 && sim.boar.phase==Phase::Graze)
            startleBoar(flat(focus),e==Element::Vortex?9.3:7.8);
        if(e==Element::Vortex)attract(attack.well(),dt);
        else for(auto& b:sim.blocks){
            V toward=focus-b.position;
            toward.z=0;
            double dist=length(toward);
            if(dist>radius)continue;
            double pull=(1-dist/radius)*19.9/std::max(b.mass,.38);
            if(!b.free){
                b.integrity-=dt*pull*.145;
                if(b.integrity<0)b.free=true;
            }
            if(b.free){
                b.resting=false;
                V desired=unit(toward)*pull;
                desired=desired+unit(cross(toward,Z))*pull*1.9+Z*pull;
                b.velocity=clampLength(b.velocity+(desired+Z*8.)*dt,14.);
                b.spin=unit(cross(b.velocity,X))*(.66+.14*pull);
            }
        }
        attack.untilBrush-=dt;
        if(attack.untilBrush<=0){
            attack.untilBrush+=.10;
            wound(1.7,flat(focus),6.);
            if(e==Element::Vortex && attack.charge>=.55 && attack.nextBeat%3==0 &&
               !destruct::isProtectedLocalAnchor(focus)){
                // Damage is local to the core, not the full attractive field.
                // Newly detached material joins the inward stream immediately.
                const auto well=attack.well();
                impactWorld(focus,Z,well.fullRadius()*1.31+.24,.23+.16*well.power(),false,true);
            }
            if((attack.nextBeat++)%(e==Element::Vortex?9:5)==0){
                const double gain=e==Element::Vortex?.17+.21*smooth(attack.charge/1.9):.45;
                emit(Sound::Wind,focus,gain,magic,e);
            }
        }
    }
    if(e==Element::Frost || e==Element::Bloom || (e==Element::Fire && attack.channel)){
        attack.untilBrush-=dt;
        if(attack.untilBrush<=0){attack.untilBrush+=.16;
            area(e,latest,e==Element::Fire?1.44:2.4,e==Element::Fire?.36:1.,direction,e==Element::Fire?100:magic);
            if(e==Element::Bloom){
                // 持续施放繁花/生长魔法时，同步催熟附近树木并推进攀爬爬山虎藤蔓（按住 G 通道键则叠加时间催熟）。
                applyBloomGrowthAt(latest,4.4,unit(direction),.28);
                if(attack.channel)applyTimeGrowAt(latest,6.0,10.0);
            }
            if(e==Element::Fire)wound(3.8,latest,1.5);
        }
    }
    // Filling the indicator is never an implicit firing command. A second
    // gesture, trigger release or confirmed voice command releases the spell.
    if(!(edges&&cmd.release))return;
    V start=castSource(*this,cmd);
    if((e==Element::Fire && !attack.channel) || e==Element::Gust || e==Element::Water){
        if(e==Element::Water && attack.charge>=.93 && direction.z>.28){
            storm::start(*this,start,direction);
        }else{
            double delay=e==Element::Water?std::clamp(length(start-latest)/18.,.085,1.24):
                std::clamp(length(start-latest)/34.,.065,.78);
            sim.bolts.push_back({e,start,latest,power,0,delay,0,magic});
        }
    }
    if(e==Element::Frost || e==Element::Bloom)area(e,latest,2.4,1.,direction,magic);
    if(e==Element::Bloom){
        // 繁花/生长魔法释放：萌发幼树或催生沿石/树干攀爬的大片爬山虎藤蔓。
        applyBloomGrowthAt(latest,4.8,unit(direction),0.85);
    }
    if(e==Element::Meteor){
        if(attack.charge+1.e-6<1.65){
            area(e,attack.target,4.8+5.2*power,power,-Z,3);
        }else{
            // The held core is an actual point on the path to the first
            // surface. Release it from exactly the last rendered position.
            Bolt first=makeMeteor(attack,0);
            const V path=first.end-first.start;
            const Hit roof=trace(first.start,path,length(path));
            const V near=roof.kind==Species::None?flat(first.end):roof.at;
            first.start=first.start+(near-first.start)*(.54*.54);
            first.duration=.285;
            sim.bolts.push_back(first);
            for(int i:{1,2})sim.bolts.push_back(makeMeteor(attack,i));
            emit(Sound::Swipe,attack.target,.83,4,e);
        }
    }
    if(e==Element::Vortex){
        auto well=attack.well();
        well.id=serial;
        sim.wells.push_back(well);
    }
    if(e==Element::Tornado){
        const V ground=airflow::grounded(*this,attack.current);
        airflow::release(sim,ground,attack.charge);
        emit(Sound::Wind,ground,.7,6,e);
    }
    sim.wind.endChannel();
    attack={};cooldown=.171;
}
} // namespace ain::play
