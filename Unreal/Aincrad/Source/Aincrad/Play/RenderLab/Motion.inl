#include "Movement.inl"
    void gem(V2 centre,float r,int sides,float rotation0,Vec tint){
        V2 peak=centre+V2(-.17f*r,-.22f*r);
        for(int i=0;i<sides;++i){
            float phi=rotation0+i*tau/sides;
            V2 p=centre+polar(phi,r),q=centre+polar(phi+tau/sides,r);
            Vec c=blend(tint*.48f,tint+ivory*.17f,.5f-.5f*sine(phi+.3f));
            face(peak,p,q,c);
            if(r>.09f)line(peak,p,night,.0035f,.66f);
        }
    }
    void submission(){
        surface();
        int count0=id==92?72:raw;
        int group=id==93?count0:id==92?raw:1;
        int cols=id==93?20:12;
        float dx=1.76f/cols,dy=id==93?.092f:.133f;
        for(int first=0;first<count0;first+=group){
            int amount=limit(count0-first,0,group);
            Vec color=blend(aqua,sky,randf(first+85));
            for(int j=0;j<amount;++j){
                int index0=first+j;
                int x=index0%cols,y=index0/cols;
                V2 p(.12f+(x+.5f)*dx,.061f+(y+.5f)*dy);
                float r=dy*(.237f+.121f*randf(97+index0));
                if(id==93){
                    p.y+=.014f*sine(2.33f*x+time*tau/3+y);
                    color=blend(aqua,lilac,randf(292+index0));
                }
                gem(p,r,6,randf(index0)*tau+(id==93?time:0),color);
                if(id!=93){
                    V2 d(dx*.48f,dy*.464f);
                    if(j==0||x==0)line(p-d,p+V2(-d.x,d.y),color,.004f);
                    if(j==amount-1||x==cols-1)line(p+V2(d.x,-d.y),p+d,color,.004f);
                    line(p-d,p+V2(d.x,-d.y),color,.004f);
                    line(p+V2(-d.x,d.y),p+d,color,.004f);
                }
            }
            ++work;
        }
        secondary=count0;
        line({.12f,.933f},{1.65f,.933f},slate,.028f);
        line({.12f,.933f},{.12f+1.53f*work/72.f,.933f},amber,.028f);
        number(work,{1.861f,.934f},ivory);
    }
    void detailLevel(){
        surface(true);
        int n=raw<4?48:raw<8?24:raw<14?12:raw<19?8:5;
        float radius=.39f/(1+.39f*(raw-1));
        V2 p(.495f,.5f),q(1.475f,.49f);
        gem(p,radius,n,.2f,aqua);
        gem(q,.363f,n,.2f,aqua);
        outline(p-V2(radius,radius),p+V2(radius,radius),amber);
        ring(q,.364f,ivory,.003f,.53f);
        line({p.x+radius,p.y-radius},q-V2(.4f,.365f),sky,.004f,.54f);
        line({p.x+radius,p.y+radius},q+V2(-.4f,.365f),sky,.004f,.54f);
        number(n,{1.91f,.897f},ivory);work=n;
    }
    void mipmaps(){
        constexpr int base=128;
        for(int y=0;y<base;++y)for(int x=0;x<base;++x){
            float k=checker(x/4.f,y/4.f);
            a[x+y*base]=blend(sea,amber,k);
        }
        int n=base;
        for(int j=0;j<raw;++j){
            int half=n/2;
            for(int y=0;y<half;y++)for(int x=0;x<half;x++){
                int k=2*(x+y*n);
                a[x+y*half]=(a[k]+a[k+1]+a[k+n]+a[k+1+n])*.25f;
            }
            n=half;
        }
        pixels([&](int i,int,int,V2 p){
            float v=1.f/(p.y+.14f);
            float offset=time/6;
            V2 uv(fract((p.x-1)*v+offset),fract(v*.67f));
            film[i]=sample(a,uv.x*(n-1),uv.y*(n-1));
        });
        work=n;
    }
    void overdraw(){
        surface();
        for(int i=0;i<size;++i)stencil[i]=0;
        for(int k=0;k<raw;k++){
            V2 p(.168f+.61f*randf(k+62),.19f+.59f*randf(k+37));
            const float radius=.19f+.103f*randf(k+47);
            region(p-V2(radius,radius),p+V2(radius,radius),[&](int i,V2 s){
                if(s.x>=1||mag(s-p)>radius)return;
                ++stencil[i];++work;
                paint(i,k%2?sky:lilac,.42f);
            });
        }
        for(int y=0;y<h;++y)for(int x=0;x<h;++x){
            int i=y*w+x,s=stencil[i];if(!s)continue;
            secondary=s>secondary?s:secondary;
            film[i+h]=s<4?blend(sea,amber,(s-1)/3.f):blend(amber,rose,ramp(4,9,s));
        }
        split();number(secondary,{1.927f,.88f},ivory);
    }
    void atlas(){
        constexpr int cols=80,rows=40;
        // High-contrast neighbors expose bilinear sampling bleed.
        for(int y=0;y<rows;y++)for(int x=0;x<cols;x++){
            bool own=x<40+raw;
            V2 p((x%40-20)*.025f,(y-20)*.025f);
            Vec c=own?sea:rose;
            if(x<40&&rune(p))c=amber;
            if(!own&&mag(p)<.25f)c=ivory;
            a[y*cols+x]=c;
        }
        surface();
        region({.068f,.27f},{.912f,.692f},[&](int i,V2 p){
            film[i]=sample(a,(p.x-.068f)*94,(p.y-.27f)*94,cols,rows);
        });
        outline({.068f,.27f},{.49f,.692f},ivory);
        // Show an expanded footprint across the sprite's rightmost texels.
        region({1.047f,.149f},{1.927f,.851f},[&](int i,V2 p){
            film[i]=sample(a,32+(p.x-1.047f)*18.25f,(p.y-.149f)*55.55f,cols,rows);
        });
        line({1.459f,.127f},{1.459f,.884f},ivory,.006f);
        line({.49f,.27f},{1.047f,.149f},sky,.004f,.47f);
        line({.49f,.692f},{1.047f,.851f},sky,.004f,.47f);
        work=raw;
    }
    void offscreen(){
        int n=raw,m=raw/2;
        for(int y=0;y<m;++y)for(int x=0;x<n;++x){
            float z=0;
            V2 p((x+.5f)*2/n,(y+.5f)/m);
            p.x+=.15f*sine(time*tau/6);
            p.x=clamp(p.x,.001f,1.999f);
            b[y*n+x]=tone(evening(p,z));
        }
        surface(true);
        // The panel narrows toward the right. Invert the projective warp
        // for each destination sample before the texture lookup.
        pixels([&](int i,int,int,V2 p){
            float x=(p.x-.211f)/1.536f;
            float k=1.f-.33f*x;
            float y=(p.y-.5f)/(.837f*k)+.5f;
            if(x<0||x>1||y<0||y>1)return;
            float s=.67f*x/k;
            film[i]=b[limit(int(y*m),0,m-1)*n+limit(int(s*n),0,n-1)];
        });
        line({.211f,.0815f},{1.747f,.2196f},ivory);
        line({.211f,.9185f},{1.747f,.7804f},ivory);
        line({.211f,.0815f},{.211f,.9185f},ivory);
        line({1.747f,.2196f},{1.747f,.7804f},ivory);
        work=n*m;secondary=n;
    }
    void presentation(){
        surface(true);
        // Model a top-to-bottom 60 Hz scan. The left swap chain is
        // allowed to present during scanout. The right latches at vblank.
        constexpr float interval=1000.f/60;
        float scanStart=tick*interval;
        for(int y=0;y<h;++y){
            float t=(y+.5f)/h;if(t<.1f||t>.90f)continue;
            int swap0=int((scanStart+interval*(t-.1f)/.8f)/raw);
            int swap1=int(scanStart/raw);
            float x0=.48f+.31f*sine(.006f*raw*swap0);
            float x1=1.48f+.31f*sine(.006f*raw*swap1);
            for(int x=0;x<w;++x){
                float p=(x+.5f)/h;
                if(absf(p-x0)<.105f)film[y*w+x]=rose;
                if(absf(p-x1)<.105f)film[y*w+x]=aqua;
            }
            if(y&&swap0!=int((scanStart+interval*((y-.5f)/h-.1f)/.8f)/raw)){
                line({.04f,t},{.94f,t},ivory,.008f,.67f);++work;
            }
        }
        outline({.042f,.093f},{.945f,.908f},sky);outline({1.041f,.093f},{1.948f,.908f},sky);
        secondary=int(scanStart/raw);
    }
    void budget(){
        surface(true);
        // Deterministic load trace for navigation; the host separately
        // reports measured timings. Never use this trace as a device score.
        constexpr int n=68;
        for(int j=0;j<n;++j){
            int k=(tick+j)%360;
            float ms=3.24f+u*(11+8*sine(.28f*k)+6*randf(k)+21*fall(.12f*sq(float(k%29)-13)));
            float height=ms*.0179f;
            float x=.067f+.026f*j;
            rect({x,.897f-height},{x+.021f,.897f},ms>16.667f?rose:aqua);
            if(ms>16.667f)++work;
        }
        for(int f=0;f<2;++f){
            float y=.897f-.0179f*(f?33.333f:16.667f);
            line({.06f,y},{1.84f,y},f?amber:ivory,.005f);
            number(f?30:60,{1.955f,y},f?amber:ivory,.024f);
        }
        // A real, bounded workload to profile alongside the controlled trace.
        unsigned digest0=987654321;
        for(int j=0;j<raw*2300;j++)digest0=mixBits(digest0+unsigned(j));
        secondary=int(digest0&0x7fffffffu);
    }
    void motion(){
        switch(id){
        case 81:case 82:case 83:case 84:case 90:combat();break;
        case 85:case 88:case 89:gait();break;
        case 86:ik();break;
        case 87:skinning();break;
        case 91:case 92:case 93:submission();break;
        case 94:detailLevel();break;
        case 95:mipmaps();break;
        case 96:overdraw();break;
        case 97:atlas();break;
        case 98:offscreen();break;
        case 99:presentation();break;
        case 100:budget();break;
        }
    }
