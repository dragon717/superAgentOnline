    // The field is reconstructed from tick zero when seeking. This keeps
    // scrubbing, single-step and comparing two coefficients path independent.
    void dye(){
        constexpr int cols=72,rows=36,sz=cols*rows;
        auto cell=[](int x,int y){return limit(x,0,cols-1)+cols*limit(y,0,rows-1);};
        for(int j=0;j<sz;++j){
            int x=j%cols,y=j/cols;
            stencil[j]=y==0||y==rows-1||sq(x-31.f)+sq(y-17.f)<21;
            a[j]={};depth[j]=0;field[j]=0;
        }
        int steps=36+(tick%180)/3;
        for(int t=0;t<steps;++t){
            for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
                int i=cell(x,y);
                if(stencil[i]){b[i]={};continue;}
                // Backtrace each cell and transport velocity and dye together.
                Vec v=a[i];
                float px=x-v.x,py=y-v.y;
                Vec next=sample(a,px,py,cols,rows)*.995f;
                if(stencil[cell(int(px+.5f),int(py+.5f))])next={};
                if(x<4){
                    float d=y-17.5f-2.9f*sine(t*.13f);
                    float inlet=fall(.043f*d*d);
                    next={1.12f+.68f*inlet,.23f*cosine(t*.2f),inlet};
                }
                if(stencil[cell(x+1,y)]&&next.x>0)next.x=0;
                if(stencil[cell(x,y+1)]&&next.y>0)next.y=0;
                if(stencil[cell(x,y-1)]&&next.y<0)next.y=0;
                b[i]=next;
            }
            for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
                int i=cell(x,y);
                field[i]=.5f*(b[cell(x+1,y)].x-b[cell(x-1,y)].x+b[cell(x,y+1)].y-b[cell(x,y-1)].y);
                depth[i]=0;
            }
            // Jacobi pressure solve and discrete projection. Neumann walls.
            for(int k=0;k<raw;++k){
                for(int i=0;i<sz;++i){
                    if(stencil[i]){a[i].x=0;continue;}
                    int l=i%cols?i-1:i,r=i%cols==cols-1?i:i+1;
                    auto pressure=[&](int q){return stencil[q]?depth[i]:depth[q];};
                    a[i].x=(pressure(l)+pressure(r)+pressure(i-cols)+pressure(i+cols)-field[i])*.25f;
                }
                for(int i=0;i<sz;++i)depth[i]=a[i].x;
            }
            for(int i=0;i<sz;++i){
                if(stencil[i]){a[i]={};continue;}
                int l=i%cols?i-1:i,r=i%cols==cols-1?i:i+1;
                auto pressure=[&](int q){return stencil[q]?depth[i]:depth[q];};
                a[i]={clamp(b[i].x-.5f*(pressure(r)-pressure(l)),-1.9f,2.3f),
                      clamp(b[i].y-.5f*(pressure(i+cols)-pressure(i-cols)),-1.7f,1.7f),b[i].z};
            }
        }
        pixels([&](int i,int,int,V2 p){
            auto q=sample(a,p.x*rows-.5f,p.y*rows-.5f,cols,rows);
            Vec velocity=blend(night,sea,.27f*mag(q.xy()));
            film[i]=blend(velocity,blend(sky,aqua,.5f+sine(q.y*5)*.5f),root(q.z));
        });
        for(int y=3;y<rows;y+=4)for(int x=3;x<cols-1;x+=5){
            Vec v=a[cell(x,y)];if(mag(v)<.11f)continue;
            V2 p((x+.5f)/rows,(y+.5f)/rows);
            arrow(p,p+v.xy()*.043f,ivory,.0035f,.26f);
        }
        disk({31.5f/rows,17.5f/rows},.119f,night);
        ring({31.5f/rows,17.5f/rows},.122f,amber,.007f);
        work=steps;secondary=raw;
    }
    void fragments(){
        surface();
        line({.05f,.92f},{1.95f,.92f},sky,.007f);
        constexpr float dx=.112f,dy=.104f,step=1.f/90;
        int elapsed=limit(tick%180-16,0,180);
        for(int j=0;j<4;++j)for(int k=0;k<6;++k)for(int half=0;half<2;++half){
            int key=j*12+2*k+half;
            V2 corner(.664f+dx*k,.234f+dy*j);
            V2 v[3]={{0,0},{dx,dy},half?V2(dx,0):V2(0,dy)};
            V2 centre=(v[0]+v[1]+v[2])/3;
            for(auto& p:v)p-=centre;
            V2 pos=corner+centre;
            float scale=raw/100.f;
            V2 impulse=unit(pos-V2(.96f,.52f))*((.22f+randf(key+57)*.58f)*scale);
            V2 velocity=impulse+V2(.1f,-.51f*scale-.17f);
            float phi=0,spin=(randf(973+key)-.5f)*21*scale;
            for(int s=0;s<elapsed*3/2;++s){
                velocity.y+=1.94f*step;
                pos+=velocity*step;phi+=spin*step;
                float bottom=-1;
                for(auto point:v)bottom=high(bottom,turn(point,phi).y);
                if(pos.y+bottom>.913f){
                    pos.y=.913f-bottom;
                    velocity.y=-absf(velocity.y)*.31f;velocity.x*=.79f;spin*=.71f;
                }
                if(pos.x<.076f||pos.x>1.924f){
                    velocity.x*=-.63f;pos.x=clamp(pos.x,.076f,1.924f);
                }
            }
            for(auto& q:v)q=pos+turn(q,phi);
            face(v[0],v[1],v[2],blend(sky,aqua,randf(key+51))*(.6f+.25f*half));
            wire(v[0],v[1],v[2],slate,.005f);
            ++work;
        }
    }
    void cloth(){
        constexpr int cols=22,rows=13;
        constexpr float spacing=.057f;
        const Vec centre(1.175f,.596f,-.085f);
        constexpr float radius=.19f;
        auto rest=[](int i){return Vec(.33f+spacing*(i%cols),.128f+spacing*(i/cols),.015f*sine(float(i%cols)));};
        for(int i=0;i<rows*cols;i++)a[i]=b[i]=rest(i);
        auto pin=[](int i){return i<cols&&(i%5==0||i==cols-1);};
        auto constrain=[&](int i,int j,float restLength){
            auto d=a[j]-a[i];float length=mag(d);if(length<1.e-7f)return;
            Vec v=d*(1-restLength/length);
            bool pi=pin(i),pj=pin(j);
            if(!pi)a[i]+=v*(pj?1.f:.5f);
            if(!pj)a[j]+=v*(pi?-1.f:-.5f);
        };
        int steps=32+tick/3;
        for(int k=0;k<steps;++k){
            for(int j=0;j<cols*rows;j++){
                if(pin(j))continue;
                Vec p=a[j],v=(p-b[j])*.978f;
                float gust=u*(.55f+.41f*sine(k*.123f-p.y*3.f)+.22f*sine(21*p.x+k*.083f));
                // Verlet integration with a transverse force, then iterative
                // stretch and shear projection and a sphere contact.
                a[j]+=v+Vec(.0017f*gust,.00194f,.00243f*gust);b[j]=p;
            }
            for(int s=0;s<5;s++)for(int i=0;i<cols*rows;++i){
                if(i%cols)constrain(i-1,i,spacing);
                if(i>=cols)constrain(i-cols,i,spacing);
                if(i>=cols&&i%cols)constrain(i-cols-1,i,spacing*1.41421356f);
                if(i>=cols&&(i+1)%cols)constrain(i-cols+1,i,spacing*1.41421356f);
                auto d=a[i]-centre;
                if(!pin(i)&&mag(d)<radius+.005f)a[i]=centre+unit(d)*(radius+.005f);
            }
        }
        surface(true);
        auto proj=[](Vec v){return V2(v.x+.37f*v.z,v.y-.19f*v.z);};
        disk(proj(centre),radius,slate);ring(proj(centre),radius,amber,.006f);
        for(int i=0;i<cols*rows;i++){
            if(i<cols||i%cols==0)continue;
            int idx[4]={i-cols-1,i-cols,i,i-1};
            Vec n=unit(cross(a[idx[2]]-a[idx[0]],a[idx[3]]-a[idx[1]]));
            Vec color=blend(sea,aqua,.29f+.65f*clamp(dot(n,unit({-.56f,-.38f,.73f}))));
            if(i%cols==1||i%cols==cols-1||i>=(rows-1)*cols)color=amber;
            V2 p=proj(a[idx[0]]),q=proj(a[idx[1]]),r=proj(a[idx[2]]),s=proj(a[idx[3]]);
            quad(p,q,r,s,color);
            line(p,q,night,.003f,.44f);line(p,s,night,.003f,.44f);
        }
        for(int i=0;i<cols;i++)if(pin(i))disk(proj(a[i]),.013f,ivory);
        work=cols*rows;secondary=steps;
    }
