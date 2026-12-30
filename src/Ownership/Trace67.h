#pragma once
#include "MovementDriver.h"
#include <cstdio>
namespace wof::ownership {
// Called on the next input sample, never in the physical write path.
struct Trace67 {
    double sum=0,peak=0;
    int mode=-1;
    unsigned count=0;
    Environment environment=Environment::Loading;
    bool different=false;
    const char* last="none";
    Id lastObserved=0;
    const char* lastBlocked="none";
    template<class Log>
    void observe(Log& log,const Driver& d,const Snapshot& s,const Result& r,const Settings& cfg,bool forced){
        const auto& q=d.receipt;
        if(q.frame==s.frame&&s.slide.keyEdge&&std::strcmp(s.slide.reject,"none"))
            lastBlocked=s.slide.reject;
        if((!cfg.log&&!forced)||(!forced&&(!q.frame||s.frame!=q.frame)))return;
        if(q.frame&&q.frame==lastObserved)return;
        lastObserved=q.frame;
        if(count&&(count>=120||forced||mode!=q.mode)){
            log.log("E67Cost frame=%llu mode=%s n=%u meanUs=%.5f maxUs=%.5f",s.frame,modeName(mode),count,sum/count,peak);
            sum=peak=0;count=0;
        }
        mode=q.mode;sum+=q.us;peak=std::max(peak,q.us);++count;
        const auto& x=s.slide;
        bool changed=environment!=d.surface.state||different!=q.diff()||std::strcmp(last,q.reason);
        environment=d.surface.state;different=q.diff();last=q.reason;
        if(!forced&&!(cfg.ownershipDiff&&q.diff())&&(!cfg.leaseTrace||
           (!changed&&!x.keyEdge&&!x.id&&!q.ap&&s.frame%60&&
             (!std::strcmp(q.event,"retain")||!std::strcmp(q.event,"inspect")||!std::strcmp(q.event,"reject")))))return;
        const auto& e=r.evidence;
        const auto c=d.manager.stats();
        const auto& a=d.travel;
        log.log("E67Lease frame=%llu gen=%u rig=%u mode=%s action=%s env=%s event=%s lease=%llu oldLease=%llu session=%llu resources=%u "
           "owner=%s lower=%s ap=%s legacy=%d allow=%d write=%d diff=%d reason=%s firstWall=%.6f wall=%.6f sim=%.6f "
           "movementMs=%.6f simMs=%.6f realMs=%.6f scale=%.6f graphMs=nan lastWrite=%llu attempts=%llu grants=%llu releases=%llu rejectCount=%llu "
           "inSpeed=%.7f inRad=%.7f outSpeed=%.7f outRad=%.7f prevSpeed=%.7f prevRad=%.7f rawSpeed=%.7f rawRad=%.7f verticalSpeed=%.4f airMs=%.3f "
           "clockGate=%s phase=%s combat=%s buttons=%u along=%.5f lateral=%.5f deviation=%.5f groundNormal=unknown collision=unknown "
           "moveIndex=%llu update=%llu early=%u calls=%u actor=%.6f camera=%.6f world=%.6f pending=%d guard=%s duty=%d costUs=%.3f "
           "predictedDt=%.7f earlyCandidate=%d dispatched=%d filterWhy=%s actualAP=%.4f actionMask=%u actualSlide=%llu forced=%d filterDtPredictionMs=%.6f unscaledMs=%.6f "
           "leaseReason=%s requestId=%llu wallDeltaMs=%.4f minSprint=%.4f sprintAge=%.4f cooldownLeft=%.4f cost=%.4f "
           "singleStep=%d recheck=%d terminalRest=%d admission=%s reservedAP=%d chargedSourceLease=%llu slideDebit=%.4f sprintDebit=%.4f filterActor=%.7f filterX=%.5f filterY=%.5f",
           s.frame,d.epoch,d.rig,modeName(q.mode),name(q.action),name(d.surface.state),q.event,q.id,q.previous,q.session,q.resources,
           q.write?"WOF":d.context.external?"External":"Engine",q.maskDuty?"Cleanup":x.lower&&x.id?"Slide":"Engine",
           q.ap?"WOF":x.apOwner,q.legacy,q.allow,int(q.write),int(q.diff()),q.reason,q.since,s.time,s.clock.simTime,
           e.movementDt*1000.,s.gameDt*1000.,s.dt*1000.,s.clock.scale,q.lastWrite,c.attempts,c.grants,c.releases,c.rejects,
           q.input,q.local,q.output,q.angle,r.previousSpeed,e.previousAngle,r.controllerSpeed,e.rawLocal,d.surface.vertical,d.surface.airMs,
           x.driveTiming67,x.state,x.reloadPending67?"reloadPending":s.gun==4?"reload":s.secondaryHeld?"ADS":s.e4.primary?"fire":"none",
           s.buttons,a.along,a.cross,a.angle,Id(e.index),Id(e.update),unsigned(e.earlyCalls),unsigned(e.calls),s.actor,s.yaw,x.world,
           int(x.reloadPending67),s.guard,int(q.maskDuty),q.us,x.predictedFilterDt67,int(x.earlyDispatch67),int(x.sent),x.reject,x.debit,s.combatButtons,x.id,int(forced),x.predictedFilterDt67*1000.,s.clock.realEngineDt*1000.,
           q.leaseReason,x.keyEdge?Id(s.frame):Id(x.id),q.wallDeltaMs,x.minSprint67a,x.sprintAge67a,x.cooldownLeft67a,x.cost67a,
           int(x.singleStep67a),int(x.recheck67a),int(x.terminalRest67a),s.admission,
           int(q.ap),q.ap?q.previous:Id(0),x.debit,s.debit,x.filterActor67a,x.filterX67a,x.filterY67a);
    }
    template<size_t N>
    void panel(char(&text)[N],const Driver& d,const Snapshot& s,bool kr=false,const char* body="?",double gain=nanf32)const{
        const auto& q=d.receipt;
        const auto& x=s.slide;
        std::snprintf(text,N,kr?
           "WOF %s | %s %s | XY %s Z Engine | %s #%llu | %s %.0f%% %.1fm %.1f° | ADS %d | AP %s | 하체 %s | %s / %s | 최근 거절 %s | 신체 %s %.0f%%":
           "WOF %s | %s %s | XY %s Z Engine | %s #%llu | %s %.0f%% %.1fm %.1fdeg | ADS %d | AP %s | lower %s | %s / %s | last reject %s | body %s %.0f%%",
           modeName(q.mode),name(q.action),name(d.surface.state),q.write?"WOF":d.context.external?"External":"Engine",
           s.unifiedGraph?"Unified":"Legacy",q.id,x.id?x.state:x.gate,100.*x.progress,x.distance/SlideOptions::unitsPerMeter,
           d.travel.angle,int(s.secondaryHeld),q.ap?"WOF":x.apOwner,q.maskDuty?"Cleanup":x.lower&&x.id?"Slide":"Engine",
           std::strcmp(q.reason,"none")?q.reason:d.lastLoss,d.recovery,lastBlocked,body,gain*100.);
    }
};
}
