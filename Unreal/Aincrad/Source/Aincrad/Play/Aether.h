#pragma once
// Included after legacySpell's mesh helpers and Lens.
namespace ain::play::legacySpell::aether {
// The disk keeps its world plane when the spectator moves. Only the thin
// photon ring faces the eye. Opaque fragments occlude both in the depth pass.
inline void disc(Model& g,const Singularity& well,V eye){
    const V p=well.center,view=unit(p-eye);
    const double r=well.radius(),t=well.held+well.age;
    if(r<.002 || length(view)<.5)return;
    const V side=normal(view),up=unit(cross(side,view));
    g.ball(p,{r,r,r},shade(Pupil,.063),32,16);
    if(!g.sceneLens){
        // Strong lensing folds the far side back over the shadow. Keep
        // the near limb outside the sphere but away from the viewer even
        // when the physical outer radius is larger than the eye distance.
        V u=unit(cross(view,well.axis));
        if(length(u)<.5)u=side;
        const V sky=unit(cross(u,view));
        const double distance=length(eye-p);
        const double incidence=dot(well.axis,-view);
        const double nearHeight=std::max(.037,std::abs(incidence));
        const double above=incidence<0.?-1.:1.;
        const double edge=1.-smooth((nearHeight-.14)/.67);
        auto at=[&](double x,double y,double z){
            double depth=std::clamp(z*r,-.36*distance,.36*distance);
            return p+view*depth+(u*x+sky*(above*y))*(r*(1.+depth/distance));
        };
        Face rim{g,p,u,sky,r};
        rim.arc(1.058,.019,Flare,0,1,96);
        rim.arc(1.097,.008,Lamp,0,1,96);
        for(int j=0;j<17;++j){
            const double band=j/16.,d=1.35+3.05*band,phase=3.2*t/std::pow(d,1.5)+j*2.4;
            auto lineAt=[&](double a,double y){
                const double x=d*std::cos(a),z=d*std::sin(a);
                const double ripple=.012*std::sin(4.*a+phase)+.006*std::cos(9.*a-2.*phase);
                const double bend=.51*edge*std::max(0.,std::sin(a))*std::exp(-std::abs(x)*.72);
                return at(x,z*nearHeight+bend+ripple+y,std::clamp(z,-1.19,.85));
            };
            for(int i=0;i<64;++i){
                const double a=i*circle/64.,b=a+circle/64.;
                const double heat=(1.-.66*band)*(.89+.25*std::sin(4.*a+phase));
                const int tone=heat>.84?Flare:heat>.54?Lamp:Ember;
                const double w=(.006+.086*nearHeight)*(.39+heat);
                g.quad(lineAt(a,-w),lineAt(b,-w),lineAt(b,w),lineAt(a,w),shade(tone,.26+.58*heat));
            }
            if(edge>.02){
                const double bright=(1.-band*.89)*edge;
                for(int k:{-1,1}){
                    const double spread=k>0?.60:.162;
                    const double end=1.11+spread*band;
                    Face hoop{g,p,u,sky*(above*k),r};
                    hoop.arc(end,.007*bright+.003*edge,j<2?Flare:j<7?Lamp:Ember,.016,.495,88);
                }
            }
        }
    }
    // Particle ages are analytical, including the last inward sweep on release.
    const double squeeze=well.age/Singularity::collapse;
    for(int i=0;i<288;++i){
        const double life=2.4+noise(i+608);
        const double age=wrap(well.held/life+noise(i+91))*life;
        if(age>well.held)continue;
        const double f=age/life+(1.-age/life)*squeeze;
        const double a=i*2.39996+f*(1.+4.7*f);
        const V d=radial(a);
        const V from=(d*(8.+22.*noise(i+43))+Z*(-12.7+16.*std::pow(noise(i+33),2)))*field;
        const V at=p+from*(1.-f*f);
        const double width=.032*std::sin(pi*f);
        const V velocity=unit(cross(Z,d)*(1.-f*f)*(1.+9.4*f)-unit(from)*(2.*f));
        if(i%17==0)Face{g,at,side,up,width*3.2}.rune(a,0.,1.,i,Lamp);
        else grain(g,at,velocity*(width*(3.+3.*f)),width,i%4?Lamp:Flare);
    }
}
inline void released(Model& g,const Singularity& well,V eye){
    if(well.age<Singularity::collapse){disc(g,well,eye);return;}
    const double age=well.age-Singularity::collapse;
    const V p=well.center,view=unit(p-eye),side=normal(view),up=unit(cross(side,view));
    if(age<.28){
        const double f=age/.28,peak=1.-smooth(f);
        const double size=field*(1.+5.*smooth(f))*peak;
        g.ball(p,{size,size,size*.64},shade(Flare,.9),16,8);
        Face bloom{g,p,side,up,size};
        for(int j=0;j<12;++j){
            const double a=j*pi/6.+.14;
            const V d=bloom.dir(a);
            const double len=size*(j%3?1.6:3.5);
            grain(g,p+d*(len*.58),d*(len*.58),size*.064,j%2?Glacier:Flare);
        }
    }
    if(age<Singularity::wave){
        const double radius=airflow::ring(age),w=.082*std::pow(1.-age/Singularity::wave,2);
        g.band(p,X,Y,radius,w,shade(Flare),128);
        for(int i=0;i<22;++i){
            const double a=i*circle/22+age*.32;
            g.band(p,X,Y,radius*(.942+.042*noise(i+9)),w*.51,shade(Lamp),6,a,a+.08+.18*noise(i+116));
        }
    }
    for(int i=0;i<34;++i){
        const double a=i*2.4,life=.8+.6*noise(73*i+39);
        if(age>=life)continue;
        const V c=p+(radial(a)*(10.+26.*noise(i+42))+Z*(3.*std::sin(a)))*(field*(1.-std::exp(-age)));
        Face{g,c,side,up,field}.rune(pi/2+a*.14+age,0,.47*(1.-age/life),i,i%4?Lamp:Flare);
    }
    for(int i=0;i<420;++i){
        const auto seed=unsigned(well.id)+i*137u;
        const double life=.8+1.6*noise(seed);
        if(age>=life)continue;
        const V vel=(radial(i*2.39996)*(14.+50.*noise(seed+5))+Z*(10.*noise(seed+23)-5.))*field;
        const double drag=std::exp(-.6*age),fade=1.-age/life;
        const V c=p+vel*((1.-drag)/.6)-Z*(1.5*field*age*age);
        grain(g,c,unit(vel*drag-Z*(3.*field*age))*(.23*fade),.033*fade,i%4?Lamp:Flare);
    }
}
inline void cyclone(Model& g,V p,double t,bool fire,double fade=1){
    double down=smooth((t-1.15)/.3),grow=smooth(t/1.15);
    if(grow<.001||fade<.001)return;
    auto center=[&](double h){
        return airflow::funnelAxis(p,t,h);
    };
    // Thin inflow traces skim the ground before the cloud reaches it.
    // Keep them orbiting the same axis through the whole discharge.
    const double nearFlow=smooth(t/.47)*fade*fade;
    if(nearFlow>.002)for(int i=0;i<13;++i){
        const double life=wrap(.92*t+noise(117+i));
        const double amp=nearFlow*std::sin(pi*life);
        const double phase=i*2.39996+life*(3.3+2.*noise(i+91));
        const double broad=.6+1.8*noise(67+i);
        const double rise=.18+1.48*noise(i+328);
        auto stroke=[&](double u,double side){
            const double length0=life*.74+u*.26;
            const V radial0=radial(phase+u*(.75+.93*noise(i+224)));
            const double h=.04+rise*length0*length0*nearFlow;
            const double r=.38+broad*(1.-length0)*(.48+.52*nearFlow);
            const double w=amp*(.004+.012*noise(435+i))*std::sin(pi*u);
            return center(h/16.7)+radial0*(r+side*w*.87)+Z*(side*w);
        };
        auto a=stroke(0.,-1.),b=stroke(0.,1.);
        for(int j=1;j<=9;++j){
            const auto c=stroke(j/9.,1.),d=stroke(j/9.,-1.);
            g.quad(a,b,c,d,shade(fire?Embers:Spray,.24+.59*amp));
            a=d;b=c;
        }
    }
    constexpr int N=32;
    V ring[2][N];
    // Condensation wall connects directly into the rotating cloud base.
    for(int j=0;j<=32;j++){
        const double q=j/25.,out=std::max(0.,q-1)*3.57;
        const double h=1-std::max(0.,1-q*(.46+.54*q))*down*std::sqrt(fade);
        // Bounded twist, even when a player holds the cast for minutes.
        const double spin=t*1.71-3.4*h-.64*out+.39*std::sin(5.*h-1.9*t);
        double r=(.276+.64*h+3.15*h*h+2.34*h*h*h*h+out*17+.218*(1.-smooth(h/.044)))*grow*fade;
        for(int i=0;i<N;i++){
            double a=i*circle/N+spin;
            double corr=.117*std::sin(4*a-16*h-4*t)+.064*std::cos(7*a-34*h-5*t);
            ring[j%2][i]=center(h)+radial(a)*(r*(1+corr))+Z*(out*(1.9+6*corr)+.15*std::sin(3*a-t)*h);
        }
        if(!j||(!down&&j<=25))continue;
        for(int i=0;i<N;i++){
            int k=(i+1)%N;
            double a=i*circle/N+spin;
            double light=.54+.18*std::sin(a)+.17*std::cos(4*a-26*h-4*t)+.12*noise(i*27+j/3);
            if(out>.84&&noise(i+52)<.32)continue;
            auto& lo=ring[1-j%2];auto& hi=ring[j%2];
            g.quad(lo[i],hi[i],hi[k],lo[k],shade(fire&&h<.72?Embers:Condensation,light));
        }
    }
    if(down<.01)return;
    // Sheared wisps travel up the wall and disintegrate into the canopy.
    for(int j=0;j<16;j++){
        auto tuft=[&](double f,double side){
            double h=1-down*fade*(1-(j+f*2.7)/19.);
            double a=j*2.4+t*(2.4-1.3*h)-f*2.75;
            double r=(.64+.4*h+3.37*h*h+2.58*std::pow(h,4)+.32*noise(71+j))*fade;
            return center(h)+radial(a)*r+Z*(side*(.048+.13*h)*std::sin(f*pi)*fade);
        };
        for(int i=0;i<14;i++){
            double a=i/14.,b=(i+1)/14.;
            g.quad(tuft(a,-1),tuft(b,-1),tuft(b,1),tuft(a,1),shade(fire?Ember:Condensation,.65+.21*noise(j)));
        }
    }
    for(int i=0;i<115;i++){
        double f=wrap(t*(.25+.21*noise(i+1))+noise(i+59)),h=(1-down*fade)+down*fade*f*f;
        double a=i*2.4+3.9*t-2*f*f,r=(1.32+5.4*std::pow(h,4)+noise(i+85)*2.1*(1-f))*fade;
        V d=radial(a),c=center(h)+d*r;
        double w=fade*std::sin(pi*f)*(.03+.076*noise(i+94));
        grain(g,c,(cross(Z,d)+Z*(.16+.7*f))*w*(i%4?1.2:5.),w,fire?Ember:i%4?Rough:Glacier);
    }
}
inline void dial(Model& g,const Session& s,bool reverse){
    double age=reverse?s.attack.charge-.32:s.elapsed;
    for(auto it=s.events.rbegin();!reverse&&it!=s.events.rend();++it)if(it->cue==Sound::Stop){age=s.elapsed-it->time;break;}
    double f=smooth(age/.38),turn=reverse?age*3.4:.22*(1-f);
    if(f<.001)return;
    V n=unit(flat(s.aim())),u=normal(n),v=unit(Z-n*.29);
    Face face{g,s.head()+n*7+Z*2.19,u,v,2.01*f};
    face.arc(1,.032,Carbon);face.arc(.69,.013,Carbon);
    face.c=face.c-n*.019;
    face.arc(1,.013,Ember);face.arc(.967,.004,Flare);face.arc(.69,.005,Ember);
    for(int i=0;i<60;i++){
        double a=i*circle/60+.06*turn;
        face.stroke(face.at(a,i%5?.898:.79),face.at(a,.95),i%5?.004:.012,i%5?Ember:Flare);
        if(!(i%5))face.arc(.737,.009,Flare,a-.09,.029,180);
    }
    for(int i=0;i<2;i++){
        double a=i?2.4+turn/12:.78+turn;
        V side=face.dir(a+pi/2)*.095*f;
        g.quad(face.at(a,-.15),face.at(a,.16)+side*1.7,face.at(a,i?.52:.88),face.at(a,.16)-side*1.7,shade(Carbon));
        face.c=face.c-n*.012;
        g.quad(face.at(a,-.135),face.at(a,.16)+side,face.at(a,i?.49:.84),face.at(a,.16)-side,shade(Flare));
    }
    face.arc(.082,.017,Ember);
    for(int i=0;i<120;i++){
        double a=i*2.4+turn*.14;
        V d=radial(a),p=s.feet()+d*(2+12*noise(i+22))+Z*(.22+4*noise(i+37));
        grain(g,p,(reverse?cross(Z,d):Z)*(.024*f*(reverse?4:1)),.012*f,Flare);
    }
}
inline void strike(Model& g,const CleaveStroke& cut,V eye,double age,double pause){
    if(age<0 || age>=.52 || length(cut.along)<.01)return;
    const V d=cut.along,n=unit(eye-cut.at);
    const double scale=std::clamp(length(eye-cut.at)*.095,.06,1.4);
    const double reach=std::clamp(cut.reach,.21,18.);
    const V v=cut.normal,p=cut.at+n*(.047*scale);
    if(!cut.hit){
        if(age<.13)grain(g,p+d*((age/.13-.5)*reach),d*(reach*.42),scale*.027*(1.-age/.13),Foam);
        return;
    }
    const double life=1.-smooth(age/.26),flash=std::exp(-age*22.);
    const double progress=1.-pause/CleaveStroke::pause;
    // Hold the plane in the world while the fine marks catch up to it.
    // Only the observer and this short pulse advance during the contact beat.
    if(age<.21){
        const double opening=smooth(.3+progress*1.4),fade=1.-smooth(age/.21);
        const double r=scale*(2.43+.57*opening+.53*age);
        Face seal{g,p+n*.011,d,v,r};
        seal.arc(1.,.006*fade,Flare,-pi,opening,96);
        seal.arc(.96,.0027*fade,Lamp,0,opening,96);
        seal.arc(.81,.004*fade,Flare,0,opening,96);
        for(int i=0;i<56*opening;i++){
            const double a=i*circle/56.+.12;
            seal.stroke(seal.at(a,.768),seal.at(a,i%7?.796:.833),.0026*fade,Flare);
            if(i%2==0)seal.rune(a,.886,.041*fade,i*7+1,Lamp);
        }
    }
    for(int j=0;j<3;j++){
        const double w=scale*(j==0?.047*life*life:j==1?.021*life:.008*flash);
        auto edge=[&](double x,double sign){
            return p+d*(x*reach)+n*(j*.009*scale)+v*(sign*w*(1.-x*x));
        };
        for(int i=0;i<24;i++){
            const double a=i/12.-1.,b=a+1./12.;
            if(a>2.*smooth(.18+progress*2.8)-1.)break;
            g.quad(edge(a,-1),edge(b,-1),edge(b,1),edge(a,1),shade(j==0?Lamp:j==1?Flare:Foam));
        }
    }
    for(int i=0;i<72;i++){
        const double x=noise(i+341)*2.-1.,sign=i%2?1.:-1.;
        if(x>2.*smooth(.18+progress*2.8)-1.)continue;
        const V dir=unit(d*(.17+noise(i*5)) + v*(sign*(.15+noise(i*13))));
        const double len=scale*(.038+noise(i+9)*.183)*life;
        const V q=p+d*(x*reach)+dir*(scale*(age*4.5+.12*progress)*(1.-std::abs(x)));
        grain(g,q,dir*len,len*.109,i%4?Flare:Lamp);
    }
}
}
