#include <cstdio>
#include "ResidentDesk.cpp"
int main(){
    for(int r=0;r<8;r++){
        pick(r);
        for(int i=0;i<channelCount();i++){
            setValue(i,(r*37+i*59)%270-48);
            std::printf("%d ",valueOf(i));
        }
        for(int i=0;i<7;i++){
            changeMood(i);
            for(int k=0;k<20;k++)std::printf("%d ",valueOf(k));
        }
        changeMood(1);changeFinish(2);
        for(int p=0;p<14;p++)inputs[p]={float(p*4-26),15.f,float(17-p*7),1.f,-5.f};
        deform(14,0,30.,-59.,21.,0.,0.,0.);
        for(int i=0;i<14;i++)std::printf("%.8f %.8f %.8f ",results[i].x,results[i].y,results[i].z);
        auto row=lamps();for(int i=0;i<9;i++)std::printf("%.8f ",row[i]);
        restore();clearGuides();
        for(int k=0;k<8;k++){
            for(int m=0;m<knots;m++){
                auto q=guideInput()+3*m;
                q[0]=float((k%2?1.:-1.)*(21.+(r+1)*m));
                q[1]=float(-39.-k*17.-2.5*m);
                q[2]=float(87.-(18.+k*4+r)*m);
            }
            std::printf("%d ",addGuide(k,.42+.071*k,.037*k));
        }
        for(int style=0;style<Styles;style++){
            hairStyle(style);setValue(Length,71+r*9);
            for(int j=Length;j<ChannelCount;j++)std::printf("%d ",valueOf(j));
            for(int tick=0;tick<5;tick++){
                if(tick==3)setValue(Dynamics,0);
                if(tick==4)setValue(Dynamics,100);
                std::printf("%d ",solveGuides(tick*.15,tick?9:0,tick==0,tick*.25));
                for(int j=0;j<8*knots*12;j++)std::printf("%.10g ",guideTexture()[j]);
            }
        }
        restore();setValue(Wind,80);setValue(Dynamics,100);
        for(int k=Length;k<Dynamics;k++)for(int step=0;step<4;step++)for(int bank=0;bank<2;bank++){
            const int level=bank?channels[k].maximum:channels[k].minimum;
            std::printf("%d ",solveTrial(step*.15,step?9:0,step==0,step/3.,bank,k,level));
            for(int j=0;j<3;j++)std::printf("%.14g ",trialMetric(bank,j));
            for(int j=0;j<8*knots*12;j++)std::printf("%.10g ",guideTexture()[j]);
        }
    }
}
