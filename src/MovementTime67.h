#pragma once
#include "Core.h"

namespace wof {
// PlayerControls supplies an unscaled tick and a scale-filtered simulation
// tick. The early movement hook supplies its own integration interval. A
// transition can reach the movement hook before the simulation ramp finishes.
// Never infer an interval for a missing hook or use wall time for damping.
struct SlideClock67 {
    float candidate=nanf32,lastRate=nanf32,otherRate=nanf32;
    unsigned count=0;
    uint64_t update=0,index=0;

    static bool sameReading(float a,float b){
        return a>0&&b>0&&std::isfinite(a)&&std::isfinite(b)&&
            std::abs(a-b)<=8*std::numeric_limits<float>::epsilon()*std::max(a,b);
    }
    static bool measured(const Snapshot& s){
        const auto& c=s.clock;
        return !std::strcmp(c.binding,"verified")&&c.realEngineDt>=.001f&&c.realEngineDt<.1f&&
            s.gameDt>=.001f&&s.gameDt<=.08f&&sameReading(c.scale*c.realEngineDt,s.gameDt);
    }
    static bool sameStep(const Snapshot& s,float dt){
        return dt>=.001f&&dt<=.08f&&std::abs(dt-s.gameDt)<.00001f;
    }
    // A single measured step can exceed the nominal 80 ms budget while
    // remaining inside the lifetime of the current player publication.
    // This is a separate path, never a wider simulation/filter tolerance.
    static bool longTick(const Snapshot& s){
        const auto& c=s.clock;
        return s.slide.policy67>=2&&!std::strcmp(c.binding,"verified")&&
            c.realEngineDt>=.001f&&c.realEngineDt<.12f&&s.gameDt>.08f&&s.gameDt<=.10f&&
            sameReading(c.scale*c.realEngineDt,s.gameDt);
    }
    static bool single(const Snapshot& s,float dt){
        return s.slide.singleStep67a&&longTick(s)&&sameReading(dt,s.gameDt);
    }
    static bool transition(const Snapshot& s,float dt){
        return s.slide.policy67>=2&&dt>=.001f&&dt<=.08f&&measured(s)&&
            sameReading(s.slide.predictedFilterDt67,dt);
    }
    // A previous, missed authorized command cannot certify a new sample.
    static bool paired(const Snapshot& s,float dt){
        return sameStep(s,dt)||(single(s,dt)&&s.slide.authorized&&s.slide.write&&
            sameReading(s.slide.writtenDt67,dt))||(transition(s,dt)&&
            (!s.slide.authorized||(s.slide.write&&sameReading(s.slide.writtenDt67,dt))));
    }
    void observe(Snapshot& s,const Snapshot& old,const Result& result,bool same){
        auto& x=s.slide;
        x.predictedFilterDt67=nanf32;
        const auto& e=result.evidence;
        if(!same||!s.player||old.player!=s.player||!old.clock.root||old.clock.root!=s.clock.root||
           !old.clock.loaded||s.clock.loaded!=old.clock.loaded||!old.clock.manager||
           s.clock.manager!=old.clock.manager||!s.e4.token.generation||
           old.e4.token.generation!=s.e4.token.generation||s.frame!=old.frame+1||
           !(s.time>old.time&&s.time-old.time<.10)||!measured(old)||!measured(s)){
            *this={};return;
        }
        if(!result.seen||!e.index||!e.update||e.calls!=1||e.earlyCalls!=1||
           !(e.movementDt>=.001f&&e.movementDt<=.08f)){
            *this={};return;
        }
        if(index&&(index+1!=e.index||update+1!=e.update))*this={};
        index=e.index;update=e.update;
        const float previous=old.clock.scale,current=s.clock.scale;
        if(sameReading(old.gameDt,e.movementDt)){
            if(!sameReading(candidate,previous)){candidate=previous;count=0;}
            if(count<3)++count;
            if(count==3&&!sameReading(lastRate,previous)){
                otherRate=lastRate;lastRate=previous;
            }
        }else count=0;
        // A mismatching step is admissible only on a moving ramp towards
        // a measured same-rig plateau (or the unscaled identity). A plateau
        // observed once never justifies an unrelated clock in steady state.
        if(!std::isfinite(lastRate)||sameReading(previous,current))return;
        auto ahead=[&](float rate){
            return (current>previous&&rate>current)||(current<previous&&rate<current);
        };
        const float target=ahead(lastRate)?lastRate:ahead(otherRate)?otherRate:1.f;
        if(ahead(target))x.predictedFilterDt67=target*s.clock.realEngineDt;
    }
};
}
