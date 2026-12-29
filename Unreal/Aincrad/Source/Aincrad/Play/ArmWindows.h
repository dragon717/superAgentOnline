#pragma once
#include "CurvedGlass.h"
#include "Waypoints.h"

namespace ain::play {
// The axis goes through the player's standing reference, never the eyes.
// Azimuth, height and depth are independent for each sheet. Pixel X measures arc
// length, so a fingertip and a printed point share exactly the same inverse.
struct ArmWindows {
    enum Layer { Book, Map, GM };
    static constexpr double bookDensity=1428.,density=1660.;
    static constexpr double pixels(Layer l){return l==Book?bookDensity:density;}
    static constexpr int mapBar=36,gmBar=53,mapClose=54,gmClose=56;
    static constexpr int mapGrip=207,gmGrip=208;
    static constexpr bool grip(int id){return id==mapGrip || id==gmGrip;}
    static constexpr bool shell(int id){return id==57 || id==58 || id==59 || id==91 || id==waypoint::Sidebar;}
    static constexpr bool toolbar(int id){
        return id==168 || id==169 || id==148 || id==132 || id==59 || id==91 || (id>=33 && id<=34) || id==49 || (id>=79 && id<=81) || (id>=103 && id<=105);
    }
    static constexpr Layer layer(int id){
        if(id==mapGrip || waypoint::mapControl(id))return Map;
        if(id==gmGrip)return GM;
        if((id>=32 && id<=39) || id==mapClose || id==57 || id==59 || id==92)return Map;
        if((id>=132 && id<=206) || (id>=79 && id<=84) || id==99 || (id>=49 && id<=53) || id==gmClose || id==58 || id==91 || id==93 || id==85 || (id>=101 && id<=126))return GM;
        return Book;
    }
    static constexpr bool inner(int id){return layer(id)!=Book && !shell(id) && !grip(id);}
    static constexpr bool houses(int host,int id){
        if(!shell(host) || !inner(id) || layer(host)!=layer(id))return false;
        if(host==waypoint::Sidebar || waypoint::side(id))return host==waypoint::Sidebar && waypoint::side(id);
        return toolbar(host)==toolbar(id);
    }
    static constexpr bool handle(int id){return id==mapBar || id==gmBar || grip(id);}
    struct Window {
        bool open=false,placed=false,handPlaced=false;
        double yaw=0,height=-.064,depthOffset=0;
        Pose pose{};
    };
    Window map,gm;
    bool stacked=false;
    Layer front=Book;
    static Layer requested(const Session& s){
        if(!s.canPlay())return Book;
        if(s.mapOpen && (!s.gmOpen || s.mapLast))return Map;
        return s.gmOpen?GM:Book;
    }
    double radius=arc::menuDepth,defaultDepth=arc::menuDepth,baseYaw=0;
    V base{};
    Layer moving=Book;
    V last{};
    Window& get(Layer l){return l==Map?map:gm;}
    const Window& get(Layer l)const{return l==Map?map:gm;}
    bool any()const{return map.open || gm.open;}
    static double mid(Layer l){return l==Map?917.:898.;}
    // Keep the group centred even when the side menu opens. Its right
    // edge fits both eye frusta without shifting the grip mid-gesture.
    static double pivot(Layer l){return mid(l)+(l==Map?160.:0.);}
    static double extent(Layer l,bool rightEdge){return l==Map && rightEdge?618.:295.;}
    static double angle(double a){return std::remainder(a,2.*pi);}
    void place(Layer id,double yaw){
        auto& w=get(id);
        w.yaw=angle(yaw);w.placed=true;
    }
    void position(Layer id){
        auto& w=get(id);
        const double a=w.yaw-(pivot(id)-800.)/(density*radius);
        w.pose={base+heading(a)*radius+Z*w.height,axes(a)};
    }
    void setDefault(Layer id,double reach){
        defaultDepth=reach;
        radius=arc::distance(reach+get(id).depthOffset);
        position(id);
    }
    void push(Layer id,double amount){
        auto& w=get(id);
        if(!w.open || !std::isfinite(amount))return;
        radius=arc::distance(radius+amount);
        w.depthOffset=radius-defaultDepth;
        w.handPlaced=true;
        position(id);
    }
    void sync(const Session& s,double reach){
        if(!any())baseYaw=s.player.yaw;
        base=s.head()-s.headOffset;
        defaultDepth=std::clamp(reach,.36,.58);
        stacked=s.mapOpen && s.gmOpen;
        front=requested(s);
        map.open=front==Map;
        gm.open=front==GM;
        if(!any()){moving=Book;return;}
        const auto id=map.open?Map:GM;
        auto& w=get(id);
        radius=arc::distance(defaultDepth+w.depthOffset);
        if(!w.placed){
            const auto& back=get(id==Map?GM:Map);
            w.height=stacked && back.placed?back.height:std::min(-.068,.25*radius-301./density);
            place(id,stacked && back.placed?back.yaw:s.player.yaw);
        }
        position(id);
        if(moving!=Book && !get(moving).open)moving=Book;
    }
    // Omit only sheets under a foreground book. Stowed sheets keep their
    // world heading, height and content. Never push them aside in combat.
    void reserveBook(const Pose& book){
        const auto d=book.p-base;
        const double a=std::atan2(d.x,d.y);
        for(auto id:{Map,GM}){
            auto& w=get(id);
            if(!w.open)continue;
            const double offset=angle(w.yaw-a);
            const double extent=(offset>0.?410.:290.)/(bookDensity*std::max(.30,length(flat(d))));
            if(std::abs(offset)<extent+((id==Map?458.:295.)+18.)/(density*radius))w.open=false;
        }
    }
    void turnBy(double yaw){
        baseYaw=angle(baseYaw+yaw);
        for(auto id:{Map,GM})if(get(id).placed)get(id).yaw=angle(get(id).yaw+yaw);
    }
    bool begin(int id,V point){
        if(!handle(id) || !get(layer(id)).open || moving!=Book || !std::isfinite(dot(point,point)))return false;
        last=point;moving=layer(id);return true;
    }
    bool drag(V p){
        if(moving==Book)return false;
        auto& w=get(moving);
        const auto d=p-last;
        if(!(length(d)<.24)){moving=Book;return false;}
        // A near finger follows the arc exactly. For a remote pinch the
        // physical hand supplies a tangent delta, independent of head motion.
        const double r=length(flat(p)),old=length(flat(last));
        const bool nearFinger=r>.72*radius && old>.72*radius;
        const double da=nearFinger?
            angle(std::atan2(p.x,p.y)-std::atan2(last.x,last.y)):
            dot(d,heading(w.yaw+pi*.5))/radius;
        // A circular sweep has zero radial travel. With a remote pinch use
        // the hand's displacement along the window normal instead of its range.
        const double radial=nearFinger?r-old:dot(d,heading(w.yaw));
        last=p;
        const double gripArc=nearFinger?angle(std::atan2(p.x,p.y)-w.yaw-da):0.;
        const double prior=radius;
        push(moving,radial);
        place(moving,w.yaw+da+gripArc*(1.-prior/radius));
        w.height=std::clamp(w.height+d.z,-.145,.077);
        position(moving);
        return true;
    }
    // Both tools occupy the same slot. Only the front window is submitted.
    // The back layer owns no pixels or touch regions while it is covered.
    double width()const{return any()?1950.:1600.;}
    double shift(Layer id)const{
        if(!any())return 0.;
        // The sidebar occupies pixels 609..918. The leftmost book
        // control in a shared atlas begins after 950, for either hand.
        return id==Book?(map.open?660.:600.):300.-mid(id);
    }
};
} // namespace ain::play
