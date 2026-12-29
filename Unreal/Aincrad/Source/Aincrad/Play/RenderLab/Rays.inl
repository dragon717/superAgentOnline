    // Camera and the box use a right-handed local optical frame with +Z
    // pointing into the room. All distances below are in scene metres.
    struct Hit {float z=1.e4f;Vec p,n,albedo;int material=0;};
    static float sphereRay(Vec from,Vec dir,Vec centre,float radius){
        Vec v=from-centre;
        float q=dot(v,dir),d=q*q-dot(v,v)+radius*radius;
        if(d<=0)return 1.e4f;
        float s=root(d),t=-q-s;if(t<.0001f)t=-q+s;
        return t>.0001f?t:1.e4f;
    }
    static Vec roomSphere(int i){return i?Vec(.65f,.40f,.04f):Vec(-.53f,.59f,.36f);}
    static float roomRadius(int i){return i?.40f:.59f;}
    static Hit intersect(Vec ro,Vec rd,bool open){
        Hit hit;
        for(int i=0;i<2;i++){
            Vec centre=roomSphere(i);float t=sphereRay(ro,rd,centre,roomRadius(i));
            if(t>=hit.z)continue;
            hit.z=t;hit.p=ro+rd*t;hit.n=unit(hit.p-centre);
            hit.material=1+i;hit.albedo=open?(i?Vec(.94f,.57f,.27f):Vec(.79f,.90f,.95f)):Vec(.78f);
        }
        auto plane=[&](float gap,float speed,Vec normal,Vec color,int tag){
            if(absf(speed)<1.e-7f)return;
            float d=gap/speed;if(d<=.0001f||d>=hit.z)return;
            Vec p=ro+rd*d;
            if(!open&&(p.z< -1.2f||p.z>1.65f||p.y<-.001f||p.y>2.021f||absf(p.x)>1.70f))return;
            hit={d,p,normal,color,tag};
        };
        if(rd.y<0)plane(-ro.y,rd.y,{0,1,0},Vec(.75f),3);
        if(open){
            if(hit.material==3)hit.albedo=blend(Vec(.17f,.23f,.3f),Vec(.75f,.68f,.53f),checker(hit.p.x*2,hit.p.z*2));
            return hit;
        }
        if(rd.z>0)plane(1.64f-ro.z,rd.z,{0,0,-1},Vec(.78f),4);
        if(rd.x<0)plane(-1.69f-ro.x,rd.x,{1,0,0},{.78f,.12f,.06f},5);
        if(rd.x>0)plane(1.69f-ro.x,rd.x,{-1,0,0},{.04f,.56f,.44f},6);
        if(rd.y>0)plane(2.02f-ro.y,rd.y,{0,-1,0},Vec(.63f),7);
        return hit;
    }
    static bool blocker(Vec from,Vec dir,float maxT){
        return sphereRay(from,dir,roomSphere(0),.59f)<maxT||sphereRay(from,dir,roomSphere(1),.4f)<maxT;
    }
    static Vec hemisphere(Vec normal,float xi,float eta){
        Vec axis=absf(normal.y)<.8f?Vec(0,1,0):Vec(0,0,1);
        Vec tangent=unit(cross(axis,normal)),bitangent=cross(normal,tangent);
        V2 d=polar(xi*tau,root(eta));
        return tangent*d.x+bitangent*d.y+normal*root(1-eta);
    }
    static Vec studioSky(Vec dir){
        float panel=fall(85*sq(dir.y-.55f))*(.15f+.95f*ramp(.38f,.22f,absf(dir.x+.42f)));
        float sun=power(clamp(dot(dir,unit({.6f,.45f,-.4f}))),64);
        return blend(Vec(.055f,.07f,.105f),Vec(.38f,.69f,1.0f),clamp(dir.y*.6f+.46f))
             +Vec(6.f,5.8f,5.f)*panel+Vec(4.f,2.5f,1.f)*sun;
    }
    Vec mirrors(Vec ro,Vec rd){
        Vec throughput(1),radiance;
        for(int k=0;k<=raw;k++){
            ++work;
            auto hit=intersect(ro,rd,true);
            if(!hit.material){radiance+=throughput*studioSky(rd);break;}
            Vec key=unit({-.72f,.98f,-.44f});
            ro=hit.p+hit.n*.001f;
            float direct=blocker(ro,key,20.f)?0:clamp(dot(hit.n,key));
            if(hit.material==3){
                Vec floor=hit.albedo*(.24f+1.27f*direct);
                radiance+=throughput*blend(floor,Vec(.25f,.4f,.56f),ramp(2,19,hit.p.z));
                break;
            }
            float edge=fifth(1-clamp(dot(hit.n,-rd)));
            radiance+=throughput*hit.albedo*(.024f+.075f*direct);
            throughput=throughput*blend(hit.albedo,Vec(1),edge)*.91f;
            rd=reflect(rd,hit.n);
        }
        return tone(radiance);
    }
    // Cosine-weighted Monte Carlo path integration. Direct lighting uses
    // a rectangular emitter sample and a visibility ray at every bounce.
    Vec path(Vec origin,Vec ray,unsigned seed,int bounces,float weight){
        Vec sum,beta(1.f);
        auto next=[&]{return randf(seed+=0x9e3779b9u);};
        for(int j=0;j<=bounces;++j){
            auto hit=intersect(origin,ray,false);++work;
            if(!hit.material){sum+=beta*Vec(.016f,.03f,.055f);break;}
            if(hit.material==7&&absf(hit.p.x)<.53f&&absf(hit.p.z-.15f)<.42f){
                if(!j)sum+=Vec(10.f,9.25f,7.3f);
                break; // Secondary light hits are already estimated by direct sampling.
            }
            origin=hit.p+hit.n*.001f;
            float rx=next(),rz=next();Vec L=Vec((rx-.5f)*1.06f,2.01f,.15f+(rz-.5f)*.84f)-origin;
            float d=mag(L);L=L/high(d,.001f);
            float cosines=high(dot(hit.n,L),0)*high(0,L.y);
            beta=beta*hit.albedo;
            if(cosines>0&&!blocker(origin,L,d)){
                sum+=beta*Vec(10.f,9.25f,7.3f)*(cosines*(1.06f*.84f/piL)/high(.01f,d*d));
            }
            if(!weight||j==bounces)break;
            float xi=next(),eta=next();ray=hemisphere(hit.n,xi,eta);beta*=weight;
        }
        return sum;
    }
    static Vec roomView(V2 p){return unit(Vec(p.x-1,.5f-p.y-.08f,1.88f));}
    void opticalRoom(){
        const Vec cam(0,1.07f,-4.15f);
        const int samples=id==3?raw:id==32?9:1;
        // Keep a full ray per displayed sample, but bound the interactive
        // path integrator cost independently of atlas / browser resolution.
        const int step=id!=2&&h>100?(h+111)/112:1;
        for(int y=0;y<h;y+=step)for(int x=0;x<w;x+=step){
            V2 p((x+.5f*step)*unitPx,(y+.5f*step)*unitPx);
            Vec color;
            if(id==2)color=mirrors({0,1.18f,-3.05f},unit({p.x-1,.5f-p.y-.284f,1.69f}));
            else{
                Vec result;
                for(int s=0;s<samples;s++){
                    unsigned seed=mixBits(unsigned(y*w+x)*4315u+unsigned(s)*7103u);
                    V2 jitter(randf(seed)-.5f,randf(seed+17)-.5f);
                    result+=path(cam,roomView(p+jitter*(unitPx*step)),seed,id==32?1:3,id==32?u:1.f);
                }
                color=tone(result*(1.55f/samples));
            }
            Hit centre;
            if(id==32)centre=intersect(cam,roomView(p),false);
            for(int j=y;j<y+step&&j<h;++j)for(int i=x;i<x+step&&i<w;++i){
                int k=j*w+i;
                film[k]=color;
                if(id==32){
                    stencil[k]=static_cast<unsigned char>(centre.material);b[k]=centre.n;depth[k]=centre.z;
                }
            }
        }
        secondary=samples;
        if(id==32)filterBounce(step);
    }


    // Preserve occluder boundaries using the unjittered normal, depth
    // and object id. Lesson 3 always exposes the unfiltered estimator.
    void filterBounce(int dilation){
        for(int iter=0;iter<3;++iter){
            for(int k=0;k<size;++k)a[k]=film[k];
            int d=iter==0?1:dilation*iter;
            pixels([&](int i,int x,int y,V2){
                Vec c=a[i]*2;float sum=2;
                for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
                    if(!dx&&!dy)continue;
                    int k=index(x+dx*d,y+dy*d);
                    if(stencil[i]!=stencil[k])continue;
                    float f=clamp(11*(dot(b[i],b[k])-.91f))*ramp(.34f,.02f,absf(depth[k]-depth[i]));
                    c+=a[k]*f;sum+=f;
                }
                film[i]=c/sum;
            });
        }
    }
