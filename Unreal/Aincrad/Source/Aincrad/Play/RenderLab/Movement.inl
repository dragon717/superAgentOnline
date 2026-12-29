    struct Rig {V2 hip,shoulder,head,fist;};
    Rig figure(V2 hip,float heading,float phase,float gait,float run,float attack,Vec color){
        const float f=heading;
        V2 shoulder=hip+V2((.025f+.058f*run+.067f*attack)*f,-.209f+.027f*attack);
        V2 head=shoulder+V2(.025f*f,-.089f);
        for(int k=0;k<2;++k){
            const float stride=phase+piL*k;
            float drive=blend(.42f*sine(stride),.92f*sine(stride+.16f),run)*gait;
            float bend=blend(.21f+.44f*clamp(-cosine(stride)),.39f+1.12f*clamp(-cosine(stride)),run)*gait;
            float lean=drive+.5f*bend+(k==0?-.33f:.37f)*(1-gait);
            V2 knee=hip+V2(f*sine(lean),cosine(lean))*.153f;
            float angle0=lean-bend;
            V2 foot=knee+V2(f*sine(angle0),cosine(angle0))*.157f;
            Vec pigment=color*(k?.78f:.44f);
            line(hip,knee,pigment,.064f);line(knee,foot,pigment,.041f);
            line(foot,foot+V2(.048f*f,.004f),pigment,.041f);
            disk(knee,.028f,pigment);disk(foot,.021f,ivory,.51f);
        }
        V2 wrist;
        for(int k=0;k<2;++k){
            float swing=-(.47f+.35f*run)*sine(phase+piL*k)*gait;
            Vec shade=color*(k?1.f:.56f);
            V2 elbow=shoulder+V2(f*(sine(swing)*.138f+(k?.022f:-.081f)),cosine(swing)*.125f);
            V2 end=elbow+V2(.119f*f,run*(-.084f)+.021f);
            if(k){
                line(hip,shoulder,color,.109f);
                line(hip+V2(-.057f,0),hip+V2(.058f,0),night,.038f);
                disk(head,.074f,color);
                line(head+V2(-.064f*f,-.017f),head+V2(.079f*f,-.012f),night,.04f);
                line(head+V2(.033f*f,-.017f),head+V2(.067f*f,-.016f),ivory,.011f);
                face(shoulder,shoulder+V2(-.224f*f,.065f+.044f*sine(phase)),shoulder+V2(0,.053f),amber);
                elbow=blend(elbow,shoulder+V2(.122f*f,.046f),attack);
                end=blend(end,shoulder+V2(.243f*f,.026f),attack);
                wrist=end;
            }
            line(shoulder,elbow,shade,.048f);line(elbow,end,shade,.04f);disk(end,.029f,ivory);
        }
        return {hip,shoulder,head,wrist};
    }
    void floorLines(float slide=0){
        surface(true);
        line({0,.851f},{2,.851f},sky,.006f,.84f);
        for(int j=0;j<19;++j){
            float x=2*fract((j-slide)/19.f);
            line({x,.851f},{x-.043f,.91f},sky,.004f,.39f);
        }
    }
    void combat(){
        constexpr int hit=42;
        int frame=tick%120,elapsed=frame-hit;
        float since=elapsed*(1000.f/60.f);
        float freeze=id==81?raw*.06f:0;
        float clock=frame-(elapsed>0?low(elapsed,freeze):0);
        float attack=ramp(26,hit,clock)*ramp(68,hit,clock);
        float recoil=ramp(0,18,clock-hit)*ramp(36,18,clock-hit);
        float flash=id==83&&raw>0&&elapsed>=0?clamp(1-since/raw):0;
        bool impact=id==82&&elapsed>=0&&elapsed<raw;
        V2 shake;
        if(id==84&&elapsed>=0)shake=V2(cosine(elapsed*1.56f),sine(elapsed*1.46f))*(.00625f*raw*fall(elapsed*.16f));
        floorLines(0);
        for(int j=0;j<43;++j){
            V2 p(2*fract(randf(j)+time/6),.079f+.649f*randf(57*j));
            disk(p,.004f+.003f*randf(j+5),ivory,.59f);
        }
        if(impact)for(int i=0;i<size;++i)film[i]=rgb(0xf8deb1);
        float shift=id==90?.385f*u:.32f;
        auto source=figure({.279f+shift*attack,.536f},1,clock*.075f,.15f,0,attack,impact?night:aqua);
        auto target=figure({1.44f+.226f*recoil,.536f},-1,clock*.12f,.18f,0,0,impact?night:blend(rose,ivory,flash));
        V2 axis=polar(-1.88f+1.883f*attack);
        V2 guard=source.fist+axis*.055f,tip=guard+axis*.49f;
        line(guard-perp(axis)*.064f,guard+perp(axis)*.064f,amber,.02f);
        line(guard,tip,impact?night:ivory,.025f);
        line(guard+perp(axis)*.012f,tip,sky,.009f);
        V2 p0=guard+V2(0,-.047f),p1=tip+V2(0,.046f);
        V2 q0=target.shoulder+V2(-.057f,-.045f),q1=target.hip+V2(.071f,.026f);
        bool active=clock>=39&&clock<=48;
        bool contact=active&&p1.x>q0.x&&p0.x<q1.x&&p1.y>q0.y&&p0.y<q1.y;
        if(id==90){
            outline(q0,q1,rose,.012f);
            if(active)outline(p0,p1,aqua,.012f);
            if(contact)rect({high(q0.x,p0.x),high(q0.y,p0.y)},{low(q1.x,p1.x),low(q1.y,p1.y)},amber,.98f);
            work=contact;
        }else if(clock>=hit&&clock<hit+11.f){
            float s=clamp((clock-hit)/11.f);
            for(int k=0;k<14;++k){
                V2 d=polar(tau*randf(k+121));
                V2 p(1.343f,.365f);
                float r=(.125f+.212f*randf(k))*(.4f+s);
                line(p+d*(r*.19f),p+d*(impact?r*2:r),impact?night:amber,.009f,1-s);
            }
            glow({1.343f,.365f},.081f,ivory,.6f);
        }
        if(id==84&&(shake.x||shake.y)){
            for(int i=0;i<size;++i)a[i]=film[i];
            pixels([&](int i,int,int,V2 p){film[i]=tap(a,p+shake);});
        }
        rect({.13f,.944f},{1.87f,.965f},slate);
        rect({.13f+1.74f*39/120,.944f},{.13f+1.74f*48/120,.965f},amber);
        disk({.13f+1.74f*clock/120,.954f},.021f,ivory);
        if(id==81||id==82){
            // Both shorter and longer holds can cover the current frame.
            // Show the selected window independently of the instantaneous pose.
            float x=.13f+1.74f*hit/120;
            float duration=id==81?freeze:raw;
            if(duration>0)rect({x,.916f},{x+duration*1.74f/120,.933f},id==81?aqua:rose);
        }
        if(id==81)disk({.13f+1.74f*frame/120,.914f},.013f,aqua);
        secondary=active;
    }
    void ik(){
        surface(true);
        V2 root0(.55f,.55f),goal(1.13f+.229f*sine(time*tau/3),.95f-raw*.009f),v=goal-root0;
        constexpr float lenA=.413f,lenB=.344f;
        float reach=clamp(mag(v),lenA-lenB+.0001f,lenA+lenB-.0001f);
        float along=(sq(lenA)+sq(reach)-sq(lenB))/(2*reach);
        auto axis=unit(v);
        V2 knee=root0+axis*along-perp(axis)*root(sq(lenA)-sq(along));
        auto end=root0+axis*reach;
        ring(root0,lenA+lenB,sky,.004f,.39f);
        line(root0,goal,ivory,.004f,.38f);
        line(root0,knee,aqua,.071f);line(knee,end,sky,.051f);
        disk(root0,.062f,ivory);disk(knee,.044f,night);ring(knee,.047f,ivory);
        disk(end,.036f,ivory);ring(goal,.048f,amber,.012f);
        line(goal-V2(.076f,0),goal+V2(.076f,0),amber);line(goal-V2(0,.076f),goal+V2(0,.076f),amber);
        work=int(mag(goal-end)*1000+.5f);
    }
    void skinning(){
        surface(true);V2 joint(.94f,.53f);
        auto point=[&](float x,float v){
            V2 local(x,v*(.096f-.026f*absf(x)));
            float weight=ramp(-.15f,.154f,x);
            return joint+blend(local,turn(local,-rad(raw)),weight);
        };
        for(int j=0;j<6;++j)for(int k=0;k<32;++k){
            float x=(k-16)*.029f,s=(j-3)/3.f;
            V2 p=point(x,s),q=point(x+.029f,s),r=point(x+.029f,s+1/3.f),t=point(x,s+1/3.f);
            quad(p,q,r,t,blend(aqua,amber,ramp(-.15f,.15f,x)));
            line(p,q,night,.003f,.51f);line(q,r,night,.003f,.51f);
        }
        V2 arm=point(-.464f,0),hand=point(.464f,0);
        line(arm,joint,ivory,.017f);line(joint,hand,ivory,.017f);
        disk(joint,.033f,night);ring(joint,.036f,ivory);
        disk(arm,.022f,ivory);disk(hand,.022f,ivory);
    }
    void gait(){
        float step=tau*time;
        if(id==85){
            float phase0=fract(time/3);
            float stride=raw*.01f,travel=stride*phase0*.835f;
            floorLines();
            V2 start(.248f,.533f),pos=start+V2(travel,.018f*sine(2*step));
            line({start.x,.937f},{pos.x,.937f},aqua,.009f);
            for(int j=0;j<int(phase0*6)+1;++j){
                float x=start.x+.835f*stride*(j/6.f);
                line({x,.87f},{x+.049f,.87f},amber,.018f);
            }
            figure(pos,1,step,1,.18f,0,aqua);
            disk(pos,.027f,amber);work=int(travel*120);
        }else if(id==88){
            floorLines(2.f*time);
            for(int j=0;j<3;++j){
                float q=j==1?u:j*.5f;
                float z=.533f+(.025f+.039f*q)*sine(step*2);
                auto pigment=j==1?blend(aqua,amber,q):slate+sky*.28f;
                figure({.322f+.63f*j,z},1,step,1,q,0,pigment);
            }
            line({.38f,.944f},{1.64f,.944f},ivory,.008f);
            disk({.38f+1.26f*u,.944f},.022f,amber);
        }else{
            enum Stage:int {Idle,Walk,Jump,Land};
            Stage mode=Idle;
            int age=0;
            const int f=tick%180;
            floorLines(time*2);
            Vec colors[]={slate,aqua,amber,sky};
            for(int k=0;k<180;k++){
                float input=clamp(sine(k*piL/180));
                ++age;
                Stage before=mode;
                if(mode==Idle&&input>.2f)mode=Walk;
                else if(mode==Walk&&k<90&&input>raw*.01f)mode=Jump;
                else if(mode==Walk&&input<.20f)mode=Idle;
                else if(mode==Jump&&age>=57)mode=Land;
                else if(mode==Land&&age>12)mode=Walk;
                if(mode!=before)age=0;
                if(k==f){
                    float jump=mode==Jump?.168f*sine(age*piL/57):mode==Land?-.035f:0;
                    figure({.985f,.532f-jump},1,step,mode==Idle?0:1,.24f,0,colors[mode]+Vec(.108f));
                    work=int(mode)+1;
                }
                float x=.103f+.01f*k;
                rect({x,.932f},{x+.01f,.967f},colors[mode]);
            }
            disk({.103f+.01f*f,.947f},.018f,ivory);
        }
    }
