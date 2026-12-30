#pragma once
#include "Core.h"

namespace wof {
// A policy selection is not a grant. Dynamic eligibility, writes, AP and pose
// receipts are still checked separately. Never use a failed read as a reason
// to start a second (native) animation in the middle of a private hold.
struct UnifiedSprintRoute {
    U generation=0;
    const char* fault=nullptr;
    bool fallback=false;
    // A discrepant XY sample revokes the boost, not the right to monitor
    // the same private animation's exit. Only repeated failures can change
    // the dispatcher, and only across a clean, released pair.
    bool blockBoost=false,tracking=false,quarantined=false;
    double aligned=0,lastFault=-1;
    unsigned retries=0,samples=0;
    float error=nanf32;
    const char* state="normal";
    static bool headingFault(const Snapshot& v){
        return v.unifiedGraph&&v.move.dir==F&&(!std::strcmp(v.pose.cause,"reverseHeading")||
                                               !std::strcmp(v.pose.cause,"directionMismatch"));
    }
    static bool settled(const Snapshot& v){
        return !v.vanilla&&!nativeGraph(v)&&!nativeTakeover(v)&&
            !externalAnimation(v)&&v.stop==Stop::ok&&v.camera==8&&v.ground==1&&
            v.pose.names&&v.pose.graph==0&&!v.pose.held&&!v.pose.pending&&
            v.e4.sprinting==0&&v.e4.sync==0&&v.e4.driven==0&&
            !v.e4.token.id&&!v.e4.queued&&!v.slide.reserve&&v.slide.mask==0;
    }
    static bool clear(const Snapshot& v){return !v.sprint&&settled(v);}
    static bool sameRig(const Snapshot& s,const Snapshot& old){
        return s.player&&s.player==old.player&&s.cell&&s.cell==old.cell&&s.form&&s.form==old.form&&
            s.pose.graphKey&&s.pose.graphKey==old.pose.graphKey&&old.frame+1==s.frame&&
            s.e4.token.generation==old.e4.token.generation&&s.revision==old.revision&&
            s.clock.manager==old.clock.manager&&s.clock.root==old.clock.root&&
            s.clock.loaded==old.clock.loaded&&s.time>old.time&&s.time-old.time<.12;
    }
    static bool reading(const Snapshot& v){
        return v.camera==8&&v.ground==1&&v.stop==Stop::ok&&v.run&&v.move.dir==F&&
            mappedDirection(v.buttons)==F&&v.pose.names&&(v.pose.graph==0||v.pose.graph==48)&&
            v.e4.graphAvailable==1&&
            v.e4.sprinting==0&&v.e4.sync==0&&v.e4.driven==0&&v.e4.camera==0&&
            !v.vanilla&&!nativeTakeover(v)&&!externalAnimation(v)&&!v.e4.token.id&&
            !v.e4.queued&&!v.e4.primary&&!v.secondaryHeld&&!v.otherCombatHeld&&
            !v.slide.reserve&&v.slide.mask==0&&v.clock.manager&&v.clock.root&&v.clock.loaded;
    }
    void observe(const Snapshot& s,const Snapshot& old,bool same){
        error=nanf32;
        const double dt=s.time-old.time;
        if(same&&reading(s)&&reading(old)&&dt<=.05&&old.gameDt>=.001f&&old.gameDt<=.08f&&
           std::abs(wrap(s.yaw-old.yaw))<=pi/90){
            const float x=s.pos.x-old.pos.x,y=s.pos.y-old.pos.y,d=std::hypot(x,y);
            // Compare displacement with the ray at the START of the
            // physics interval. An input reversal is not a graph fault.
            if(d>.2f&&d>=40*old.gameDt&&d<=1200*old.gameDt&&
               std::abs(s.pos.z-old.pos.z)<.35f*d)
                error=std::abs(wrap(std::atan2(x,y)-old.move.angle))*180/pi;
            if(error<=10.f&&d>=80*old.gameDt&&std::abs(s.pos.z-old.pos.z)<.15f*d){
                tracking=true;
                if(!s.pose.pending&&!old.pose.pending&&!headingFault(old)){
                    ++samples;aligned=std::min(.5,aligned+dt);
                }else{samples=0;aligned=0;}
            }else{samples=0;aligned=0;}
        }else{tracking=false;aligned=0;samples=0;}
        const bool reverse=tracking&&error>=150&&s.sprint&&old.sprint&&
            old.unifiedGraph&&old.pose.graph==48&&old.pose.held;
        if(!quarantined&&(reverse||headingFault(old))){
            if(lastFault<0||s.time-lastFault>2.)retries=0;
            ++retries;lastFault=s.time;quarantined=true;aligned=0;samples=0;
            if(retries>=3&&!fault)fault="repeatedHeading";
        }
    }
    void guardSpeed(Snapshot& s)const{
        if((blockBoost||headingFault(s))&&s.speed.active&&
           (s.speed.virtualRun||s.speed.tail||s.speed.native)&&!s.slide.reserve){
            s.speed.permitted=false;s.speed.reject="headingGuard";
        }
    }

    const char* select(Snapshot& s,const Snapshot& old,const Settings& cfg,bool pump,bool recognized){
        const auto epoch=s.e4.token.generation;
        if(generation!=epoch||!cfg.unifiedGraph){
            *this={};generation=epoch;
        }
        s.unifiedGraph=false;blockBoost=false;state="legacy";error=nanf32;
        if(!cfg.unifiedGraph)return "configuredLegacy";
        if(!cfg.enabled||cfg.mode!=Backend::E2||cfg.backOnly||
           cfg.forwardMode!=ForwardMode::FullWOFForward||!cfg.speed.enabled||
           !cfg.apEnabled||!cfg.omnidirectional)return "requiresFullE2";
        if(!cfg.poseMaster||!cfg.omni.enabled||!cfg.omni.direction[F]||
           !cfg.diagonalPose||cfg.nativeDiagonalProbe||
           cfg.animation!=AnimationMode::OwnedSprintDirectional)return "posePolicy";
        if(!pump||!recognized||!epoch)return "overlayUnavailable";
        if(!fault&&old.unifiedGraph&&old.e4.token.generation==epoch&&old.move.dir==F){
            if(!std::strcmp(old.pose.reason,"attemptLimit"))fault="entryLimit";
            else if(!std::strcmp(old.pose.reason,"exitLimit"))fault="exitLimit";
        }
        const bool same=sameRig(s,old),released=same&&clear(s)&&clear(old);
        observe(s,old,same);
        const bool hard=fault&&std::strcmp(fault,"repeatedHeading");
        if(fault&&!fallback){
            fallback=released;
        }
        // After a clean release the next W+Shift edge can arrive before a
        // walk-up. Only switch back while still UNOWNED. Neither a native
        // grant nor a queued stop may be replaced by a fresh private pose.
        const bool unownedRestart=fallback&&same&&settled(old)&&settled(s);
        const bool restored=!hard&&quarantined&&samples>=4&&aligned>=.12-1.e-8&&
            s.time-lastFault>=(fault?.30:.12)-1.e-8&&(!fault||released||unownedRestart);
        if(restored){quarantined=false;fault=nullptr;fallback=false;}
        blockBoost=quarantined&&s.move.dir==F;
        s.unifiedGraph=!fallback;
        state=hard?"hardFault":fallback?"headingFallback":restored?"headingRecovered":
            quarantined?(samples?"headingRecovery":"headingBlocked"):"normal";
        return fault?fault:quarantined?"headingGuard":"none";
    }
};

// Compute policy before checking transient reads, without making an
// input eligible for movement. Native diagonal probing stays opt-in.
inline void selectPosePolicy(Snapshot& s,const Snapshot& old,const Settings& cfg){
    const auto d=mappedDirection(s.buttons);
    const auto& opt=cfg.omni;
    const bool rollover=s.stop==Stop::opposed&&s.sprint&&(s.buttons&15u)&&
        old.sprint&&old.sector.poseAllowed&&old.pose.held;
    s.sector.poseAllowed=!s.sprintInhibited&&cfg.enabled&&cfg.poseMaster&&opt.enabled&&
        (cfg.omnidirectional||d==F)&&
        (d==None?rollover:(opt.direction[int(d)]&&(!frontDiagonal(d)||cfg.forwardDiagonals)));
    s.sector.virtualPose=s.sector.poseAllowed&&s.sprint&&(s.unifiedGraph||d!=F)&&d!=None&&
        cfg.diagonalPose&&!cfg.nativeDiagonalProbe&&cfg.mode==Backend::E2&&!cfg.backOnly&&
        s.forwardMode==ForwardMode::FullWOFForward&&s.e4.mode==AnimationMode::OwnedSprintDirectional;
}

// A feed-forward measurement upstream of the affected chain. No
// feedback from head/weapon yaw, no integration, no actor or camera turn.
// Positive XY yaw points right. Positive MODEL +Z twist turns left.
inline float parentHeading(const Snapshot& s,const Snapshot::PostureSample& v){
    if(!s.sector.poseAllowed||!s.sector.virtualPose||!s.pose.request||!s.pose.held||
       s.pose.graph!=48||s.pose.pending||s.pose.leaving||!virtualPoseAxes(s)||
       inFrontSector(s.move.dir)||!s.intent()||!s.canSprintAP(s.debit)||
       nativeTakeover(s)||s.vanilla||nativeGraph(s)||externalAnimation(s)||
       s.e4.primary||s.secondaryHeld||s.otherCombatHeld||s.e4.camera!=0||
       s.e4.sprinting!=0||s.e4.driven!=0||s.e4.sync!=0||s.e4.weaponType!=9||
       !std::isfinite(v.direction)||!std::isfinite(v.com)||!std::isfinite(s.actor)||
       !std::isfinite(v.pelvis)||!std::isfinite(v.root)||!std::isfinite(v.turnGoal)||
       !std::isfinite(v.leftTurn)||!std::isfinite(v.parentRead))return nanf32;
    // Never select a sign from the key. In particular, BR is allowed to
    // have opposite signs in different authored locomotion trees.
    if(std::abs(wrap(v.direction*2*pi-int(s.move.dir)*pi/4))>pi/16||
       std::abs(wrap(v.root-s.actor))>pi/6)return nanf32;
    const float yaw=wrap(v.com-s.actor)*180.f/pi;
    // Reject implausible turns rather than wrapping the chest through 180.
    if(std::abs(yaw)>105.f)return nanf32;
    const float delta=std::max(std::abs(yaw)-6.f,0.f)*.8f;
    return std::copysign(std::min(25.f,delta),yaw);
}

// A continuous mapped sprint and an individual animation request have different
// lifetimes. Only input can create an intent. This observer never writes velocity.
struct ForwardSector {
    uint64_t session=0;
    Dir previous=None,blocked=None;
    // A diagnostic umbrella over a short opposed-key overlap. Never used
    // as an admission ticket or as proof of a confirmed speed write.
    double opposedSince=-1;
    uint64_t omniId=0;
    double stable=0,window=-1;
    float heading=0;
    Position from{};
    unsigned forwardWindows=0;

    void clearWindow(){stable=0;window=-1;forwardWindows=0;}
    void update(Snapshot& s,const Snapshot& old,bool same,bool probeNative){
        const Dir key=mappedDirection(s.buttons);
        auto& x=s.sector;
        const bool held=s.sprint&&!s.sprintInhibited&&key!=None&&s.camera==8&&s.player&&s.form&&s.cell&&
            s.stop!=Stop::loading&&s.stop!=Stop::controls&&s.stop!=Stop::menu&&
            s.stop!=Stop::otherCamera&&s.stop!=Stop::actor&&s.stop!=Stop::invalid;
        if(!held){
            if(session)x.edge=!s.sprint?"release":key==None?"noMovement":"suspended";
            if(key==None&&s.sector.poseAllowed&&s.stop==Stop::opposed&&s.sprint&&
               ((s.buttons&15u)==3u||(s.buttons&15u)==12u)&&s.camera==8&&same&&
               s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.12&&omniId){
                if(opposedSince<0)opposedSince=s.time;
                if(s.time-opposedSince<.06){
                    session=0;previous=blocked=None;clearWindow();
                    x.omniSession=omniId;x.edge="keyRollover";return;
                }
            }
            *this={};return;
        }
        const bool changed=s.player!=old.player||s.form!=old.form||s.weapon!=old.weapon||
            old.frame+1!=s.frame||!(s.time>old.time&&s.time-old.time<.12);
        const bool carryId=!changed&&same&&omniId&&opposedSince>=0&&s.time-opposedSince<.06&&
            old.stop==Stop::opposed&&old.sector.poseAllowed&&s.sector.poseAllowed&&old.pose.held;
        if(!session||changed){*this={};session=s.frame;x.edge="newIntent";omniId=carryId?old.sector.omniSession:session;}
        x.session=session;
        x.omniSession=omniId;
        opposedSince=-1;
        if(key!=previous){
            if(previous!=None)x.edge=inFrontSector(previous)&&inFrontSector(key)?"withinFront":
                inFrontSector(previous)?"leaveFront":inFrontSector(key)?"returnFront":"changeDirection";
            previous=key;blocked=None;clearWindow();
        }
        if(s.e4.mode!=AnimationMode::OwnedSprintDirectional||!frontDiagonal(key))return;
        // Session 090913, frames 1587-1625: the final filter still supplied
        // +45 degrees while actual XY collapsed to zero degrees. The mapped
        // diagonal is valid for the E2 filter, but not for native animation.
        // Do this BEFORE queue admission, including fresh WA/WD from idle.
        if(!probeNative){
            x.virtualDiagonal=x.fallback=true;
            return;
        }
        x.fallback=blocked==key;
        // Never measure a turn, a discontinuous frame, combat, externally driven
        // motion or an unowned sprint as evidence of a forward lock.
        if(x.fallback||!same||!s.intent()||!s.vanilla||s.e4.sprinting!=1||s.e4.sync!=0||
           s.e4.driven!=0||externalAnimation(s)||nativeTakeover(s)||!old.e4.token.id||
           !old.e4.token.proof||old.e4.token.pending||!old.vanilla||old.e4.sprinting!=1||
           old.e4.token.generation!=s.e4.token.generation||old.stop!=Stop::ok||
           !std::isfinite(s.yaw)||!std::isfinite(s.pos.x)||!std::isfinite(s.pos.y)||!std::isfinite(s.pos.z)){
            clearWindow();return;
        }
        if(!stable){stable=s.time;return;}
        // Opt-in compatibility experiment. Native direction collapsed after
        // ~0.2 s; E4.3's 0.9 s gate missed every observed hold in this run.
        if(s.time-stable<.16)return;
        if(window<0){window=s.time;heading=s.yaw;from=s.pos;return;}
        if(std::abs(wrap(s.yaw-heading))>2*pi/180.f){clearWindow();return;}
        if(s.time-window<.08)return;
        const auto dx=s.pos.x-from.x,dy=s.pos.y-from.y;
        const float distance=std::hypot(dx,dy);
        // A stationary wall contact, jump or steep slope cannot trigger the
        // fallback. Never increase speed or require a fixed sprint speed.
        if(!(std::isfinite(distance)&&distance>4.f&&std::abs(s.pos.z-from.z)<=.10f*distance)){
            clearWindow();return;
        }
        x.windowAngle=wrap(std::atan2(dx,dy)-heading)*180/pi;
        const auto lateral=key==FL?-x.windowAngle:x.windowAngle;
        if(lateral<15.f)++forwardWindows;
        else forwardWindows=0;
        window=s.time;heading=s.yaw;from=s.pos;
        if(forwardWindows>=2){
            // Hand back only our animation. Resume the existing E2 scalar
            // filter after both native signals clear. No blind angle writes.
            blocked=key;x.fallback=true;x.edge="diagonalMismatch";
        }
    }
};
}
