#pragma once
#include "Core.h"
#include "DirectionalPace.h"
#include "SpeedOwnership.h"
#include <array>

namespace wof {
// Use the mapped axis once, in the same XY frame as resolve(). Speed is
// scalar. The final filter owns neither yaw nor vertical displacement.
inline bool unifiedSpeed(const Settings& cfg){
    return cfg.enabled&&cfg.mode==Backend::E2&&cfg.speed.enabled&&
        !cfg.backOnly&&cfg.forwardMode==ForwardMode::FullWOFForward;
}
inline bool paceActor(U flags,U actions){
    if((actions&0x3800u)!=0&&(actions&0x3800u)!=0x800u)return false;
    const bool ads=((actions>>14)&15)==6;
    if(ads&&((actions>>1)&7)!=3)return false;
    // Check the rest of the existing actor restrictions even in a stance.
    if(ads)actions&=~(15u<<14);
    return actorGate(flags,actions&~0x800u).stop==Stop::ok;
}

struct MovementSpeedController {
    Dir direction=None;
    Pace pace=Pace::Suspended;
    uint64_t frame=0;
    double elapsed=0,total=0,distance=0,window=0,path=0,rise=0,turn=0;
    float reference=nanf32,from=nanf32,to90=nanf32,to95=nanf32;
    float estimates[4]{},gain=1,desired=1,proposal=nanf32;
    unsigned blocks=0,count=0;
    bool calibrated=false;
    void clearWindow(){distance=window=rise=turn=0;count=0;}
    void resetGain(){
        gain=desired=1;proposal=nanf32;blocks=0;calibrated=false;clearWindow();
    }

    // Speed samples describe n-1 -> n. They cannot prove that a specific
    // filter invocation caused the next displacement.
    static void sample(Snapshot& s,const Snapshot& old,bool same){
        auto& a=s.speed;
        if(!same||s.player!=old.player||!s.player||s.cell!=old.cell||!s.cell||
           !old.frame||s.frame!=old.frame+1||s.camera!=8||old.camera!=8)return;
        double dt=s.time-old.time;
        if(!(dt>0&&dt<=.1&&s.gameDt>0&&s.gameDt<=.1f))return;
        const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y,dz=s.pos.z-old.pos.z;
        const float xy=std::hypot(dx,dy);
        if(!(std::isfinite(xy)&&std::isfinite(dz)&&xy<=std::min(dt,s.gameDt*1.)*2000+2&&
             std::abs(dz)<100&&std::isfinite(old.yaw)&&std::isfinite(s.yaw)))return;
        a.interval=s.gameDt;
        a.sim=xy/s.gameDt;a.wall=float(xy/dt);
        a.slope=xy>.001f?dz/xy:nanf32;
        a.heightDelta=dz;
        a.pathAngle=xy>.001f?std::atan2(dz,xy)*180/pi:nanf32;
        const float path3=std::hypot(xy,dz);
        a.sim3d=path3/s.gameDt;a.wall3d=float(path3/dt);
        a.yawRate=wrap(s.yaw-old.yaw)*180/(pi*s.gameDt);
        const auto f=axis(old.yaw);
        a.longitudinal=(dx*f.x+dy*f.y)/s.gameDt;
        a.lateral=(dx*f.y-dy*f.x)/s.gameDt;
        if(old.speed.permitted&&old.speed.target>0){
            a.ratio=a.sim/old.speed.target;a.error=a.sim-old.speed.target;
        }
    }

    static const char* classify(Snapshot& s,const Snapshot& old,const Settings& cfg,DirectionalPace& gait){
        auto& a=s.speed;
        if(!s.player||!s.cell||s.camera!=8||s.ground!=1)return "playerOrGround";
        if(s.move.dir==None||!(s.move.magnitude>0)){
            a.state=Pace::Idle;a.target=a.configured=0;return "idle";
        }
        if(unsigned(s.move.dir)>=8||!(s.move.magnitude<=1)||!std::isfinite(s.move.angle)||
           !std::isfinite(s.actor)||!std::isfinite(s.yaw))return "invalidInput";
        if(!a.ready||!paceActor(s.flags,s.actions))return "restrictedActor";
        if(!std::isfinite(s.ap)||s.ap<0)return "invalidAP";
        if(externalAnimation(s)||s.e4.driven!=0||s.e4.primary||s.otherCombatHeld||
           s.jumpEdge||s.sneakEdge||(s.buttons&(64u|128u)))return "externalOrAction";
        if(s.e4.sync<0||s.e4.sprinting<0)return "unknownGraph";
        if(s.e4.camera>0)return "camera";
        a.crouch=(s.actions&0x3800u)==0x800u;
        a.ads=s.gun==6&&s.weapon==3;
        if(!a.ads&&(s.secondaryHeld||(s.buttons&256u)))return "combatInput";
        if((s.buttons&15u)&&mappedDirection(s.buttons)!=s.move.dir)return "axisTransition";
        if(!(s.buttons&15u)&&(old.buttons&15u))return "mappedRelease";
        const bool zoom=a.ads&&s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS");
        if(s.stop!=Stop::ok&&s.stop!=Stop::exhausted&&!(a.crouch&&s.stop==Stop::stance)&&
           !(a.ads&&s.stop==Stop::combat)&&!zoom)return "protectedState";
        const auto& opt=cfg.speed;
        if(a.crouch||a.ads){
            if(s.vanilla||s.e4.sprinting||s.e4.sync)return "nativeExit";
            bool crouchWins=a.crouch&&(!a.ads||opt.combined==SpeedOptions::Combined::Crouch||
                (opt.combined==SpeedOptions::Combined::Lower&&opt.target[2]<=opt.target[3]));
            a.state=crouchWins?Pace::Crouch:Pace::ADS;
        }else if(s.vanilla){
            // An active engine sprint can only be rescaled for an observed
            // forward grant. Do not take ownership of vanilla/external starts.
            const auto& token=s.e4.token;
            if(!s.sprint||s.stop!=Stop::ok||s.move.dir!=F||!s.run||!s.canSprintAP(s.debit)||
               !token.id||!token.proof||token.pending||std::strcmp(token.owner,"WOF")||
               s.e4.sprinting!=1||s.pose.graph==48)return "nativeOwner";
            a.native=true;a.state=Pace::Sprint;
        }else{
            if(s.e4.sprinting||s.e4.sync||s.toggled||s.requested||s.resumeAttempt)return "pendingNative";
            const bool authorized=s.sprint&&s.intent()&&s.canSprintAP(s.debit)&&
                s.managedRun()&&e2Direction(s,cfg);
            a.virtualRun=authorized;
            a.tail=!s.sprint&&s.motion.tail()&&s.stop==Stop::ok&&s.canSprintAP();
            a.state=authorized?Pace::Sprint:s.run?Pace::Run:Pace::Walk;
            if(!authorized&&!s.sprintInhibited&&(cfg.omnidirectional||s.move.dir==F)&&s.sprint&&s.run&&s.stop==Stop::ok&&s.canSprintAP()&&
               s.move.magnitude>=.95f)return "sprintGuard";
        }
        // No gameplay AV is modified. Native Vanilla sets its own pace.
        const bool vanilla=opt.preset==0;
        const bool sprinting=a.state==Pace::Sprint;
        a.ordinarySprint=opt.target[5];
        if(vanilla){
            if(!sprinting||(!s.tactical.active&&!s.tactical.blend&&a.native)){
                s.vanillaReference="engine";
                return "vanillaEngine";
            }
            // referenceCap is raw, pre-filter, and already includes gameplay effects.
            // Never feed an adjusted output back into the baseline.
            if(s.referenceCap>0&&std::isfinite(s.referenceCap)&&a.modifier>0){
                a.ordinarySprint=s.referenceCap/a.modifier;
                s.vanillaReference="forwardReceipt";
            }else if(s.clock.damperReference>0&&s.clock.damperReference<=750){
                a.ordinarySprint=s.clock.damperReference*1.10f;
                s.vanillaReference="movementRunFallback";
            }else{
                a.ordinarySprint=opt.target[4]*1.10f;
                s.vanillaReference="conservativeFallback";
            }
        }
        if(sprinting&&s.tactical.active&&opt.target[6]<=a.ordinarySprint){
            s.tactical.active=false;s.tactical.blend=0;s.tactical.reason="goalBelowReference";
            s.tactical.multiplier=1;s.tactical.remaining=0;
        }
        a.configured=sprinting?(s.tactical.active?opt.target[6]:a.ordinarySprint):opt.target[int(a.state)];
        gait=DirectionalPace::read(opt,s);
        a.dir=sprinting?(s.tactical.active?gait.tactical:gait.sprint):gait.run;
        if(a.encumbered!=0||a.injured!=0||std::strcmp(a.gameplay,"ok")||
           !(a.modifier>=.50f&&a.modifier<=1.5f))return "gameplayRestriction";
        const float scale=a.modifier*a.dir*s.move.magnitude;
        a.target=a.configured*scale;
        const float run=vanilla?std::min(a.ordinarySprint*.9f,opt.target[4]):opt.target[int(Pace::Run)];
        a.base=run*(a.modifier*gait.run*s.move.magnitude);
        // An explicit low custom target may reduce normal motion, but never
        // lift a protected input. Do not bypass the external-speed check.
        const bool wide=opt.wideDirections||(opt.rearMode==1&&(sprinting||a.state==Pace::Run));
        const bool ordinaryContributes=(sprinting||a.tail)&&s.tactical.blend<1.f;
        a.requestedReduction=wide&&
            (a.dir<1.f||gait.run<1.f||a.configured<400.f||s.tactical.blend>0||
             (ordinaryContributes&&gait.sprint<1.f));
        const float floor=wide?.5f:.85f,ceiling=wide?1.2f:1.15f;
        auto valid=[&](float x){return x>=floor&&x<=ceiling;};
        if(!(a.target>0&&a.target<=850&&a.base>0&&a.base<=850&&valid(gait.run)&&
            valid(gait.sprint)&&valid(gait.tactical)))
            return "invalidTarget";
        return "none";
    }

    // Fit one absolute response from four independent uncorrected windows.
    // No recursive ratio feedback. Reset on any lost sample or obstruction.
    void calibration(Snapshot& s,const Snapshot& old,const Result& last,const SpeedOptions& opt){
        auto& a=s.speed;
        auto deny=[&](const char* reason){a.calReject=reason;resetGain();};
        if(!opt.calibration)return deny("disabled");
        if(elapsed<.5||s.motion.tail()||s.motion.edge||s.motion.phase==Phase::Entry||
           s.motion.phase==Phase::Turn||s.move.magnitude<.999f||std::abs(a.modifier-1)>.001f)
            return deny("settling");
        if(!std::isfinite(a.sim)||!(a.interval>0&&a.interval<=.05f&&s.dt>0&&s.dt<=.05f)||
           !(s.gameDt/s.dt>.70f&&s.gameDt/s.dt<1.30f))return deny("clock");
        if(!last.seen||std::strcmp(last.speedSkip,"none")||!old.speed.permitted||
           !(last.after>0&&last.controllerSpeed>0)||
           std::abs(last.after-old.speed.command)>.02f*old.speed.command||
           std::abs(last.before/last.controllerSpeed-1)>.04f)return deny("engineDamping");
        if(a.sim<.75f*a.target||a.sim>1.25f*a.target){
            a.collision=a.sim<.75f*a.target?1:-1;return deny("displacement");
        }
        const auto xyAngle=std::atan2(a.lateral,a.longitudinal);
        if(!std::isfinite(xyAngle)||std::abs(wrap(xyAngle-(old.move.angle-old.yaw)))>pi/36){
            a.collision=1;return deny("direction");
        }
        if(!(std::abs(a.slope)<.04f&&std::abs(a.yawRate)<10))return deny("terrainOrTurn");
        a.collision=0;
        a.eligible=true;a.calReject="none";
        if(calibrated)return;
        ++count;
        distance+=a.sim*a.interval;window+=a.interval;
        rise+=std::abs(a.slope)*a.sim*a.interval;turn+=std::abs(a.yawRate)*a.interval;
        if(window<.25)return;
        if(count<6||rise>.02*distance||turn>5*window)return deny("unstableWindow");
        const float estimate=float(window*last.after/distance);
        if(!(estimate>=.83f&&estimate<=1.20f))return deny("outsideModel");
        estimates[blocks++]=estimate;clearWindow();
        if(blocks<4)return;
        std::sort(estimates,estimates+4);
        if(estimates[3]-estimates[0]>.05f)return deny("outlier");
        proposal=std::clamp(.5f*(estimates[1]+estimates[2]),.90f,1.12f);
        calibrated=true;
        if(opt.adaptive)desired=proposal;
    }

    void update(Snapshot& s,const Snapshot& old,const Result& last,bool same,const Settings& cfg){
        auto& a=s.speed;
        if(!unifiedSpeed(cfg)){*this={};return;}
        a.active=true;a.trace=cfg.speed.diagnostics;
        sample(s,old,same);
        DirectionalPace gait;
        a.reject=classify(s,old,cfg,gait);
        if(!same||s.time<=old.time||s.time-old.time>=.12||!(s.gameDt>0&&s.gameDt<.12f)||
           s.frame!=old.frame+1||s.player!=old.player||s.cell!=old.cell||s.form!=old.form){
            a.reject="context";*this={};return;
        }
        if(std::strcmp(a.reject,"none")){*this={};return;}
        a.permitted=true;
        const bool newSpan=frame+1!=s.frame||direction!=s.move.dir||pace!=a.state||
            old.speed.native!=a.native||s.form!=old.form||s.weapon!=old.weapon||
            s.gun!=old.gun||s.godMode!=old.godMode||old.speed.crouch!=a.crouch||
            old.speed.ads!=a.ads||!std::isfinite(reference)||std::abs(a.target-reference)>.005f*reference;
        if(newSpan){
            *this={};direction=s.move.dir;pace=a.state;reference=a.target;
            from=std::isfinite(a.sim)?a.sim:nanf32;
        }else if(std::isfinite(a.sim)){
            elapsed+=a.interval;
            total+=a.interval;path+=a.interval*a.sim;
            if(total>=.075){
                if(std::isfinite(from)&&std::abs(a.target-from)>.05f*a.target){
                    const float progress=(float(path/total)-from)/(a.target-from);
                    if(progress>=.90f&&!std::isfinite(to90))to90=float(elapsed*1000);
                    if(progress>=.95f&&!std::isfinite(to95))to95=float(elapsed*1000);
                }
                total=path=0;
            }
        }else{elapsed=total=path=0;from=to90=to95=nanf32;}
        frame=s.frame;
        a.t90=to90;a.t95=to95;
        calibration(s,old,last,cfg.speed);
        gain+=std::clamp(desired-gain,-.08f*s.gameDt,.08f*s.gameDt);
        a.blocks=blocks;a.correction=gain;a.estimate=proposal;
        a.command=a.target*gain;
        if(a.tail||a.state==Pace::Sprint){
            const float regular=a.ordinarySprint;
            // Interpolate scaled endpoints so a tactical press/expiry cannot
            // switch the ordinary directional factor in a single tick.
            const float upper=std::max(regular,cfg.speed.target[6]);
            const float requested=std::lerp(regular*gait.sprint,upper*gait.tactical,s.tactical.blend);
            // TacticalSprint drops its blend on Shift release. Continue
            // from the previous authorized envelope, never its raw speed
            // or the separate unblended target displayed in diagnostics.
            const bool releasing=a.tail&&s.motion.priorFull>0;
            const float full=releasing?s.motion.priorFull:requested*a.modifier*s.move.magnitude*gain;
            const float weight=s.motion.enabled?s.motion.amount:1;
            const float retain=s.motion.enabled?s.motion.limit:1;
            // Independent scales may intentionally put sprint below run.
            // A high run factor can invert the envelope even if neither
            // sprint factor is below 100%. The fresh raw speed guards
            // still apply independently at the filter.
            const bool descending=cfg.speed.rearMode==1&&full<=a.base;
            if(!(weight>=0&&weight<=1&&retain>=0&&retain<=1&&full>0&&(full>a.base||descending)&&full<=900)){
                a.permitted=false;a.reject="envelope";return;
            }
            a.envelopeFull=full;
            if(descending&&releasing)a.requestedReduction=true;
            a.command=std::min(std::lerp(a.base,full,weight),std::max(a.base,full*retain));
        }
    }
};

// One post-damper scalar assignment. Keep the E2 virtual receipt separate
// from ordinary locomotion and engine-owned sprint AP/animation.
inline void applyUnified(const Snapshot& s,Result& r,float& speed,float local){
    if(r.seen)return;
    const auto& a=s.speed;
    r.before=r.after=r.filterSpeed=speed;r.local=local;r.seen=true;r.speedSkip=a.reject;
    if(!a.permitted||!a.active)return;
    const float raw=r.controllerSpeed;
    auto reject=[&](const char* why){r.speedSkip=why;};
    // An already aligned motion has reversed under an owned upper pose.
    // Do not amplify it while that graph is retiring. Once off, allow the
    // normal directional locomotion to establish fresh XY evidence.
    if(s.pose.graph==48&&s.pose.pending&&!std::strcmp(s.pose.cause,"reverseHeading"))
        return reject("reverseHeading");
    if(!(std::isfinite(raw)&&raw>0&&std::isfinite(speed)&&speed>0&&
         std::isfinite(local)&&std::isfinite(a.command)&&a.command>0))return reject("noMotion");
    const auto tolerance=(frontDiagonal(s.move.dir)||rearDiagonal(s.move.dir))?pi/8:pi/4;
    if(!(std::abs(wrap(s.actor+local-s.move.angle))<=tolerance))return reject("directionPending");
    if(speed<.2f*raw){
        if(a.virtualRun||a.tail)r.failure="lowFilterOutput";
        return reject("lowFilterOutput");
    }
    if(speed>1.05f*raw){
        if(!SpeedOwnership::confirm(s,r,speed,local))return reject("externalSpeed");
    }else r.evidence.kind="OriginalEngineMovement";
    // Preserve the original damper, no upward amplification of tiny commands.
    // The cap is relative to this frame's *fresh* raw request, never our output.
    const float ceiling=(a.state==Pace::Sprint||a.tail)?3.6f:2.6f;
    if(raw*ceiling<a.command||a.command<raw*.40f)return reject("restrictedRequest");
    const float next=a.command*std::min(1.f,speed/raw);
    if(!(next>0&&next<=900&&std::isfinite(next)))return reject("range");
    if(a.virtualRun||a.tail||a.native){
        if(!a.native&&next<=speed&&!a.requestedReduction)return reject("engineAhead");
        r.source="unifiedXY";r.planned=next;
        r.fullTarget=std::isfinite(a.envelopeFull)?a.envelopeFull:a.target*a.correction;
        const float span=r.fullTarget-a.base;
        r.fraction=std::abs(span)>.0001f?std::clamp((a.command-a.base)/span,0.f,1.f):0;
        r.speedMultiplier=a.dir;r.applied=!a.native;
    }
    r.speedSkip="none";
    if(std::abs(next-speed)<.0001f&&!r.applied)return;
    speed=r.after=next;r.unifiedWrite=true;
    r.evidence.write=r.evidence.index;
    r.evidence.bypassed=r.evidence.valid;
}
}
