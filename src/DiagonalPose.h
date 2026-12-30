#pragma once
#include "Core.h"

namespace wof {
// A virtual speed write is not permission to run the overlay. The legacy
// virtualDiagonal bit only qualifies the original two front diagonals.
inline bool poseSector(const Snapshot& s){
    return s.sector.poseAllowed&&s.sector.session&&
        (s.sector.virtualPose||(s.sector.virtualDiagonal&&frontDiagonal(mappedDirection(s.buttons))));
}
// A private state INSIDE the weapon graph. No access to the sprint watchdog,
// movement vectors, AP, camera, or inventory. Observe and act on the player only.
inline bool wantArms(const Snapshot& s){
    return poseSector(s) && virtualPoseAxes(s) &&
        s.forwardMode==ForwardMode::FullWOFForward && s.intent() && s.canSprintAP(s.debit) &&
        s.player && s.form && s.cell && s.weapon==3 && s.e4.weaponType==9 &&
        (s.gun==5||s.gun==1||s.gun==3||s.gun==0) && !s.vanilla && !nativeTakeover(s) &&
        !externalAnimation(s) && !s.e4.primary && !s.otherCombatHeld && !s.secondaryHeld &&
        !(s.buttons&256) && s.e4.camera==0 && s.e4.sprinting==0 && s.e4.sync==0 &&
        s.e4.driven==0 && actorGate(s.flags,s.actions).stop==Stop::ok && !s.motion.tail();
}

// A gap invalidates the controller clock and deliberately starts a NEW
// ForwardSector session. Only an already observed, unchanged private pose
// may span that one cancelled tick. Check both fresh snapshots, including
// the first usable input after the gap. Never infer intent from state 48.
inline bool poseClockPair(const Snapshot& s,const Snapshot& old){
    return old.pose.held&&old.pose.request&&old.pose.generation&&!old.pose.pending&&
        old.pose.graph==48&&old.pose.names&&s.pose.graph==48&&s.pose.names&&
        s.pose.actorId&&s.pose.actorId==old.pose.actorId&&s.pose.cellId&&s.pose.cellId==old.pose.cellId&&
        s.pose.graphKey&&s.pose.graphKey==old.pose.graphKey&&s.frame==old.frame+1&&
        s.e4.token.generation&&s.e4.token.generation==old.e4.token.generation&&
        s.player&&s.player==old.player&&s.cell&&s.cell==old.cell&&s.form&&s.form==old.form&&
        s.weapon==3&&s.weapon==old.weapon&&s.gun==old.gun&&s.inCombat==old.inCombat&&
        s.buttons==old.buttons&&(s.buttons&~15u)==16u&&s.move.dir==old.move.dir&&
        s.sprint&&old.sprint&&s.run&&s.camera==8&&s.ground==1&&std::isfinite(s.yaw)&&
        poseSector(s)&&virtualPoseAxes(s)&&
        s.forwardMode==ForwardMode::FullWOFForward&&s.e4.weaponType==9&&
        (s.gun==0||s.gun==1||s.gun==3||s.gun==5)&&s.e4.graphAvailable==1&&
        !s.vanilla&&!nativeTakeover(s)&&!s.e4.token.id&&!s.e4.queued&&
        !externalAnimation(s)&&!s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&
        s.e4.camera==0&&s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&
        actorGate(s.flags,s.actions).stop==Stop::ok&&s.canSprintAP(s.debit)&&
        old.debit>=0&&std::isfinite(old.debit)&&s.ap>=old.ap-old.debit-.0001f&&
        !std::strcmp(old.e4.apBlocked,"none")&&!std::strcmp(old.e4.apFailure,"none")&&
        !std::strcmp(s.guard,"none")&&!std::strcmp(s.e4.apBlocked,"none")&&
        !std::strcmp(s.e4.apFailure,"none");
}

// Opaque session-local counters. These address values are synchronously
// sampled, compared for equality only, never printed or dereferenced here.
struct PoseContext {
    struct Serial {
        P last=0;
        U value=0;
        U sample(P current){
            if(!current)return 0;
            if(last!=current){last=current;++value;}
            return value;
        }
    } actor,cell,graph;
    void sample(Snapshot& s,const Snapshot& old,P id,bool recent){
        auto& x=s.pose;
        x.actorId=actor.sample(s.player);
        x.cellId=cell.sample(s.cell);
        x.graphKey=graph.sample(id);
        x.previousGraph=old.pose.graph;
        x.boundary=!old.frame?"first":!recent?"clockGap":
            old.player!=s.player?"playerChanged":old.camera!=s.camera?"cameraChanged":
            old.form!=s.form?"weaponChanged":old.pose.graphKey&&x.graphKey&&
            old.pose.graphKey!=x.graphKey?"graphChanged":old.cell!=s.cell?"cellChanged":
            old.pose.graphKey&&!id?"managerMissing":"none";
    }
};
// Do not take controller or AP authority from a previous pose. Block an
// uncertain sample before AP settlement and before both movement filters.
inline void checkPoseSample(Snapshot& s,const Snapshot& old){
    const Dir key=mappedDirection(s.buttons);
    if(s.stop!=Stop::ok||!old.pose.held||!s.sprint||!s.sector.poseAllowed||
       key==None||(key==F&&!s.unifiedGraph)||s.vanilla||nativeGraph(s)||
       externalAnimation(s)||s.e4.primary||s.secondaryHeld||s.otherCombatHeld)return;
    if(!s.pose.graphKey||!s.pose.names||s.pose.graph<0||!virtualPoseAxes(s)){
        s.stop=Stop::stale;
        s.guard=!s.pose.graphKey?"managerMissing":(!s.pose.names||s.pose.graph<0)?"poseReadGap":"axisGap";
    }
}
inline const char* poseStartBlock(const Snapshot& s){
    const auto& x=s.pose;
    const auto& t=s.e4.token;
    if(!wantArms(s))return "intentOrAction";
    if(!x.names||x.graph!=0)return "weaponGraph";
    if(s.e4.queued)return "nativeDispatch";
    if(!t.id)return nullptr;
    if(x.handoffAuthorized&&x.retiringId==t.id&&t.proof&&t.pending&&t.watchArmed&&
       t.generation&&t.intentSession&&s.sector.session&&x.graphKey&&
       !t.stopRequest&&!t.recover&&!t.startRequest&&!t.stopped&&
       std::isfinite(t.actorOff)&&std::isfinite(t.graphOff)&&
       x.bothOffSince>=0&&s.time>=x.bothOffSince)return nullptr;
    return "nativeToken";
}
inline bool canStartPose(const Snapshot& s){
    return !poseStartBlock(s);
}
inline bool canDispatchPoseStop(const Snapshot& s){
    // The private exit is scoped to live state 48. Exhaustion forbids
    // *starting* a pose, never the cleanup of a verified grant.
    const bool safe=s.stop==Stop::ok||s.stop==Stop::exhausted||s.stop==Stop::limited||
        s.stop==Stop::opposed;
    return safe&&s.pose.graph==48&&s.pose.names&&s.player&&s.cell&&s.camera==8&&
        s.ground==1&&s.form&&s.weapon==3&&s.e4.weaponType==9&&!s.vanilla&&
        !nativeTakeover(s)&&!nativeGraph(s)&&!externalAnimation(s)&&s.e4.driven==0&&
        s.e4.sprinting==0&&s.e4.sync==0&&!s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&
        actorGate(s.flags,s.actions).stop==Stop::ok;
}
enum class PoseValidity { valid, transient, hardStop };
struct PoseDecision { PoseValidity validity; const char* reason; };
inline PoseDecision poseValidity(const Snapshot& s){
    using enum PoseValidity;
    const auto key=mappedDirection(s.buttons);
    const U keys=s.buttons&15u;
    const bool rollover=(keys==3u||keys==12u)&&s.stop==Stop::opposed&&
        s.move.dir==None&&s.right==0&&s.forward==0&&s.pose.graph==48&&
        s.pose.graphKey&&s.pose.names&&(s.buttons&~15u)==16u;
    if(s.stop==Stop::exhausted)return {hardStop,"exhausted"};
    if(!s.sprint)return {hardStop,"released"};
    if(!keys||(key==None&&!rollover))return {hardStop,"noMovement"};
    if(!s.sector.poseAllowed)return {hardStop,"poseDisabled"};
    if(s.camera!=8||!s.player||!s.cell||!s.form||s.weapon!=3||s.e4.weaponType!=9)
        return {hardStop,"context"};
    if(externalAnimation(s))return {hardStop,"external"};
    if(s.e4.primary||s.otherCombatHeld||s.secondaryHeld||(s.buttons&256))
        return {hardStop,"combat"};
    if(s.vanilla||nativeTakeover(s)||nativeGraph(s))return {hardStop,"native"};
    if(s.stop!=Stop::ok&&s.stop!=Stop::cell&&s.stop!=Stop::stale&&!rollover)
        return {hardStop,stops[int(s.stop)]};
    if(!s.canSprintAP(s.debit)||s.ground!=1||!s.run||s.e4.camera!=0||
       s.e4.driven!=0||s.e4.sprinting!=0||s.e4.sync!=0||s.motion.tail()||
       s.e4.mode!=AnimationMode::OwnedSprintDirectional||s.forwardMode!=ForwardMode::FullWOFForward||
       !(s.gun==5||s.gun==1||s.gun==3||s.gun==0)||
       actorGate(s.flags,s.actions).stop!=Stop::ok)return {hardStop,"action"};
    // Only an existing, observed grant can bridge a genuinely opposed
    // key pair. Stop::opposed remains on the movement and AP branches.
    if(rollover)return {transient,"keyRollover"};
    if(s.stop==Stop::cell){
        // No extension to the filter, AP or animation dispatch deadlines.
        if(!poseSector(s)||!virtualPoseAxes(s))return {hardStop,s.pose.boundary};
        if(s.alignment.carried&&!std::strcmp(s.pose.boundary,"clockGap"))
            return {transient,"clockGap"};
        if(s.pose.graph==48&&
           !std::strcmp(s.pose.boundary,"cellChanged"))return {transient,"streamedCell"};
        return {hardStop,s.pose.boundary};
    }
    if(s.stop==Stop::stale&&poseSector(s)&&
       (!std::strcmp(s.guard,"poseReadGap")||!std::strcmp(s.guard,"axisGap")))
        return {transient,s.guard};
    if(wantArms(s))return {valid,frontDiagonal(key)?"diagonal":"directional"};
    // A valid, fully sampled W between WA and WD can use the existing
    // virtual forward movement briefly while the pose alone bridges.
    if(!s.unifiedGraph&&s.stop==Stop::ok&&key==F&&s.move.dir==F&&s.intent()&&s.pose.graph==48&&
       s.forward>=.95f&&std::abs(s.right)<.05f)return {valid,"forwardBridge"};
    return {hardStop,"direction"};
}

struct PoseBridge {
    static constexpr int graphId=48;
    // A queued grant or exit belongs to one publication. The grant itself
    // intentionally outlives changes of direction. A delayed receipt from
    // an earlier frame must never clear the new publication's busy flag.
    struct Publication {
        uint64_t frame=0,session=0;
        P manager=0,player=0,cell=0;
        U form=0,buttons=0,epoch=0;
        Dir direction=None;
        uint64_t retirement=0;
        bool matches(const Snapshot& s,P id,U liveEpoch)const{
            return frame==s.frame&&session==s.sector.session&&manager==id&&
                player==s.player&&cell==s.cell&&form==s.form&&buttons==s.buttons&&
                epoch==liveEpoch&&direction==s.move.dir&&retirement==s.pose.retiringId;
        }
    } published;
    uint64_t grant=0, queued=0, lastSession=0, serial=0;
    P manager=0,player=0;
    U weapon=0,generation=0;
    bool forwardOnly=false,entered=false,stopping=false,start=false,busy=false,locked=false,clockWait=false;
    unsigned tries=0,exits=0,failures=0;
    double began=0,next=0,gapSince=-1,stopSince=-1,firstTry=-1;
    double nativeOff=-1;
    const char *stopReason="none",*cooldown="none";
    // Quarantine a bad heading only for this actor/weapon/graph/direction.
    // The automatic re-entry budget is per sprint intent. A failed exit
    // remains a separate epoch-wide safety fault, never cleared by motion.
    bool exitFailed=false;
    struct Rejection {
        U form=0,graph=0;
        const char* reason=nullptr;
        P actor=0;
        uint64_t intent=0;
        unsigned retries=0;
    } rejected[8]{};
    const char* rejectedPose(const Snapshot& s)const{
        if(s.move.dir==None||(s.move.dir==F&&!s.unifiedGraph))return nullptr;
        const auto& r=rejected[s.move.dir];
        return r.actor==s.player&&r.form==s.form&&r.graph==s.pose.graphKey?r.reason:nullptr;
    }
    static uint64_t intentId(const Snapshot& s){
        return s.sector.omniSession?s.sector.omniSession:s.sector.session;
    }
    void quarantine(const Snapshot& s,const char* why){
        auto& r=rejected[s.move.dir];
        if(r.actor!=s.player||r.form!=s.form||r.graph!=s.pose.graphKey||r.intent!=intentId(s))
            r={};
        r.actor=s.player;r.form=s.form;r.graph=s.pose.graphKey;
        r.intent=intentId(s);r.reason=why;
    }
    // Only a sequence of actual XY intervals can reopen a blocked direction.
    // One window shared by all directions prevents stitching disjoint holds.
    struct RecoveryWindow {
        Dir dir=None;
        uint64_t frame=0,session=0;
        P cell=0,actor=0,manager=0;
        U form=0;
        Position prev{};
        float yaw=0;
        unsigned samples=0;
        double last=0,span=0;
        bool observe(const Snapshot& s,P id){
            const double dt=s.time-last;
            const float x=s.pos.x-prev.x,y=s.pos.y-prev.y,d=std::hypot(x,y);
            // Compare against the prior command that generated this interval.
            const auto unit=axis(yaw+int(dir)*pi/4);
            const bool ok=dir==s.move.dir&&session==s.sector.session&&frame+1==s.frame&&
                cell==s.cell&&actor==s.player&&form==s.form&&manager==id&&dt>0&&dt<=.05&&
                std::abs(wrap(s.yaw-yaw))<=pi/90&&d>=80.*dt&&d<=1200.*dt&&
                std::abs(s.pos.z-prev.z)<.15f*d&&x*unit.x+y*unit.y>=d*std::cos(
                    s.unifiedGraph&&dir==F?pi/18:pi/36);
            if(ok){++samples;span+=dt;}
            else {samples=0;span=0;}
            dir=s.move.dir;session=s.sector.session;frame=s.frame;
            cell=s.cell;actor=s.player;form=s.form;manager=id;
            prev=s.pos;yaw=s.yaw;last=s.time;
            return samples>=3&&span>=.060-1.e-8;
        }
    } recovery;
    bool recover(Snapshot& s,P id){
        auto& x=s.pose;
        auto& r=rejected[s.move.dir];
        if(r.intent!=intentId(s)){r.intent=intentId(s);r.retries=0;}
        if(r.retries>=2){recovery={};x.phase="RepeatedFailure";return false;}
        const bool ready=recovery.observe(s,id);
        if(!ready){
            x.phase=recovery.samples?"RecoveryCandidate":"GuardActive";
            x.heldMs=float(recovery.span*1000);
            return false;
        }
        ++r.retries;r.reason=nullptr;recovery={};
        x.gap="headingRecovered";
        return true;
    }
    // Require a fresh settle interval on EVERY direction change. Observe
    // actual XY in the camera frame, never the requested filter vector.
    struct HeadingGuard {
        Dir dir=None;
        P cell=0;
        uint64_t frame=0;
        double since=0,last=0,window=-1;
        float yaw=0,prior=nanf32,minZ=0,maxZ=0;
        Position origin{};
        Position prev{};
        bool aligned=false;
        unsigned opposite=0;
        float reverseDistance=0;
        double reverseSpan=0;
        // #1338-1343: direction was already correct in world space and
        // abruptly inverted while the same pose, keys and camera persisted.
        // Do not classify the initial inertial lag of a reversal as a fault.
        bool reversed(const Snapshot& s,double dt){
            const float x=s.pos.x-prev.x,y=s.pos.y-prev.y,d=std::hypot(x,y);
            const float zChange=s.pos.z-prev.z;
            prev=s.pos;
            const auto unit=axis(s.move.angle);
            const float projection=x*unit.x+y*unit.y;
            const bool usable=dt>0&&dt<=.05&&d>.2f&&d>=20.*dt&&d<=1200.*dt&&
                std::abs(zChange)<.35f*d;
            if(usable&&projection>=d*std::cos(pi/18))aligned=true;
            if(!usable||!aligned||!(projection<=-d*std::cos(pi/6))){
                reverseDistance=0;reverseSpan=0;opposite=0;return false;
            }
            reverseSpan+=dt;reverseDistance-=projection;
            return ++opposite>=3&&reverseSpan>=.045&&reverseDistance>=8;
        }
        void beginWindow(const Snapshot& s){
            window=s.time;origin=s.pos;minZ=maxZ=s.pos.z;
        }
        const char* observe(const Snapshot& s){
            if(s.pose.graph!=graphId||!s.pose.names||!std::isfinite(s.time)||
               !std::isfinite(s.yaw)||!std::isfinite(s.pos.x)||
               !std::isfinite(s.pos.y)||!std::isfinite(s.pos.z)){
                *this={};return nullptr;
            }
            if(dir!=s.move.dir||cell!=s.cell||s.frame!=frame+1||
               !(s.time>last&&s.time-last<.12)||std::abs(wrap(s.yaw-yaw))>pi/90.f){
                *this={};dir=s.move.dir;cell=s.cell;since=s.time;yaw=s.yaw;
            }
            const bool reverse=reversed(s,s.time-last);
            frame=s.frame;last=s.time;
            if(reverse)return "reverseHeading";
            if(s.time-since<.25)return nullptr;
            if(window<0){beginWindow(s);return nullptr;}
            minZ=std::min(minZ,s.pos.z);maxZ=std::max(maxZ,s.pos.z);
            if(s.time-window<.10)return nullptr;
            const float x=s.pos.x-origin.x,y=s.pos.y-origin.y,d=std::hypot(x,y);
            const bool flat=d>4.f&&std::isfinite(d)&&maxZ-minZ<.1f*d;
            beginWindow(s);
            if(!flat){prior=nanf32;return nullptr;}
            const float observed=wrap(std::atan2(x,y)-yaw);
            const float error=std::abs(wrap(observed-int(dir)*pi/4));
            if(error<pi/6){prior=nanf32;return nullptr;}
            const float previous=prior;prior=observed;
            if(!std::isfinite(previous))return nullptr;
            if(std::abs(previous)<pi/12&&std::abs(observed)<pi/12)return "straightLock";
            return std::abs(wrap(observed-previous))<=pi/12?"directionMismatch":nullptr;
        }
    } heading;

    bool blocksNative(const Snapshot& s,P id,U epoch)const{
        if(epoch!=generation)return false;
        if(busy)return true;
        if(!grant||manager!=id||s.player!=player||s.form!=weapon)return false;
        // A receipt may precede the first state-48 sample by several frames.
        // Never race a second (native) start against this observation window.
        return !entered||s.pose.graph<0||s.pose.graph==graphId;
    }
    void forget(){
        grant=0;manager=player=0;weapon=0;entered=stopping=clockWait=false;
        exits=0;heading={};gapSince=stopSince=firstTry=-1;
        nativeOff=-1;
        stopReason=cooldown="none";next=0;
    }
    void requireStop(double time,const char* why){
        if(!stopping){stopping=true;stopSince=time;stopReason=why;next=0;}
        gapSince=-1;
    }
    bool queue(Snapshot& s,P id,U epoch,bool enabled,bool lastWrite,bool nativeBusy,
               const PoseOptions& options={}){
        queued=0;
        auto& x=s.pose;
        x.exhausted=s.stop==Stop::exhausted;
        if(!enabled||busy)return false;
        if(generation!=epoch){*this={};generation=epoch;}
        const bool want=wantArms(s);
        const char* rejection=rejectedPose(s);
        if(rejection&&!grant&&want&&id&&x.graphKey&&!nativeBusy&&lastWrite&&
           !exitFailed&&canStartPose(s)&&std::isfinite(s.time)&&std::isfinite(s.yaw)){
            if(recover(s,id))rejection=nullptr;
        }else recovery={};
        locked=exitFailed||rejection;
        if(s.sector.session!=lastSession){
            tries=0;lastSession=s.sector.session;
        }
        if(!s.sprint||!(s.buttons&15))tries=0;
        if(grant){
            x.request=grant;x.held=true;x.generation=serial;
            // No controller is also reported as "loading" by capture().
            // Keep only the cleanup obligation on a short read failure.
            // New epochs always reset above. Never dispatch using cached data.
            const bool missing=s.stop==Stop::loading&&
                (!std::strcmp(s.guard,"noController")||!std::strcmp(s.guard,"wrongControls")||
                 !std::strcmp(s.guard,"playerNotReady"));
            if((s.player&&player!=s.player)||(id&&id!=manager)||(s.form&&s.form!=weapon)||
               (s.stop==Stop::loading&&!missing)||(s.weapon>=0&&s.weapon!=3&&s.camera==8)){
                forget();x.held=false;x.route="fallback";x.phase="Invalidated";
                x.reason=x.cause="identityChanged";return false;
            }
            if(missing){
                requireStop(s.time,"contextMissing");
                x.pending=true;x.cause=stopReason;x.phase="StopPending";x.reason=s.guard;
                x.stopAge=float(1000*(s.time-stopSince));x.route="wait";return false;
            }
            if(x.graph==graphId&&id==manager){
                if(!entered&&nativeOff>=0&&s.time>=nativeOff){
                    x.handoffDurationMs=float(1000*(s.time-nativeOff));
                    x.handoffReason="observedOmni";
                    nativeOff=-1;
                }
                entered=true;
            }
            x.pending=stopping;x.cause=stopReason;
            if(stopping)x.stopAge=float(1000*(s.time-stopSince));
            x.retries=exits?exits-1:0;x.stopAt=firstTry<0?-1:firstTry*1000;
            if(id==manager&&x.graph>=0&&x.graph!=graphId&&
               (entered||s.time-began>.35||s.vanilla||nativeGraph(s))){
                const bool missed=!entered;
                const bool unexpected=entered&&!stopping&&want;
                x.reason=missed?"noPoseObserved":"observedExit";
                x.phase=missed?"StartUnconfirmed":unexpected?"UnexpectedExit":"Stopped";
                // An acknowledged exit no longer owns a timer. Only failed
                // or interrupted starts are subject to entry backoff.
                forget();x.held=x.pending=false;x.route="fallback";
                if(missed||unexpected){
                    ++tries;next=s.time+.15;cooldown=x.phase;
                }else tries=0;
                return false;
            }
            const auto check=poseValidity(s);
            if(clockWait){
                clockWait=false;
                if(!want||nativeBusy||id!=manager||x.graph!=graphId||
                   std::strcmp(x.gap,"clockRechecked"))
                    requireStop(s.time,check.validity==PoseValidity::hardStop?check.reason:"clockInvalid");
            }
            // Revoke an unpublished exit only when the *same* live private
            // state is still owned. Once any attempt ran we must wait for
            // the observed exit, even if the user presses Shift again.
            const bool inputReturn=!std::strcmp(stopReason,"released")||
                !std::strcmp(stopReason,"noMovement")||!std::strcmp(stopReason,"direction")||
                !std::strcmp(stopReason,"forward");
            if(options.continuity&&stopping&&inputReturn&&!exits&&!locked&&
               want&&check.validity==PoseValidity::valid&&id==manager&&s.player==player&&
               s.form==weapon&&x.graph==graphId&&x.names&&!nativeBusy){
                stopping=false;stopSince=gapSince=-1;stopReason="none";x.pending=false;
                x.stopAge=nanf32;x.cause="none";x.gap="cancelledBeforeSend";
            }
            const bool front=check.validity==PoseValidity::valid&&!want;
            const bool canBridge=options.continuity&&entered&&!nativeBusy&&id&&id==manager&&
                s.player==player&&s.form==weapon&&s.cell&&s.pose.names&&
                (check.validity==PoseValidity::transient||(front&&options.bridge));
            if(!stopping&&canBridge){
                if(gapSince<0){gapSince=s.time;forwardOnly=front;}
                if(!std::strcmp(check.reason,"clockGap")){
                    // Only the unspent part of the existing grace remains.
                    // Do not bridge a second gap or a queued native operation.
                    clockWait=!nativeBusy&&x.graph==graphId&&x.heldMs>=0&&gapSince==s.time;
                    gapSince=clockWait?s.time-.001*x.heldMs:s.time-options.grace();
                }
                if(!front)forwardOnly=false;
                const double duration=forwardOnly?options.handoff():options.grace();
                const double elapsed=s.time-gapSince;
                x.heldMs=float(1000*elapsed);x.gap=check.reason;
                if(elapsed>=0&&elapsed<duration-1e-8){
                    x.graceLeft=float(1000*(duration-elapsed));x.transient=!front;
                    x.route="held";x.phase=front?"DirectionBridge":"TransientHold";
                    x.reason=check.reason;heading={};return false;
                }
                requireStop(s.time,front?"forward":"graceExpired");
            }else if(!stopping&&(!want||check.validity!=PoseValidity::valid)){
                requireStop(s.time,check.reason);
            }else if(!stopping&&gapSince>=0){
                x.heldMs=float((s.time-gapSince)*1000);gapSince=-1;
                // A sampled, fully valid W was never a loss of authority.
                // On return, re-use state 48 unless an exit was already sent.
                if(!forwardOnly&&x.heldMs>float(options.grace()*1000)+.001f)
                    requireStop(s.time,"graceExpired");
                else x.gap="resumed";
            }
            if(!want||stopping||nativeBusy||!entered||id!=manager)heading={};
            if(want&&!stopping){
                // Also retire a grant carried *from* an unaffected direction
                // into an already quarantined one. Never alter input or speed.
                if(rejection)requireStop(s.time,rejection);
                else if(!nativeBusy&&entered&&id==manager){
                    if(const auto why=heading.observe(s)){
                        quarantine(s,why);
                        requireStop(s.time,why);locked=true;
                    }
                }
            }
            if(!stopping){
                x.route="held";x.reason=entered?"state48":"awaitState";
                x.phase=entered?"Active":"AwaitingActivation";return false;
            }
            x.pending=true;x.cause=stopReason;x.stopAge=float(1000*(s.time-stopSince));
            x.phase=externalAnimation(s)?"ExternalOwned":exits?"Recovering":"StopPending";
        }else if(!want){
            if(externalAnimation(s))x.phase="ExternalOwned";
            return false;
        }
        if(!x.names){x.route="unavailable";x.reason="namesMissing";return false;}
        x.route="wait";
        x.stopSafe=grant&&id==manager&&s.player==player&&s.form==weapon&&
            !nativeBusy&&canDispatchPoseStop(s);
        if(!id||nativeBusy||(grant&&!x.stopSafe)){
            x.weaponBusyReason=!id?"missingManager":nativeBusy?"nativeDispatch":"unsafePrivateExit";
            x.reason="yield";return false;
        }
        if(s.time+1.e-8<next){
            x.reason="settling";x.delay=cooldown;x.waitMs=float(1000*(next-s.time));return false;
        }
        if(!grant){
            if(locked||tries>=2||failures>=3){
                x.route="fallback";x.reason=rejection?rejection:locked?"poseSuspended":"attemptLimit";return false;
            }
            // The normal route retains its previous write gate. During
            // retirement we can prepare the first eligible tick but must
            // see this tick's actual virtual write before dispatch.
            const auto block=poseStartBlock(s);
            if((!lastWrite&&!x.handoffAuthorized)||block){
                x.weaponBusyReason=block?block:"noPriorWrite";
                x.reason=lastWrite?"weaponBusy":"awaitWrite";return false;
            }
            x.pendingPose="Omni";
            x.request=s.frame;x.generation=++serial;x.route="queuedStart";
            x.entering=true;x.phase="StartPending";
        }else{
            if(exits>=(options.retry?3u:1u)){
                // Give the final accepted event time to leave the state
                // before suspending any further starts for this epoch.
                if(s.time<next+.12){x.reason="awaitFinalExit";return false;}
                exitFailed=locked=true;x.route="fallback";x.reason="exitLimit";x.phase="ExitUnconfirmed";return false;
            }
            x.leaving=true;x.retries=exits;x.route="queuedExit";
        }
        queued=s.frame;start=!grant;
        published={s.frame,s.sector.session,id,s.player,s.cell,s.form,s.buttons,epoch,s.move.dir,x.retiringId};
        return true;
    }
    bool claim(const Snapshot& s,P id,U epoch,double t,bool denied,bool currentWrite=false){
        if(busy||!queued||queued!=s.frame||epoch!=generation||!id||
           !(t>=s.time&&t-s.time<.12)||!s.pose.names||serial!=s.pose.generation||
           !published.matches(s,id,epoch))return false;
        if(start&&s.pose.handoffAuthorized&&(!currentWrite||s.e4.token.generation!=epoch))return false;
        if(start?(denied||grant||!s.pose.entering||s.pose.request!=s.frame||!canStartPose(s)):
           (!grant||!stopping||!s.pose.leaving||!s.pose.stopSafe||!canDispatchPoseStop(s)||
            grant!=s.pose.request||s.player!=player||id!=manager||s.form!=weapon))return false;
        queued=0;busy=true;
        return true;
    }
    // Runtime overload. Log a refusal after the final filter separately
    // from a refusal caused by the pump running before that filter.
    bool claim(Snapshot& s,P id,U epoch,double t,bool denied,bool currentWrite){
        const bool accepted=claim(static_cast<const Snapshot&>(s),id,epoch,t,denied,currentWrite);
        if(!accepted&&start&&queued==s.frame&&s.pose.handoffAuthorized&&
           published.matches(s,id,epoch)){
            auto& x=s.pose;
            x.reason=x.handoffReason=denied?"currentWriteBlocked":
                !currentWrite?"currentWriteUnobserved":"handoffChanged";
            x.route="wait";x.phase="StartDeferred";
        }
        return accepted;
    }
    void receipt(const Snapshot& s,P id,bool sent,int accepted,const char* why,PoseSample& x,double at=-1){
        if(!busy||x.generation!=serial||!published.matches(s,id,generation))return;
        busy=false;
        const double time=at>=s.time?at:s.time;
        x.sent=sent;x.accepted=accepted;x.reason=why;
        x.route=sent?(start?"sentStart":"sentExit"):"fallback";
        if(start){
            if(sent&&accepted==1){
                grant=s.frame;manager=id;player=s.player;weapon=s.form;
                nativeOff=s.pose.handoffAuthorized?s.pose.bothOffSince:-1;
                if(nativeOff>=0)x.handoffReason="privateAccepted";
                began=time;entered=stopping=false;exits=failures=0;next=0;
                x.phase="AwaitingActivation";
            }else{
                ++tries;++failures;next=time+(sent?.25:.15);
                cooldown=sent?"engineRejected":"dispatchBlocked";
                x.phase="StartFailed";x.delay=cooldown;x.waitMs=float(1000*(next-time));
            }
        }else{
            if(!exits)firstTry=time;
            ++exits;
            x.stopAt=firstTry*1000;
            x.phase=sent&&accepted==1?"AwaitingExit":"Recovering";
            // 80 / 200 ms from first attempt. Never fire consecutive
            // retries after a stall. Only the *same* live 48 can be retried.
            next=std::max(time+.08,firstTry+(exits==1?.08:.20));
            cooldown=sent?(accepted==1?"awaitExit":"exitRejected"):"exitBlocked";
            x.delay=cooldown;x.waitMs=float(1000*(next-time));
        }
        x.held=grant!=0;
    }
};
}
