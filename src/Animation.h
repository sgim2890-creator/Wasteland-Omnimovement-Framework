#pragma once
#include "StopWatchdog.h"

namespace wof {
// Input-thread owner. The pump receives a copy of a single request. Stored
// addresses are only equality tokens; the live actor is reacquired at delivery.
struct Animation {
    static constexpr double activationWindow=.45, quietWindow=.10;
    static constexpr double crouchGrace=.35;
    StopWatchdog watch{};
    Ownership token{};
    P identity=0,player=0,cell=0;
    U form=0;
    Dir naturalDiagonal=None;
    bool accepted=false,actorSeen=false,disabled=false,inhibit=false;
    unsigned attempts=0;
    double acceptedAt=0,offSince=-1,neutralSince=-1,holdUntil=0;
    const char* previous="None";
    // An unsent forward task carries no STOP obligation. Retain only the
    // right to re-evaluate eligibility, never the old event or a game pointer.
    struct WriteRecovery {
        uint64_t session=0;
        U generation=0,count=0,limit=0;
        double since=0,deadline=0;
        const char* reason="none";
        bool waiting=false;
        static bool temporary(const char* why){
            // These are refusals of a scalar write, not permission to
            // override its guard. A fresh successful write is mandatory.
            return !std::strcmp(why,"externalSpeed")||!std::strcmp(why,"directionPending")||
                   !std::strcmp(why,"engineAhead");
        }
        void init(const Snapshot& s,const Settings& cfg){
            *this={};
            if(!cfg.retryOnValidWrite||!cfg.maxAnimationRetries||!cfg.animationRetryWindowMs||
               s.move.dir!=F||!s.sector.session)return;
            session=s.sector.session;generation=s.e4.token.generation;
            since=s.time;deadline=since+.001*std::min(cfg.animationRetryWindowMs,250u);
            limit=std::min(cfg.maxAnimationRetries,2u);
        }
    } retry{};

    void resetEpoch(){
        // Losing a player generation invalidates all tickets, not a session fuse.
        const bool fuse=disabled;
        *this={};disabled=fuse;
    }
    static const char* unowned(const Snapshot& s){
        if(externalAnimation(s))return "External";
        if(s.vanilla||s.e4.sprinting==1)return nativeTakeover(s)?"Vanilla":"Unknown";
        return "None";
    }
    static void show(Integration& a,const Ownership& t,const char* phase){
        a.token=t;a.stage=phase;a.token.lifecycle=phase;
        a.owner=t.owner;
    }
    void finish(Integration& a,const char* result,bool stopped=false,bool fuse=false){
        a.token=token;
        a.token.result=result;a.token.stopped=stopped;a.token.pending=false;
        a.token.reason=result;a.token.lifecycle=a.stage=fuse?"Suspended":"Idle";
        a.token.owner=a.owner="None";
        if(fuse){a.failure=result;a.token.recovery="disabledForSession";}
        if(watch.tracks(token)){
            a.token.watchArmed=false;
            a.token.watchResult=fuse?"failed":!stopped?"invalidated":
                watch.sent>1?"clearedAfterRetry":watch.sent?"clearedAfterPrimary":"engineEnded";
            if(stopped&&watch.sent>1)a.token.recovery="cleared";
        }
        const bool locked=disabled||fuse;
        const bool latch=inhibit||!stopped;
        *this={};disabled=locked;inhibit=latch;
    }
    // An accepted START creates a debt, not proof of Graph activation.
    // No STOP receipt can erase it. Only observation or an invalidated
    // object boundary / positively competing request can end our authority.
    void receipt(Integration& a,bool enter,double now,bool revoked){
        if(!token.id||token.id!=a.token.id||token.generation!=a.token.generation)return;
        if(enter){
            if(!a.enter||a.entered!=1){
                a.failure=a.enter?"entryRejected":a.gateReason;
                if(!a.enter&&!revoked&&a.transient&&!std::strcmp(a.gateReason,"NoCurrentWrite")&&
                   retry.session&&retry.session==token.intentSession&&retry.generation==token.generation&&
                   !accepted&&!token.pending&&!watch.tracks(token)&&
                   WriteRecovery::temporary(a.noCurrentWriteReason)){
                    if(retry.count<retry.limit&&now>=retry.since&&now<retry.deadline){
                        retry.waiting=true;retry.reason=a.noCurrentWriteReason;
                        a.animationRetryResult="waiting";a.waitingForValidWrite=true;
                        a.token.result="notSent";a.token.reason="NoCurrentWrite";
                        a.token.owner=a.owner="None";
                        a.stage=a.token.lifecycle="WaitingForValidWrite";
                        token={}; // no event reached the engine, no watchdog to disarm
                        return;
                    }
                    a.animationRetryResult=retry.count>=retry.limit?"retryLimit":"expired";
                }else if(retry.count)a.animationRetryResult=a.enter?"rejected":"cancelled";
                finish(a,a.enter?"startRejected":revoked?"cancelled":"notSent");
                return;
            }
            if(retry.count)a.animationRetryResult="accepted";
            retry={};
            accepted=true;acceptedAt=now;watch.arm(token);
            token.start=a.token.start;token.owner="WOF";token.reason="acceptedStart";
            show(a,token,"StartDispatched");
        }else{
            if(a.exit){
                watch.sentStop(token,a.token.stop,a.exited==1);
                token.recovery=watch.sent>1?"retrySent":"none";
                if(a.exited!=1)a.failure="stopRejected";
            }else{
                a.failure=a.gateReason;
                // A revoked job never reached the engine. It still needs a
                // fresh ownership check after the suspension.
                if(revoked&&attempts)--attempts;
                if(!revoked)++watch.failedChecks;
                if(!std::strcmp(a.gateReason,"renewedInput")){
                    token.stopCancelled=true;token.watchResult="cancelledByInput";watch.pausedForInput=true;
                }
            }
            show(a,token,a.exit?"StopDispatched":"StopDeferred");
        }
    }
    static bool hold(const Snapshot& s){
        return !s.unifiedGraph&&continuingFront(s)&&s.intent()&&!externalAnimation(s)&&
            !s.secondaryHeld&&!s.otherCombatHeld&&!s.e4.primary&&!(s.buttons&256)&&
            s.canSprintAP(s.debit)&&s.e4.camera==0;
    }
    static bool sameDirectionalHandoff(const Snapshot& s,const Ownership& t){
        // Turning off the forward pose while holding W is also a handoff.
        // Only an uninterrupted input span may retry the original STOP.
        // This predicate is rechecked by the dispatch task before delivery.
        const auto key=mappedDirection(s.buttons);
        const bool disabledFront=ownsEvents(s.e4.mode)&&!s.sector.poseAllowed&&
            key==F&&s.move.dir==F;
        const bool leavingFront=s.e4.mode==AnimationMode::OwnedSprintDirectional&&
            key!=None&&(s.unifiedGraph||s.sector.fallback||!inFrontSector(key));
        return (disabledFront||leavingFront)&&s.sector.session&&
            s.sector.session==t.intentSession&&t.pending&&t.proof&&!t.stopCancelled&&
            !std::isfinite(t.released)&&!(s.buttons&32)&&!nativeTakeover(s)&&
            !externalAnimation(s)&&s.stop==Stop::ok&&s.sprint;
    }
    void cancelIntent(const Snapshot& s,const char* why){
        if(!token.pending){token.reason=why;token.pending=true;}
        if((!s.sprint||!(s.buttons&15))&&!std::isfinite(token.released))token.released=s.time*1000;
    }
    // Count the whole quiet window regardless of private pose admission.
    // An acknowledged native exit and two *different* graph channels must
    // both be observable. A start proposal never consumes the native debt.
    void retire(Snapshot& s,const Snapshot& old,bool same)const{
        const auto& t=token;
        auto& x=s.pose;
        if(!t.pending||!watch.tracks(t)||!watch.linked||!t.proof||!actorSeen||
           !watch.sent||!watch.ack||!std::isfinite(t.firstStop)||!t.watchArmed)return;
        x.retiringPose="Native";x.retiringId=t.id;x.bothOffSince=offSince;
        if(!s.sector.virtualPose||!virtualPoseAxes(s)||!s.intent()||s.vanilla||
           s.e4.sprinting!=0||s.e4.sync!=0||s.e4.driven!=0||s.e4.camera!=0||
           nativeTakeover(s)||s.e4.primary||s.otherCombatHeld||s.secondaryHeld||
           externalAnimation(s)||!s.canSprintAP(s.debit)||s.time<holdUntil){
            x.handoffReason="watchOnly";return;
        }
        if(x.names&&x.graph==48){x.handoffReason="privateObserved";return;}
        x.pendingPose="Omni";
        // A fresh physical intent may acquire its own private generation
        // only after two adjacent samples of that new session. It does
        // not inherit the old ticket or its right to send a stop.
        if(!same||!s.sector.session||s.sector.session!=old.sector.session||
           !old.sprint||!old.sector.virtualPose||s.frame!=old.frame+1||
           !(s.time>old.time&&s.time-old.time<.12)||!x.graphKey||
           x.graphKey!=old.pose.graphKey||old.e4.token.generation!=t.generation||
           old.e4.token.id!=t.id||old.e4.queued||!x.names||x.graph!=0||
           !old.pose.names||old.pose.graph!=0||s.e4.graphAvailable!=1||
           old.e4.graphAvailable!=1||old.player!=player||s.player!=player||
           old.cell!=cell||s.cell!=cell||s.form!=form||old.form!=form||
           s.weapon!=3||old.weapon!=3||!s.e4.token.generation||
           s.stop!=Stop::ok||old.stop!=Stop::ok||externalAnimation(old)){
            x.handoffReason="serial";return;
        }
        x.handoffAuthorized=true;
        x.handoffReason=s.sector.session==t.intentSession?"bothOff":"newPrivateIntent";
    }
    // Also called when a task is in flight. A short release must not be lost
    // while the input thread waits for a notification receipt.
    void observeQueued(const Snapshot& s){
        if(!token.id)return;
        if(!hold(s))cancelIntent(s,"releasedDuringDispatch");
        if(s.sneakEdge||s.jumpEdge)holdUntil=s.time+(s.zk?1.85:crouchGrace);
    }
    // Crossing a streamed cell is not the same operation as loading a save.
    // Verify continuity without ever carrying a queued call across the boundary.
    bool followCell(const Snapshot& s,const Snapshot& old,P manager){
        if(!token.id||!s.cell||s.cell==cell)return true;
        if(!accepted||!watch.tracks(token)||!manager||manager!=identity||
           s.e4.token.generation!=token.generation||s.player!=player||old.player!=player||
           s.form!=form||old.form!=form||s.weapon!=3||old.weapon!=3||
           old.cell!=cell||old.camera!=8||s.camera!=8||s.frame!=old.frame+1||
           !(s.time>old.time&&s.time-old.time<.12)||nativeTakeover(s)||
           s.e4.sync!=0||s.e4.sprinting<0||s.stop==Stop::loading||s.stop==Stop::menu||
           s.stop==Stop::controls||s.stop==Stop::invalid||s.stop==Stop::otherCamera)return false;
        // At most one local stride. This bound only rejects discontinuous
        // identity evidence. It never limits speed or changes coordinates.
        const auto dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y,dz=s.pos.z-old.pos.z;
        if(!(dx*dx+dy*dy+dz*dz<=64.f*64.f))return false;
        if(!token.proof&&!(old.e4.sprinting==0&&s.e4.sprinting==1&&!old.vanilla&&
                           s.time>=acceptedAt&&s.time-acceptedAt<=activationWindow))return false;
        cell=s.cell;token.cellHandoff=true;token.reason="cellRebound";
        return true;
    }
    template<class Notify>
    void update(Snapshot& s,const Snapshot& old,const Result& last,P manager,bool same,Notify notify,
                const Settings& cfg=Settings{}){
        auto& a=s.e4;
        auto& t=token;
        const auto now=s.time;
        const char* prior=previous;
        struct SavePrevious {const char*& save;Integration& a;const char* prior;
            ~SavePrevious(){a.token.previous=prior;save=a.token.owner;}
        } history{previous,a,prior};
        const auto gen=a.token.generation;
        a.token.owner=unowned(s);
        if(s.vanilla)a.owner="Vanilla";
        if(externalAnimation(s))a.owner="External";
        if(s.sector.fallback)a.fallback=s.sector.virtualDiagonal?"virtualDiagonal":"measuredDiagonalMismatch";
        if(s.unifiedGraph&&s.sector.virtualPose)a.desired="OmniSprint";
        else if(continuingFront(s))a.desired="ForwardSprint";
        else if(s.sprint&&s.move.dir!=None)a.desired="DirectionalRun";
        if(!ownsEvents(a.mode)){retry={};a.fallback="observeOnly";return;}
        // A natural engine cancellation on a diagonal may latch that direction.
        // A new, valid forward input can still acquire a fresh ticket. Never
        // clear a conflict/failure latch solely on an in-sector direction change.
        if(!s.sprint||!animationDirection(s)||s.stop==Stop::combat||
           (naturalDiagonal!=None&&mappedDirection(s.buttons)!=naturalDiagonal)){
            inhibit=false;naturalDiagonal=None;
        }
        if(disabled){a.stage=a.token.lifecycle="Suspended";a.fallback="sessionFuse";return;}
        if(!t.id){
            // A new private hold never starts native sprint. Keep the code
            // below for any outstanding LegacyForward STOP / watchdog debt.
            if(s.unifiedGraph){retry={};return;}
            if(retry.waiting){
                a.retries=retry.count;
                a.ageMs=float((now-retry.since)*1000.);
                const bool linked=same&&s.frame==old.frame+1&&now>old.time&&now-old.time<.12&&
                    manager&&identity==manager&&s.player==player&&s.cell==cell&&s.form==form&&
                    retry.generation==gen&&retry.session==s.sector.session&&retry.session==old.sector.session;
                const bool intent=cfg.retryOnValidWrite&&s.move.dir==F&&startEligible(s)&&
                    !s.pose.blockNative&&s.pose.graph!=48&&!s.sector.virtualPose&&!s.sector.virtualDiagonal&&
                    !std::strcmp(a.fallback,"none");
                if(!linked||!intent||!(now>=retry.since&&now<retry.deadline)){
                    // A later input belongs to normal admission, never to this task.
                    a.animationRetryResult=!intent?"intentChanged":!linked?"contextChanged":"expired";
                    if(intent&&linked)inhibit=true; // enforce the window for this held input
                    retry={};return;
                }
                if(!last.seen||!last.applied||!last.unifiedWrite){
                    if(last.seen&&!WriteRecovery::temporary(last.speedSkip)){
                        a.animationRetryResult="protectedWrite";retry={};return;
                    }
                    a.noCurrentWriteReason=retry.reason;a.waitingForValidWrite=true;
                    a.animationRetryResult="waiting";a.stage=a.token.lifecycle="WaitingForValidWrite";
                    return;
                }
            }
            // A live private weapon pose must leave before the normal
            // sprint event. This doesn't suppress forward virtual movement.
            if(s.pose.blockNative||(s.pose.graph==48&&s.pose.names)){a.fallback="awaitPoseExit";return;}
            if(s.sector.virtualPose||s.sector.virtualDiagonal||!s.sector.poseAllowed)return; // no new native ticket; a prior ticket must still exit
            if(inhibit){a.fallback="awaitNewIntent";return;}
            if(!same||!manager||!s.frame||!gen||!last.seen||!last.applied||
               !old.intent()||old.vanilla||old.motion.tail()||!animationDirection(old)||
               s.form!=old.form||s.weapon!=old.weapon||s.cell!=old.cell||s.player!=old.player){
                if(s.sprint)a.fallback=manager?"awaitForwardWrite":a.fallback;
                return;
            }
            if(!startEligible(s)||std::strcmp(a.fallback,"none")){
                if(a.camera>0)a.fallback="cameraEnabled";
                else if(a.camera<0)a.fallback="cameraUnknown";
                else if(nativeTakeover(s)||s.vanilla||a.sprinting==1)a.fallback="nativeAlreadyActive";
                else if(a.weaponType!=9)a.fallback="unsupportedWeapon";
                return;
            }
            identity=manager;player=s.player;cell=s.cell;form=s.form;
            t.id=s.frame;t.intentSession=s.sector.session;t.generation=gen;t.result="pending";t.reason="newIntent";
            if(retry.waiting){
                retry.waiting=false;a.retries=++retry.count;a.retryDeadline=retry.deadline;
                a.animationRetryResult="retryPending";t.reason="freshWrite";
            }else retry.init(s,cfg);
            t.actorBefore=int(s.vanilla);t.graphBefore=a.sprinting;t.startRequest=true;
            t.owner="Unknown";a.attempt=true;a.attemptNo=1+a.retries;
            show(a,t,"StartRequested");
            a.enter=notify(s,manager,true,a.entered);
            if(!a.queued){a.token.start=now*1000;receipt(a,true,now,false);}
            return;
        }
        t.startRequest=t.stopRequest=t.confirmed=t.recover=false;
        t.cellHandoff=t.stopCancelled=false;
        t.reason="retained";
        watch.distance(t,old,s);
        const bool followed=followCell(s,old,manager);
        if(t.generation!=gen||(s.player&&s.player!=player)||!followed||
           (manager&&manager!=identity)||(s.form&&s.form!=form)||
           (s.weapon>=0&&s.weapon!=3&&s.camera==8&&s.stop!=Stop::loading)){
            a.cancel=t.generation!=gen?"generationChanged":s.player&&s.player!=player?"playerChanged":
                manager&&manager!=identity?"graphChanged":s.form&&s.form!=form?"weaponChanged":
                !followed?"discontinuousCell":"weaponStateChanged";
            finish(a,"contextLost");return;
        }
        if(!accepted){show(a,t,"StartRequested");return;}
        if(nativeTakeover(s)){
            // No ticket authorises us to cancel a later physical/native request.
            a.cancel="newNativeRequest";finish(a,"ownershipConflict");
            a.token.owner=a.owner=s.vanilla?"Vanilla":"Unknown";return;
        }
        if(s.sneakEdge||s.jumpEdge)holdUntil=now+(s.zk?1.85:crouchGrace);
        const bool lost=!(s.buttons&15)||!s.sprint;
        if(!hold(s)&&!(s.stop==Stop::cell&&continuingFront(s)&&s.ground==1&&!externalAnimation(s)))
            cancelIntent(s,lost?"release":externalAnimation(s)?"external":
                        s.sector.virtualDiagonal?"diagonalHandoff":s.sector.fallback?"diagonalMismatch":
                        s.stop!=Stop::ok?stops[int(s.stop)]:"directionOrAction");
        // A verified graph rise can precede crouch/stance by one frame.
        // Record that edge while the same graph is readable, but do not
        // notify from a menu or while another animation owns the character.
        if(!t.proof&&manager&&s.form==form&&s.cell==cell&&s.player==player&&
           s.camera==8&&a.sprinting==1&&a.sync==0&&a.driven==0&&s.graphDriven!=1&&
           now>=acceptedAt&&now-acceptedAt<=activationWindow&&
           (!externalAnimation(s)||s.sneakEdge||s.jumpEdge)){
            watch.linked=true;t.proof=true;t.confirmed=true;t.delayed=t.pending;
            t.reason="linkedGraphRise";a.transition=1;
        }
        // Keep the receipt across a menu, missed packet or foreign action.
        // No event is sent against a hidden graph or while a slide owns it.
        // 2002 -> 2070 in E4.1c: the graph and actor cleared during
        // traversal. We may witness that end while notifications are barred.
        const bool passiveEnd=t.proof&&a.sprinting==0&&!s.vanilla;
        if(!manager||s.camera!=8||!s.player||!s.cell||!s.form||
           s.stop==Stop::loading||s.stop==Stop::menu||s.stop==Stop::controls||
           a.sync!=0||a.sprinting<0||(!passiveEnd&&(a.driven!=0||externalAnimation(s)||now<holdUntil))){
            offSince=neutralSince=-1;
            show(a,t,"Suspended");
            if(externalAnimation(s))a.owner="External";
            return;
        }
        if(!t.proof){
            if(now-acceptedAt>activationWindow||now<acceptedAt){
                a.cancel="noTimelyEvidence";finish(a,"activationTimeout",false,true);return;
            }
            show(a,t,"AwaitingActivation");return;
        }
        const bool previouslyActive=actorSeen;
        if(s.vanilla){actorSeen=true;t.actorOff=nanf32;}
        if(a.sprinting==1)t.graphOff=nanf32;
        if(actorSeen&&!s.vanilla&&!std::isfinite(t.actorOff))t.actorOff=now*1000;
        if(a.sprinting==0&&!std::isfinite(t.graphOff))t.graphOff=now*1000;
        if(!s.vanilla&&!a.sprinting){
            // Guard against an actor rise one or more frames behind the graph.
            if(offSince<0||!same)offSince=now;
            const double grace=actorSeen?quietWindow:.22;
            if(now-offSince>=grace){
                const bool natural=!t.pending;
                if(natural)inhibit=true; // natural cancellation while held
                finish(a,watch.sent?"stopped":"nativeEnded",true);
                if(natural&&a.mode==AnimationMode::OwnedSprintDirectional&&frontDiagonal(mappedDirection(s.buttons)))
                    naturalDiagonal=mappedDirection(s.buttons);
                return;
            }
            show(a,t,"AwaitingDeactivation");
            retire(s,old,same);
            if(externalAnimation(s))a.owner="External";
            return;
        }
        if(offSince>=0&&previouslyActive&&t.pending&&s.sprint&&(s.buttons&15)){
            // Both were observed off. A separate activation in the quiet
            // interval cannot be attributed to this ticket. Never stop it.
            t.stopCancelled=true;a.cancel="reactivatedAfterClear";
            finish(a,"ownershipConflict");return;
        }
        if(offSince>=0){
            t.actorOff=t.graphOff=nanf32;
            t.delayed=true;
            cancelIntent(s,"lateActivation");
        }
        offSince=-1;
        // A graph-only grant without a corresponding actor can otherwise
        // leave real movement and AP permanently unaccounted for.
        if(!actorSeen&&now-acceptedAt>activationWindow){
            cancelIntent(s,"actorNotObserved");inhibit=true;
        }
        // Independently reconcile physical release even if another layer
        // has changed the animation owner or labelled the movement Vanilla.
        if(watch.tracks(t)&&watch.linked&&lost&&!t.pending)cancelIntent(s,"watchRelease");
        if(!t.pending){show(a,t,"Active");return;}
        // Renewed input must not inherit an old retry. A continuous handoff
        // outside the supported sector may still owe the same native STOP.
        if((hold(s)&&(actorSeen||!inhibit))||
           (watch.sent&&s.sprint&&(s.buttons&15)&&s.move.dir!=None&&s.stop==Stop::ok&&
            !sameDirectionalHandoff(s,t))){
            // If a stop has already reached the game, keep watching it. Don't
            // send the old retry into renewed input or generate a second start.
            if(!watch.pausedForInput){
                if(hold(s)){
                    t.stopCancelled=true;t.reason="renewedInput";t.watchResult="cancelledByInput";
                }else t.watchResult="directionHandoff";
            }
            watch.pausedForInput=true;
            if(!watch.sent){
                t.pending=false;t.released=nanf32;t.firstRequest=nanf32;watch.pausedForInput=false;
            }
            show(a,t,watch.sent?"WatchingRenewedInput":"Active");return;
        }
        watch.pausedForInput=false;
        // The old STOP never targets a live or outstanding private grant.
        // Keep watching even when a late actor rise follows a key release.
        if(!same||!stopEligible(s,t)||s.stop==Stop::cell||s.pose.graph==48||
           s.slide.mask==1||s.slide.watchOverlap||(old.slide.lower&&old.slide.sent&&!old.slide.off)||
           old.pose.held||(old.pose.handoffAuthorized&&(!s.pose.names||s.pose.graph!=0))){
            neutralSince=-1;show(a,t,"Suspended");return;
        }
        if(!s.sprint&&!(s.buttons&15)&&s.move.dir==None&&s.stop==Stop::ok){
            if(neutralSince<0)neutralSince=now;
        }else neutralSince=-1;
        const auto action=watch.poll(t,now);
        if(action==StopWatchdog::Action::failed){finish(a,"stopTimeout",false,true);return;}
        if(action==StopWatchdog::Action::wait){
            show(a,t,"AwaitingDeactivation");return;
        }
        if(action==StopWatchdog::Action::retry){
            t.recover=true;t.recovery=neutralSince>=0&&now-neutralSince>=.25?
                "neutralResidual":"stillActive";
        }
        if(!std::isfinite(t.firstRequest))t.firstRequest=now*1000;
        t.stopRequest=true;watch.lastCheck=now;++attempts;a.attemptNo=attempts;
        show(a,t,t.recover?"Recovering":"StopRequested");
        a.exit=notify(s,identity,false,a.exited);
        if(!a.queued){a.token.stop=now*1000;receipt(a,false,now,false);}
    }
};
}
