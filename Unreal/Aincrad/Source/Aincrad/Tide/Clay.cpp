#include "Clay.h"
namespace ain::tide {
void Clay::box(Frame f,V size,Ink color,double light){
    const V u=f.x*(size.x*.5),v=f.y*(size.y*.5),h=f.z*(size.z*.5);
    const V p[]={f.o-u-v,f.o+u-v,f.o+u+v,f.o-u+v};
    for(int i=0;i<4;i++){
        V a=p[i],b=p[(i+1)%4];
        skin(a-h,b-h,b+h,a+h,f.o,color,light);
    }
    skin(p[0]+h,p[1]+h,p[2]+h,p[3]+h,f.o,color,light);
    skin(p[0]-h,p[1]-h,p[2]-h,p[3]-h,f.o,shade(color,.82),light);
}
void Clay::beam(V a,V b,double width,double depth,Ink c,double light){
    const V z=unit(b-a),x=unit(cross(std::abs(z.z)>.987?north:up,z)),y=cross(z,x);
    box({(a+b)*.5,x,y,z},{width,depth,length(a-b)},c,light);
}
void Clay::tube(V a,V b,double width,double end,Ink c,int n,double light){
    V z=unit(b-a),x=unit(cross(std::abs(z.z)>.987?north:up,z)),y=cross(z,x);
    V p=x;
    for(int i=1;i<=n;i++){
        const double t=i*2.*pi/n;V v=x*std::cos(t)+y*std::sin(t);
        quad(a+p*width,a+v*width,b+v*end,b+p*end,c,light);
        if(width>0)tri(a,a+v*width,a+p*width,c,light);
        if(end>0)tri(b,b+p*end,b+v*end,c,light);
        p=v;
    }
}
// A continuous cross section along a curved spine. Use the supplied lateral
// direction instead of an arbitrary perpendicular that flips as a joint bends.
void Clay::loft(std::initializer_list<Rib> ribs,V lateral,Ink color,int sides,double light){
    if(ribs.size()<2)return;
    sides=std::clamp(sides,3,24);
    std::array<V,24> last{},now{};
    for(int j=0;j<int(ribs.size());j++){
        const auto* row=ribs.begin()+j;
        const auto* prev=j==0?row:row-1;
        const auto* next=j+1==int(ribs.size())?row:row+1;
        V z=unit(next->p-prev->p);
        V y=unit(cross(z,lateral));if(length(y)<.8)y=unit(cross(z,std::abs(z.z)>.94?north:up));
        V x=cross(y,z);
        for(int i=0;i<sides;i++){
            double a=i*2*pi/sides;
            now[i]=row->p+x*(row->wide*std::cos(a))+y*(row->high*std::sin(a));
        }
        for(int i=0;i<sides;i++){
            int k=(i+1)%sides;
            if(j==0)tri(row->p,now[k],now[i],color,light);
            else quad(last[i],last[k],now[k],now[i],color,light);
            if(row==next)tri(row->p,now[i],now[k],color,light);
        }
        last=now;
    }
}
void Clay::oval(Frame f,V radius,Ink c,int n,int rows,double light){
    n=std::clamp(n,3,24);std::array<V,24> last{},now{};
    for(int j=0;j<=rows;j++){
        const double a=(double(j)/rows-.5)*pi;
        for(int i=0;i<n;i++){
            const double u=2.*pi*i/n;
            now[i]=f.at(radius.x*std::cos(a)*std::cos(u),radius.y*std::cos(a)*std::sin(u),radius.z*std::sin(a));
        }
        if(j)for(int i=0;i<n;i++){
            const int k=(i+1)%n;
            if(j>1)tri(last[i],last[k],now[k],c,light);
            if(j<rows)tri(last[i],now[k],now[i],c,light);
        }
        last=now;
    }
}
void Clay::ridge(V a,V b,V c,V normal,double thick,Ink col,double light){
    V center=(a+b+c)/3.,p=center+unit(normal)*thick,q=center-unit(normal)*thick;
    if(dot(cross(b-a,c-a),normal)<0)std::swap(a,b);
    tri(a,b,p,col,light);tri(b,c,p,col,light);tri(c,a,p,col,light);
    tri(b,a,q,col,light);tri(c,b,q,col,light);tri(a,c,q,col,light);
}
void Clay::arc(V o,V a,V b,double r,double start,double end,double width,Ink c,int n,double light){
    auto at=[&](double t){return a*std::cos(t)+b*std::sin(t);};
    V u=at(start);
    for(int i=1;i<=n;i++){
        const V v=at(start+(end-start)*i/n);
        quad(o+u*r,o+u*(r+width),o+v*(r+width),o+v*r,c,light);u=v;
    }
}
}
