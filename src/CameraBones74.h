#pragma once
#include "CameraOptions.h"
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace wof::camera7::bones74 {
struct V {
    double x{},y{},z{};
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double k)const{return {x*k,y*k,z*k};}
    double sq()const{return x*x+y*y+z*z;}
    V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
};
struct Joint {
    V p{},axis[3]{};
    double drive{}; // E6 demand magnitude in degrees, never treated as measured rotation
    bool valid{};
};
struct Frame {
    Joint j[6]{};
    std::uintptr_t skeleton{};
    unsigned weapon{},revision{};
    double actor{},time{},feet[2]{};
    bool footValid{};
};
// All transforms were already fetched and validated by UpperBodyProbe.
// Pelvis follows COM translation. Children use only the local displacement
// relative to their anatomical parent, expressed in the parent basis.
template<class Pose>
Joint read(const Pose& w,const Pose& parent,V origin,double actor,bool pelvis){
    const auto axis=[](const Pose& t,int i)->V{return {t.rot[i][0],t.rot[i][1],t.rot[i][2]};};
    const auto local=[&](V a)->V{return {a.dot(axis(parent,0)),a.dot(axis(parent,1)),a.dot(axis(parent,2))};};
    const V pos{w.x,w.y,w.z},base{parent.x,parent.y,parent.z};
    Joint j{};
    if(pelvis){
        const auto d=pos-origin;
        const double c=std::cos(actor),s=std::sin(actor);
        j.p={d.x*c-d.y*s,d.x*s+d.y*c,d.z};
    }else j.p=local(pos-base);
    for(int i=0;i<3;++i)j.axis[i]=local(axis(w,i));
    j.valid=j.p.sq()<(pelvis?19600.:3600.)&&std::abs(j.axis[0].cross(j.axis[1]).dot(j.axis[2])-1.)<.08;
    return j;
}
struct Output {
    unsigned mask{},reset{};
    double raw[6]{},filtered[6]{},angle[6]{},spin[6]{},drive[6]{};
    V shift{};
    double roll{}; // preview only
};
struct Filter {
    struct History {Joint rest{},previous{};V smooth{},slow{};bool ready{};};
    History h[6]{};
    std::uintptr_t skeleton{};
    unsigned weapon{},revision{};
    double time{},fade{};
    V out{};
    double tilt{};
    static double limit(double v,double cap){return cap>0?cap*std::tanh(v/cap):0;}
    Output step(const Options& c,const Frame& f,double dt,double yaw,double speed,
                bool sprint,bool slide,bool ads,bool fire,bool reload){
        Output o{};
        if(!c.bonePercent()||c.boneMode<2){*this={};return o;}
        const bool valid=f.skeleton&&std::isfinite(f.actor+f.time+yaw)&&dt>0&&dt<=.1;
        if(valid&&(skeleton!=f.skeleton||weapon!=f.weapon||revision!=f.revision||
            f.time<time||f.time-time>.10)){
            *this={};skeleton=f.skeleton;weapon=f.weapon;revision=f.revision;
        }
        const bool newer=valid&&time!=f.time;
        if(valid)time=f.time;
        const auto k=[&](double t){return -std::expm1(-std::clamp(dt,0.,.1)/t);};
        const auto a=k(.012+.0011*c.boneFilter),b=k(.24),avg=k(.88);
        V sum{},shoulders{};
        double roll=0;
        constexpr double mix[]{.45,.17,.14,.06,.09,.09};
        for(int i=0;i<6&&newer;++i){
            auto& u=h[i];const auto& m=f.j[i];
            if(!m.valid||!(m.p.sq()<19600.)||!std::isfinite(m.drive)||
                !(std::abs(m.axis[0].cross(m.axis[1]).dot(m.axis[2])-1.)<.09)){
                u={};continue;
            }
            bool pop=!u.ready||(m.p-u.previous.p).sq()>144;
            for(int l=0;l<3;++l)pop|=u.previous.axis[l].dot(m.axis[l])<.68;
            u.previous=m;
            if(pop){u.rest=m;u.ready=true;u.smooth=u.slow={};o.reset|=1u<<i;continue;}
            o.mask|=1u<<i;
            V rv{};
            for(int l=0;l<3;++l){
                auto& axis=u.rest.axis[l];
                rv=rv+axis.cross(m.axis[l])*.5;
                axis=axis+(m.axis[l]-axis)*avg;
                axis=axis*(1./std::sqrt(std::max(.1,axis.sq())));
            }
            const V dp=m.p-u.rest.p;
            u.rest.p=u.rest.p+dp*avg;
            o.raw[i]=std::sqrt(dp.sq());o.angle[i]=std::sqrt(rv.sq())*57.29578;
            // The rendered pose may contain a delayed WOF command. Attenuate
            // correlated rotation instead of subtracting an unverified pose.
            o.drive[i]=std::abs(m.drive);
            const auto gain=c.boneRotate*.01*c.boneRotation[i]*.01/(1.+.24*o.drive[i]);
            const V turn{rv.z*6.,-rv.x*7.,rv.y*3.};
            const V signal=dp*(c.bonePosition[i]*.01)+turn*gain;
            u.smooth=u.smooth+(signal-u.smooth)*a;
            u.slow=u.slow+(u.smooth-u.slow)*b;
            const auto rhythm=(u.smooth-u.slow)*(c.boneRhythm*.01);
            const auto v=rhythm+u.slow*(slide?.02:.30);
            o.filtered[i]=std::sqrt(v.sq());o.spin[i]=rv.y;
            const auto w=mix[i]*(i>=4&&reload?1.28:1.);
            sum=sum+v*w;
            if(i>=4)shoulders=shoulders+v*w;
            roll+=rv.y*gain*w*15;
        }
        const auto intensity=c.bonePercent()*.01*c.boneGain*.01;
        const double scale=intensity*(slide?.22:sprint?1.28:speed>100?1.:.68);
        const double heading=valid?yaw-f.actor:0,co=std::cos(heading),si=std::sin(heading);
        const V goal{(sum.x*co-sum.y*si)*c.boneX*.01,(sum.y*co+sum.x*si)*c.boneY*.01,sum.z*c.boneZ*.01};
        const auto follow=k(o.mask?.028:.06);
        out=out+(goal*scale-out)*follow;
        tilt+=(roll*scale-tilt)*follow;
        // Damp after filtering, including the tail on the first ADS frame.
        const double safety=fire?0.:ads?.15*(1.-c.boneAds*.01):1.;
        const double n=std::sqrt(out.sq());
        if(n>1e-5)o.shift=out*(safety*limit(n,c.boneLimit*.1)/n);
        // Bone residuals are parent-local. Do not route pelvic compression
        // or a vertical shoulder drop into the firing impulse.
        if(c.gunOn()&&c.gunPreset!=7){
            if(fire&&o.mask&&(!ads||c.boneAds<100)){
                const double m=scale*.01*c.gunBone*(ads?.15*(1.-c.boneAds*.01):1.);
                const auto bound=std::min(.32,c.boneLimit*.06);
                o.shift={limit((co*shoulders.x-si*shoulders.y)*m*c.boneX*.01,bound),
                         limit((co*shoulders.y+si*shoulders.x)*m*c.boneY*.01,bound),0.};
            }
            if(reload&&o.shift.z<0)o.shift.z=limit(o.shift.z,.72);
        }
        o.roll=ads||fire?0.:limit(tilt,c.boneRoll*.1);
        return o;
    }
};
}
