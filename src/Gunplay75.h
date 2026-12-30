#pragma once
#include "CameraOptions.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wof::camera7::gun75 {
struct Profile {
    double back,rise,side,peak,release,frequency,build;
};
// Game units and wall seconds. 0 generic, 1 pistol, 2 SMG, 3 rifle,
// 4 shotgun, 5 sniper, 6 LMG, 7 heavy, 8 battle, 9 energy, 10 AMR, 11 rotary.
inline constexpr Profile classes[]{
    {3.7,1.8,.38,.022,.134,11,.18},{3.2,1.9,.30,.016,.103,13,.10},
    {2.1,1.2,.42,.014,.095,16,.24},{4.,2.1,.46,.020,.126,12,.16},
    {7.9,3.3,.56,.029,.185,8,.12},{6.1,2.6,.36,.026,.204,8,.08},
    {4.7,2.4,.63,.022,.159,10,.41},{5.7,2.3,.61,.028,.183,9,.30},
    {5.4,2.6,.51,.024,.15,10,.16},{2.7,1.,.21,.024,.122,18,.17},
    {9.2,3.6,.64,.032,.223,7,.1},{2.2,.98,.76,.016,.147,16,.74}
};
struct Pulse {
    double back{},rise{},side{},roll{},anchor{},envelope{},age{},interval{};
    unsigned kind{},count{};
    bool active{};
};
struct History {
    // At most one measured group per update. Never manufacture timestamps
    // for rounds already grouped by the engine. No animation/event queue.
    struct Hit { double age{},power{},sign{}; };
    Hit items[16]{};
    unsigned used{},serial{},kind{},form{};
    std::uint64_t stack{};
    double elapsed{},anchor{},heat{},interval{};
    int preset{};
    template<class Sample>
    Pulse step(const Options& c,const Sample& s,double dt,double strength){
        Pulse p{};
        if(!c.gunOn()||c.gunPreset==7||!c.shotImpulse||!s.drawn||s.reload||
           !(dt>0.&&dt<=.1&&std::abs(s.pitch)<=1.58&&strength>0&&std::isfinite(s.mass+strength))){
            if(used||serial)*this={};
            return p;
        }
        int which=c.gunOverride?c.gunOverride:s.weaponClass;
        if(which<0||which>11)which=0;
        auto index=unsigned(which);
        if(serial&&(form!=s.weaponForm||stack!=s.stack||kind!=index||preset!=c.gunPreset))*this={};
        if(!used&&!s.spent)return p;
        const auto mult=c.gunClass[index==10?5:index==11?7:index];
        if(!mult){*this={};return p;}
        const auto& a=classes[index];
        const bool hit=s.shooting&&s.spent>=1&&s.spent<=8;
        const double end=.64;
        elapsed+=dt;
        if(elapsed>=end){used=0;heat=0;interval=0;}
        if(!used&&!hit)return p;
        const double pitch=std::sin(s.pitch);
        if(used){
            // Long bursts follow a deliberate view change. Do not feed a
            // shifted camera origin or a smoothed look direction back in.
            anchor+=(pitch-anchor)*(-std::expm1(-dt/1.45));
            heat*=std::exp(-dt/.31);
            unsigned n=0;
            for(unsigned i=0;i<used;++i){
                auto h=items[i];h.age+=dt;
                if(h.age<end&&n<16u-unsigned(hit))items[n++]=h;
            }
            used=n;
        }
        if(hit){
            if(!used)anchor=pitch;
            else interval=elapsed;
            elapsed=0;
            preset=c.gunPreset;form=s.weaponForm;stack=s.stack;kind=index;
            heat+=(1.-heat)*(1.-std::exp(-.31*s.spent));
            const auto power=std::sqrt(double(s.spent))*(1.+a.build*heat);
            items[used++]={0.,power,(++serial&1)?1.:-1.};
            p.count=unsigned(s.spent);
        }
        if(!used)return p;
        constexpr double impulses[]{0,.66,1.08,.97,1.48,1.,1.};
        constexpr double duration[]{1,.86,1.1,.80,1.19,1.,1.};
        const double mass=c.weight&&s.mass>0?std::clamp((s.mass-10.)/22.,-.4,.8)*c.weightInfluence*.01:0.;
        const auto release=std::clamp(a.release*duration[preset]*(1.+.29*mass)*100./std::max(25,c.gunReturn),.072,.32);
        const auto gain=impulses[preset]*c.shotImpulse*.01*mult*.01*std::clamp(strength,.1,2.2)*
                        (s.ads?1.-.01*c.gunAds:1.)*(s.sliding?.79:1.);
        double back=0,up=0,side=0;
        for(unsigned i=0;i<used;++i){
            const auto& h=items[i];
            const double t=h.age+.008;
            const auto x=t/a.peak;
            const double strike=x*std::exp(1.-x);
            const double absorb=std::min(1.,x)*std::exp(-std::max(0.,t-a.peak)*(3.6+.012*c.gunAbsorb)/release);
            const double tail=(1.-strike)*std::exp(-t*3.7/release)*(.01*c.gunTail);
            const double wave=std::sin(t*a.frequency*6.283185307);
            back+=h.power*(.64*strike+.36*absorb+.14*tail*wave);
            up+=h.power*(.82*strike+.18*absorb-.12*tail*.01*c.gunDown);
            side+=h.power*h.sign*(strike*.52+tail*wave);
        }
        const auto bound=[](double v,double cap){return cap*std::tanh(v/cap);};
        p.active=true;p.kind=kind;p.interval=interval;p.age=elapsed;
        p.back=bound(std::max(0.,back)*gain*a.back*c.gunBack*.01,13.);
        p.rise=bound(up*gain*a.rise*c.gunVertical*.01,6.);
        p.side=bound(side*gain*a.side*c.gunSide*.01,1.85);
        p.roll=s.ads?0.:bound(side*gain*a.side*c.gunRoll*.01,.8); // telemetry only
        p.anchor=anchor;
        const double t=std::clamp((elapsed-.14)/.49,0.,1.);
        p.envelope=(1.-t*t*(3.-2.*t))*std::min(1.,gain*6.)*
                   std::min(1.,.01*c.gunAbsorb)*(1.-.01*c.gunDown);
        return p;
    }
};
struct Offset {double x{},y{},z{},lift{};};
// Operate on the already guarded, *added* boom, after native zoom. Never
// compensate engine recoil, edit the optical axis, or bypass a collision.
inline Offset project(const Pulse& p,double y,double sinPitch,double cosPitch){
    if(!p.active||!(cosPitch>.25&&cosPitch<=1.001&&std::abs(sinPitch)<=1.001&&
       std::abs(y)<900&&std::isfinite(p.back+p.side+p.rise+p.anchor+p.envelope)))return {};
    const auto added=std::max(0.,-y);
    const double sag=added*std::max(0.,sinPitch-p.anchor);
    const double lift=26.*std::tanh(sag/(26.*cosPitch))*p.envelope;
    // Backward impulse is horizontal in world height, even when looking up.
    return {p.side,-p.back,p.rise+lift+p.back*sinPitch/cosPitch,lift};
}
}
