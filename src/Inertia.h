#pragma once
#include "DiagonalPose.h"

namespace wof {
// Evaluate curves from elapsed real time. Nothing writes positions, angles,
// input events, AP, or the player's persistent movement state here.
inline float progress(double elapsed,float duration){
    // Millisecond INI values are floats. At exactly 150 ms, comparing a
    // double clock against .15f can otherwise leave a zero-boost Release tick.
    if(duration<=0||elapsed+1.e-7>=duration)return 1.f;
    return float(std::clamp(elapsed/duration,0.,1.));
}
inline float smooth(float x){return x*x*(3-2*x);}
inline float inputAngle(Vec a,Vec b){
    const float length=std::hypot(a.x,a.y)*std::hypot(b.x,b.y);
    if(!(length>.0001f&&std::isfinite(length)))return nanf32;
    return std::acos(std::clamp((a.x*b.x+a.y*b.y)/length,-1.f,1.f))*180/pi;
}
inline float curveAt(const std::array<float,4>& points,float angle,float zero){
    const float index=std::clamp(angle,0.f,180.f)/45;
    const int high=std::min(3,int(index));
    return std::lerp(high?points[high-1]:zero,points[high],index-high);
}

// No official ZK state callback. A sudden AP loss during confirmed, uncharged
// non-forward movement is an early reason to yield, not proof of traversal.
struct TraversalGuard {
    double until=0;
    void update(Snapshot& s,const Snapshot& old,const Result& last,bool same,bool enabled){
        if(!enabled||!same||!s.zk||s.camera!=8||s.weapon!=old.weapon||
           !(s.time>old.time&&s.time-old.time<.12)){
            until=0;return;
        }
        const bool drop=last.applied&&!old.vanilla&&!s.vanilla&&(old.sprint||old.motion.tail())&&
            old.stop==Stop::ok&&old.managedRun()&&s.move.dir==old.move.dir&&
            old.debit>=0&&std::isfinite(old.debit)&&std::isfinite(old.ap)&&std::isfinite(s.ap)&&old.ap-old.debit-s.ap>3;
        const bool low=last.seen&&last.controllerSpeed>0&&old.weapon==3&&
            (old.gun==0||old.time<until)&&last.filterSpeed>=0&&
            last.filterSpeed<.2f*last.controllerSpeed&&old.managedRun()&&(old.sprint||old.motion.tail());
        if(drop||low)until=s.time+.20;
        if(s.time<until&&s.stop==Stop::ok){
            s.stop=Stop::external;s.external=Yield::traversal;
            s.guard=drop?"zkUnchargedAPDrop":low?"zkDamping":"zkYield";
        }
    }
};

struct Inertia {
    Vec input{};
    Dir dir=None;
    double started=0,turnAt=-1,released=-1,emptyAt=-1;
    float startBoost=0,releaseBoost=0,low=1,requested=1,seconds=0,angle=0;
    bool active=false;
    uint64_t gapGrant=0,gapGeneration=0;
    // Carry only the time/fraction of a proven native release. This can
    // never authorize a write during Actor/Graph ownership or create AP.
    uint64_t nativeExit=0;
    float nativeFull=0;
    double gapDeadline=0;
    void update(Snapshot& s,const Snapshot& old,const Result& last,bool same,const Settings& cfg){
        auto& m=s.motion;
        m={};
        const auto& options=cfg.dynamics;
        const auto& c=options.curve;
        s.forwardMode=cfg.forwardMode;
        m.enabled=options.active()&&cfg.mode==Backend::E2&&cfg.forwardMode!=ForwardMode::Observation;
        auto cancel=[&](const char* why){
            m.phase=m.enabled?Phase::Cancelled:Phase::Legacy;
            s.alignment.reset=why;m.cancel=why;m.amount=0;
            *this={};
        };
        if(!m.enabled){*this={};return;}
        // E4.3g #5948 -> #5949: the 142 ms clock break invalidated every
        // command, although the same 48 was still sampled. Retain only the
        // Cruise clock and a receipt for one recheck, never cost or speed.
        const double dt=s.time-old.time,grace=cfg.poseOptions.grace();
        if(gapGrant){
            const bool fresh=same&&dt>0&&s.time<gapDeadline&&old.alignment.carried&&
                old.pose.transient&&old.pose.request==gapGrant&&old.pose.generation==gapGeneration&&
                s.sector.session==old.sector.session&&s.stop==Stop::ok&&
                !std::strcmp(s.pose.boundary,"none")&&poseClockPair(s,old)&&wantArms(s);
            gapGrant=gapGeneration=0;
            if(!fresh){cancel("clockInvalid");return;}
            s.pose.gap="clockRechecked";
        }else if(!same&&active&&released<0&&dir==s.move.dir&&cfg.diagonalPose&&!cfg.nativeDiagonalProbe&&
           (!frontDiagonal(dir)||cfg.forwardDiagonals)&&dt>=.12&&dt<.12+grace&&s.stop==Stop::cell&&
           !std::strcmp(s.pose.boundary,"clockGap")&&old.motion.phase==Phase::Cruise&&
           !old.pose.transient&&last.applied&&wantArms(old)&&poseClockPair(s,old)){
            gapGrant=old.pose.request;gapGeneration=old.pose.generation;
            gapDeadline=old.time+.12+grace;
            s.pose.heldMs=float((dt-.12)*1000);
            s.alignment.carried=true;
            m.phase=Phase::Cancelled;m.cancel="clockGap";m.amount=0;return;
        }
        // Preserve the elapsed Arcade clock, never the previous command or
        // AP debit, across one verified streamed-cell sample (E4.3c #346).
        // The current sample stays cancelled. A new intent cannot inherit it.
        if(!same&&active&&released<0&&s.stop==Stop::cell&&old.stop==Stop::ok&&
           cfg.diagonalPose&&cfg.poseOptions.continuity&&cfg.poseOptions.grace()>0&&
           s.time>old.time&&s.time-old.time<=cfg.poseOptions.grace()&&
           s.player&&s.player==old.player&&s.form&&s.form==old.form&&s.weapon==old.weapon&&
           s.gun==old.gun&&s.cell&&old.cell&&s.cell!=old.cell&&s.camera==8&&old.camera==8&&
           s.frame==old.frame+1&&s.sprint&&old.sprint&&dir==s.move.dir&&s.sector.poseAllowed&&virtualPoseAxes(s)&&
           s.sector.session&&s.sector.session==old.sector.session&&old.pose.held&&!old.pose.pending&&
           s.pose.graphKey&&s.pose.graphKey==old.pose.graphKey&&s.pose.names&&
           old.pose.graph==48&&s.pose.graph==48&&s.run&&s.ground==1&&s.canSprintAP(s.debit)&&
           !s.vanilla&&!nativeTakeover(s)&&!nativeGraph(s)&&!externalAnimation(s)&&
           !s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&!(s.buttons&256)&&
           s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&s.e4.camera==0&&
           old.motion.phase==Phase::Cruise&&last.applied){
            s.alignment.carried=true;
            m.phase=Phase::Cancelled;m.cancel="streamedCell";m.amount=0;
            m.entry=old.motion.entry;return;
        }
        if(old.alignment.carried&&(!same||s.sector.session!=old.sector.session||
           s.pose.graphKey!=old.pose.graphKey||s.pose.graph!=48||!s.sprint||
           s.time-old.time>cfg.poseOptions.grace()||s.stop!=Stop::ok)){
            cancel("handoffInvalid");return;
        }
        if(!same||s.weapon!=old.weapon||s.cell!=old.cell||s.form!=old.form||
           s.player!=old.player||!s.player||!s.cell){
            cancel("context");return;
        }
        if(!(s.time>old.time&&s.time-old.time<.12&&std::isfinite(s.time))){
            cancel("clock");return;
        }
        if(s.sprintInhibited||s.camera!=8||s.external!=Yield::none||s.sneakEdge||s.jumpEdge||s.graphDriven==1||
           s.ground!=1||(s.stop!=Stop::ok&&s.stop!=Stop::opposed)||(s.buttons&256)||
           !(s.canSprintAP())){
            cancel(std::strcmp(s.guard,"none")?s.guard:s.stop==Stop::ok?"unsafeState":stops[int(s.stop)]);
            return;
        }
        if(!std::strcmp(last.failure,"lowFilterOutput")||
           (std::strcmp(last.cancel,"none")&&std::strcmp(last.cancel,"engineAhead"))||
           (std::strcmp(last.failure,"none")&&std::strcmp(last.failure,"directionPending")&&
            !(s.unified()&&!std::strcmp(last.failure,"sprintChanged")))){
            s.alignment.reset=std::strcmp(last.cancel,"none")?last.cancel:last.failure;
            *this={};
        }
        const auto now=s.time;
        const bool neutral=s.move.dir==None||s.stop==Stop::opposed;
        if(!std::isfinite(s.right)||!std::isfinite(s.forward)||!std::isfinite(s.yaw)||
           std::abs(s.right)>1.01f||std::abs(s.forward)>1.01f){cancel("invalidInput");return;}
        if(neutral){
            if(emptyAt<0)emptyAt=now;
            if(!s.sprint||released>=0||now-emptyAt>c.memory)*this={};
            // Direction memory never produces a request in neutral.
            m.phase=Phase::Idle;m.amount=0;m.cancel="noInput";return;
        }
        if(!s.run||s.move.magnitude<.95f||!(std::hypot(s.right,s.forward)>=.95f)){
            cancel("notRunning");return;
        }
        if(emptyAt>=0){
            if(now-emptyAt>c.memory||s.move.dir==dir)*this={};
            emptyAt=-1;
        }
        m.phase=Phase::Idle;
        if(!s.sprint){
            // If a digital move was held, do not taper on a stale controller axis
            // after its mapped action was released. Pure stick input has no bits.
            const bool lostDigital=(old.buttons&15)&&((old.buttons^s.buttons)&15);
            const bool nativeReceipt=last.unifiedWrite&&old.speed.native&&old.sprint&&
                old.e4.token.proof&&old.e4.token.id&&last.fraction>0;
            const bool nativeTrail=(nativeReceipt||nativeExit)&&s.move.dir==F&&s.speed.ready&&
                s.e4.sprinting>=0&&s.e4.sync==0&&!s.toggled&&!s.requested&&
                !externalAnimation(s)&&!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld&&
                (s.buttons&15u)==1u&&s.speed.injured==0&&s.speed.encumbered==0&&
                (!s.e4.token.id||s.e4.token.id==(nativeReceipt?old.e4.token.id:nativeExit));
            if(lostDigital||!active||!options.deceleration||c.release<=0||s.move.dir!=dir||
               (!nativeTrail&&(s.vanilla||!last.applied||!old.managedRun()||!(last.fraction>0)))||
               last.virt||old.gun!=s.gun||s.inCombat!=old.inCombat){
                if(active)cancel("releaseInterrupted");
                else *this={};
                return;
            }
            if(released<0){
                released=now;releaseBoost=last.fraction;
                turnAt=-1;seconds=0;requested=low=1;
            }
            m.release=progress(now-released,c.release);m.released=released;
            if(m.release>=1){*this={};m.amount=0;m.cancel="releaseComplete";return;}
            if(nativeReceipt){
                nativeExit=old.e4.token.id;nativeFull=last.fullTarget;
            }
            if(nativeTrail&&(s.vanilla||nativeGraph(s))){
                m.phase=Phase::Vanilla;m.amount=0;return;
            }
            m.phase=Phase::Release;
            m.priorBase=last.controllerSpeed;m.priorFull=nativeTrail?nativeFull:last.fullTarget;
            nativeExit=0;
            m.priorOutput=last.after;
            m.amount=releaseBoost*(1-smooth(m.release));
            return;
        }
        nativeExit=0;
        const Vec next{s.right,s.forward};
        if(!active||released>=0){
            startBoost=(active&&released>=0&&last.applied&&dir==s.move.dir)?
                releaseBoost*(1-smooth(progress(now-released,c.release))):0;
            if(!std::strcmp(s.alignment.reset,"none"))
                s.alignment.reset=released>=0?"repress":"newIntent";
            started=now;released=-1;active=true;turnAt=-1;
            low=requested=1;seconds=angle=0;dir=None;
        }
        if(dir!=None&&s.move.dir!=dir){
            angle=inputAngle(input,next);
            if(!std::isfinite(angle)){cancel("invalidTurn");return;}
            m.edge=true;
            const float previous=std::lerp(low,1.f,smooth(progress(now-turnAt,seconds)));
            turnAt=now;
            requested=options.turns?curveAt(c.retention,angle,1):1;
            seconds=options.turns?curveAt(c.recovery,angle,0):0;
            // A new turn can deepen a dip once, never multiply earlier dips.
            low=std::min(previous,requested);
        }
        dir=s.move.dir;input=next;
        // E3 used to snap the envelope to 100% on a vanilla tick. Unified
        // modes retain one clock, even during an engine-owned interval.
        if(s.vanilla&&!s.unified())startBoost=1;
        m.entry=options.acceleration&&startBoost<1?progress(now-started,c.entry):1;
        m.amount=std::lerp(startBoost,1.f,smooth(m.entry));
        m.recovery=turnAt<0?1:progress(now-turnAt,seconds);
        m.limit=std::lerp(low,1.f,smooth(m.recovery));
        m.angle=angle;m.seconds=seconds;m.retention=requested;
        if(turnAt>=0)m.changed=turnAt;
        m.phase=s.vanilla?Phase::Vanilla:s.move.dir==F&&!s.unified()?Phase::Idle:
            m.recovery<1?Phase::Turn:m.entry<1?Phase::Entry:Phase::Cruise;
    }
};

inline const char* movementOwner(const Snapshot& s,const Result& r){
    if(s.external!=Yield::none||s.graphDriven==1||s.stop==Stop::external||
       !std::strcmp(r.failure,"lowFilterOutput"))return "ExternalMovement";
    if(r.unifiedWrite)return s.speed.native?"NativeSpeedOverride":"WOFMovement";
    if(s.stop!=Stop::ok||s.camera!=8)return "Suspended";
    return r.applied?"WOFMovement":s.vanilla?"VanillaSprint":"Engine";
}
}
