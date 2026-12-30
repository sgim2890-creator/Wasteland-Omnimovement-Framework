#pragma once
#include "SlideWitness.h"

namespace wof {
// Input thread only. The filter may run later on the same update. Inspect
// only its completed receipt (old), never the current permission, as proof.
struct ControlTrace66a {
    const char* state="Uninitialized";
    const char* first="none";
    uint64_t healthy=0,rayFrame=0,raySession=0;
    bool deviating=false;
    U generation=0;
    double since=0;
    struct Cost {
        double sum=0,peak=0;
        unsigned count=0;
        void add(double us){if(us>=0&&std::isfinite(us)){sum+=us;peak=std::max(peak,us);++count;}}
        double mean()const{return count?sum/count:0;}
    } gate,filter,hud,settings;
    double next=0;
    void reset(U gen,double time){*this={};generation=gen;next=time+3.;since=time;}
    template<class Log>
    void observe(Log& log,const Snapshot& old,const Result& receipt){
        if(!old.frame||generation!=old.e4.token.generation)return;
        const auto& x=old.slide;
        const auto drive=SlideDrive::read(old);
        // XY captured on this update follows the preceding filter receipt.
        // It cannot distinguish collision, animation root motion or other later consumers.
        const bool follow=raySession&&raySession==x.id&&rayFrame+1==old.frame;
        const bool measurable=follow&&x.actual>=80&&std::isfinite(x.error);
        if(measurable&&((!deviating&&x.error>8)||(deviating&&x.error<5))){
            deviating=!deviating;
            log.log("E66aTrajectory frame=%llu writeFrame=%llu session=%llu wall=%.6f state=%s error=%.4f actual=%.3f worldDeg=%.4f entryDeg=%.4f along=%.3f cross=%.3f slope=%.4f collision=%d buttons=%u camera=%.5f actor=%.5f",
                old.frame,rayFrame,x.id,old.time,deviating?"diverged":"aligned",x.error,x.actual,
                x.actualAngle,x.entryAngle,x.along,x.cross,old.speed.slope,x.collision,old.buttons,old.yaw,old.actor);
        }
        if(!measurable)deviating=false;
        raySession=x.write?x.id:0;
        rayFrame=old.frame;
        const bool revoked=x.authorized&&!x.write;
        const bool external=drive.external()||externalAnimation(old);
        const char* phase=external?"ExternalOwned":x.cleanupID?"CleanupPending":
            x.write?"Active":revoked?"Suspended":x.off||std::strcmp(x.exit,"none")?"Exiting":
            x.id?(x.authorized?"Authorized":x.dispatch||x.sent?"Entering":x.state):
            x.mask==1?"Unattributed":x.proof?"Ready":x.providerVerified?"Recovering":"Invalidated";
        const bool ready=x.proof&&!external&&drive.clear()&&!revoked&&!x.cleanupID&&
            (x.write||(!x.reserve&&x.mask==0));
        const char* guard=std::strcmp(x.reject,"none")?x.reject:
            revoked?(receipt.seen?receipt.speedSkip:receipt.failure):std::strcmp(x.exit,"none")?x.exit:
            std::strcmp(x.cancel,"none")?x.cancel:external?"external":x.gateCause;
        if(!ready&&!std::strcmp(first,"none")&&guard&&std::strcmp(guard,"none"))first=guard;
        const bool change=std::strcmp(phase,state)!=0;
        if(change||x.physicalEdge||revoked){
            log.log("E66aOwner frame=%llu gen=%u wall=%.6f sim=%.6f from=%s to=%s ageMs=%.2f session=%llu cleanup=%llu input=%d verified=%d permit=%d write=%d owner=%s animation=%s ap=%s mask=%d priorHealthy=%llu guard=%s first=%s recovery=%s filter=%llu calls=%u accept=%d actorBlocks=%d prevReq=%d postReq=%d withdrawal=%s",
                old.frame,generation,old.time,old.clock.simTime,state,phase,
                std::max(0.,(old.time-since)*1000),x.id,x.cleanupID,int(x.physicalEdge),
                int(x.proof),int(x.authorized),int(x.write),x.owner,x.animation,x.apOwner,
                x.mask,healthy,guard?guard:"unknown",first,x.recovery,receipt.evidence.update,
                unsigned(receipt.evidence.calls),x.accepted,x.actorBlockFlags,old.beforeRequest,old.afterRequest,old.admission);
        }
        if(change){state=phase;since=old.time;}
        if(ready){healthy=old.frame;first="none";}
        if(x.filterCostUs>=0)filter.add(x.filterCostUs);
        if(old.time>=next){
            log.log("E66aBudget frame=%llu gateN=%u gateMeanUs=%.4f gateMaxUs=%.4f filterN=%u filterMeanUs=%.4f filterMaxUs=%.4f hudN=%u hudMeanUs=%.4f hudMaxUs=%.4f pollN=%u pollMeanUs=%.4f pollMaxUs=%.4f",
                old.frame,gate.count,gate.mean(),gate.peak,filter.count,filter.mean(),filter.peak,
                hud.count,hud.mean(),hud.peak,settings.count,settings.mean(),settings.peak);
            gate={};filter={};hud={};settings={};next=old.time+3.;
        }
    }
};
}

