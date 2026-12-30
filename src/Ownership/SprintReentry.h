#pragma once
#include "InputBuffer.h"
#include "MovementDriver.h"
#include "../TacticalSprint.h"
#include <cstdio>

namespace wof::intentbuf {
// Called by the input producer only. The filter is the sole write site.
// A held key during a slide is sampled again at exit, never stored as a
// timed Sprint action across the 2.08 s slide.
struct SprintReentry {
    InputBufferManager queue{};
    Key key{},tacticalKey{};
    Id sequence=0,slide=0,previousSession=0,previousLease=0;
    Binding slideRig{};
    bool blocked=false,watchHold=false,renewed=false,press=false,release=false,heldTransition=false;
    Tick holdUntil=0;
    unsigned retries=0;
    double latency=0;
    const char* last="idle";
    unsigned traceSamples=0;
    double traceSum=0,tracePeak=0;

    void reset(){
        queue.reset();key=tacticalKey={};slide=previousSession=previousLease=0;
        watchHold=renewed=blocked=heldTransition=false;last="reset";latency=0;
    }
    static bool sprint(Action a){return a==Action::Sprint||a==Action::TacticalSprint;}
    static bool moving(const Snapshot& s){
        return mappedDirection(s.buttons)!=None&&s.move.dir!=None&&s.move.magnitude>=.95f;
    }
    static const char* unsafe(const Snapshot& s,const ownership::Driver& d){
        if(!s.settingsEnabled||s.camera!=8||!d.matches(s)||!d.context.binding.valid()||
            !s.cell||!s.clock.manager||s.e4.graphAvailable!=1||s.e4.driven<0||
            s.gameDt<=0||s.gameDt>=.12f)return "invalidBinding";
        if(s.external!=Yield::none||d.context.external||externalAnimation(s)||s.graphDriven==1||
            s.e4.driven!=0)return "external";
        if(!s.canSprintAP(s.debit))return "AP";
        if(s.e4.primary||s.otherCombatHeld||s.secondaryHeld||s.combatButtons||
            s.gun==4||s.gun==6||s.stop==Stop::combat)return "combat";
        if(s.jumpEdge||s.sneakEdge||s.ground!=1||!d.context.ground||s.stop!=Stop::ok)
            return s.guard&&std::strcmp(s.guard,"none")?s.guard:"protected";
        return nullptr;
    }
    template<class Log>
    void trace(Log& log,const Settings& cfg,const Snapshot& s,const ownership::Driver& d,
               Key k,const char* event,const char* reason,bool wrote=false)const{
        if(!cfg.log||!cfg.reentry.trace)return;
        const auto& r=queue.get(k);
        const auto now=micros(s.time);
        log.log("E67bIntent frame=%llu wall=%.6f sim=%.6f sequence=%llu id=%llu event=%s type=%s held=%d press=%d release=%d state=%s reason=%s ageMs=%.3f leftMs=%.3f retries=%u previousSession=%llu previousLease=%llu lease=%llu rig=%u watchdog=%d cleanup=%d graph=%d write=%d generation=%llu inputFrame=%llu attempt=%llu duplicates=%llu",
            s.frame,s.time,s.clock.simTime,r.key?r.origin.sequence:sequence,k.id,event,
            ownership::name(k.action),int(s.sprint),int(press),int(release),name(r.state),reason,
            r.key?(now-r.origin.time)*.001:0.,std::max<Tick>(0,r.deadline-now)*.001,r.retries,
            r.previousSession,r.previousLease,d.ticket.id,d.rig,int(s.e4.token.pending),
            int(s.slide.reserve||s.slide.mask==1),s.pose.graph,int(wrote),k.generation,
            r.origin.frame,r.attemptFrame,queue.duplicates);
    }
    // Reconcile the previous update before begin() rotates the ledger.
    // A one-frame-delayed receipt acknowledges the *original* attempt only.
    template<class Log>
    void settle(Log& log,const Settings& cfg,const Snapshot& old,const Result& result,
                const ownership::Driver& d,TacticalSprint& tactical){
        const auto& q=d.receipt;
        const bool applied=q.frame==old.frame&&q.id&&q.id==d.ticket.id&&q.write&&q.allow==1&&
            q.lastWrite==old.frame&&sprint(q.action)&&result.unifiedWrite&&old.speed.state==Pace::Sprint;
        if(applied){previousLease=q.id;previousSession=q.session;}
        for(auto k:{key,tacticalKey}){
            const auto& req=queue.get(k);
            if(req.state!=State::Ready||req.attemptFrame!=old.frame)continue;
            const bool modifier=k.action==Action::TacticalSprint;
            if(applied&&(!modifier||q.action==Action::TacticalSprint)&&queue.consume(k,old.frame,d.bound)){
                latency=(micros(old.time)-req.origin.time)*.001;last="write";retries=req.retries;
                trace(log,cfg,old,d,k,"consumed","write",true);
            }else if(modifier){
                // Never keep a tactical multiplier from a failed first grant.
                if(d.manages(false))tactical.abortUnwritten();
                queue.cancel(k,"noTacticalWrite");trace(log,cfg,old,d,k,"denied","noTacticalWrite");
            }else{
                last=q.action==Action::Slide?"slide":!result.seen?"noFilter":result.speedSkip;
                trace(log,cfg,old,d,k,"denied",last);
            }
        }
    }
    void seal(Snapshot& s)const{
        if(s.speed.state!=Pace::Sprint)return;
        for(auto k:{key,tacticalKey}){
            const auto& r=queue.get(k);
            if(r.state==State::Ready&&r.attemptFrame==s.frame&&r.retries&&
               (!s.sprintDeadlineUs||r.deadline<s.sprintDeadlineUs))s.sprintDeadlineUs=r.deadline;
        }
    }
    static bool expired(const Snapshot& s,double wall){
        return s.sprintDeadlineUs&&(micros(wall)<0||micros(wall)>=s.sprintDeadlineUs);
    }
    template<class Log>
    void update(Log& log,const Settings& cfg,Snapshot& s,const Snapshot& old,const Result& prior,
                const ownership::Driver& d,bool down,bool up,bool overflow,bool manual){
        press=down;release=up||(!s.sprint&&old.sprint);
        const auto& opt=cfg.reentry;
        const Tick now=micros(s.time);
        auto end=[&](const char* why){
            if(queue.cancel(key,why)){
                last=why;trace(log,cfg,s,d,key,"cancelled",why);
            }
            watchHold=false;
        };
        if(release||down){
            end(release?"released":"superseded");
            blocked=renewed=heldTransition=false;slide=0;++sequence;
        }
        if(!d.manages(false)||!opt.enabled||opt.bufferMs==0||!opt.rapid||!s.unifiedGraph||manual||overflow){
            end(overflow?"edgeOverflow":"disabled");slide=0;blocked=false;return;
        }
        if(!s.sprint){end("released");slide=0;blocked=false;return;}
        const auto& r=queue.get(key);
        const bool carrying=r.live()||watchHold||slide;
        const bool lower=s.slide.reserve&&s.slide.lower&&s.slide.id;
        const bool observedHold=!down&&!old.sprint&&opt.hold&&cfg.autoResume&&!blocked&&
            !release&&!carrying&&previousLease&&s.frame==old.frame+1&&old.stop==Stop::ok&&
            old.e4.driven==0&&old.ground==1&&old.run&&!old.combatButtons&&
            !old.vanilla&&!old.toggled&&!old.slide.reserve&&!s.toggled&&!s.vanilla;
        if(!down&&!observedHold&&!carrying&&!lower&&!blocked)return;
        auto inhibit=[&](){
            // Keep raw input, AP latches and the slide controller intact.
            // No new sprint proposal, animation or charge on a waiting tick.
            if(!lower&&s.stop==Stop::ok&&!s.vanilla&&!s.toggled&&!s.slide.reserve&&s.slide.mask!=1){
                s.sprintInhibited=true;
            }
        };
        if(blocked){inhibit();return;}
        const bool changed=old.frame&&(s.frame!=old.frame+1||!(s.time>old.time&&s.time-old.time<.12)||
            s.form!=old.form||s.weapon!=old.weapon||s.revision!=old.revision||
            !d.matches(old)||old.camera!=8);
        const char* danger=unsafe(s,d);
        // Ordinary physical entry from a standstill remains engine-driven.
        // Do not capture an empty direction as a delayed command.
        if(danger||changed||!moving(s)){
            end(danger?danger:changed?"context":"neutral");
            blocked=(carrying||lower)&&(danger||changed||!lower);slide=0;
            if(blocked)inhibit();
            return;
        }
        if(lower||s.slide.mask==1){
            end("slide");
            if(lower&&opt.afterSlide&&cfg.slide.resume&&s.slide.proof&&s.slide.foreground&&
               !s.vanilla&&!s.toggled&&!s.e4.token.stopCancelled){
                slide=s.slide.id;slideRig=d.bound;
            }else if(lower){slide=0;blocked=true;}
            return;
        }
        bool exit=false;
        if(slide){
            // Allow a NEW sprint after a verified obstruction stop. The
            // lower-only lease must still be our own powered session. Never
            // carry the old velocity, AP cost, or a stale cleanup event.
            const bool blockedExit=!std::strcmp(old.slide.exit,"obstructionSuspected")&&
                !old.slide.cleanupID&&!old.slide.watchdog&&old.slide.proof&&
                old.slide.foreground&&old.slide.safeGround&&s.slide.safeGround&&
                old.slide.providerVerified&&s.slide.providerVerified&&
                !std::strcmp(old.slide.animation,"WOFLower")&&
                d.completedMask(s,old,prior)==slide;
            exit=opt.afterSlide&&cfg.slide.resume&&old.slide.id==slide&&old.slide.mask==0&&
                old.slide.lower&&!std::strcmp(old.slide.recovery,"released")&&
                (!std::strcmp(old.slide.exit,"duration")||blockedExit)&&s.slide.mask==0&&slideRig==d.bound;
            slide=0;
            if(!exit){blocked=true;inhibit();return;}
        }
        const bool busy=s.vanilla||s.toggled||s.requested||s.e4.sprinting!=0||s.e4.sync!=0;
        const auto lease=d.manager.GetSnapshot(d.ticket);
        const bool waiting=lease.action==Action::Slide&&(!lease.cleanup||s.slide.mask!=0);
        const bool eligible=!busy&&!waiting&&s.intent()&&s.speed.ready&&s.move.dir==mappedDirection(s.buttons);
        Sample sample{d.bound,s.frame,sequence,now,s.clock.simTime,true,true};
        auto start=[&](bool hold){
            sample.sequence=++sequence;
            key=queue.submit(Action::Sprint,{opt.bufferMs,1,1,4},sample,previousSession,previousLease);
            if(key){last=hold?"heldRecheck":exit?"standing":"pressed";
                trace(log,cfg,s,d,key,hold?"hold":"request",last);}
        };
        if(observedHold){renewed=true;start(true);}
        else if(down||exit)start(false);
        else if(watchHold){
            // Expiry never extends an input or retries an event. If a real
            // engine sprint outlives the short recovery window, observe its
            // release on the live Hold path without taking it over. A fresh
            // ID is possible once, only on that transition in the same rig.
            const bool cleared=old.vanilla||old.toggled||old.requested||old.e4.sprinting==1||old.e4.sync==1;
            const bool native=busy&&s.e4.sprinting>=0&&s.e4.sync>=0;
            const bool liveExit=cleared&&eligible&&!s.e4.queued&&!s.e4.token.pending&&
                s.pose.graph==0&&!s.pose.held&&!s.pose.pending&&d.surface.safe()&&
                old.cell==s.cell&&d.matches(old)&&s.run;
            if(!opt.hold||!cfg.autoResume||(now>=holdUntil&&!native&&!liveExit)){
                end("holdTimeout");blocked=true;inhibit();return;
            }
            if(!eligible){inhibit();return;}
            watchHold=false;renewed=true;start(true);
        }
        if(!key||!queue.get(key).live())return;
        auto stopWaiting=[&](){
            const auto& current=queue.get(key);
            const bool expired=current.state==State::Expired;
            last=current.reason;
            trace(log,cfg,s,d,key,expired?"expired":"cancelled",last);
            // Only a change from an observed native/cleanup wait to a clean
            // sample may create ONE new request from the still-held action.
            watchHold=expired&&heldTransition&&opt.hold&&cfg.autoResume&&!renewed&&
                current.policy.ms>0&&current.attemptFrame==0&&
                now<current.deadline+300000;
            holdUntil=current.deadline+300000;
            blocked=!watchHold;
            if(!watchHold||!eligible){inhibit();return;}
            watchHold=false;renewed=true;start(true);
            if(key)queue.offer(key,sample,true);
        };
        if(!queue.check(key,sample)){stopWaiting();return;}
        const auto& current=queue.get(key);
        if(current.state==State::Ready&&current.attemptFrame<s.frame){
            // Retry only an internal, uncommitted attempt. No retry on a
            // foreign vector, a stale binding, AP veto or external owner.
            const auto skip=prior.speedSkip;
            const bool transient=!prior.unifiedWrite&&
                (!prior.seen||!std::strcmp(skip,"directionPending")||!std::strcmp(skip,"engineAhead")||
                 !std::strcmp(skip,"pendingNative")||!std::strcmp(skip,"notCalled")||
                 !std::strcmp(skip,"sprintGuard")||!std::strcmp(skip,"mappedRelease"));
            if(!transient){end(skip);return;}
            if(!queue.defer(key,sample,"NoCurrentWrite")){stopWaiting();return;}
            trace(log,cfg,s,d,key,"pending","NoCurrentWrite");
        }
        if(!eligible){
            const char* why=waiting?"CleanupPending":busy?"nativeExit":"directionPending";
            const bool first=current.state!=State::Pending||std::strcmp(current.reason,why);
            if(!queue.defer(key,sample,why)){stopWaiting();return;}
            heldTransition=busy||waiting;
            last=why;
            if(first)trace(log,cfg,s,d,key,"pending",why);
            inhibit();return;
        }
        if(queue.offer(key,sample,true)&&current.retries){
            last="revalidated";trace(log,cfg,s,d,key,"retry",last);
        }
    }
};
}
