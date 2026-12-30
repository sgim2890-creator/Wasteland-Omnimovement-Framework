#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include "CameraOptions.h"

namespace wof::camera7::composition {
// Horizontal ratios use units of viewport HEIGHT. Native zoom is a driver of
// placement, never the desired ADS arm. World coordinates never cross a binding.
constexpr float unknown=std::numeric_limits<float>::quiet_NaN();
struct Position {float x=unknown,y=unknown,z=unknown;};
struct Landmarks {
    Position head,left,right,weapon,pelvis;
    std::uint64_t frame{};
    std::uintptr_t player{},cell{},loaded{};
    unsigned epoch{},weaponForm{};
};
struct Projected {
    double x=unknown,y=unknown,depth=unknown;
    bool good() const {return depth>1&&std::isfinite(x+y);}
};
struct Lens {
    double aspect{},halfY{};
    bool certified{};
    static Lens from(double aspect,double fov,double tx=0,double ty=0){
        if(!(aspect>=1&&aspect<=4&&fov>=30&&fov<=145))return {};
        if(ty>.12&&ty<2.5&&tx>0&&std::abs(tx/ty-aspect)<.025)return {aspect,ty,true};
        return {aspect,std::tan(fov*.008726646259971648)/(16./9.),false};
    }
    Projected project(double right,double forward,double up)const{
        if(!(forward>1&&halfY>.0&&aspect>=1&&std::isfinite(right+forward+up)))return {};
        const auto h=2.*forward*halfY;
        return {.5+right/(aspect*h),.5-up/h,forward};
    }
};
// Exclude scoped/foreign positive additions. The engine can interpolate a
// negative aim adjustment. Its candidate is an estimate, never a lens receipt.
inline double ordinaryFov(double world,int enabled,double adjust,double animator){
    if(!(world>=42&&world<=145&&(enabled==0||enabled==1)&&
         std::isfinite(adjust+animator)&&adjust<=.001&&std::abs(animator)<150))return 0;
    const auto effective=world+(enabled?adjust:0);
    return effective>=42&&effective<=145?effective:0;
}
struct Layout {double sideH{},rise{},range=1.;};
// MWII run/sprint/hip-fire anchors and BO6 run/sprint/slide. Fall back
// to neutral interpolation where the reference has too few clean segments.
inline Layout layout(int profile,double run,double sprint,double slide,bool drawn){
    const auto blend=[&](double ready,double moving,double fast,double low){
        return std::lerp(std::lerp(std::lerp(ready,moving,run),fast,sprint),low,slide);
    };
    switch(profile){
    case 8:return {blend(drawn?.215:.183,.19705,.22145,.1363),
                   blend(.141,.16712,.17179,.128),blend(1.,1.,1.04,1.02)};
    case 2:return {blend(.19,.2382,.1899,.1363),blend(.124,.1148,.1485,.1284),1.};
    case 3:return {.206,.138,.94};
    case 4:return {.190,.12,1.08};
    case 5:return {.23,.15,1.04};
    case 6:return {.255,.17,1.12};
    default:return {};
    }
}
struct Goal {
    bool valid{},aim{},guard{},retiring{};
    double aspect{},alpha{},minimum{},depth{},right{},up{},targetX{},targetY{};
    bool continuous{};
    double slideReserve{};
};

// Preserve room for the player's head during the turn BEFORE aim. Compress
// only the inward tail. Do not oppose a manual shoulder swap or wall fade.
inline double roomForAim(double base,double proposed,double sign){
    if(!(std::abs(sign)>.96&&base*sign>12.))return proposed;
    const double inward=(base-proposed)*std::copysign(1.,sign);
    const double width=std::abs(base);
    if(inward<=width*.14)return proposed;
    const auto bounded=width*(.14+.18*std::tanh((inward/width-.14)/.18));
    return base-std::copysign(bounded,sign);
}
// During ordinary zoom the native eye may still be travelling along the
// requested boom. This authorizes separating a look reference ONLY. Never
// extends the swept distance or writes the final eye. Reject lateral slides,
// a crossed shoulder, close obstructions and untrusted pivots.
inline bool onShoulderRay(double side,double actualSide,double depth,double gap){
    if(!(depth>=45 && depth<=800 && gap>=0 && gap<depth-30 &&
         std::abs(side)>=2 && std::abs(side)<=108 && side*actualSide>0))return false;
    const auto retained=1.-gap/std::hypot(depth,side);
    return std::abs(actualSide-side*retained)<=2.+.06*std::abs(side);

};

// Before placement, +48 and +54 can still refer to different pivots.
// Their raw gap is not a paired sweep. Keep native collision authoritative
// and preserve only part of the lateral composition on a verified path.
// Never carry a world position, a previous command or a gun impulse forward.
struct ShoulderReceipt {
    double pivot{},gap{},arm{};
    int sign{};
    bool clear() const {
        return (sign==1||sign==-1)&&arm>=60&&arm<=800&&gap>=0&&gap<arm-40&&
            std::abs(pivot)<=32&&pivot*sign>=-3;
    }
    double protect(int side,double base,double wanted,double gain,double depth) const {
        const auto ordinary=wanted*gain;
        if(!clear()||side!=sign||!(gain>=0&&gain<1&&depth>=60&&depth<=800&&
           std::abs(base)<=4&&wanted*sign>8&&wanted*sign<=108))return ordinary;
        // Leave space for a translated pivot and the user's existing shoulder.
        // This is a lower bound on a proposal to the native sweep ONLY.
        const double free=std::max(0.,41.-std::max(0.,pivot*sign)-base*sign);
        const double room=std::min(arm-gap,depth);
        const double reserve=std::min({std::abs(wanted),28.,.27*room,free});
        return sign*std::max(reserve,ordinary*sign);
    }
    // Native zoom can contract about a pivot offset from the actor origin.
    // Accept only the same shoulder and a corroborated, longitudinal sweep.
    // The eye and actual collision are never written here.
    bool translated(int side,double x,double bias,double eye,double depth,double length,
                    double forward) const {
        if(!clear()||side!=sign||!(std::abs(bias-pivot)<=2.5&&std::abs(bias)<=32&&
           bias*sign>=-3&&x*sign>2&&eye*sign>2&&eye*sign<=(x+bias)*sign+1&&
           length>12&&forward>=.91*length&&forward<=1.02*length&&depth-length>40))return false;
        return onShoulderRay(x,eye-bias,depth,length);
    }
};
struct Adjustment {double x{},y{},z{};bool valid{},limited{};};
// Solve inside native placement, after the engine has advanced its zoom.
// No division by native arm; it legitimately passes through zero.
inline Adjustment resolve(const Goal& g,double arm,double x,double z,double fov){
    if(!g.valid||!(arm>=-80&&arm<=900&&std::abs(x)<=140&&std::abs(z)<=140&&
        g.alpha>=0&&g.alpha<=1&&g.depth>=45&&g.depth<=800&&g.minimum>=45&&g.minimum<=220&&
        std::isfinite(g.right+g.up)))return {};
    const auto lens=Lens::from(g.aspect,fov);
    if(!(lens.halfY>0))return {};
    const auto low=std::max(g.minimum,g.guard?90.:60.);
    // Avoid cropping when the native optical zoom changes. No FOV write.
    const auto required=g.guard?std::clamp(58./lens.halfY,low,240.):low;
    const auto distance=std::clamp(g.depth,required,std::max(260.,arm+80.));
    const auto h=2.*distance*lens.halfY;
    const auto sideLimit=g.guard?std::min({.39*h, .52*distance,100.}):108.;
    // The eye converges along the native boom during slide aim, shortening
    // the lateral arm too. Feed forward from native zoom, never from the
    // last corrected eye or a previous collision. Preserve the same caps.
    double requested=g.right;
    if(g.continuous&&g.guard&&g.slideReserve>0&&std::abs(requested)>12.){
        const auto t=std::clamp(1.-arm/std::max(g.depth,60.),0.,1.);
        const auto reserve=std::min(8.,std::abs(requested)*.22);
        requested+=std::copysign(reserve*std::min(1.,g.slideReserve)*g.alpha*t*t*(3.-2.*t),requested);
    }
    const auto side=std::clamp(requested,-sideLimit,sideLimit);
    const auto height=std::clamp(g.up,-std::min(50.,h*.24),std::min(50.,h*.24));
    if(std::abs(arm-distance)>320||std::abs(side-x)>205||std::abs(height-z)>165)return {};
    return {side-x,arm-distance,height-z,true,
        distance!=g.depth||side!=requested||height!=g.up};
}
struct Observation {
    Projected head,shoulder,weapon,pelvis,left,right;
    double errorX=unknown,errorY=unknown,fov=unknown;
    bool lens{},risk{},measured{};
};
struct Trim {
    double x{},z{};
    void advance(const Options& c,const Observation& p,double t,double arm,double fov,double ty,double aspect,bool stable){
        // Never chase telemetry from an estimated lens. Trim a stationary
        // pose only. Return to the analytic profile when proof is absent.
        const auto lens=Lens::from(aspect,fov,ty*aspect,ty);
        const auto h=2.*arm*lens.halfY;
        const bool valid=stable&&c.calibrate&&p.measured&&p.lens&&lens.certified&&
            h>20&&std::isfinite(h+p.errorX+p.errorY);
        const auto k=-std::expm1(-std::clamp(t,0.,.1)*2302.585/std::max(100,c.correctionMs));
        const auto update=[&](double v,double error){
            if(!valid)return v*(1-k);
            const double dead=c.deadzone*.01;
            const double correction=std::copysign(std::max(0.,std::abs(error)-dead),error);
            const double cap=std::min(double(c.correctionMax),.04*h);
            return std::clamp(v+std::clamp(k*correction*h,-25.*t,25.*t),-cap,cap);
        };
        x=update(x,p.errorX);z=update(z,-p.errorY);
    }
};
}
