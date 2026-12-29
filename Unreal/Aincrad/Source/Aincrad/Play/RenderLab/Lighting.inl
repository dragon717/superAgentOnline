    struct Material {Vec albedo;float metal,roughness,aniso;};
    // Trowbridge-Reitz microfacets with separable Smith masking. All
    // reflectance, irradiance and bounce sums stay in linear RGB.
    static Vec response(Vec n,Vec view,Vec light,Material m){
        Vec halfway=unit(light+view);
        float noL=clamp(dot(n,light)),noV=clamp(dot(n,view));
        if(noL<=0||noV<=0)return {};
        float f=clamp(dot(halfway,view));
        Vec f0=blend(Vec(.04f),m.albedo,m.metal);
        Vec fresnel=blend(f0,Vec(1),fifth(1-f));
        float scale=high(.002f,sq(m.roughness));
        float ratio=root(1-.92f*absf(m.aniso));
        float ax=m.aniso>=0?scale/ratio:scale*ratio,ay=scale*scale/ax;
        Vec tangent=unit(cross(absf(n.y)<.98f?Vec(0,1,0):Vec(0,0,1),n));
        Vec bitangent=cross(n,tangent);
        float normalizer=sq(dot(halfway,tangent)/ax)+sq(dot(halfway,bitangent)/ay)+sq(dot(halfway,n));
        float distribution=1/high(piL*ax*ay*sq(normalizer),1.e-8f);
        auto smith=[&](Vec w,float z){
            float slope=sq(ax*dot(tangent,w))+sq(ay*dot(bitangent,w));
            return 2*z/high(.00001f,z+root(z*z+slope));
        };
        float mask=smith(light,noL)*smith(view,noV);
        Vec spec=fresnel*(distribution*mask/high(.0001f,4*noL*noV));
        Vec diffuse=(Vec(1)-fresnel)*m.albedo*((1-m.metal)/piL);
        return spec+diffuse;
    }
    static Vec coated(Vec n,Vec l,Material m){
        Vec v(0,0,1);
        Vec direct=response(n,v,l,m)*(3.25f*clamp(dot(n,l)));
        float edge=fifth(1-clamp(n.z));
        Vec f=blend(Vec(.04f),m.albedo,m.metal);
        Vec spec=blend(f,Vec(1),edge)*studioSky(reflect(-v,n))*(.26f*(1-m.roughness));
        return tone(direct+spec+m.albedo*(.032f+.12f*clamp(.5f-.5f*n.y)));
    }
    void pbr(){
        surface();
        int total=id==21?3:id==23?2:1;
        for(int j=0;j<total;j++){
            float radius=id==21?.284f:id==23?.336f:.406f;
            V2 center((2.f*j+1)/total,.469f);
            V2 span(radius,radius);
            auto base=Material{{.043f,.35f,.32f},0,.32f,0};
            Vec light=unit({-.51f,-.62f,.66f});
            if(id==21){
                if(j==0)base={Vec(.74f,.65f,.56f),0,.81f,0};
                if(j==1)base={Vec(.955f,.38f,.16f),1,.26f,0};
                if(j==2)base.roughness=.19f;
                light=unit({sine(rad(raw)),-.47f,cosine(rad(raw))});
            }
            if(id==23)base.albedo=Vec(1,.395f,.133f)*(raw*.01f);
            if(id==24)base={Vec(.9f,.376f,.122f),u,.273f,0};
            if(id==25)base={Vec(.047f,.315f,.27f),.2f,.01f*raw,0};
            if(id==31)base={Vec(.64f,.47f,.28f),.81f,.43f,.01f*raw};
            V2 sh(center.x+.045f,center.y+radius+.035f);
            region(sh-V2(radius,.062f),sh+V2(radius,.062f),[&](int i,V2 p){
                float k=sq((p.x-sh.x)/radius)+sq((p.y-sh.y)*18);
                paint(i,Vec(0),.65f*sq(clamp(1-k)));
            });
            region(center-span,center+span,[&](int i,V2 p){
                auto v=(p-center)/radius;float d=dot(v,v);if(d>=1)return;
                Vec n(v,root(1-d));
                Vec color=coated(n,light,base);
                if(id==23&&!j)color=display(base.albedo);
                if(id==29){
                    float eta=raw*.01f;
                    float f0=sq((1-eta)/(1+eta)),r=f0+(1-f0)*fifth(1-n.z);
                    Vec ck=blend(slate,sea,.35f+.18f*checker(8*p.x,8*p.y));
                    color=blend(ck,display(studioSky(reflect({0,0,-1},n)))+Vec(.51f),r);
                }
                if(id==30){
                    Vec L=unit({.92f,-.29f,-.23f});
                    float lit=clamp(dot(n,L));
                    color=Vec(1,.51f,.265f)*(.064f+1.51f*lit)+Vec(1,.17f,.032f)*(.76f*fall(6*n.z));
                }
                film[i]=color;++work;
            });
        }
        if(id!=30||raw==0)return;
        for(int i=0;i<size;++i)a[i]=film[i];
        for(int axis=0;axis<2;++axis){
            pixels([&](int i,int x,int y,V2 p){
                if(mag(p-V2(1,.469f))>.406f)return;
                Vec sum,weights;
                for(int j=-10;j<=10;++j){
                    float v=j*.1f;int dx=int(v*raw*h/146.f);
                    int k=index(x+(axis?0:dx),y+(axis?dx:0));
                    Vec weight(fall(2*v*v),fall(8*v*v),fall(20*v*v));
                    sum+=(axis?b[k]:a[k])*weight;weights+=weight;
                }
                Vec col(sum.x/weights.x,sum.y/weights.y,sum.z/weights.z);
                if(axis)film[i]=col;else b[i]=col;
            });
            if(!axis)for(int i=0;i<size;++i)if(mag(at(i%w,i/w)-V2(1,.469f))>.406f)b[i]=a[i];
        }
    }
    void distribution(){
        surface(true);
        V2 pivot(1,.855f);
        line({.1f,.856f},{1.9f,.856f},sky,.012f);
        arrow(pivot,{1,.064f},ivory);
        Vec inc=unit({-.71f,0,.855f});
        V2 p=pivot+V2(inc.x,-inc.z)*.813f;
        glow(p,.1f,amber,.58f);disk(p,.027f,ivory);arrow(p,pivot,amber);
        V2 previous=pivot;
        for(int i=0;i<=180;++i){
            float theta=rad(i-90.f);
            Vec v(sine(theta),0,cosine(theta));
            auto f=response({0,0,1},v,inc,{Vec(.72f),.91f,raw*.01f,0});
            float length=.033f+.69f*reinhard(1.3f*f.x);
            V2 pt=pivot+V2(v.x,-v.z)*length;
            face(pivot,previous,pt,sea);line(previous,pt,aqua,.011f);
            previous=pt;
        }
    }
    // All three relief studies start at exactly the same staggered tiles.
    static float tileHeight(V2 p){
        float fy=p.y*5;float fx=p.x*3.f+.5f*(int(floorL(fy))&1);
        float dx=.5f-absf(fract(fx)-.5f),dy=.5f-absf(fract(fy)-.5f);
        float h0=ramp(.018f,.104f,low(dx*1.67f,dy));
        return .04f+h0*(.71f+.17f*random2(int(floorL(fx)),int(floorL(fy)))+.064f*noise(fx*3,fy*1.7f));
    }
    static Vec tileColor(V2 p,float scale){
        constexpr float e=.002f;
        float c=tileHeight(p);
        float dx=tileHeight(p+V2(e,0))-tileHeight(p-V2(e,0));
        float dy=tileHeight(p+V2(0,e))-tileHeight(p-V2(0,e));
        Vec n=unit({-dx*scale,-dy*scale,.103f});
        Vec base=blend(rgb(0x363944),rgb(0xc67949),clamp(c*1.12f));
        return base*(.26f+1.03f*clamp(dot(n,unit({-.64f,-.55f,.67f}))))+Vec(power(clamp(dot(n,unit({-.36f,-.39f,.9f}))),30)*.19f);
    }
    void relief(){
        surface();
        if(id==28){
            constexpr int cols=112,rows=52;
            auto node=[&](int i,int j){
                V2 uv(i*2.f/cols,j*1.f/rows);
                float height=tileHeight(uv);
                return Vec(.123f+uv.x*.76f+uv.y*.23f,.258f+uv.y*.62f-height*.233f*u+.069f*sine(time*tau/6)*(uv.x-1),height);
            };
            for(int j=0;j<rows;++j)for(int i=0;i<cols;++i){
                Vec v0=node(i,j),v1=node(i+1,j),v2=node(i+1,j+1),v3=node(i,j+1);
                float diff=clamp(.83f+u*((v1.z-v0.z)*1.35f+(v3.z-v0.z)*1.02f));
                Vec color=blend(slate,rgb(0xd58f59),v0.z);
                quad(v0.xy(),v1.xy(),v2.xy(),v3.xy(),color*diff);
            }
            work=(cols+1)*(rows+1);return;
        }
        pixels([&](int i,int,int,V2 p){
            V2 uv=p;
            if(id==27){
                float offset=.15f*u*(1.f+.55f*sine(time*tau/6));
                V2 step(offset/24,-.029f*u/24);
                for(int k=0;k<24;++k){
                    ++work;if(1.f-float(k)/24<=tileHeight(uv))break;
                    uv+=step;
                }
            }
            film[i]=tileColor(uv,id==26?raw*.01f:1.f);
        });
    }
    static Vec groundColor(Vec p){
        float checkValue=checker(p.x*1.35f,p.z*1.35f);
        return blend(rgb(0x243445),rgb(0x385364),checkValue);
    }
    static Vec sceneEye(){return {0,1.12f,-3.45f};}
    static Vec sceneRay(V2 p){return unit({p.x-1,.5f-p.y-.19f,1.64f});}
    static V2 screen(Vec point){
        Vec v=point-sceneEye();
        float r=1.64f/high(.001f,v.z);
        return {1+v.x*r,.31f-v.y*r};
    }
    void visibilityStudy(){
        // Positive forward distance is the depth used by both screen passes.
        auto eye=sceneEye();
        pixels([&](int i,int,int,V2 p){
            auto ray=sceneRay(p);
            auto rec=intersect(eye,ray,true);stencil[i]=static_cast<unsigned char>(rec.material);
            depth[i]=rec.z*ray.z;a[i]=rec.p;b[i]=rec.n;
            Vec c=rec.material?rec.material==1?amber:rec.material==2?aqua:groundColor(rec.p):sky*.76f;
            Vec color=c*(.33f+.66f*clamp(dot(rec.n,unit({-.5f,.73f,-.42f}))));
            if(id==33&&rec.material){
                float occl=0;Vec from=rec.p+rec.n*.001f;
                for(int j=0;j<16;++j){
                    Vec dir=hemisphere(rec.n,fract(.618034f*j+randf(i)),(j+.5f)/16);
                    float range=raw*.01f;
                    if(blocker(from,dir,range)||(dir.y<0&&from.y< -range*dir.y))occl+=1;
                    ++work;
                }
                color=Vec(.87f,.94f,.96f)*(.78f-occl/23.f);
            }
            film[i]=rec.material?blend(color,sky*.63f,ramp(8,30,rec.p.z)):blend(night,sky*.63f,clamp(2.7f*p.y));
        });
        if(id==33)filterBounce(1);
        if(id==34){
            pixels([&](int i,int x,int y,V2){
                if(!stencil[i]||depth[i]>15)return;
                float amount=0;
                for(int j=0;j<18;++j){
                    auto d=polar(j*2.39996f,raw*root((j+1)/18.f)*h/160);
                    int k=index(x+int(d.x),y+int(d.y));
                    if(!stencil[k]||i==k)continue;
                    Vec v=a[k]-a[i];
                    // A depth sample raised above the tangent plane blocks sky.
                    amount+=clamp(dot(unit(v),b[i])-.04f)*ramp(1.1f,.12f,mag(v));++work;
                }
                film[i]*=1-.91f*clamp(amount/5.5f);
            });
        }
        if(id==35){
            for(int i=0;i<size;++i)b[i]=film[i];
            pixels([&](int i,int,int,V2 p){
                if(stencil[i]!=3)return;
                Vec ray=reflect(sceneRay(p),{0,1,0});
                const float stride=.029f;
                for(int j=1;j<=raw;++j){
                    ++work;
                    Vec world=a[i]+ray*(stride*j);
                    V2 pt=screen(world);
                    if(pt.x<0||pt.y<0||pt.x>=2||pt.y>=1)break;
                    auto k=index(int(pt.x*h),int(pt.y*h));
                    float dz=world.z-eye.z-depth[k];
                    if(stencil[k]&&stencil[k]!=3&&dz>=-.026f&&dz<.13f){
                        film[i]=blend(film[i],b[k],.79f*ramp(2.4f,0,j*stride));
                        ++secondary;break;
                    }
                }
            });
        }
    }
    void environmentMap(){
        constexpr int wide=192,tall=96;
        // Equirectangular HDR capture. Project the same environment onto
        // mirror and rough lobes, with a strip showing the rotated source.
        for(int y=0;y<tall;++y)for(int x=0;x<wide;++x){
            float az=((x+.5f)/wide-.5f)*tau,alt=(.5f-(y+.5f)/tall)*piL;
            Vec d(sine(az)*cosine(alt),sine(alt),cosine(az)*cosine(alt));
            a[y*wide+x]=studioSky(d)+Vec(3.6f,.54f,.18f)*fall(80*sq(d.x+.65f)+10*sq(d.y-.12f));
        }
        auto env=[&](Vec d){
            float x=fract(.5f+angle(d.x,d.z)/tau+raw/360.f);
            float y=.5f-angle(d.y,length2(d.x,d.z))/piL;
            return sample(a,x*(wide-1),y*(tall-1),wide,tall);
        };
        pixels([&](int i,int,int,V2 pt){
            V2 p=(pt-V2(pt.x<1?.56f:1.44f,.43f))/.369f;
            if(dot(p,p)<=1){
                Vec n(p.x,-p.y,root(1-dot(p,p)));
                Vec dir=reflect({0,0,-1},n);
                Vec sum=env(dir);
                if(pt.x>=1){
                    for(int j=0;j<9;j++)sum+=env(hemisphere(dir,fract(j*.618f),(j+.5f)/31));
                    sum*=.1f;
                }
                film[i]=tone(sum*1.3f);
            }else if(pt.y>.88f)film[i]=tone(sample(a,fract(pt.x*.5f+raw/360.f)*(wide-1),(.5f+4*(pt.y-.93f))*tall,wide,tall));
            else film[i]=blend(night,slate,pt.y);
        });
    }
    // Orthographic light coordinates. Rasterize shadow depth for spheres by
    // ray intersection on a separate grid; receiver lookups are nearest texel.
    void shadowMaps(){
        int edge=id==37?raw:44;
        int ranges=id==38?2:1;float boundary=1-raw*.01f;
        auto ball=[](int j){return Vec(.30f+j*.44f,.87f-j*.221f,.091f-j*.009f);};
        Vec beam=unit({-.78f,-.48f,1});
        for(int k=0;k<ranges;++k){
            float y0=k==0?0:boundary,y1=k==0&&ranges==2?boundary:1;
            for(int y=0;y<edge;++y)for(int x=0;x<edge;++x){
                Vec floor((x+.5f)*2.f/edge,blend(y0,y1,(y+.5f)/edge),0);
                Vec start=floor+beam;
                float z=1.f;
                for(int j=0;j<4;++j){
                    auto c=ball(j);z=low(z,sphereRay(start,-beam,c,c.z));
                }
                depth[(k*edge+y)*edge+x]=z;
            }
        }
        pixels([&](int i,int,int,V2 pt){
            int k=ranges==2&&pt.y>=boundary;
            float y0=k?boundary:0,y1=!k&&ranges==2?boundary:1;
            int y=limit(int(edge*(pt.y-y0)/(y1-y0)),0,edge-1);
            bool visible=depth[(k*edge+y)*edge+int(.5f*pt.x*edge)]>.999f;
            Vec floorColor=blend(rgb(0xc9c2a8),rgb(0xede0be),checker(pt.x*7,pt.y*7));
            Vec c=visible?floorColor:floorColor*Vec(.31f,.38f,.51f);
            for(int j=0;j<4;++j){
                auto obj=ball(j);
                V2 v=(pt-obj.xy())/obj.z;float d=dot(v,v);
                if(d<1)c=coated(Vec(v,root(1-d)),beam,{{.04f,.34f,.31f},.15f,.39f,0});
            }
            film[i]=c;
        });
        if(ranges==2)line({0,boundary},{2,boundary},rose,.009f);
        work=ranges*edge*edge;secondary=ranges;
    }
    void bakeMap(){
        int n=id==39?raw:47,samples=id==39?16:raw;
        for(int j=0;j<n;++j)for(int k=0;k<n;++k){
            float x=(k+.5f)/n,y=(j+.5f)/n;
            Vec base((x-.5f)*3.45f,.002f,(.6f-y)*3.45f);
            float occl=0;
            for(int s=0;s<samples;s++){
                Vec dir=hemisphere({0,1,0},fract(randf(k+n*j)+.618034f*s),(s+.5f)/samples);
                if(blocker(base,dir,1.7f))occl+=1;
            }
            float wash=.12f+.91f*fall(sq(x-.23f)*4+sq(y-.21f)*2);
            a[k+n*j]=Vec(wash*(1-occl/samples*.89f))+Vec(.64f,.85f,1)*.041f;
        }
        work=n*n*samples;
        pixels([&](int i,int,int,V2 p){
            bool unwrapOnly=id==40&&p.x<1;
            V2 tex(id==39?p.x*.5f:fract(p.x),p.y);
            auto baked=sample(a,tex.x*n-.5f,tex.y*n-.5f,n,n);
            if(unwrapOnly){film[i]=baked;return;}
            Vec color=blend(amber,aqua,.29f+.25f*checker(tex.x*13,tex.y*13));
            film[i]=color*display(baked);
            for(int j=0;j<2;++j){
                auto c=roomSphere(j);
                V2 v=(tex-V2(.5f+c.x/3.45f,.6f-c.z/3.45f))*(3.45f/roomRadius(j));
                if(id==39)v.x*=2;
                if(dot(v,v)<1)film[i]=ivory*(.29f+.71f*clamp(dot({v,root(1-dot(v,v))},unit({-.8f,-.84f,.7f}))));
            }
        });
        if(id==40)split();
    }
    void lighting(){
        switch(id){
        case 22:distribution();break;
        case 26:case 27:case 28:relief();break;
        case 32:opticalRoom();break;
        case 33:case 34:case 35:visibilityStudy();break;
        case 36:environmentMap();break;
        case 37:case 38:shadowMaps();break;
        case 39:case 40:bakeMap();break;
        default:pbr();break;
        }
    }
