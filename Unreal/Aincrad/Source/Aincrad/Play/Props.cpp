#include "SatchelObjects.h"
#include "Draw.h"
#include "StormBreak.h"
namespace ain::play {
const std::vector<Tri>& Block::pottery(){
    // One closed meridian serves drawing, picking and both fracture tools.
    // The outer lip returns down the inner wall to a raised clay floor.
    static const auto mesh=[]{
        Model g;
        constexpr V profile[]={{.156,0,-.36},{.294,0,-.13},{.194,0,.25},{.153,0,.33},{.21,0,.36},
                               {.165,0,.36},{.119,0,.33},{.158,0,.25},{.251,0,-.13},{.136,0,-.315}};
        for(int i=0;i<12;++i){
            auto p=[&](int j,int side){
                const auto& v=profile[j];
                const double a=2.*pi*(i+side)/12.;
                return V{std::cos(a)*v.x,std::sin(a)*v.x,v.z};
            };
            for(int j=0;j<9;++j)g.quad(p(j,0),p(j,1),p(j+1,1),p(j+1,0),
                j==2?shade(dye::Brass,.79):shade(dye::Clay,j<5?.71:.41));
            g.tri(-Z*.36,p(0,1),p(0,0),shade(dye::Clay,.52));
            g.tri(-Z*.315,p(9,0),p(9,1),shade(dye::Clay,.43));
        }
        return std::move(g.w.parts.back().tris);
    }();
    return mesh;
}
namespace {
using namespace dye;
void crate(Model& g,const Block& b,double age){
    if(storm::isPlank(b) && length(b.cut)<.01){storm::plank(g,b);return;}
    Pose f{b.position,b.basis()};
    V h=b.half;
    double tint=b.scorched?.216:b.wet>0?.493:.663;
    g.box(f,h,shade(Wood,tint),b.cut,b.cutOffset,age<.14?shade(Flare,.9-.62*age/.14):shade(Grain,.73));
    if(length(b.cut)>0)return;
    for(int s:{-1,1}){
        for(int j=-2;j<=2;j++){
            V p=f.at({j*.4*h.x,s*h.y,0});
            g.box({p,f.r},{h.x*.189,.021,h.z*.938},shade(Wood,tint+.06*std::cos(j*9.2)));
        }
        for(int j:{-1,1}){
            V q=f.at({j*(h.x-.059),s*(h.y+.018),0});
            g.box({q,f.r},{.061,.046,h.z},shade(Bark,tint));
            g.box({f.at({0,s*(h.y+.019),j*(h.z-.055)}),f.r},{h.x,.052,.056},shade(Bark,tint));
            for(int k:{-1,1})
                g.ball(q+f.r.world({0,s*.059,k*(h.z-.06)}),{.023,.017,.021},shade(Iron,.43),6,4);
        }
        g.line(f.at({-h.x*.8,s*(h.y+.042),-h.z*.81}),f.at({h.x*.79,s*(h.y+.042),h.z*.81}),.063,.064,shade(Wood,tint),5);
        g.box({f.at({s*h.x,0,0}),f.r},{.037,h.y,.079},shade(Leather,tint));
    }
}
// Draw the actual exposed solid, including a narrow dressed outer lip.
// Rings and mineral veins are constructed in the object's own cut plane.
void endGrain(Model& g,const Block& b,double age){
    const Pose pose{b.position,b.basis()};
    const V h=b.half,n=b.cut;
    const bool wood=b.material==Material::Oak;
    const V u=unit(cross(n,std::abs(n.z)<.92?Z:Y)),v=cross(n,u);
    V loop[12];int count=0;
    V center{};
    for(int i=0;i<8;++i){
        const V a{i&1?h.x:-h.x,i&2?h.y:-h.y,i&4?h.z:-h.z};
        for(int bit:{1,2,4})if(!(i&bit)){
            const V e=(bit==1?X*h.x:bit==2?Y*h.y:Z*h.z)*2.;
            const double da=dot(n,a)-b.cutOffset,db=da+dot(n,e);
            if((da>0.)==(db>0.))continue;
            const V q=a+e*(da/(da-db));
            bool duplicate=false;
            for(int k=0;k<count;k++)duplicate|=length(loop[k]-q)<1.e-6;
            if(!duplicate){loop[count++]=q;center=center+q;}
        }
    }
    if(count<3)return;
    center=center/count;
    auto angle=[&](V q){return std::atan2(dot(q-center,v),dot(q-center,u));};
    std::sort(loop,loop+count,[&](V x,V y){return angle(x)<angle(y);});
    const unsigned seed=unsigned(b.column*211+b.tier*103);
    const double hot=1.-smooth(age/.78);
    const double lip=.992-.028*hot;
    const auto edge=hot>.04?shade(age<.09?Flare:Ember,.17+.71*hot):shade(wood?BarkFace:Slate,.49);
    // Both sides use the same knot, independent of loop winding.
    const V growth=radial(noise(seed)*2.*pi)+Z*.38;
    const V outer=*std::max_element(loop,loop+count,[&](V a,V c){return dot(a,growth)<dot(c,growth);});
    const V knot=center+(outer-center)*(wood?.2+.43*noise(seed+14):.11);
    auto at=[&](V q,double f,double depth=.0){return pose.at(knot+(q-knot)*f+n*depth);};
    for(int k=0;k<count;++k){
        auto a=loop[k],c=loop[(k+1)%count];
        g.tri(pose.at(knot),at(a,lip),at(c,lip),shade(wood?FreshWood:FreshStone,.72+.08*noise(k+seed)+hot*.11));
        g.quad(at(a,lip),at(a,1.),at(c,1.),at(c,lip),edge);
        if(age<.32){
            const double w=.026*(1.-smooth(age/.32));
            g.quad(at(a,1.,-.012),at(c,1.,-.012),at(c,1.,w),at(a,1.,w),shade(Flare,.85));
        }
        // Long, tapering splinters run with the fibres. Stone has fewer,
        // offset cleavage lines with a second lighter mineral face.
        for(int j=0;j<(wood?5:3);j++){
            const double d=noise(seed+k*163+j+173);
            V q=a+(c-a)*d;
            const V root=at(q,.93,.002),tip=at(q,.43+.42*noise(j*89+k+5),.002);
            V shift=unit(pose.r.world(c-a))*(wood?.0024:.0046);
            const V mid=(root+tip)*.5+shift*(noise(j+51*k)*6.-3.);
            g.tri(root-shift,root+shift,mid,shade(wood?Bark:Rough,.35));
            g.tri(mid-shift*.56,mid+shift*.56,tip,shade(wood?Bark:Slate,.56));
        }
    }
    if(!wood){
        // Calcite streaks span the interior instead of following the rim.
        for(int j=0;j<5;j++){
            const int l=(seed+1)%count,r=(l+count/2)%count;
            const double t=.09+.19*j;
            const V left=loop[l]*(1.-t)+loop[(l+1)%count]*t;
            const V right=loop[r]*t+loop[(r+1)%count]*(1.-t);
            V prev{},side{};
            for(int k=0;k<=12;++k){
                const double a=k/12.;
                const V p=left*(1.-a)+right*a;
                const double f=.985-(.035+.14*noise(seed+j*91+k))*std::sin(a*pi);
                const V here=at(p,f,.0026),next=at(p,f-(.008+.037*noise(seed+k+j*37)),.0026);
                if(k)g.quad(prev,side,next,here,shade(FreshStone,j%2?.9:.33+.19*noise(k+seed)));
                prev=here;side=next;
            }
        }
        return;
    }
    // Compute polygon bounds once per direction. Narrow irregular bands,
    // slightly elongated with the fibre, survive the cut without a decal.
    const V grain=unit(std::abs(n.x)<.86?X-n*n.x:Y-n*n.y);
    const V side=unit(cross(n,grain))*(dot(n,growth)>0.?1.:-1.);
    const double phase=noise(seed+42)*2.*pi;
    V prev[16][2]{};
    for(int k=0;k<=36;k++){
        const double a=k*2.*pi/36.;
        const V dir=grain*(std::cos(a)*1.6)+side*(std::sin(a)*.81);
        double limit=1.e6;
        for(int i=0;i<count;++i){
            const V outward=cross(loop[(i+1)%count]-loop[i],n);
            if(dot(dir,outward)>1.e-7)limit=std::min(limit,dot(loop[i]-knot,outward)/dot(dir,outward));
        }
        for(int j=0;j<16;j++){
            const double wave=.20*std::sin(3.*a+phase+j*.19)+.105*std::cos(7.*a+phase);
            const double r=(j+.7+wave+.35*noise(seed+j*19))*length(h)*.057;
            const double w=(.0038+.0075*noise(seed+j*137))*(1.+.4*std::sin(2.*a+j));
            auto pt=[&](double d){return pose.at(knot+dir*std::min(limit*.96,d)+n*.0025);};
            const V p=pt(r),q=pt(r+w);
            if(k && (length(p-q)>.0001 || length(prev[j][0]-prev[j][1])>.0001))
                g.quad(prev[j][0],prev[j][1],q,p,shade(FreshWood,.24+.31*noise(seed+j*11)));
            prev[j][0]=p;prev[j][1]=q;
        }
    }
}
void masonry(Model& g,const Block& b,double age){
    const Basis r=b.basis();
    Pose pose{b.position,r};
    double light=.584+.094*std::cos(2.96*b.tier+7.9*b.column);
    if(b.scorched)light*=.58;
    int face=b.ice>0?Ice:b.scorched?Rough:b.material==Material::Base?Marble:Wall;
    if(const auto* mesh=b.geometry()){
        const bool wood=b.material==Material::Oak;
        const int core=b.material==Material::Clay?Flesh:wood?FreshWood:FreshStone;
        for(const auto& f:*mesh){
            double tone=f.tone==1.?(age<.095?shade(Flare,.9-.62*age/.095):shade(core,.81)):
                f.tone!=0.?f.tone:shade(wood?Wood:face,light);
            g.tri(pose.at(f.a),pose.at(f.b),pose.at(f.c),tone);
        }
        return;
    }
    if(length(b.cut)>.1 && b.material!=Material::Clay){
        // Clip the existing planks, ribs, fasteners and mouldings too. Simply
        // replacing the mesh with a plain box destroys the evidence of a cut.
        Block whole=b;whole.cut={};whole.cutOffset=0.;
        Model source;masonry(source,whole,age);
        const V n=r.world(b.cut);
        for(const auto& t:source.w.parts.back().tris){
            const V pts[]={t.a,t.b,t.c};
            V poly[5];int count=0;
            for(int j=0;j<3;++j){
                const V q=pts[j],end=pts[(j+1)%3];
                const double d=dot(q-b.position,n)-b.cutOffset,e=dot(end-b.position,n)-b.cutOffset;
                if(d<=0.)poly[count++]=q;
                if((d>0.)!=(e>0.))poly[count++]=q+(end-q)*(d/(d-e));
            }
            for(int j=2;j<count;++j)g.tri(poly[0],poly[j-1],poly[j],t.tone);
        }
        endGrain(g,b,age);
        return;
    }
    if(b.material==Material::Oak){crate(g,b,age);return;}
    g.box(pose,b.half,shade(face,light),b.cut,b.cutOffset,age<.14?shade(Flare,.9-.62*age/.14):shade(Marble,.81));
    if(length(b.cut)>0)return;
    V h=b.half;
    bool foot=b.tier==0 || b.tier==6;
    for(double side:{-1.,1.}){
        V base=pose.at(Z*(side*(h.z-.035)));
        g.box({base,r},{h.x+.037,h.y+.037,.036},shade(foot?Stone:Marble,light+.07));
    }
    if(foot)g.box(pose,{h.x+.062,h.y+.062,.059},shade(DarkGold,.59));
    if(b.tier>=1 && b.tier<6){
        for(int s:{-1,1})for(int t:{-1,1}){
            V p=pose.at({h.x*.855*s,h.y*.857*t,0});
            g.line(p-r.z*.34,p+r.z*.34,.109,.113,shade(Stone,light+.03),8);
        }
        for(int s:{-1,1}){
            V at=pose.at({0,s*(h.y+.015),0});
            g.band(at,r.x,r.z,.128,.023,shade(DarkGold,.72),4);
            g.line(at-r.z*.15,at+r.z*.15,.014,shade(Brass,.68));
            if(b.tier==3)g.ball(at,{.084,.027,.084},shade(Inlay,.75),8,4,r);
        }
    }
    if(b.tier>6){
        for(int s:{-1,1}){
            V at=pose.at({0.,s*(h.y+.022),0.});
            g.box({at,r},{h.x*.974,.025,.069},shade(foot?Stone:DarkGold,.69));
            g.band(at+r.y*(s*.027),r.x,r.z,.098,.027,shade(Brass,.62),4);
        }
    }
    if(b.integrity<.82 && !b.free){
        V p=pose.at({-.21,-h.y-.018,.239});
        for(int i=0;i<6;i++){
            V q=p+r.world({.091*std::cos(i*5.),0,-.081});
            g.line(p,q,.015,shade(Crack,.213));p=q;
        }
    }
}
void treasure(Model& g,const Session& s){
    const Chest& b=s.kept.chest;
    if(s.spilled()){
        if(!(b.taken&1))g.ball(s.droppedLoot(1),{.085,.083,.078},shade(Quartz,.86),7,5);
        if(!(b.taken&2))for(int i=0;i<7;i++){
            auto a=s.droppedLoot(2)+radial(i*2.4)*(.027*std::sqrt(i))-.042*Z+Z*(i*.006);
            g.line(a,a+Z*.013,.046,.046,shade(Gold,.91),14);
        }
        return;
    }
    V p=b.p;
    auto slab=[&](V at,V half,int mat,double tone=.59){g.box({p+at,{}},half,shade(mat,tone));};
    auto stud=[&](V at){g.ball(p+at,{.009,.008,.009},shade(Brass,.78),7,4);};
    slab({0,0,.047},{.49,.33,.047},Iron);
    for(int side:{-1,1}){
        for(int j=0;j<5;j++){
            double z=.126+.082*j;
            slab({0,side*.304,z},{.482,.026,.0405},Wood,.46+.056*((j+2)%4));
            slab({side*.456,0,z},{.026,.278,.0405},Wood,.48+.04*(j%3));
        }
        for(double z:{.086,.495}){
            slab({0,side*.307,z},{.495,.036,.021},DarkGold);
            slab({side*.46,0,z},{.035,.271,.021},DarkGold);
        }
        for(int end:{-1,1}){
            slab({side*.448,end*.334,.292},{.049,.012,.213},Brass,.48);
            slab({side*.487,end*.296,.292},{.011,.05,.213},Brass,.48);
            slab({side*.299,end*.336,.29},{.027,.009,.21},Iron);
            for(double z:{.118,.266,.451}){
                stud({side*.299,end*.346,z});stud({side*.462,end*.347,z});
            }
            slab({side*.49,end*.124,.301},{.013,.034,.048},Iron);
            g.line(p+V{side*.499,end*.124,.317},p+V{side*.547,end*.098,.254},.011,.012,shade(Brass),9);
            stud({side*.506,end*.124,.333});
        }
        g.line(p+V{side*.547,-.101,.254},p+V{side*.547,.101,.254},.02,.02,shade(Leather),12);
        for(int i=0;i<3;i++){
            V a=p+V{side*.299-.061+.041*i,.345,.52};
            g.line(a,a+X*.04,.019,.019,shade(i==1?Brass:Iron),10);
        }
    }
    // Recessed leather tray seated on two rails below the lip.
    for(int side:{-1,1})slab({side*.397,0,.217},{.032,.275,.126},Wood);
    slab({0,0,.354},{.428,.276,.012},Leather,.32);
    slab({.008,0,.394},{.008,.275,.029},DarkGold);
    for(int side:{-1,1}){
        slab({side*.419,0,.405},{.01,.275,.04},Leather,.46);
        slab({0,side*.263,.405},{.409,.012,.04},Leather,.46);
    }
    Pose cover{p+V{0,.345,.52},axes(0,-b.angle)};
    auto lid=[&](V q,V h,int m,double light){g.box({cover.at(q),cover.r},h,shade(m,light));};
    for(int side:{-1,1}){
        lid({0,-.345+side*.31,.015},{.496,.033,.018},DarkGold,.65);
        lid({side*.463,-.345,.015},{.033,.277,.018},DarkGold,.65);
    }
    for(int j=0;j<16;j++){
        double a=pi*j/16,c=pi*(j+1)/16;
        auto pt=[&](double x,double phi,double r){return cover.at({x,-.345-r*std::cos(phi),.029+r*std::sin(phi)*.68});};
        auto plank=[&](double x,double y,double r,double mat){
            g.quad(pt(x,a,r),pt(y,a,r),pt(y,c,r),pt(x,c,r),mat);
        };
        plank(-.48,.48,.326,shade(Wood,.49+.05*(j%3)));
        plank(.465,-.465,.307,shade(Leather,.41+.028*(j%3)));
        for(int side:{-1,1}){
            for(double x:{.464,.48}){
                g.tri(pt(side*x,a,.326),pt(side*x,c,.326),cover.at({side*x,-.345,.029}),shade(Wood,.51));
            }
            for(double x:{.299,.459}){
                plank(side*x-.023,side*x+.023,.331,shade(x>.4?Brass:Iron,.55));
                if(j%4==1)g.ball(pt(side*x,a,.333),{.008,.008,.008},shade(Brass,.78),7,4);
            }
        }
    }
    slab({0,-.345,.403},{.085,.015,.069},Brass);
    slab({0,-.365,.402},{.041,.006,.047},Iron);
    for(int side:{-1,1})for(double z:{.355,.45})stud({side*.067,-.36,z});
    lid({0,-.698,-.026},{.032,.009,.083},Brass,.72);
    g.band(p+V{0,-.378,.398},X,Z,.024,.006,shade(Gold,.72),14);
    slab({0,-.379,.385},{.005,.003,.012},Iron);
    if(b.angle<.015)return;
    slab({.195,-.014,.38},{.121,.109,.014},Leather,.56);
    auto flight=[&](int bit,double start,double delay){
        if(!(b.taken&bit))return 0.;
        return start<0?1.:smooth((s.kept.worldTime-start-delay)/.43);
    };
    auto lift=[&](V source,double f){
        V target=s.head()-Z*.29+unit(flat(p-s.head()))*.37;
        V raised=source+Z*(.26*smooth(f/.4));
        return raised+(target-raised)*smooth((f-.32)/.68);
    };
    double stone=flight(1,b.stoneAt,0);
    if(stone<1.)satchelObject(g,1,{lift(b.stone(),stone),axes(.13+stone,-pi/2+.64*stone)},2.05*(1.-stone));
    for(int i=0;i<6;i++){
        double f=flight(2,b.coinsAt,i*.024);
        if(f>=1.)continue;
        double size=1.-f;
        V start=lift(b.pile(i),f),top=start;
        for(int j=0;j<Chest::count(i);j++){
            V base=start+V{.004*std::sin(i+j),.004*std::cos(j*2.),j*.015}*size;
            top=base+Z*(.015*size);
            g.line(base,base+Z*(.012*size),.048*size,.048*size,shade(DarkGold,.65+.06*(j%2)),20);
            g.line(base+Z*(.012*size),top,.048*size,.046*size,shade(Gold,.84),20);
        }
        g.band(top+Z*(.001*size),X,Y,.037*size,.002*size,shade(Brass,.64),20);
        g.band(top+Z*(.001*size),X,Y,.019*size,.004*size,shade(DarkGold,.62),4);
    }
}
void timber(Model& g,const Log& log){
    Basis r=axes(log.angle,0,log.tilt);
    V up=r.z*.25;
    for(int i=0;i<log.n;i++){
        V a=log.p+r.world(log.contour[i]),b=log.p+r.world(log.contour[(i+1)%log.n]);
        bool cut=length(a-b)>.069;
        g.quad(a-up,b-up,b+up,a+up,shade(cut?Grain:BarkFace,.57+.063*std::cos(i*2.8)));
        g.tri(log.p+up,a+up,b+up,shade(Grain,.71));
        g.tri(log.p-up,b-up,a-up,shade(Grain,.642));
        for(int k=0;k<3;k++){
            double f=.18+k*.289;
            V u=log.p+(a-log.p)*f+up+r.z*.00072;
            V v=log.p+(b-log.p)*f+up+r.z*.00072;
            g.line(u,v,.0016,.0016,shade(Wood,.45),4);
        }
        if(!cut)g.line(a-up,a+up,.007,.009,shade(Bark,.413),5);
    }
}
}
void appleMesh(Model& g,const Apple& a){
    using namespace dye;
    // Sample the first zero of the bitten solid along radial sections.
    // Both the skin and all exposed flesh are part of this one mesh.
    constexpr int n=64,m=42;
    struct Sample {V p;bool inside;};
    std::array<Sample,n*(m+1)> local{};
    auto surface=[&](V d){
        const V point=a.onSkin(d);
        return Sample{point,a.bites>0 && a.flesh(point)};
    };
    for(int j=0;j<=m;j++)for(int i=0;i<n;i++){
        double theta=i*2.*pi/n,phi=(j/double(m)-.5)*pi;
        local[j*n+i]=surface(radial(theta)*std::cos(phi)+Z*std::sin(phi));
    }
    auto draw=[&](Sample u,Sample v,Sample z){
        V p=(u.p+v.p+z.p)/3.;
        // A face bridging the lip belongs to the flesh. Its centroid is
        // inside the solid, so testing only the centroid creates red spikes.
        bool flesh=u.inside || v.inside || z.inside;
        double tone=.678+.091*std::sin(p.x*42+p.y*84)+.083*std::sin(p.y*182+p.z*73);
        g.tri(a.pose.at(u.p),a.pose.at(v.p),a.pose.at(z.p),shade(flesh?Flesh:AppleSkin,flesh?.84:tone));
    };
    auto facet=[&](Sample u,Sample v,Sample z){
        if(u.inside==v.inside && v.inside==z.inside){draw(u,v,z);return;}
        // Split only edges that cross a bite. Both neighbours choose the
        // identical midpoints, including on the seam of the radial sections.
        if(u.inside==v.inside){auto first=u;u=z;z=v;v=first;}
        else if(u.inside==z.inside){auto first=u;u=v;v=z;z=first;}
        auto p=surface(unit(unit(u.p)+unit(v.p))),q=surface(unit(unit(u.p)+unit(z.p)));
        draw(u,p,q);draw(p,v,z);draw(p,z,q);
    };
    for(int j=0;j<m;j++)for(int i=0;i<n;i++){
        int a0=j*n+i,b=j*n+(i+1)%n;
        facet(local[a0],local[b],local[a0+n]);facet(local[b],local[b+n],local[a0+n]);
    }
    V p=a.pose.at({0,0,.032}),q=a.pose.at({.005,.002,.057}),r=a.pose.at({.011,.004,.066});
    g.line(p,q,.0023,.00181,shade(BarkFace,.62));g.line(q,r,.00181,.00167,shade(Bark,.642));
    V tip=a.pose.at({.046,.006,.068});
    V m0=a.pose.at({.026,-.009,.071}),m1=a.pose.at({.027,.014,.076});
    g.tri(q,m0,tip,shade(Leaf,.83));g.tri(q,tip,m1,shade(Green,.89));
    g.line(q,tip,.00064,.00016,shade(Herb,.92),4);
}
void objects(Model& g,const Session& s,bool includeFruit,const V* eye){
    using namespace dye;
    // Authoring calls omit the eye and retain every prop. In live play each
    // movable object is culled independently, including anything brought back.
    auto visible=[&](V p,double extent=0.){return !eye || nearTrialProp(*eye,p,extent);};
    g.begin("Encounter.Masonry");
    for(const auto& b:s.sim.blocks)if(visible(b.position,length(b.half))){
        auto& triangles=g.w.parts.back().tris;
        const auto first=triangles.size();
        masonry(g,b,s.sim.now-b.cutTime);
        if(b.scale<1.)for(size_t i=first;i<triangles.size();i++){
            auto& t=triangles[i];
            for(V* v:{&t.a,&t.b,&t.c})*v=b.position+(*v-b.position)*b.scale;
        }
    }
    g.begin("Encounter.Felling");
    if(!s.sim.breakage.broken(breakage::stumpId) && visible(firewood,1.)){
        g.line(firewood-Z*.41,firewood,.382,.344,shade(BarkFace,.618),18);
        g.line(firewood-Z*.012,firewood+Z*.004,.304,.313,shade(Grain,.637),18);
    }
    for(const auto& log:s.sim.logs)if(visible(log.p,1.))timber(g,log);
    g.begin("Encounter.Offer");
    if(!s.sim.breakage.broken(breakage::trayId) && visible(tray,1.)){
        for(int i:{-1,1})for(int j:{-1,1}){
            V v=tray+V{.229*i,.153*j,-.076};
            g.line(v,v-Z*.94,.039,.026,shade(Bark,.63));
            g.line(v-Z*.23,v+X*(-.199*i),.028,shade(Bark,.49));
        }
        for(int j=-2;j<=2;j++)
            g.box({tray+V{0,j*.086,-.034},{}},{.298,.042,.034},shade(Wood,.61+.039*j));
        for(int s0:{-1,1}){
            g.box({tray+V{s0*.282,0,-.046},{}},{.017,.213,.021},shade(Brass,.64));
        }
        g.band(tray+Z*.0021,X,Y,.083,.011,shade(Brass,.613),32);
    }
    const auto& fruit=s.kept.fruit;
    if(includeFruit && !s.sim.breakage.broken(breakage::fruitId) && !fruit.stowed && (fruit.hand>=0 || visible(fruit.pose.p)))appleMesh(g,fruit);
    if(s.chestReady() && visible(s.kept.chest.p,1.))treasure(g,s);
}
} // namespace ain::play
