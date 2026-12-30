#pragma once
#include "Core.h"

namespace wof {
// Absolute factors, never multiplied by a second, legacy rear factor.
// Sample the current input ray in actor space. This has no temporal state:
// E3 alone owns entry, turns, neutral gaps and release timing.
struct DirectionalPace {
    float run=1, sprint=1, tactical=1;

    static DirectionalPace read(const SpeedOptions& opt,const Snapshot& s){
        const auto state=s.speed.state;
        if(opt.rearMode==0||(state!=Pace::Run&&state!=Pace::Sprint)){
            const float v=opt.direction[s.move.dir];
            return {v,v,v};
        }
        if(opt.rearMode==2)return {};
        const float local=wrap(s.move.angle-s.actor);
        if(opt.rearMode!=1||!std::isfinite(local))return {nanf32,nanf32,nanf32};
        const float index=std::min(std::abs(local)*(4/pi),4.f);
        const int lo=std::min(3,int(index));
        const float fraction=index-lo;
        const float t=opt.smoothRear?fraction*fraction*(3-2*fraction):float(fraction>=.5f);
        const float front=opt.direction[F],diagonal=opt.direction[local<0?FL:FR];
        auto factor=[&](float rearDiagonal,float rear){
            const float knots[]{front,diagonal,opt.side,rearDiagonal,rear};
            return std::lerp(knots[lo],knots[lo+1],t);
        };
        return {factor(opt.rearRunDiagonal,opt.rearRun),
                factor(opt.rearSprintDiagonal,opt.rearSprint),
                factor(opt.rearTacticalDiagonal,opt.rearTactical)};
    }
};
}
