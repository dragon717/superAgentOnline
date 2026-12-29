    void sparks(){
        surface();
        const int count0=id==63?182:raw;
        for(int j=0;j<count0;j++){
            float phase=fract(time*(id==62?.16f:.5f)+randf(j+495));
            float strength=randf(j+85);
            V2 point,velocity;
            Vec tint=blend(rose,amber,strength);
            if(id==62){
                float angle0=tau*(randf(389+j)+phase*(.6f+1.25f*strength));
                float r=.028f+.832f*phase;
                point={1+cosine(angle0)*r,.5f+sine(angle0)*r*.48f};
                velocity={-sine(angle0),.48f*cosine(angle0)};
                tint=blend(lilac,aqua,.5f+.5f*sine(angle0*3+time));
            }else{
                float half=id==63?.5f*rad(raw):.65f;
                float theta=(randf(j+139)-.5f)*2*half;
                float v0=1.52f+.73f*strength;
                if(id==63){
                    V2 nozzle(.172f,.5f);
                    velocity=polar(theta,1.83f);
                    point=nozzle+velocity*phase;tint=blend(sky,aqua,strength);
                }else{
                    V2 origin(1,.88f),speed=polar(theta-piL*.5f,v0);
                    point=origin+speed*phase+V2(0,1.86f*phase*phase);
                    velocity=speed+V2(0,3.72f*phase);
                }
            }
            float life=ramp(1.f,.55f,phase);
            glow(point,.03f*life+.006f,tint,.28f*life);
            line(point,point-velocity*.013f,tint,.006f+.009f*life,.85f*life);
        }
        if(id==63){
            rect({.05f,.449f},{.172f,.551f},sea);line({.172f,.445f},{.172f,.555f},ivory,.014f);
            for(int k=-1;k<2;k+=2)line({.172f,.50f},V2(.172f,.50f)+polar(k*rad(.5f*raw),1.75f),amber,.005f,.85f);
        }
        if(id==61){
            glow({1,.88f},.079f,amber,.78f);disk({1,.88f},.022f,ivory);
            line({.83f,.922f},{1.17f,.922f},aqua);
        }
        work=count0;
    }
    void cards(){
        surface(true);
        float az=rad(raw);
        for(int j=0;j<7;++j){
            const float x=-1.34f+j*.38f,z=1.32f+.33f*randf(6+j);
            V2 v=turn({x,z},az*.58f);
            float d=3.48f+v.y;
            float cx=.87f+2.35f*v.x/d,ground=.46f+.98f/d;
            if(cx<.02f||cx>1.99f)continue;
            float height=(1.44f+randf(j)*.68f)/d;
            V2 toe(cx,ground);
            line(toe,toe-V2(0,height*.54f),amber,.022f);
            for(int i=0;i<3;i++){
                V2 crown=toe-V2(0,height*(.49f+.19f*i));
                float width=height*(.34f-.064f*i);
                face(crown+V2(0,-height*.19f),crown+V2(-width,height*.20f),crown+V2(width,height*.20f),
                     blend(sea,aqua,i*.26f+.19f*randf(j)));
            }
            outline(toe+V2(-height*.35f,-height*1.067f),toe+V2(height*.35f,0),sky,.003f,.41f);
        }
        float dx=.164f*cosine(az);
        rect({1.658f-dx,.19f},{1.658f+dx,.72f},amber,.64f);
        outline({1.658f-dx,.19f},{1.658f+dx,.72f},ivory,.005f);
    }
    void trail(){
        surface();
        auto pos=[&](float t){
            t=t*tau/3;
            return V2(1+.76f*sine(t),.50f+.31f*sine(2*t+.42f));
        };
        V2 lastA,lastB;
        for(int j=raw;j>=0;--j){
            float s=1-float(j)/raw,t=time-j/60.f;
            V2 p=pos(t),n=unit(perp(pos(t+.001f)-pos(t-.001f)))*(.046f*s+.002f);
            V2 left=p-n,right=p+n;
            if(j!=raw){
                quad(lastA,lastB,right,left,blend(slate,sky,s));
                line(lastA,left,ivory,.008f,s);
                line(lastB,right,aqua,.007f,s);
            }
            lastA=left;lastB=right;
        }
        glow(pos(time),.12f,sky,.8f);disk(pos(time),.036f,ivory);
        work=raw*2;
    }
    void flipbook(){
        constexpr int cell=32,row=cell*4;
        for(int y=0;y<row;++y)for(int x=0;x<row;++x){
            int index0=x/cell+4*(y/cell);
            float t=(index0+.25f)/16;
            V2 d((x%cell+.5f)/cell-.5f,(y%cell+.5f)/cell-.5f);
            float r=mag(d),v=angle(d.y,d.x);
            float envelope=fall(390*sq(r-.39f*t-.025f*sine(7*v)));
            float streak=power(clamp(cosine(v*13)),6)*fall(192*sq(r-.48f*t));
            a[y*row+x]=night+(amber*envelope+rose*streak+ivory*fall(70*dot(d,d)))*(1-t*t);
        }
        int frame=int(time*raw)%16;
        pixels([&](int i,int,int,V2 p){
            V2 uv(fract(p.x),p.y);
            V2 src=p.x<1?uv*row:(uv*float(cell-1)+V2((frame%4)*cell,(frame/4)*cell));
            film[i]=sample(a,src.x,src.y,row,row);
        });
        V2 corner(.25f*(frame%4),.25f*(frame/4));
        outline(corner,corner+V2(.25f,.25f),aqua,.011f);
        split();work=frame+1;
    }
    void vectorStudy(){
        surface(true);
        auto velocity=[&](V2 p){
            V2 v=p-V2(1,.5f);
            return perp(v)*(.42f*u/(.044f+dot(v,v)))+V2(.26f,.035f*sine(9*p.x+time));
        };
        for(int j=0;j<9;++j)for(int i=0;i<18;++i){
            V2 p(.061f+.108f*i,.064f+.108f*j);
            arrow(p,p+velocity(p)*.084f,sky,.004f,.32f);
        }
        for(int j=0;j<32;++j){
            V2 p(.12f+1.07f*randf(j+21),.129f+.72f*randf(j+12));
            int steps=14+int(37*fract(time*.5f+randf(j)));
            for(int k=0;k<steps;++k){
                V2 next=p+velocity(p+velocity(p)*.017f)*.034f;
                line(p,next,aqua,.007f,.16f+.71f*k/steps);p=next;
            }
            disk(p,.012f,amber);
        }
    }
    void cellular(){
        pixels([&](int i,int,int,V2 p){
            p=p*float(raw);
            int x=int(p.x),y=int(p.y);
            float nearest=5,second=5,tint=0;
            for(int j=y-1;j<=y+1;++j)for(int k=x-1;k<=x+1;++k){
                float r=random2(k,j);
                V2 v=V2(k+.5f,j+.5f)+polar(tau*(r+time/6),.338f)-p;
                float d=dot(v,v);
                if(d<nearest){second=nearest;nearest=d;tint=r;}
                else second=low(d,second);
            }
            float edge=root(second)-root(nearest);
            film[i]=blend(night,blend(sea,sky,tint)*(.9f-.52f*nearest),ramp(0,.061f,edge));
            if(nearest<.0019f)film[i]=ivory;
        });
    }
    static bool rune(V2 p){
        float radius=mag(p);
        return absf(radius-.26f)<.014f||absf(absf(p.x)+absf(p.y)-.166f)<.021f||
            (low(absf(p.x),absf(p.y))<.011f&&radius<.34f);
    }
    void textureStudy(){
        surface();
        pixels([&](int i,int,int,V2 p){
            V2 d=p-V2(1,.50f);
            if(id==68){
                float n=fractal(2.3f*p.x+time*.26f,2.3f*p.y,raw);
                Vec land=blend(sea,amber,ramp(.41f,.695f,n));
                film[i]=blend(slate,land,ramp(.027f,.48f,n))+ivory*(.17f*ramp(.91f,.98f,fract(n*10)));
            }
            if(id==70){
                float v=fractal(4*p.x+.28f*time,p.y*4);
                float dist=absf(d.x)*.69f+absf(d.y)-.43f;
                if(dist>0||v<u)return;
                Vec c=blend(sea,sky,clamp(.5f+1.6f*d.y-1.5f*d.x));
                if(rune(d))c=ivory;
                film[i]=blend(Vec(2.f,1.08f,.12f),c,ramp(.0f,.069f,v-u));
            }
            if(id==71){
                if(absf(d.y)>.324f)return;
                float x=p.x-time*(raw*.01f),v=fractal(4*x,4*p.y);
                float s=.5f+.5f*sine(tau*(p.y*8+v));
                film[i]=blend(slate,sea,s)+sky*(power(s,11)*.76f);
            }
            if(id==72){
                float r=mag(d),phase=angle(d.y,d.x)/tau;
                float delta=phase*raw+time*.94f-r*4;
                float mark=.51f+.49f*cosine(tau*delta);
                film[i]+=sky*(fall(690*sq(r-.347f))*(1+mark))+
                        aqua*(fall(155*sq(r-.218f))*mark)+ivory*(fall(3600*sq(r-.44f))*mark);
            }
            if(id==73){
                float z=.13f*sine(7*d.x+1.27f*d.y);
                Vec n=unit({-.91f*cosine(7*d.x+1.27f*d.y),-.1651f*cosine(7*d.x+1.27f*d.y),1});
                Vec proj=rotY(Vec(d,z),rad(raw));
                float energy=.39f+.61f*clamp(dot(n,unit({-.66f,-.67f,.51f})));
                bool hit=absf(proj.z)<.35f&&rune(proj.xy());
                Vec base=blend(slate,sky,.29f+.08f*checker(p.x*12,p.y*12));
                film[i]=(hit?amber:base)*energy;
                if(absf(boxDist(proj.xy(),{.374f,.374f}))<.004f&&absf(proj.z)<.35f)film[i]=ivory;
            }
        });
        if(id==71)outline({.025f,.172f},{1.975f,.828f},ivory,.004f,.7f);
    }
#include "Fluids.inl"
    void vat(){
        constexpr int knots=34,frames=38;
        // Encode each knot's position into an RGB strip. Decode only the
        // two rows bracketing the animation time and keep the index buffer.
        for(int j=0;j<frames;j++)for(int i=0;i<knots;++i){
            float x=i/(knots-1.f),p=j*tau/frames;
            a[j*knots+i]={x,.48f+.27f*sine(x*8+p)+.12f*sine(5*x-p*2),.52f+.4f*cosine(11*x+p)};
        }
        float sample0=fract(time*.005f*raw)*frames;
        int left=int(sample0),right=(left+1)%frames;
        surface();
        region({.1f,.1f},{.79f,.896f},[&](int i,V2 p){
            int s=limit(int((p.x-.1f)*knots/.69f),0,knots-1);
            int k=limit(int((p.y-.1f)*frames/.796f),0,frames-1);
            film[i]=a[k*knots+s];
        });
        outline({.08f,.097f+.796f*left/frames},{.81f,.097f+.796f*(left+1)/frames},ivory);
        V2 prev;
        for(int j=0;j<knots;++j){
            Vec p=blend(a[left*knots+j],a[right*knots+j],sample0-left);
            V2 point(1.f+.88f*p.x,.12f+.76f*p.y);
            if(j)line(prev,point,blend(aqua,sky,p.z),.018f);
            disk(point,.014f,ivory);prev=point;
        }
        split(.906f);work=knots;secondary=frames;
    }
    static float volumeNoise(Vec p){
        // Interpolate across two neighbouring Z slices of a 3-D lattice.
        float z=floorL(p.z),r=p.z-z;
        return blend(noise(p.x+3*z,p.y+5*z),noise(p.x+3*z+3,p.y+5*z+5),r*r*(3-2*r));
    }
    void volume(){
        const int step=h>120?(h+119)/120:1;
        for(int y=0;y<h;y+=step)for(int x=0;x<w;x+=step){
            auto p=at(x,y);Vec sky0=blend(rgb(0x3a6687),rgb(0xffbe85),p.y);
            Vec light;float trans=1;
            for(int j=0;j<23;++j){
                float z=(j+.5f)/23-.5f;
                Vec v(p.x-1,p.y-.54f,z);
                Vec n=v*3.3f+Vec(time*.28f,.17f*time,.23f*time);
                float base=1-sq(v.x*1.135f)-sq(v.y*3.54f)-sq(z*2.4f);
                if(base<-.56f)continue;
                float field0=volumeNoise(n)+.44f*volumeNoise(n*2.45f);
                float density=high(0,base*.56f+.84f*field0);
                float tr=fall(.0062f*raw*density);
                float height=clamp(.49f-v.y*1.94f-.21f*z+.37f*field0);
                Vec scatter=blend(rgb(0x72465e),rgb(0xfff8ec),height);
                light+=scatter*(trans*(1-tr));trans*=tr;
                if(trans<.009f)break;
            }
            Vec c=light+sky0*trans;
            for(int j=y;j<y+step&&j<h;++j)for(int i=x;i<x+step&&i<w;++i)film[j*w+i]=c;
        }
    }
    static float sceneDistance(Vec p,float ct,float st){
        float y=p.y*ct-p.z*st,z=p.z*ct+p.y*st;
        float toroid=length2(length2(p.x,y)-.66f,z)-.159f;
        Vec d=p-Vec(.146f*ct,.17f*st,.04f);
        return low(toroid,mag(d)-.225f);
    }
    void march(){
        float a0=.7f+.46f*sine(time*tau/6),ct=cosine(a0),st=sine(a0);
        pixels([&](int i,int,int,V2 p){
            Vec ray=unit({p.x-1,p.y-.5f,1.44f});
            Vec pos(0,0,-2.85f);bool found=false;
            for(int j=0;j<raw;++j){
                float d=sceneDistance(pos,ct,st);++work;
                if(d<.001f){found=true;break;}
                pos+=ray*d;if(pos.z>1.4f)break;
            }
            if(!found){film[i]=blend(night,slate,p.y);return;}
            constexpr float eps=.001f;
            auto diff=[&](Vec dir){return sceneDistance(pos+dir,ct,st)-sceneDistance(pos-dir,ct,st);};
            Vec n=unit({diff({eps,0,0}),diff({0,eps,0}),diff({0,0,eps})});
            Vec albedo=mag(pos)<.48f?amber:aqua;
            Vec l=unit({-.6f,-.89f,-.57f});
            film[i]=albedo*(.16f+.78f*clamp(dot(n,l)))+ivory*power(clamp(dot(n,unit(l-ray))),40);
            ++secondary;
        });
    }
    void distances(){
        pixels([&](int i,int,int,V2 p){
            float circle=mag(p-V2(.75f+.067f*sine(time*tau/3),.51f))-.239f;
            float box=boxDist(turn(p-V2(1.256f,.472f),.32f),{.185f,.164f})-.043f;
            float radius=u*.46f;
            float t=radius>0?clamp(.5f+.5f*(box-circle)/radius):0;
            float d=radius>0?blend(box,circle,t)-radius*t*(1-t):low(circle,box);
            Vec tint=d<0?aqua:amber;
            film[i]=blend(night,tint,.16f+.31f*fall(4*absf(d)));
            if(fract(absf(d)*18)<.088f)film[i]+=tint*.35f;
            if(absf(d)<.006f)film[i]=ivory;
        });
    }
    void effects(){
        switch(id){
        case 61:case 62:case 63:sparks();break;
        case 64:cards();break;
        case 65:trail();break;
        case 66:flipbook();break;
        case 67:vectorStudy();break;
        case 68:case 70:case 71:case 72:case 73:textureStudy();break;
        case 69:cellular();break;
        case 74:dye();break;
        case 75:fragments();break;
        case 76:cloth();break;
        case 77:vat();break;
        case 78:volume();break;
        case 79:march();break;
        case 80:distances();break;
        }
    }
