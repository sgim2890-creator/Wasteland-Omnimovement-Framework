#pragma once
#include "SlideWitness.h"
#include "SpeedOwnership.h"
#include "Ownership/MovementOwnership.h"

namespace wof {
// Shared discrete vector test defined by SlideController.h. No fitting or
// widening of the native filter's tolerance on a missing callback.
inline bool slideInputVector(const Snapshot&,Result&,float,float);
// One gap per already powered, paid, fixed-heading slide. No command is
// published during the probe. The next command still uses the normal curve,
// live actor/IDLE checks, damper model and the same exclusive lease.
struct SlideResume75 {
    static constexpr double limit=.100;
    static bool clean(const Snapshot& s,bool published){
        const auto& x=s.slide;
        // Main.cpp marks the ordinary gait as limited AFTER slide update.
        const bool ownedGuard=published&&s.stop==Stop::limited&&!std::strcmp(s.guard,"slideExclusive");
        return s.player&&s.cell&&s.form&&s.frame&&s.camera==8&&s.ground==1&&
            s.clock.loaded&&s.clock.root&&s.clock.manager&&s.e4.token.generation&&
            (s.stop==Stop::ok||ownedGuard)&&!s.jumpEdge&&!s.sneakEdge&&!s.vanilla&&!s.toggled&&
            !s.requested&&!s.e4.token.pending&&!s.e4.primary&&!s.otherCombatHeld&&
            !s.secondaryHeld&&s.external==Yield::none&&!externalAnimation(s)&&
            !s.e4.sprinting&&!s.e4.sync&&SlideDrive::read(s).clear()&&idleDrawnGun(s)&&
            s.ap>0&&std::isfinite(s.ap)&&s.debit==0&&x.debit==0&&
            x.foreground&&x.id&&x.policy67>=2&&x.reserve&&x.lower&&x.mask==1&&
            x.providerVerified&&x.safeGround&&!x.off&&!x.cleanupID&&!x.dispatch&&
            !x.singleStep67a&&!x.recheck67a&&!x.boundaryLinked&&!x.keyEdge&&
            !x.reloadPending67&&!x.adsTail&&!x.retainedName&&!x.retainedStep&&
            s.gameDt>=.001f&&s.gameDt<=.08f&&std::isfinite(s.actor)&&std::isfinite(s.yaw);
    }
    static bool aligned(const Snapshot& s,const Snapshot& old,float speed,bool rest){
        const auto ray=axis(old.slide.world);
        const float d=speed*old.gameDt,dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
        return (rest&&std::hypot(dx,dy)<=.02f)||
            (d>.2f&&std::hypot(dx-ray.x*d,dy-ray.y*d)<=.065f*d+.03f);
    }
    static bool native(const Snapshot& s,const Result& r,float v,float a){
        if(!(v>=0&&v<=900&&r.controllerSpeed>=0&&r.controllerSpeed<=900&&
             std::isfinite(a)&&std::isfinite(r.evidence.rawLocal)))return false;
        // slideInputVector records diagnostic values. Never mutate the
        // evidence from a previous update or publish our check as a write.
        auto check=r;
        return slideInputVector(s,check,v,a);
    }
    static bool prior(const SlideSample& p,const Result& r){
        return SpeedOwnership::closeSpeed(r.previousSpeed,p.priorCommand)&&
            (p.priorCommand==0||std::abs(wrap(r.evidence.previousAngle-p.priorLocal))<=SpeedOwnership::angleTolerance);
    }
    static bool observe(Snapshot& s,const Snapshot& old,const Result& r,bool eligible){
        auto& x=s.slide;
        const auto& p=old.slide;
        if(!p.id||p.id!=x.id)return false;
        x.usedResume75=p.usedResume75;
        if(!eligible||p.write||(!p.paused75&&(!p.authorized||p.usedResume75)))return false;
        const auto& e=r.evidence;
        if(!clean(s,false)||!clean(old,true)||!p.proof||p.idle!=0||!p.entryArmed||p.sent||
           !p.sameDamper||!p.expectedIndex||!p.expectedUpdate||r.applied||r.unifiedWrite||
           !std::isfinite(p.world)||std::strcmp(r.failure,"none")||std::strcmp(p.reject,"none")||
           s.player!=old.player||s.cell!=old.cell||s.form!=old.form||s.frame!=old.frame+1||
           s.revision!=old.revision||s.clock.manager!=old.clock.manager||s.clock.root!=old.clock.root||
           s.clock.loaded!=old.clock.loaded||s.e4.token.generation!=old.e4.token.generation||
           !s.clock.damperForm||s.clock.damperForm!=old.clock.damperForm||
           s.clock.dampen!=old.clock.dampen||s.clock.damperReference!=old.clock.damperReference||
           !(s.time>old.time&&s.time-old.time<limit&&s.ap+.01f>=old.ap&&
             std::abs(s.pos.z-old.pos.z)<4&&p.priorCommand>=80&&p.priorCommand<=900&&
             std::isfinite(p.priorLocal)))return false;
        if(!p.paused75){
            // Only a genuinely absent final callback. Never reinterpret a
            // seen but rejected vector, wrong order, or stale lease as a gap.
            if(r.seen||e.calls||e.earlyCalls>1||e.index||e.previous||
               !aligned(s,old,p.priorCommand,true)||
               (e.earlyCalls?(e.update!=p.expectedUpdate||!SlideClock67::sameStep(old,e.movementDt)):
                             e.update!=0))return false;
            x.paused75=x.usedResume75=true;x.missedAt75=old.time;
            x.expectedIndex=p.expectedIndex;x.expectedUpdate=p.expectedUpdate+e.earlyCalls;
            x.priorCommand=p.priorCommand;x.priorLocal=p.priorLocal;x.sameDamper=true;
            return true;
        }
        // Exactly one native-only movement interval after the missing tick.
        // A stationary probe cannot establish clearance from an obstruction.
        if(!p.usedResume75||p.authorized||!r.seen||std::strcmp(r.speedSkip,"slideReserved")||
           !(p.missedAt75<old.time&&s.time<=p.missedAt75+limit&&e.at>=old.time&&e.at<=s.time)||
           e.calls!=1||e.earlyCalls!=1||e.index!=p.expectedIndex||e.update!=p.expectedUpdate||
           !SlideClock67::sameStep(old,e.movementDt)||!prior(p,r)||
           !native(old,r,r.after,r.local)||r.after!=r.filterSpeed||r.after<80||
           !(std::abs(wrap(old.actor+r.local-p.world))<.09f)||!aligned(s,old,r.after,false))return false;
        x.resuming75=true;x.missedAt75=p.missedAt75;
        x.expectedIndex=e.index+1;x.expectedUpdate=e.update+1;
        x.priorCommand=r.after;x.priorLocal=r.local;x.sameDamper=true;
        return true;
    }
    static bool filter(const Snapshot& s,const Result& r,float speed,float local){
        const auto& x=s.slide;
        const auto& e=r.evidence;
        if(x.paused75)return false;
        if(!x.resuming75)return true;
        return x.usedResume75&&x.policy67>=2&&x.missedAt75<s.time&&
            e.at>=s.time&&e.at<=x.missedAt75+limit&&SlideClock67::sameStep(s,e.movementDt)&&
            prior(x,r)&&native(s,r,speed,local);
    }
    static bool renew(ownership::Manager& m,ownership::Token token,
                      const ownership::Context& c,const Snapshot& s){
        const auto& x=s.slide;
        if(!x.paused75&&!x.resuming75)return m.renew(token,c);
        const auto lease=m.GetSnapshot(token);
        if(!x.usedResume75||x.paused75==x.resuming75||!token||!m.Validate(token,c)||
           c.frame!=s.frame||c.wall!=s.time||!(c.wall>x.missedAt75&&c.wall<=x.missedAt75+limit)||
           lease.action!=ownership::Action::Slide||!x.id||lease.session!=x.id||
           lease.cleanup||lease.lastFrame+1!=s.frame||lease.lastWrite<x.id||
           lease.lastWrite+(x.paused75?2:3)!=s.frame||
           lease.resources!=(ownership::Horizontal|ownership::Direction|ownership::Lower|ownership::AP))
            return false;
        if(x.paused75)return !x.authorized&&m.renew(token,c)&&m.Suspend(token,"slideProbe75");
        return x.authorized&&lease.suspended&&!std::strcmp(lease.reason,"slideProbe75")&&m.Resume(token,c);
    }
};
}
