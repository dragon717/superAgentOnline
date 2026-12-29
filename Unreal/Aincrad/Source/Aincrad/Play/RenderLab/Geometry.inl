#include "Rays.inl"
    void rasterSamples(){
        surface(true);
        V2 p0(.17f,.84f),p1(1.05f+.21f*sine(time*tau/6),.11f),p2(1.86f,.67f);
        float s=2.f/raw;
        for(int y=0;y*2<raw;++y)for(int x=0;x<raw;++x){
            V2 p((x+.5f)*s,(y+.5f)*s);
            Vec l=bary(p,p0,p1,p2);if(!inside(l))continue;
            Vec c=aqua*l.x+rose*l.y+sky*l.z;
            rect(p-V2(.47f,.47f)*s,p+V2(.47f,.47f)*s,c);
            if(s>.04f)disk(p,s*.055f,night);
            ++work;
        }
        wire(p0,p1,p2,ivory,.007f);
        disk(p0,.015f,ivory);disk(p1,.015f,ivory);disk(p2,.015f,ivory);
    }
    void incidentLight(){
        surface();
        V2 at0(.57f,.754f);
        line({.057f,.76f},{1.1f,.76f},sky,.018f);
        Vec sum;
        for(int k=0;k<55;++k){
            float th=piL*(k+.5f)/55;
            V2 d(cosine(th),-sine(th));
            float value=fall(21*sq(th-rad(float(raw))));
            Vec energy=amber*(value*1.8f)+sky*.063f;
            sum+=linear(energy)*(-d.y*piL/55);
            V2 p=at0+d*.48f;
            line(at0+d*.08f,p,energy,.011f,.67f);
            disk(p,.008f+value*.004f,energy);
        }
        arrow(at0,{.57f,.16f},ivory);
        V2 src=at0+polar(-rad(float(raw)),.48f);
        glow(src,.122f,amber,.42f);disk(src,.032f,ivory);arrow(src,at0,amber);
        V2 eye(1.55f,.46f);
        Vec result=tone(sum*1.65f);
        disk(eye,.273f,result);ring(eye,.277f,ivory,.005f,.4f);
        line({1.26f,.86f},{1.84f,.86f},slate,.043f);
        line({1.26f,.86f},{1.26f+.58f*luma(result),.86f},amber,.043f);
        work=55;
    }
    void wavingMesh(){
        surface(true);
        auto v=[&](int i,int j){
            float s=i/22.f,t=j/10.f;
            float z=.225f*u*sine(tau*(s*1.27f-time/3)+1.27f*t);
            return V2(.15f+1.51f*s+t*.18f,.286f+t*.396f+z);
        };
        for(int j=0;j<10;++j)for(int i=0;i<22;++i){
            auto p=v(i,j),q=v(i+1,j),r=v(i+1,j+1),s=v(i,j+1);
            Vec color=blend(sea,sky,(j+1)*.064f+.24f*(1+sine(i*.5f-time*2)));
            quad(p,q,r,s,color);
            wire(p,q,r,night,.0045f);wire(p,r,s,night,.0045f);disk(p,.0066f,ivory);
        }
        work=23*11;
    }
    void thermal(){
        constexpr int nw=92,nh=40;
        for(int i=0;i<nw*nh;++i){
            V2 p(float(i%nw),float(i/nw));
            field[i]=0;
            for(int k=0;k<6;k++){
                V2 c(10+14.f*k,20+10.f*sine(k*1.4f));V2 d=p-c;
                field[i]+=fall(dot(d,d)*.24f);
            }
        }
        for(int k=0;k<raw;++k){
            for(int i=0;i<nw*nh;++i){
                bool edge=i%nw==0||i%nw==nw-1||i<nw||i>=nw*(nh-1);
                depth[i]=edge?0:.2f*(field[i]+field[i-1]+field[i+1]+field[i-nw]+field[i+nw]);
            }
            for(int i=0;i<nw*nh;++i)field[i]=depth[i];
        }
        surface();
        for(int i=0;i<nw*nh;++i){
            int x=i%nw,y=i/nw;
            V2 p(.08f+.02f*x,.1f+.02f*y);
            float q=clamp(field[i]*3.f);
            Vec c=blend(blend(slate,sea,root(q)*1.4f),amber,ramp(.2f,.82f,q));
            c=blend(c,ivory,ramp(.8f,1.f,q));
            rect(p,p+V2(.0187f,.0187f),c);
        }
        work=raw*nw*nh;
    }
    void meshlets(){
        surface(true);
        float r=raw*.0085f;
        V2 centre(.96f,.50f);
        for(int j=0;j<6;++j)for(int i=0;i<13;++i){
            V2 c(.16f+i*.139f+.065f*(j%2),.158f+j*.139f);
            const float dist=mag(c-centre);
            if(dist>r){ring(c,.054f,sky,.005f,.27f);continue;}
            ++work;
            int n=dist<.31f?12:6;
            for(int k=0;k<n;++k){
                V2 x=c+polar(tau*k/n,.067f),y=c+polar(tau*(k+1)/n,.067f);
                Vec tint=n>6?amber:aqua;
                face(c,x,y,tint*(.68f+.25f*sine(tau*k/n)));
                line(c,x,night,.003f,.6f);
            }
            secondary+=n;
        }
        ring(centre,r,ivory,.005f,.65f);
        number(work,{1.93f,.086f},ivory);
    }
    Vec localLight(V2 p,Vec n,int j,float range){
        V2 c(.13f+1.72f*fract(.46f+j*.382f+.036f*sine(time*tau/6+j)),.48f+.32f*sine(tau*(j*.42f+time/6)));
        V2 v=c-p;float d=mag(v);
        if(d>=range)return {};
        Vec tint=j%3==0?amber:j%3==1?aqua:lilac;
        ++work;
        return tint*(clamp(dot(n,unit(Vec(v,.125f))))*sq(1-d/range)*3);
    }
    void passes(){
        surface();
        int lights=id==9?raw:10;
        float radius=id==9?.5f:raw*.01f;
        for(int k=0;k<size;k++){depth[k]=8;field[k]=1;a[k]=night;b[k]={};}
        // Objects are drawn back-to-front. The forward path shades every
        // covered sample. The deferred path resolves depth before lighting.
        for(int k=0;k<6;++k){
            const Vec c[]={sky,amber,aqua,lilac,rose,ivory};
            V2 mid(.278f+.286f*k,.5f+(k%2?.10f:-.09f));
            float r=.258f+.057f*sine(k*2.42f);
            region(mid-V2(r,r),mid+V2(r,r),[&](int i,V2 p){
                V2 v=(p-mid)/r;
                if(dot(v,v)>1)return;
                Vec normal(v,root(1-dot(v,v)));
                Vec base=linear(c[k]*.72f+Vec(.11f));
                float z=2.2f-k*.2f-.15f*normal.z;
                if(id==9){
                    Vec light(.19f);
                    for(int j=0;j<lights;++j)light+=localLight(p,normal,j,radius);
                    paint(i,tone(base*light),.82f);
                }else if(z<depth[i]){
                    depth[i]=z;field[i]=.07f+k*.162f;a[i]=base;b[i]=normal;
                }
            });
        }
        if(id==11){
            pixels([&](int i,int,int,V2){
                if(depth[i]==8)return;
                film[i]=raw==1?display(a[i]):raw==2?b[i]*.5f+Vec(.5f):raw==3?Vec((2.6f-depth[i])*.66f):Vec(field[i]);
            });
        }else{
            if(id==10)pixels([&](int i,int,int,V2 p){
                if(depth[i]==8)return;
                Vec light(.14f);
                for(int k=0;k<lights;++k)light+=localLight(p,b[i],k,radius);
                film[i]=tone(a[i]*light);
            });
            for(int j=0;j<lights;++j){
                V2 c(.13f+1.72f*fract(.46f+j*.382f+.036f*sine(time*tau/6+j)),.48f+.32f*sine(tau*(j*.42f+time/6)));
                glow(c,.062f,j%3==0?amber:j%3==1?aqua:lilac,.75f);disk(c,.009f,ivory);
            }
        }
    }
    void depthTest(){
        surface(true);
        for(int j=0;j<size;++j)depth[j]=8;
        auto plane=[&](V2 x,V2 y,V2 z,Vec dz,Vec rgb0){
            tri(x,y,z,[&](int i,Vec l){
                float d=dot(dz,l);if(d>=depth[i])return;
                depth[i]=d;film[i]=rgb0*(.72f+.28f*l.x);
                if(low(low(l.x,l.y),l.z)<.017f)film[i]=ivory;
            });
        };
        plane({.1f,.16f},{1.67f,.27f},{.91f,.94f},{.3f,.8f,.4f},aqua);
        plane({.3f,.73f},{1.91f,.86f},{1.06f,.065f},Vec(.95f,.2f,.5f)+Vec(raw*.007f),rose);
    }
    void stencilPass(){
        surface(true);
        float radius=.0043f*raw;
        pixels([&](int i,int,int,V2 p){stencil[i]=mag(p-V2(1,.5f))<radius;});
        pixels([&](int i,int,int,V2 p){
            if(!stencil[i])return;
            film[i]=blend(lilac,amber,clamp(p.y*1.55f));
            if(mag(p-V2(1.08f,.393f))<.111f)film[i]=ivory;
            for(int j=0;j<3;j++){
                float y=.48f+.121f*j+.063f*sine(17*p.x+j)+.052f*cosine(p.x*27-j);
                if(p.y>y)film[i]=blend(sea,night,.23f+j*.33f);
            }
            ++work;
        });
        ring({1,.5f},radius,ivory,.012f);
    }
    struct ClipPoint {float x,y,z,w;};
    // Explicit model, view and projection stages, then perspective divide.
    static ClipPoint projectCube(Vec p,float model,float distance,float projection=.84f){
        Vec world=rotY(p,model);
        Vec view=rotX(world,.36f)+Vec(0,0,distance);
        return {view.x*projection,view.y*projection,view.z*1.02f-.202f,view.z};
    }
    void cube(){
        surface(true);
        V2 q[8];
        for(int i=0;i<8;i++){
            Vec p(i&1?1.f:-1.f,i&2?1.f:-1.f,i&4?1.f:-1.f);
            auto c=projectCube(p,rad(float(raw)),4.7f,1.04f);
            q[i]=V2(1,.50f)+V2(c.x,c.y)/c.w;
        }
        constexpr int faces[6][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3}};
        const Vec tints[6]={aqua,rose,sky,amber,lilac,sea};
        for(int j=0;j<6;j++){
            auto f=faces[j];
            V2 x=q[f[0]],y=q[f[1]],z=q[f[2]],t=q[f[3]];
            bool front=cross(y-x,z-x)<0;
            if(id==14&&!front)continue;
            ++work;
            if(id==14){
                face(x,y,z,tints[j]*.9f);face(x,z,t,tints[j]*.63f);
                wire(x,y,z,night);wire(x,z,t,night);
            }else{
                Vec color=front?ivory:sea;
                float width=front?.009f:.0035f;
                line(x,y,color,width);line(y,z,color,width);line(z,t,color,width);line(t,x,color,width);
            }
        }
        if(id==19){
            for(int i=0;i<8;++i)disk(q[i],i==0?.02f:.011f,i==0?rose:aqua);
            V2 o(.24f,.75f);
            auto axis=[&](Vec v,Vec c){
                auto pt=projectCube(v,rad(float(raw)),4.7f);
                arrow(o,o+V2(pt.x,pt.y)*.142f,c);
            };
            axis({1,0,0},rose);axis({0,-1,0},aqua);axis({0,0,1},sky);
        }else number(2*work,{1.80f,.82f},ivory,.051f);
    }
    void visibility(){
        surface(true);
        if(id==15){
            V2 origin(.13f,.5f);
            float phi=.135f*sine(time*tau/6),angle0=rad(.5f*raw);
            float farEdge=1.56f;
            float half=farEdge*sine(angle0)/cosine(angle0);
            V2 p=origin+turn({farEdge,half},phi),q=origin+turn({farEdge,-half},phi);
            face(origin,p,q,aqua,.085f);wire(origin,p,q,sky,.005f);
            disk(origin,.024f,ivory);
            for(int k=0;k<83;k++){
                V2 pt(.27f+1.65f*randf(21+k),.054f+.884f*randf(177+k));
                V2 local=turn(pt-origin,-phi);
                float r=.012f+.018f*randf(k+382);
                bool seen=local.x<farEdge+r&&absf(local.y)*cosine(angle0)-local.x*sine(angle0)<=r;
                if(seen){disk(pt,r,aqua);++work;}else ring(pt,r,sky,.004f,.48f);
            }
        }else{
            V2 p(1-u*.82f,.30f),q(1+u*.82f,.76f);
            for(int i=0;i<w;++i)depth[i]=i>=p.x*h&&i<q.x*h?.1f:1.f;
            for(int j=0;j<3;++j)for(int k=0;k<13;++k){
                float x=.116f+.147f*k,y=.18f+.19f*j+.125f*randf(91*k+17*j);
                float half=.042f+.016f*randf(j+k),height=.055f;
                bool hidden=y-height>p.y&&y+height<q.y;
                for(int i=int((x-half)*h);hidden&&i<=int((x+half)*h);++i)hidden&=depth[i]<.5f;
                if(!hidden){rect({x-half,y-height},{x+half,y+height},aqua);++work;}
                else outline({x-half,y-height},{x+half,y+height},sky,.005f,.62f);
            }
            rect(p,q,slate,.69f);outline(p,q,amber);
        }
        number(work,{1.905f,.91f},ivory);
    }
    void unwrap(){
        surface(true);
        // Six copies of the same tessellated quad, interpolated from cube
        // space to a cut cross layout. Z is used for the hidden faces.
        for(int i=0;i<size;++i)depth[i]=12;
        const Vec centers[]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0},{0,-1,0},{0,1,0}};
        const Vec col[]={aqua,sky,amber,rose,lilac,sea};
        for(int f=0;f<6;++f){
            auto map=[&](float s,float t){
                Vec p=centers[f];
                p+=f<4?Vec(-p.z*s,t,p.x*s):Vec(s,0,-t*p.y);
                auto clip=projectCube(p,.52f,5,1.05f);
                V2 cubeSpace(.95f+clip.x/clip.w,.49f+clip.y/clip.w);
                V2 cells(.85f+(f<3?.282f*f:f==3?-.282f:0),.5f+(f==4?-.282f:f==5?.282f:0));
                auto loc=blend(cubeSpace,cells+V2(s,t)*.139f,u);
                return Vec(loc,blend(clip.w,1.f,u));
            };
            for(int y=0;y<6;++y)for(int x=0;x<6;++x){
                float l=x/3.f-1,t=y/3.f-1;
                Vec p=map(l,t),q=map(l+1/3.f,t),r=map(l+1/3.f,t+1/3.f),s=map(l,t+1/3.f);
                Vec tint=col[f]*((x+y)%2?.45f:1.f);
                if(x==0&&y==0)tint=ivory;
                auto panel=[&](Vec x0,Vec y0,Vec z0){
                    tri(x0.xy(),y0.xy(),z0.xy(),[&](int i,Vec m){
                        float z=m.x*x0.z+m.y*y0.z+m.z*z0.z;
                        if(z>=depth[i])return;
                        depth[i]=z;film[i]=tint;
                    });
                };
                panel(p,q,r);panel(p,r,s);
            }
        }
    }
    void homogeneous(){
        surface(true);
        const int rows=13;
        V2 pts[rows][11];
        for(int j=0;j<rows;++j){
            float v=j/12.f,w0=blend(1.f,float(raw),v);
            for(int k=0;k<11;k++){
                float dx=(k-5)*.174f,dy=.36f-.72f*v;
                V2 p=V2(1,.49f)+V2(dx,dy)/w0;
                pts[j][k]=p;
                if(k)line(pts[j][k-1],p,blend(aqua,sky,v),.005f);
                if(j)line(pts[j-1][k],p,k%5?sky:ivory,.005f);
                if(j%4==0&&k%5==0)disk(p,.009f,amber);
            }
        }
        number(raw,{1.85f,.15f},amber,.041f);
    }
    void geometry(){
        switch(id){
        case 1:rasterSamples();break;
        case 2:case 3:opticalRoom();break;
        case 4:incidentLight();break;
        case 5:wavingMesh();break;
        case 6:
            surface(true);
            tri({.13f,.86f},{1.02f,.09f},{1.86f,.76f},[&](int i,Vec l){
                float bands=.5f+.5f*sine(raw*tau*(l.x+.35f*l.z)+time*tau/3);
                film[i]=blend(amber*l.x+sky*l.y+aqua*l.z,night,.84f*ramp(.3f,.44f,bands));
                ++work;
            });
            wire({.13f,.86f},{1.02f,.09f},{1.86f,.76f},ivory);
            break;
        case 7:thermal();break;
        case 8:meshlets();break;
        case 9:case 10:case 11:passes();break;
        case 12:depthTest();break;
        case 13:stencilPass();break;
        case 14:case 19:cube();break;
        case 15:case 16:visibility();break;
        case 17:unwrap();break;
        case 18:
            surface();
            pixels([&](int i,int,int,V2 p){
                V2 v=(p-V2(1,.5f))/.42f;
                if(dot(v,v)>=1)return;
                Vec n(v,root(1-dot(v,v)));
                Vec t=unit(cross({0,1,0},n)),s=cross(n,t);
                float a0=rad(raw)+.1f*sine(time*tau/6);
                V2 uv=turn(v,-a0);
                Vec bump=unit(n+(t*cosine(a0)+s*sine(a0))*(.44f*sine(45*uv.x)));
                Vec key=unit({-.53f,-.63f,.68f});
                film[i]=sea*(.28f+clamp(dot(key,bump)))+ivory*power(clamp(dot(unit(key+Vec(0,0,1)),bump)),27);
            });
            arrow({.28f,.60f},V2(.28f,.60f)+polar(rad(raw),.195f),rose);
            arrow({.28f,.60f},V2(.28f,.60f)+perp(polar(rad(raw),.195f)),aqua);break;
        case 20:homogeneous();break;
        }
    }
