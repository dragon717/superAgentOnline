    // A linear HDR miniature. Depth, occluders, colors and emissive details
    // come from the same scene for every lens, film and reconstruction test.
    static Vec evening(V2 p,float& z){
        float x=p.x,y=p.y;z=18;
        Vec sky0=blend(Vec(.043f,.084f,.23f),Vec(1.34f,.447f,.14f),ramp(-.08f,.54f,y));
        V2 d=p-V2(1.38f,.34f);
        float radius=mag(d);
        sky0+=Vec(1.91f,.78f,.147f)*fall(13*radius);
        if(radius<.111f)sky0=Vec(8.9f,4.25f,1.3f)*(1.12f-.38f*radius/.111f);
        Vec c=sky0;
        for(int j=0;j<3;j++){
            float ridge=.432f+j*.083f+.067f*sine(x*5.5f+j*3.11f)
                  +.042f*sine(14*x+1.7f*j)+.013f*cosine(45*x+3.4f*j);
            if(y>ridge){z=14-2.4f*j;c=blend(Vec(.32f,.152f,.168f),Vec(.019f,.043f,.083f),j*.48f);}
        }
        if(y>.651f){
            z=2.8f+6.2f*ramp(1,.65f,y);
            float streak=fract(103*y+.25f*sine(37*x+64*y));
            float wave=.5f+.5f*sine(196*y+23*noise(x*4,y*12));
            c=blend(Vec(.016f,.086f,.12f),Vec(.35f,.21f,.195f),ramp(.97f,.65f,y));
            c*=.73f+.37f*wave;
            float f=absf(x-1.38f)+wave*.11f+.015f*streak;
            if(f<.138f+(y-.65f)*.095f)c+=Vec(4.f,1.19f,.21f)*(.2f+.67f*streak);
        }
        // Dark pines and a few high-frequency windows reveal filter artifacts.
        float k=floorL(x*18),axis=(k+.5f+.19f*sine(8*k))/18;
        if(k<=15||k>28){
            float height=.063f+.21f*randf(unsigned(k)+115);
            float q=(.686f-y)/height;
            if(q>0&&q<1&&absf(x-axis)<height*(1-q)*(.23f+.12f*fract(q*3.8f))){
                c=Vec(.01f,.022f,.043f);z=8;
            }
        }
        float shore=.945f-.168f*cosine(2.72f*x)+.014f*sine(15*x);
        if(y>shore){c=Vec(.006f,.015f,.025f);z=2;}
        return c;
    }
    void landscape(){
        pixels([&](int i,int,int,V2 p){a[i]=evening(p,depth[i]);});
        for(int j=0;j<3;j++){
            V2 point(.218f+.316f*j,.442f+.054f*j);
            float s=1.f-.274f*j;
            region(point-V2(.13f,.2f)*s,point+V2(.13f,.64f)*s,[&](int i,V2 p){
                V2 q=(p-point)/s;
                float dx=absf(q.x);
                bool cap=q.y>=-.154f&&q.y<-.079f&&dx<.126f*((q.y+.154f)/.075f);
                bool cage=dx<.089f&&q.y>=-.08f&&q.y<.104f;
                bool beam=dx<.019f&&q.y>=.1f;
                if(!(cap||cage||beam))return;
                depth[i]=1.7f+j*(j==2?3.78f:3.31f);
                Vec c=Vec(.014f,.021f,.032f);
                if(cage&&dx<.071f&&dx>.006f&&q.y>-.065f&&q.y<.077f){
                    float v=1.2f+6*fall(dot(q,q)*270);
                    c=Vec(1,.44f,.086f)*v;
                }
                a[i]=c;
            });
        }
    }
    static Vec filmic(Vec c){
        auto grade=[](float x){
            return root(clamp((x*(2.51f*x+.03f))/(x*(2.43f*x+.59f)+.14f)));
        };
        return {grade(c.x),grade(c.y),grade(c.z)};
    }
    void exponentChart(){
        surface();
        constexpr int n=9;
        float gamma=raw*.1f;
        for(int j=0;j<n;++j){
            float level=(j+1)/10.f,grid=.071f+j*.207f;
            region({grid,.176f},{grid+.2f,.82f},[&](int i,V2 p){
                if(p.x<grid||p.x>grid+.201f||p.y<.18f||p.y>.82f)return;
                int x=i%w,y=i/w;
                float displayValue=power(level,1/gamma);
                float ordered=fract(.5f*x+.25f*y+.107f*(x+y));
                film[i]=Vec(p.y<.46f?(ordered<level?1.f:0.f):displayValue);
            });
        }
        line({.06f,.457f},{1.94f,.457f},night,.015f);
        for(int j=1;j<100;++j){
            float x=j*.01f,x0=x-.01f;
            line({.07f+1.85f*x0,.923f-.81f*power(x0,1/gamma)},
                 {.07f+1.85f*x,.923f-.81f*power(x,1/gamma)},aqua,.009f);
        }
    }
    void bloom(){
        for(int i=0;i<size;i++){
            float val=luma(a[i]);film[i]=a[i]*clamp((val-.95f)/high(.01f,val));
        }
        for(int pass=0;pass<2;++pass){
            pixels([&](int i,int x,int y,V2){
                Vec sum;float norm=0;
                for(int j=-9;j<=9;++j){
                    int d=int(h*.0082f*j);float scale=fall(j*j*.037f);
                    if(pass)sum+=b[index(x,y+d)]*scale;
                    else sum+=film[index(x+d,y)]*scale;
                    norm+=scale;
                }
                if(pass)film[i]=tone(a[i]+sum*(raw*.02f/norm));
                else b[i]=sum/norm;
            });
        }
    }
    void focusBlur(){
        pixels([&](int i,int x,int y,V2){
            auto circle=[&](float z){return clamp(.28f*absf(z-raw)/z,0,.085f)*h;};
            float r=circle(depth[i]);Vec sum=a[i];float total=1;
            for(int k=0;k<32;++k){
                V2 offset=polar(k*2.399963f,root((k+.5f)/32)*r);
                int j=index(x+int(offset.x),y+int(offset.y));
                if(depth[i]<depth[j]-.6f&&r<.025f*h)continue;
                float weight=depth[j]<depth[i]?clamp(circle(depth[j])-mag(offset)+1):1;
                sum+=a[j]*weight;total+=weight;
            }
            film[i]=tone(sum/total);
        });
    }
    void shutter(){
        auto position=[](float t){return V2(1+.704f*sine(t*tau),.47f+.184f*cosine(t*tau));};
        pixels([&](int i,int,int,V2 p){
            float k=0;
            for(int s=0;s<24;++s){
                float dt=(s/23.f-.5f)*(raw/360.f)/12;
                auto v=p-position(time+dt);
                k+=ramp(.083f,.079f,mag(v));
            }
            film[i]=tone(blend(a[i],Vec(.11f,2.13f,3.71f),k/24.f));
        });
    }
    void lookup(){
        constexpr int layers=12;
        for(int iz=0;iz<layers;iz++)for(int iy=0;iy<layers;iy++)for(int ix=0;ix<layers;ix++){
            Vec in=Vec(float(ix),float(iy),float(iz))/float(layers-1);
            float light=luma(in);
            Vec grade=blend(Vec(.045f,.13f,.22f),Vec(1.12f,.8f,.46f),ramp(.11f,.87f,light));
            b[ix+layers*(iy+layers*iz)]=blend(in,grade,.68f)+Vec(.01f,.037f,.04f);
        }
        for(int j=0;j<size;++j){
            Vec input=tone(a[j]),coord=input*(layers-1);
            int left=limit(int(coord.z),0,layers-2);
            auto slice=[&](int z){return sample(b+z*layers*layers,coord.x,coord.y,layers,layers);};
            Vec graded=blend(slice(left),slice(left+1),coord.z-left);
            film[j]=blend(input,graded,u);work+=8;
        }
    }
    void post(){
        if(id==44){exponentChart();return;}
        landscape();
        if(id==45){bloom();return;}
        if(id==46){focusBlur();return;}
        if(id==47){shutter();return;}
        if(id==58){lookup();return;}
        if(id==60){
            float logAverage=0;
            for(int k=0;k<size;k+=12)logAverage+=logL(high(.001f,luma(a[k])));
            float target=.20f/naturalExp(logAverage*12/size);
            auto sunlight=[](float t){return .067f+1.92f*ramp(.06f,.23f,fract(t/6))*ramp(.78f,.52f,fract(t/6));};
            float exposure=target/sunlight(0);
            for(int f=1;f<=tick;f++)exposure=blend(exposure,target/sunlight(f/60.f),1.f-fall(raw*.0018f));
            float amount=exposure*sunlight(time);
            for(int i=0;i<size;++i)film[i]=tone(a[i]*amount);
            rect({.09f,.921f},{.66f,.939f},night,.82f);
            rect({.09f,.921f},{.09f+.57f*reinhard(exposure),.939f},ivory);
            work=int(exposure*100);return;
        }
        pixels([&](int i,int x,int y,V2 p){
            V2 d=p-V2(1,.5f);
            if(id==41){
                Vec blur=(a[index(x-1,y)]+a[index(x+1,y)]+a[index(x,y-1)]+a[index(x,y+1)])*.25f;
                film[i]=tone(a[i]+(a[i]-blur)*(raw*.01f));
            }
            if(id==42){
                Vec orig=tap(a,{.50f+fract(p.x),p.y});
                Vec highRange=orig*(.33f+.67f*raw);
                if(x<w/2)highRange=Vec(clamp(highRange.x),clamp(highRange.y),clamp(highRange.z));
                film[i]=tone(highRange*(1.2f/(.33f+.67f*raw)));
            }
            if(id==43)film[i]=filmic(a[i]*naturalExp(raw*.69314718f));
            if(id==48){
                Vec sum;
                for(int j=0;j<17;++j)sum+=tap(a,p-d*(j*u*.029f));
                film[i]=tone(sum/17);
            }
            if(id==49){
                V2 delta=d*(raw/160.f*dot(d,d));
                film[i]=tone({tap(a,p+delta).x,a[i].y,tap(a,p-delta).z});
            }
            if(id==50)film[i]=tone(a[i])*(1-u*ramp(.21f,1.05f,mag(d)));
            if(id==57){
                V2 offset(noise(5*p.x+time,16*p.y+2*time),noise(9*p.x,22*p.y+time));
                film[i]=tone(tap(a,p+offset*(ramp(.14f,.74f,p.y)*raw/220)));
            }
        });
        if(id==42)split();
    }
    static bool testShape(V2 p){
        return inside(bary(p,{.14f,.86f},{.68f,.122f},{1.84f,.29f}))||
            absf(mag(p-V2(1.42f,.54f))-.293f)<.022f;
    }
    static Vec fabric(V2 p){
        return blend(aqua,amber,clamp(.5f+.6f*sine(79*p.x+3.7f*p.y)));
    }
    void spatialAA(){
        constexpr int cols=116,rows=58;
        const int n=id==51?raw*raw:raw;
        for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
            V2 centre((x+.5f)/rows,(y+.5f)/rows);
            Vec sum;
            for(int k=0;k<n;++k){
                V2 off=id==51?V2((k%raw+.5f)/raw,(k/raw+.5f)/raw):V2((k+.5f)/n,fract(.5f+(k-(n-1)*.5f)*.618034f));
                auto p=V2(float(x),float(y))/rows+off/rows;
                sum+=testShape(p)?fabric(id==51?p:centre):night;
            }
            a[x+y*cols]=sum/float(n);
        }
        pixels([&](int i,int x,int y,V2){film[i]=a[x*cols/w+(y*rows/h)*cols];});
        work=cols*rows*n;secondary=cols*rows*(id==51?n:1);
    }
    void temporalAA(){
        constexpr int cols=150,rows=75;
        auto offset=[](float t){return .206f*sine(t*tau/3);};
        auto jitter=[](int f){return V2(fract(.5f+.75487767f*f),fract(.5f+.56984029f*f));};
        auto coverage=[](V2 p){
            float d=mag(p-V2(1,.5f));
            return (d>.215f&&d<.36f&&fract(d*42)<.34f)
                ||absf(p.y-.298f-.24f*p.x)<.013f||absf(p.x+.22f*p.y-1.11f)<.012f;
        };
        for(int i=0;i<rows*cols;++i)b[i]={};
        // Reconstruct a deterministic history when seeking backwards.
        // Each history frame has its own jittered grid and object motion.
        for(int k=0;k<raw;k++){
            V2 shift=jitter((tick+360-k)%360);
            float old=offset((tick-k)/60.f);
            for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
                auto p=(V2(float(x),float(y))+shift)/rows;
                p.x-=old;
                a[x+cols*y]=coverage(p)?blend(amber,aqua,.5f*p.x):night;
            }
            float dx=(old-offset(time))*rows;
            for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
                int prev=limit(int(floorL(x+dx+1-shift.x)),0,cols-1);
                int i=x+cols*y;
                b[i]+=a[prev+cols*y]/float(raw);
            }
        }
        pixels([&](int i,int x,int y,V2){film[i]=b[x*cols/w+(y*rows/h)*cols];});
        work=rows*cols*raw;
    }
    static Vec resolutionTarget(V2 p,float t){
        V2 v=p-V2(.5f,.5f);
        float d=mag(v),angle0=angle(v.y,v.x)+t*tau/6;
        float k=fract(angle0*9.f/piL+d);
        if(d>.46f)return night;
        if(d<.12f)return d<.079f?amber:night;
        if(d>.425f)return fract(d*96)<.48f?ivory:night;
        return k<.44f?blend(sky,aqua,clamp(2*d)):night;
    }
    void reconstruct(){
        int n=limit(int(raw*.01f*h),8,h);
        for(int i=0;i<size;++i){film[i]={};field[i]=0;}
        for(int frame=0;frame<4;++frame){
            V2 offset(.25f+.5f*(frame&1),.25f+.5f*(frame>>1));
            for(int y=0;y<n;++y)for(int x=0;x<n;++x){
                V2 uv=(V2(float(x),float(y))+offset)/float(n);
                a[x+n*y]=resolutionTarget(uv,time);
            }
            pixels([&](int i,int x,int,V2 p){
                if(x<h&&frame>0)return;
                V2 address=V2(fract(p.x),p.y)*float(n)-offset;
                if(x<h)film[i]=sample(a,address.x,address.y,n,n);
                else{
                    int j=limit(int(address.x+.5f),0,n-1),k=limit(int(address.y+.5f),0,n-1);
                    V2 d=address-V2(float(j),float(k));
                    float weight=fall(dot(d,d)*10.f);
                    film[i]+=a[j+n*k]*weight;field[i]+=weight;
                }
            });
        }
        for(int i=0;i<size;++i)if(i%w>=h)film[i]=film[i]/high(field[i],1.e-6f);
        split();work=n;secondary=4;
    }
    void haze(){
        if(id==56){
            V2 sun0(1.37f,.295f+.09f*sine(time*tau/6));
            pixels([&](int i,int,int,V2 p){
                bool gap=absf(fract((p.x-.24f*p.y)*5)-.5f)>.21f&&p.y>.035f&&p.y<.87f;
                a[i]=gap?Vec(.28f,.39f,.43f)+Vec(8,5.1f,2.11f)*fall(dot(p-sun0,p-sun0)*43):Vec(.014f,.028f,.041f);
            });
            pixels([&](int i,int,int,V2 p){
                Vec through;
                float decay=1;
                for(int k=0;k<32;++k){
                    auto atRay=blend(p,sun0,(k+.5f)*.028f);
                    through+=tap(a,atRay)*decay;decay*=.939f;
                }
                film[i]=tone(a[i]+through*(u*.108f));
            });
        }else{
            pixels([&](int i,int,int,V2 p){
                float z=11;Vec base=Vec(.006f,.014f,.023f);
                for(int j=7;j>=0;--j){
                    float d=1.25f+j;
                    if(absf(p.x-.18f-.234f*j)<.088f/(1+.08f*j)&&absf(p.y-.48f)<.5f/(1+j*.17f)){
                        z=d;base=Vec(.051f,.096f,.13f);
                    }
                }
                Vec scatter;float T=1;
                for(int j=0;j<16;++j){
                    float d=z*(j+.5f)/16;
                    float density=u*(.28f+.16f*noise(p.x*3+time*.52f+d*.24f,p.y*2+d*.23f));
                    float stepT=fall(density*z/16);
                    Vec fog=blend(sky,amber,fall(2.8f*sq(p.x+.12f*d-1.9f)));
                    scatter+=fog*(T*(1-stepT));T*=stepT;
                }
                film[i]=display(base*T+scatter);
            });
        }
    }
    void corridor(){
        surface();
        float slope=sine(rad(raw*.5f))/cosine(rad(raw*.5f)),f=.5f/slope;
        V2 gate(1,.465f);
        V2 farPt[4]{};
        for(int j=17;j>0;--j){
            float z=.96f*j;float scale=f/z;
            V2 points[]={{-2.25f,-1.71f},{2.25f,-1.71f},{2.25f,1.6f},{-2.25f,1.6f}};
            for(auto& p:points)p=gate+p*scale;
            Vec ink=blend(aqua,sky,j/17.f);
            if(j<17)for(int k=0;k<4;k++){
                line(points[k],farPt[k],ink,.005f,.84f);
                if(k==2||k==3)for(int dx=1;dx<6;dx++){
                    float t=dx/6.f;
                    line(blend(points[k],points[(k+1)%4],t),blend(farPt[k],farPt[(k+1)%4],t),ink,.004f,.33f);
                }
            }
            outline(points[0],points[2],ink,.006f,.28f+.72f/(1+j*.13f));
            for(int k=0;k<4;k++)farPt[k]=points[k];
        }
        disk(gate,.22f*f/5,amber);
    }
    void lens(){
        if(id==51||id==52)spatialAA();
        else if(id==53)temporalAA();
        else if(id==54)reconstruct();
        else if(id==55||id==56)haze();
        else if(id==59)corridor();
        else post();
    }
