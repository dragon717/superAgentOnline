#include "Pelt.h"
#include "CutSurface.h"
namespace ain::play {
namespace {
using namespace dye;
constexpr double tau=2*pi;
// The follicles, local stroke directions and pigment variation never
// depend on time. Re-evaluate the deformation, wetness and incisions at
// runtime, sharing a single deterministic rest-space coat between actors.
struct PeltChart {
    static constexpr int N=cut::Around,K=cut::RingCount;
    struct Lock {
        float u,v,radius,length,normal,along,down,lateral,roll,cosine,value;
        int dye;
        bool keep;
    };
    struct Panel {
        double along,angle,ash,crest,bridge,jitter;
        int count;
        Lock locks[8];
    };
    V base[K+1][N];
    Panel panels[K][N];
    PeltChart(){

        for(int i=0;i<=K;i++)for(int j=0;j<N;j++){
            const double along=-.754+i*1.806/K;
            base[i][j]=peltRest(along,tau*j/N);
            if(i==K)continue;
            auto& area=panels[i][j];
            const unsigned seed=(i*N+j)*341u;
            const double f=(i+.5)/K,theta=(j+.5)*tau/N;
            const double top=std::sin(theta),under=smooth((.27-top)*1.22);
            const double bridge=smooth((f-.796)*10.);
            const double crest=std::pow(std::max(0.,top),4.)*smooth((.81-f)/.18)*smooth((f-.095)/.25);
            const double cheek=smooth((f-.678)*12.)*smooth((.888-f)*13.);
            double ash=.502+.042*top+.031*std::cos(32*f+theta)-under*.054;
            ash+=.074*smooth((f-.62)*11.)*(1.-bridge)*(1.-top*top)-.035*bridge-.034*smooth((top-.64)*3.);
            const double fall=(1.-top*top)*(.66+.36*cheek+.23*std::sin(32*f+theta*3.))*(1.-.78*bridge);
            area.along=-.754+f*1.806;area.angle=theta;area.ash=ash;area.crest=crest;
            area.bridge=bridge;area.jitter=noise(seed+1349);area.count=f>.979?0:f<.82?8:5;
            int first=0;
            double longest=-1.;
            for(int k=0;k<area.count;k++){
                const unsigned key=seed+151*k;
                auto& lock=area.locks[k];
                lock.u=noise(key+121);lock.v=noise(key+237);
                lock.radius=(.0008+.00206*noise(key+16))*(1.-.55*bridge)*(.76+crest*.48);
                lock.normal=.289+.71*crest-.183*bridge;
                lock.along=.669+.273*noise(key+115)+.119*crest;
                lock.down=fall+.16*noise(key+46)-.1*top*cheek;
                lock.lateral=(noise(key+8)-.5)*.206;
                // Vary blade orientation around the guide. At a grazing
                // angle the dorsal tuft must still have a visible width.
                const double angle=(noise(key+397)-.5)*(2.11+.87*crest);
                lock.roll=std::sin(angle);lock.cosine=std::cos(angle);
                double len=(.031+.062*noise(key+3)+crest*.042+cheek*.021)*(f>.813?.65:1.);
                if(f>.73&&top>.18)len*=.78;
                const auto& face=afedit::boarFace;
                const double station=-.754+(i+lock.u)*1.806/K;
                const double ahead=station-face.eyeY;
                const double arc=face.eyeOffset((j+lock.v)*tau/N);
                const double temple=std::hypot(ahead/.091,arc/.427);
                const double orbit=std::hypot(ahead/(ahead>0.?.073:.044),arc/.193);
                len*=(1.-.36*smooth((1.3-temple)/.66))*(1.-.89*smooth((1.23-orbit)/.67));
                if(f>.73&&top<-.11)len*=.91;
                if(f<.26&&top<0.)len*=1.43;
                if(top<-.28)len*=.74;
                lock.length=len;
                const double n=noise(key+51);
                lock.dye=0;lock.value=ash*(.55+.92*noise(key+113));
                if(n<.13-.096*bridge){lock.dye=1;lock.value=.62+.24*noise(key+59);}
                if(n>.812-.137*cheek&&top>-.62){lock.dye=2;lock.value=.64+.265*noise(key+88);}
                // Primary guard hairs are born at the same follicles in
                // both tiers. The inner fluff may be grouped at distance.
                if(len>longest){longest=len;first=k;}
            }
            if(area.count)std::swap(area.locks[0],area.locks[first]);
            for(int k=0;k<area.count;++k){
                auto& a=area.locks[k];
                a.keep=(a.length>=.064 && std::abs(top)<.81)||
                       (top>=.81 && a.length>=.076);
            }
        }
    }
};
// Transfer the solved change of direction without shortening a shaft
// or displacing the follicle. A shaved lock keeps its own remaining length.
V tipAt(V root,V end,V bend){
    const V segment=end-root;
    return root+unit(segment+bend*length(segment))*length(segment);
}
void coat(Model& g,const PigFrame& b,const Boar& animal){
    const auto frame=b.sideFrame();
    const V rump=frame.world(animal.fur.swing(nedo::Undercoat::Rump));
    const V neck=frame.world(animal.fur.swing(nedo::Undercoat::Withers));
    const V muzzle=frame.world(animal.fur.swing(nedo::Undercoat::Cheek));
    const double wash=animal.wet>.01?.79:1.;
    const int warm=animal.frozen>.01?Ice:(animal.flash>.106&&animal.reaction<=0?Velvet:Hide);
    const int dark=animal.frozen>.01?Dew:Mane;
    constexpr int N=cut::Around,K=cut::RingCount;
    std::array<cut::Trace,4> paths={cut::Trace(animal.marks[0]),cut::Trace(animal.marks[1]),
                                    cut::Trace(animal.marks[2]),cut::Trace(animal.marks[3])};
    auto clearance=[&](double y,double phi){
        double result=1.;
        for(int k=0;k<4;k++){
            if(animal.marks[k].extent>0 && std::abs(y-paths[k].y)<paths[k].dy+.06)
                result=std::min(result,paths[k].clearance(y,phi));
        }
        return result;
    };
    static const PeltChart chart;
    const double lod=smooth((b.coatRange-2.2)/5.1);
    // Reserve the expected draw once per pose. Growth remains legal for
    // additional cuts or hard frozen fragments on the same section.
    auto& stream=g.w.parts.back().tris;
    const size_t estimate=size_t(83500.-44800.*lod);
    if(b.age<.2)stream.reserve(stream.size()+estimate);
    std::array<std::array<V,N>,K+1> rings;
    for(int j=0;j<=K;j++)for(int k=0;k<N;k++)
        rings[j][k]=b.position(b.rig.skin(chart.base[j][k]));
    for(int i=0;i<K;i++)for(int j=0;j<N;j++){
        V p=rings[i][j],q=rings[i+1][j],r=rings[i+1][(j+1)%N],s=rings[i][(j+1)%N];
        const auto& area=chart.panels[i][j];
        if(b.age>0 && noise((i*N+j)*341u+17)<b.age)continue;
        if(b.layers)b.layers->torso.push_back(stream.size());
        g.quad(p,q,r,s,shade(warm,area.ash*wash));
        if(!area.count)continue;
        V outward=unit(cross(q-p,s-p));
        V east=unit(q-p);
        const V under=rump+(neck-rump)*smooth((area.along+.44)/.78);
        const V swing=under+(muzzle-under)*smooth((area.along-.38)/.34);
        const V sweep=swing-outward*std::min(0.,dot(outward,swing));
        const double density=1.-lod*(.89-.27*area.crest);
        const int count=std::max(1,int(area.count*density+area.jitter));
        const bool nearMark=animal.wounds>0 && clearance(area.along,area.angle)<.09;
        for(int k=0;k<area.count;k++){
            const auto& lock=area.locks[k];
            if(k>=count && !lock.keep)continue;
            double u=lock.u,v=lock.v;
            double distance=nearMark?clearance(-.754+(i+u)*1.806/K,(j+v)*tau/N):1.;
            if(distance<.002)continue;
            V at=u>=v?p*(1-u)+q*(u-v)+r*v:p*(1-v)+r*u+s*(v-u);
            const double thick=lock.radius*(1.+.88*lod);
            const V groom=outward*lock.normal-east*lock.along-Z*lock.down+b.rightSide*lock.lateral;
            double lengthOf=lock.length*(.17+.83*smooth(distance/.042));
            const V brush=unit(groom+sweep*std::min(1.,lengthOf*11.));
            V across=unit(cross(brush,outward));
            across=across*lock.cosine+cross(brush,across)*lock.roll;
            V tip=at+brush*lengthOf+outward*(.006-.004*area.bridge);
            const bool brushed=lock.dye==2;
            const double color=shade(brushed?BarkFace:lock.dye==1?dark:warm,lock.value*wash);
            const double highlight=brushed&&lock.value>.805&&animal.frozen<=.01?
                shade(Grain,(.29+.21*lock.value)*wash):color;
            if(k>=count){
                g.tri(at-across*thick,tip,at+across*thick,color);
                continue;
            }
            V mid=at+brush*(lengthOf*.51)+outward*(.01-.007*area.bridge);
            g.tri(at-across*thick,mid+across*thick,at+across*thick,color);
            g.tri(at-across*thick,mid-across*(.51*thick),mid+across*thick,color);
            g.tri(mid-across*(.51*thick),tip,mid+across*thick,highlight);
        }
    }
}
void skull(Model& g,const PigFrame& b,const nedo::Undercoat& hair){
    const V whisker=b.sideFrame().world(hair.swing(nedo::Undercoat::Cheek));
    const V ear=b.sideFrame().world(hair.swing(nedo::Undercoat::Withers));
    auto point=[&](double x,double y,double z){return headSite(b,x,y,z);};
    const Basis body=b.sideFrame().combine(axes(b.rig.glance,-.26+b.rig.nod,-.017));
    const auto& face=afedit::boarFace;
    V snout=point(0,face.muzzleY,face.discZ);
    // The upper rim projects past the flexible lower lip.
    const double width=face.width+.002*b.rig.inhale,height=face.height+.002*b.rig.inhale;
    // The flexible nasal pad grows continuously out of four rings of
    // cartilage. Recess the nostrils into its anterior plane.
    auto pad=[&](int j,int i){
        constexpr double w[]={1.27,1.,.976,.927,.45};
        constexpr double depth[]={-.082,-.033,-.004,.017,.012};
        const double theta=2*pi*i/28.;
        const double c=std::cos(theta),h=std::sin(theta);
        const double f=w[j]*(1.+.008*std::cos(theta*7.));
        return snout+body.world({width*f*c*(1.-.08*h),depth[j]+.002*c*c,
                                 height*f*h+.014*(1.-smooth(j*.372))-.004*c*c});
    };
    for(int i=0;i<28;++i){
        for(int j=0;j<4;++j)
            g.quad(pad(j,i),pad(j,i+1),pad(j+1,i+1),pad(j+1,i),shade(j==0?Hide:Nose,.473+.071*j+.044*noise(43*i+j)));
        g.tri(pad(4,i),pad(4,i+1),snout+body.y*.013,shade(Nose,.52));
    }

    g.ball(point(0,.869,.364),{.087,.116,.041},shade(Hide,.56),19,8,body);
    for(int sign:{-1,1}){
        V outward=b.rightSide*sign;
        V disk=snout+body.world({sign*.026,.015,.001});
        Basis nostril=body.combine(axes(sign*.104,0,sign*.36));
        g.ball(disk,{.012+.002*b.rig.inhale,.005,.015+.0015*b.rig.inhale},shade(Pupil,.35),13,8,nostril);
        g.band(disk+body.y*.004,nostril.x,nostril.z*1.28,.012+.0019*b.rig.inhale,.0026,shade(Nose,.73),16,-.43,pi+.43);
        // Deep-set eyes on the lateral socket. The brow follows the skull
        // with a furred upper eyelid rather than a floating sphere.
        const auto orbit=eyeSocket(b,sign);
        const auto plane=orbit.axes;
        const auto socket=orbit.seat-plane.y*.0006;
        auto local=[&](double x,double y,double z){
            return socket+plane.world({sign*x,y,z+.19*x});
        };
        // Nested, continuous cornea and iris. The eyelid margins follow
        // the same curve from the inner corner to the outer canthus.
        constexpr int samples=24;
        auto ring=[&](double a,int row){
            const double x=std::cos(a),z=std::sin(a);
            const double rightward=.018*x,edge=z*(.0127-.0023*x*x);
            switch(row){
            case 0:return local(x*.0066,.0104,z*.0069);
            case 1:return local(x*.0090,.0093,z*.0090);
            case 2:return local(x*.0109,.0074,z*.0106);
            case 3:return local(rightward,.0031,edge);
            case 4:return local(.0198*x,.0047,edge*1.14);
            case 5:return local(.025*x,.007+.012*z,edge*1.56);
            default:{
                const double y=face.eyeY-.039*x+.023*z;
                const double phi=face.eyeArc(sign)-sign*(x*.158-z*.162);
                return peltPosition(b,y,phi);
            }
            }
        };
        std::array<std::array<V,7>,samples> contour{};
        for(int i=0;i<samples;i++)for(int j=0;j<7;j++)contour[i][j]=ring(tau*i/samples,j);
        const V pupil=local(0.,.0108,0.);
        for(int i=0;i<samples;i++){
            const auto& inner=contour[i];
            const auto& next=contour[(i+1)%samples];
            if(sign>0)g.tri(pupil,next[0],inner[0],shade(Pupil,.76));
            else g.tri(pupil,inner[0],next[0],shade(Pupil,.76));
            const double radial=.63+.178*noise(37*i+41)-.239*std::sin(tau*i/samples);
            const double tones[]={shade(Leather,radial),shade(Leather,.60*radial),shade(Pupil,.64),
                                  shade(Mane,.37),shade(Hide,.49),shade(Hide,.59+.12*noise(3*i))};
            for(int j=0;j<6;j++){
                const auto v=inner[j],u=next[j],w=next[j+1],t=inner[j+1];
                if(sign>0)g.quad(v,u,w,t,tones[j]);else g.quad(u,v,t,w,tones[j]);
            }
        }
        g.ball(local(-.0028,.0108,.0039),{.00234,.0007,.0017},shade(Petal,.91),8,5,plane);
        // Arc-length samples from the posed outer fold. Keep the inner
        // corner open, and lay guard hairs away from the tear line.
        for(int k=0;k<113;k++){
            const double t=samples*((k<73?.018:.518)+.46*noise(17*k+8));
            const auto& lo=contour[int(t)];
            const auto& hi=contour[(int(t)+1)%samples];
            const double u=t-int(t),v=noise(k*61)*.96;
            auto at=[&](int j){return lo[j]+(hi[j]-lo[j])*u;};
            const V root=at(5)+(at(6)-at(5))*v;
            const V end=root+plane.x*(sign*(.006+.015*noise(7*k)))-plane.y*(.003+.005*noise(31*k))+
                        plane.z*((k<73?.006:-.005)+.004*noise(k*13));
            const V tuft=plane.z*(.00064+.00072*noise(k*49));
            g.tri(root-tuft,tipAt(root,end,whisker),root+tuft,shade(k%4?Hide:Mane,.42+.31*noise(59*k)));
        }
        auto baseAt=[&](double y,double elevation){
            return peltPosition(b,y,.5*pi-sign*std::acos(elevation));
        };
        const V earRoot=baseAt(.613,.72)-Z*.014;
        double twitch=(sign<0?.147*b.rig.earTurn:0.)+.069*b.rig.ears*sign+.016*std::sin(b.clock*1.56+sign)+.046*std::pow(std::abs(std::cos(b.clock*2.8+sign*.4)),19.);
        V tip=point(sign*(.227+.27*twitch),face.tipY-twitch,face.tipZ-.34*std::abs(twitch)+.022*std::sin(b.clock*.85));
        V inside=baseAt(.664,.87)-Z*.008;
        V outside=baseAt(.551,.51)-outward*.008;
        V innerBowl=earRoot+outward*.028-b.advance*.023+Z*.078;
        // Deepest part of the auricle and a soft, hairy fold at the base.
        V baseFold=earRoot+outward*.041+b.advance*.014+Z*.002;
        for(int h=0;h<138;h++){
            double t=noise(h*83+3),f=noise(h*117+5);
            V root=(inside*(1-t)+outside*t)*(1-f)+baseFold*f;
            V end=root+outward*(.009+.017*t)+Z*(.012+.032*noise(h*59))-b.advance*.015;
            g.tri(root-b.advance*.002,tipAt(root,end,ear),root+b.advance*.002,shade(h%4?Hide:Mane,.44+.15*t));
        }
        auto rim=[&](int i){
            double a=i/12.;double f=a*2.;
            if(a>.5){f=(1-a)*2.;return outside*(1-f)+tip*f+(outward*.026-b.advance*.027)*std::sin(f*pi);}
            return inside*(1-f)+tip*f-(outward*.020-b.advance*.028)*std::sin(f*pi);
        };
        for(int i=0;i<12;i++){
            V u=rim(i),v=rim(i+1);
            // Project the long guard hairs past the inner lip. Put their
            // roots on the moving bowl, including when the ear flicks.
            for(int j=0;j<18;j++){
                const auto key=unsigned(179*i+31*j);
                V border=u+(v-u)*noise(key+14);
                const double reach=.24+.47*noise(key+29);
                V start=border*(1.-reach)+innerBowl*reach+b.advance*.014;
                V strand=unit(tip-border+Z*.074+outward*(noise(key+81)*.062))*(
                         .016+.037*noise(key+97));
                V edge=unit(v-u)*(.00083+.00069*noise(key+63));
                g.tri(start-edge,tipAt(start,start+strand+b.advance*.008,ear),start+edge,
                      shade(j%5==0?Hide:Mane,.32+.43*noise(key+5)));
            }
            V a=u*.69+innerBowl*.31+b.advance*.011;
            V c=v*.69+innerBowl*.31+b.advance*.011;
            g.quad(u,a,c,v,shade(Hide,.39+.09*std::sin(i*.57)));
            V d=innerBowl+(a-innerBowl)*.48-b.advance*.004;
            V e=innerBowl+(c-innerBowl)*.48-b.advance*.004;
            g.quad(a,d,e,c,shade(i>4?Mane:Nose,.43+.105*std::sin(i*.79)));
            g.tri(d,innerBowl,e,shade(Nose,.26+.07*std::cos(i*.61)));
            const V back=innerBowl-b.advance*.047;
            g.tri(v,back,u,shade(Hide,.49+.135*noise(i*7)));
            for(int j=0;j<24;j++){
                const unsigned key=unsigned(i*241+j);
                const V lip=u+(v-u)*noise(key*13);
                const V root=lip+(back-lip)*(.08+.9*noise(key*17));
                const V toward=unit(tip-root);
                const V end=root+toward*(.012+.021*noise(key*7))-b.advance*.012;
                const V spread=unit(v-u)*(.0008+.0014*noise(key*31));
                g.tri(root-spread,tipAt(root,end,ear),root+spread,shade(j%3?Hide:Mane,.39+.27*noise(key)));
            }
            g.line(u,v,.005,.004,shade(Hide,.52),5);
            for(int j=0;j<15;j++){
                V base=u+(v-u)*(j/15.);
                V guard=base*.68+innerBowl*.32+b.advance*.014;
                g.tri(guard-Z*.002,tipAt(guard,guard+outward*.016+b.advance*.008+
                      Z*(.019+.022*noise(i*45+j)),ear),guard+Z*.002,shade(j%5?Hide:Mane,.48));
                g.tri(base+Z*.003,tipAt(base,base+outward*.011-b.advance*.013+
                      Z*(.006+.014*noise(71*i+j)),ear),base-Z*.002,shade(j%3==0?BarkFace:Mane,.68));
            }
        }
        g.tri(outside,innerBowl,baseFold,shade(Mane,.46));
        g.tri(baseFold,innerBowl,inside,shade(Hide,.39));
        g.tri(inside,innerBowl-b.advance*.047,outside,shade(Hide,.51));
        V jaw=point(sign*.058,1.015,.327);
        for(int i=1;i<=9;i++){
            double f=i/9.;
            V next=point(sign*(.058+.056*f),1.015-.229*f,.327+.057*f-.012*std::sin(f*pi));
            g.line(jaw,next,.0049,.0052,shade(Mane,.36),5);jaw=next;
        }
        // Curved whisker roots follow the narrowing nasal bridge.
        for(int j=0;j<92;++j){
            unsigned k=unsigned(j*67);
            const double station=.805+.207*noise(k+99);
            const auto rib=profile(station);
            double phi=(sign<0?pi:0.)+sign*(.99*noise(k+5)-.52);
            V at=peltPosition(b,station,phi);
            V axis=unit(body.x*sign*.22-body.y+body.z*(noise(k+7)-.64));
            V across=unit(cross(body.x,axis))*(.001+.00087*noise(k+11));
            V end=at+axis*(.016+.032*noise(k+12))+outward*(.007+.038*rib.width);
            g.tri(at-across,tipAt(at,end,whisker),at+across,shade(j%7?Hide:BarkFace,.35+.49*noise(k+3)));
        }
        V tooth=point(sign*.093,face.rootY,face.rootZ);
        g.line(point(sign*.075,.931,.339),point(sign*.102,.841,.369),.008,.014,shade(Nose,.43),8);
        for(int i=0;i<11;i++){
            double f=(i+1)/11.;
            V tipOf=point(sign*(.093+face.bend*std::sin(f*2.64)),face.rootY+.055*f-.057*f*f,face.rootZ+face.rise*f);
            g.line(tooth,tipOf,.0144*(1.-std::pow(i/11.,1.86)),.0144*(1.-std::pow(f,1.86)),shade(Teeth,.51+.38*f),8);
            tooth=tipOf;
        }
        for(int i=0;i<15;i++){
            double t=noise(i*91+8);
            V start=point(sign*(.068+.051*t),.976-.172*t,.356+.055*noise(i*11));
            g.line(start,tipAt(start,start+outward*.031-b.advance*.07-Z*(.044*noise(97*i)),whisker),.0013,0.,shade(i%2?Hide:Grain,.57),3);
        }
    }
}
struct LegCoat {
    struct Tuft {V direction;double cosine,sine,lean,tip,width,pigment;};
    std::array<Tuft,720> tufts;
    LegCoat(){
        for(unsigned j=0;j<tufts.size();j++){
            const double az=2.399963*j,h=2*noise(j*71+83)-1;
            const double reach=std::sqrt(1.-h*h);
            tufts[j]={{reach*std::cos(az),reach*std::sin(az),h},std::cos(az),std::sin(az),
                      .041+.18*noise(j*6),.034+.062*noise(j*113),.0019+.0026*noise(j*19),
                      shade(j%7==0?Mane:j%12==0?BarkFace:Hide,.37+.397*noise(j*73))};
        }
    }
};
void limbs(Model& g,const PigFrame& b,const nedo::Undercoat& hair){
    Basis body=b.sideFrame();
    for(int front:{-1,1})for(int side:{-1,1}){
        const int leg=(front>0?2:0)+(side>0?1:0);
        const FootPose& foot=b.rig.legs[leg];
        const V bend=body.world(hair.swing(nedo::Undercoat::HindLeft+leg));
        V root=b.position(foot.hip);
        V elbow=b.position(foot.elbow);
        V knee=b.position(foot.joint);
        V ankle=b.position(foot.pastern);
        V tip=b.position(foot.toe);
        V rightDir=body.x,fore=body.y;
        double size=front>0?.165:.166;
        // The muscle follows the upper segment, hock folds backwards in swing.
        V upper=root*.57+elbow*.43;
        // Blend the outside of the thigh into overlapping downward guard hairs.
        auto section=[](V up,V across){
            V z=unit(up);
            V x=unit(across-z*dot(z,across));
            if(length(x)<.9)x=unit(cross(Y,z));
            if(length(x)<.9)x=unit(cross(Z,z));
            return Basis{x,unit(cross(z,x)),z};
        };
        const Basis muscle=section(unit(root-elbow)*.85+body.z*.15,rightDir);
        // A tapered thigh continues into the flank. Use the same section for
        // hair roots so the coat follows expansion under load.
        auto surface=[&](double h,double c,double a){
            const double w=std::sqrt(std::max(0.,1.-h*h))*(.89+.17*h+.063*foot.load);
            const double blend=smooth((h+.21)/.98);
            return upper-rightDir*(side*.033*blend)+muscle.world({size*.739*w*c,
                size*1.07*w*a,.245*h-.029*blend});
        };
        // Each ring is shared by the cells above and below. Evaluate the
        // common muscle samples once instead of once per adjacent face.
        V thigh[13][17];
        for(int i=0;i<=12;i++)for(int j=0;j<=16;j++){
            const double a=tau*j/16.,h=std::sin(pi*(i/12.-.5));
            thigh[i][j]=surface(h,std::cos(a),std::sin(a));
        }
        for(int i=0;i<12;i++)for(int j=0;j<16;j++)
            g.quad(thigh[i][j],thigh[i][j+1],thigh[i+1][j+1],thigh[i+1][j],shade(Hide,.395+.125*noise(i*41+j)));
        static const LegCoat coatData;
        for(const auto& tuft:coatData.tufts){
            V normal=muscle.world(tuft.direction);
            if(dot(normal,rightDir)*side<-.3)continue;
            const double h=tuft.direction.z;
            V rootHair=surface(h,tuft.cosine,tuft.sine);
            const V drift=bend-normal*std::min(0.,dot(bend,normal));
            V axis=unit((elbow-root)*1.66-fore*tuft.lean+normal*.142+drift*.53);
            V edge=unit(cross(axis,normal))*tuft.width;
            V end=rootHair+axis*tuft.tip*(.68+.32*smooth((h+.86)*2.))+normal*.008;
            g.tri(rootHair-edge,end,rootHair+edge,tuft.pigment);
        }

        // Continue the lower thigh into the tendon and the back of the hock.
        // A broader forearm carries the chest. All rings follow the same IK.
        bool rear=front<0;
        Basis hoof=body.combine(axes(foot.yaw,-.59*foot.fold));
        V crown=tip+Z*(.028*foot.fold)+hoof.world({0,-.009,.049});
        // Sweep the leg perpendicular to its articulated centreline. A
        // horizontal ring across a flexed pastern collapses to a slice.
        // Sink the first two rings into the thigh rather than capping a
        // cylinder just below it. Both ends overlap the true support.
        const V offset=fore*(rear?.021:0.);
        V centers[]={root*.85+elbow*.15-offset,root*.55+elbow*.45-offset,
            root*.21+elbow*.79-offset*.88,elbow,
            elbow*.64+knee*.36,elbow*.23+knee*.77,
            knee*.83+ankle*.17,knee*.55+ankle*.45,
            knee*.15+ankle*.85,ankle,
            ankle*.48+crown*.52,crown};
        constexpr double widths[]={.054,.082,.093,.088,.073,.054,.049,.045,.042,.039,.042,.043};
        constexpr double depths[]={.073,.105,.133,.124,.106,.078,.067,.055,.047,.044,.043,.038};
        V rings[12][12];
        Basis transport[12];
        for(int i=0;i<12;i++){
            V axis=i==0?unit(root-elbow):i==11?unit(ankle-crown)+hoof.z*.6:
                unit(centers[i-1]-centers[i])+unit(centers[i]-centers[i+1]);
            transport[i]=section(axis,i==0?muscle.x:transport[i-1].x);
            for(int j=0;j<12;j++){
                double a=tau*j/12.,x=std::cos(a),y=std::sin(a);
                const double bulk=rear?1.+.076*smooth((6.-i)/4.):1.;
                rings[i][j]=centers[i]+transport[i].x*(widths[i]*x)+transport[i].y*(depths[i]*bulk*y);
            }
        }
        for(int i=0;i<11;i++)for(int j=0;j<12;j++){
            int k=(j+1)%12;
            V a=rings[i][j],c=rings[i][k],d=rings[i+1][j],e=rings[i+1][k];
            g.quad(a,d,e,c,shade(Hide,.474-.0168*i));
            for(int h=0;h<(i<6?9:7);h++){
                unsigned seed=(i*12+j)*91+h*7;
                double u=noise(seed),v=noise(seed+1);
                V start=(a*(1-u)+c*u)*(1-v)+(d*(1-u)+e*u)*v;
                V edge=(c-a)*(.034+.058*noise(seed+4));
                V end=start+unit(d-a-body.y*(.012+.016*noise(seed+5))+body.x*((u-.5)*.016))*((.033+.054*noise(seed+2))*(1.-i*.071))
                    +unit(cross(d-a,c-a))*(.011-.00064*i);
                g.tri(start-edge,end,start+edge,shade(h%7==0?Mane:h%6==0?BarkFace:Hide,.38+.49*noise(seed+3)));
            }
        }
        for(int j=0;j<12;j++)g.tri(crown,rings[11][(j+1)%12],rings[11][j],shade(Hide,.21));
        // The coronet stays on the hoof frame, including the rolled toe.
        g.ball(crown+hoof.z*.005,{.045,.045,.033},shade(Hide,.41),12,6,hoof);
        fore=hoof.y;rightDir=hoof.x;
        // Keep the contact edge below the coronary band and off a swinging hoof.
        if(foot.planted && b.fall<.001){
            V center=tip+Z*.0064;
            for(int k=0;k<12;k++){
                auto edge=[&](int n){
                    double a=tau*n/12.;
                    return center+rightDir*(.046*std::cos(a))+fore*(.052*std::sin(a));
                };
                g.tri(center,edge(k),edge(k+1),shade(Mane,.42));
            }
        }
        for(int j:{-1,1}){
            // Paired keratin walls. The outer wall rounds over the toe,
            // the inner walls stay nearly parallel along the cleft.
            V claw[4][11];
            for(int k=0;k<11;k++){
                double a=j*tau*k/11.,x=std::cos(a),y=std::sin(a);
                for(int h=0;h<4;h++){
                    constexpr double height[]={0.,.012,.040,.060};
                    constexpr double width[]={.022,.023,.021,.016};
                    constexpr double depth[]={.056,.058,.047,.032};
                    double gap=.0023+.009*std::max(0.,y);
                    claw[h][k]=tip+Z*(.028*foot.fold)+hoof.world({
                        j*(gap+width[h]*(1.+x)*(1.-.30*y)),depth[h]*y+.014-.008*h,height[h]*(1.-.23*std::max(0.,y))});
                }
            }
            for(int k=0;k<11;k++){
                int m=(k+1)%11;
                g.tri(tip+rightDir*(j*.02)+Z*(.028*foot.fold),claw[0][m],claw[0][k],shade(Pupil,.45));
                g.tri(tip+hoof.world({j*.014,-.01,.065})+Z*(.028*foot.fold),claw[3][k],claw[3][m],shade(Hide,.25));
                for(int i=0;i<3;i++)g.quad(claw[i][k],claw[i][m],claw[i+1][m],claw[i+1][k],
                    shade(i==0?Mane:i==1?BarkFace:Hide,.56+.094*i+.114*noise(k*11)));
            }
            V spur=ankle+rightDir*(j*.024)-transport[9].y*.028;
            g.line(spur,spur-transport[9].y*.027-transport[9].z*.041,.012,.003,shade(Nose,.72),8);
        }
    }
}
}
void quadruped(Model& g,const PigFrame& b,const Boar& animal){
    coat(g,b,animal);
    if(b.layers)b.layers->head=g.w.parts.back().tris.size();
    if(b.age<.74)skull(g,b,animal.fur);
    if(b.layers)b.layers->legs=g.w.parts.back().tris.size();
    if(b.age<.68)limbs(g,b,animal.fur);
    if(b.layers)b.layers->tail=g.w.parts.back().tris.size();
    if(b.age<.51){
        V prev=b.position(b.rig.deform({0,-.684,.685}));
        for(int i=0;i<11;i++){
            double t=(i+1)/11.;
            V next=b.position(b.rig.deform({.054*std::sin(b.clock*2.71+t*1.21)*t,-.684-.161*std::sin(t*1.53),
                               .685-.326*std::pow(t,1.36)}));
            g.line(prev,next,.016-.007*(t-1./11.),.016-.007*t,shade(Mane,.62));prev=next;
        }
        const V bend=b.sideFrame().world(animal.fur.swing(nedo::Undercoat::Tail));
        for(int i=0;i<157;i++){
            V drift=radial(i*2.4);
            V root=prev+drift*.009+Z*(.054*noise(131*i));
            V tip=root+drift*(.009+.024*noise(53*i))-Z*(.09+.07*noise(23*i))-b.advance*.023;
            g.tri(root-drift*.003,tipAt(root,tip,bend),root+drift*.003,shade(i%4?Hide:Mane,.36+.38*noise(i*77)));
        }
    }
}
} // namespace ain::play
