#pragma once
#include "CameraOutput.h"
#include "DynamicCamera.h"
#include <array>

namespace wof::camera7 {
// Match receipts by sequence and identity, not by the order of input and
// placement callbacks. The journal may miss updates; never fill gaps with
// the newest request. All fields are copied, no scene object is retained.
struct CameraTrace {
    struct Ticket {
        std::uint64_t frame{},generation{};
        Sample sample{};
        Demand demand{};
        double actor{},pitch{};
        int strength{};
    };
    std::array<Ticket,16> history{};
    std::uint64_t last=0;
    int priorLevel=-1;
    unsigned lastMask=~0u;
    const char* lastProvider="";
    const char* reason="startup";
    unsigned matched=0,accepted=0,dropped=0;
    void submitTicket(const Ticket& t){history[t.frame%history.size()]=t;}
    template<class Log>
    void read(Log& log,const Receipt& r,bool detail){
        if(!r.update||r.update<=last)return;
        if(last&&r.update>last+1)dropped+=unsigned(r.update-last-1);
        last=r.update;
        if(lastMask!=r.providerMask||std::strcmp(lastProvider,r.providerState)){
            lastMask=r.providerMask;lastProvider=r.providerState;
            log.log("E71Provider frame=%llu update=%llu mask=%u state=%s updateOwner=%s rotationGetter=%s translationGetter=%s rotationUpdate=%s placement=%s stable=%u",
                r.frame,r.update,r.providerMask,r.providerState,
                r.owners[0],r.owners[1],r.owners[2],r.owners[3],
                (r.providerMask&16)?"changed":"intact",r.stable);
        }
        const auto& t=history[r.frame%history.size()];
        if(!r.frame||t.frame!=r.frame||t.generation!=r.generation){
            if(detail||r.proof)log.log("E71Unmatched frame=%llu update=%llu generation=%llu reason=noTicket",
                r.frame,r.update,r.generation);
            return;
        }
        ++matched;
        if(r.accepted)++accepted;
        const bool record=detail||r.proof||std::strcmp(reason,r.reason)||priorLevel!=r.level;
        reason=r.reason;priorLevel=r.level;
        const auto& p=t.demand.gun;
        if(p.count||(detail&&p.active))
            log.log("E75Gun frame=%llu update=%llu form=%08X kind=%u spent=%u intervalMs=%.3f ageMs=%.3f ads=%d weight=%.3f back=%.4f rise=%.4f side=%.4f rollPreview=%.4f anchor=%.6f pitchSin=%.6f lift=%.4f dx=%.4f dy=%.4f dz=%.4f worldZ=%.4f limit=%d accepted=%d reason=%s",
                r.frame,r.update,t.sample.weaponForm,p.kind,p.count,p.interval*1000,p.age*1000,
                int(t.sample.ads),t.sample.mass,p.back,p.rise,p.side,p.roll,p.anchor,r.sinPitch,
                r.gunLift,r.gunX,r.gunY,r.gunZ,r.gunWorldZ,int(r.limited),int(r.accepted),r.reason);
        if(!record)return;
        const auto& s=t.sample;
        const auto& d=t.demand;
        const double unknown=Point::unknown;
        if(detail&&!r.proof&&r.level>=3&&(r.goal.valid||r.fadeGain<1.f))
            log.log("E8Shoulder frame=%llu update=%llu generation=%llu weapon=%08X aim=%d returning=%d side=%d paired=%d preGap=%.4f fade=%.4f legacyX=%.4f appliedX=%.4f pivotX=%.4f eyeX=%.4f sweepGap=%.4f translated=%d headU=%.5f shoulderU=%.5f weaponU=%.5f reticle=Unknown",
                r.frame,r.update,r.generation,s.weaponForm,int(r.goal.aim),int(r.goal.retiring),d.shoulder,
                int(r.pairedShoulder),r.beforeGap,r.fadeGain,r.legacyX,r.x,r.pivotX,r.eyeX,
                r.observed?r.collision:unknown,int(r.translatedRay),r.projection.head.x,r.projection.shoulder.x,r.projection.weapon.x);
        if(detail||r.proof){
            if(detail&&!r.proof){
                const auto& b=d.skeletal;
                log.log("E74Motion frame=%llu update=%llu look=%d mode=%d pct=%d massLife=%.4f raw=%.4f,%.4f,%.4f micro=%.4f,%.4f contact=%d phase=%.4f hit=%.4f pulse=%.4f boneMask=%u reset=%u boneShift=%.5f,%.5f,%.5f boneRollPreview=%.4f continuous=%d",
                    r.frame,r.update,d.look,d.group,t.strength,d.massLife,d.rawX,d.rawY,d.rawZ,
                    d.microX,d.microZ,d.contact,d.footPhase,d.hit,d.pulse,b.mask,b.reset,
                    b.shift.x,b.shift.y,b.shift.z,b.roll,int(r.goal.continuous));
                if(b.mask||b.reset){
                    log.log("E74Bone frame=%llu update=%llu raw=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f rotation=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f drive=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f filtered=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f",
                        r.frame,r.update,b.raw[0],b.raw[1],b.raw[2],b.raw[3],b.raw[4],b.raw[5],
                        b.angle[0],b.angle[1],b.angle[2],b.angle[3],b.angle[4],b.angle[5],
                        b.drive[0],b.drive[1],b.drive[2],b.drive[3],b.drive[4],b.drive[5],
                        b.filtered[0],b.filtered[1],b.filtered[2],b.filtered[3],b.filtered[4],b.filtered[5]);
                }
            }
            const auto side=r.forwardValid?std::atan2(double(r.forward.x),double(r.forward.y)):unknown;
            log.log("E72Studio frame=%llu update=%llu generation=%llu pct=%d shoulder=%d refArm=%.4f span=%.3f t90=%.4f base=%.3f,%.3f,%.3f lag=%.3f,%.3f rhythm=%.4f hz=%.3f slide=%.4f landing=%.4f class=%d massGain=%.3f saturated=%d desiredRoll=%.4f rollApplied=Unknown fovTarget=%.4f fovAdded=%.4f fovSeq=%llu calls=%llu fovState=%s nativeArm=%.4f viewFov=%.4f aspect=%.5f pelvis=%.4f clearance=%.3f lensTan=%.5f cameraHeading=%.6f actorYaw=%.6f weaponHeading=Unknown reticle=Unknown",
                r.frame,r.update,r.generation,t.strength,d.shoulder,d.refArm,d.span,d.t90,
                d.baseX,d.baseY,d.baseZ,d.lateral,d.longitudinal,d.rhythm,d.bobHz,d.slideZ,d.landing,
                s.weaponClass,d.massFactor,int(d.saturated),d.rollDeg,d.fovDelta,r.fovApplied,
                r.fovUpdate,r.fovCalls,r.fovStatus,r.distance,r.fov,s.aspect,s.hasPelvis?s.pelvisZ:unknown,d.clearance,s.projectedTan>0?s.projectedTan:unknown,side,t.actor);
        }
        log.log("E71Camera frame=%llu update=%llu time=%.6f generation=%llu proof=%llu phase=%u state=%d owner=%s route=placementC hook=1 called=%d level=%d preset=%d reason=%s accepted=%d restored=%d separated=%d observed=%d limited=%d external=%d worldMatched=%d collision=%.5f actor=%.6f yaw=%.6f pitch=%.6f roll=Unknown vx=%.3f vy=%.3f ax=%.3f ay=%.3f mass=%.3f ads=%d slide=%d base=%.5f,%.5f,%.5f target=%.5f,%.5f,%.5f command=%.5f,%.5f,%.5f applied=%.5f,%.5f,%.5f pre=%.5f,%.5f,%.5f world=%.5f,%.5f,%.5f camUs=%.4f",
            r.frame,r.update,s.wall,r.generation,r.proof,r.phase,r.state,
            r.external?"external":r.accepted?"WOF":"native",int(r.called),r.level,t.strength,r.reason,
            int(r.accepted),int(r.restored),int(r.separated),int(r.observed),int(r.limited),int(r.external),
            int(r.worldMatched),r.observed?r.collision:unknown,t.actor,s.yaw,t.pitch,s.vx,s.vy,s.ax,s.ay,
            s.mass,int(s.ads),int(s.sliding),r.level>=2?r.bx:unknown,r.level>=2?r.by:unknown,r.level>=2?r.bz:unknown,
            d.tx,d.ty,d.tz,d.x,d.y,d.z,r.x,r.y,r.z,r.observed?r.px:unknown,r.observed?r.py:unknown,r.observed?r.pz:unknown,
            r.observed?r.fx:unknown,r.observed?r.fy:unknown,r.observed?r.fz:unknown,r.costUs);
#define WOF71_POINT(v) r.v.x,r.v.y,r.v.z
        log.log("E71Probe frame=%llu update=%llu generation=%llu proof=%llu phase=%u preWorld=%.6f,%.6f,%.6f postWorld=%.6f,%.6f,%.6f observedDelta=%.6f,%.6f,%.6f requestedWorldDelta=%.6f,%.6f,%.6f immediate=%.6f,%.6f,%.6f forward=%.7f,%.7f,%.7f lens=%.6f,%.6f,%.6f lensForward=%.7f,%.7f,%.7f localBefore=%.5f,%.5f,%.5f localAfter=%.5f,%.5f,%.5f nextFrame=%llu nextUpdate=%llu nextLevel=%d nextValid=%d nextWorld=%.6f,%.6f,%.6f preValid=%d postValid=%d forwardValid=%d hasLens=%d hasObject=%d fieldValid=%d shoulderGoal=%.5f,%.5f,%.5f rootOffset=%.5f,%.5f,%.5f sideBlend=%.5f,%.5f,%.5f targetZoom=%.5f zoom=%.5f height=%.5f savedZoom=%.5f pitchZoom=%.5f",
            r.frame,r.update,r.generation,r.proof,r.phase,WOF71_POINT(preWorld),WOF71_POINT(postWorld),
            WOF71_POINT(delta),WOF71_POINT(requestedWorld),WOF71_POINT(immediate),WOF71_POINT(forward),
            WOF71_POINT(lensWorld),WOF71_POINT(lensForward),WOF71_POINT(localBefore),WOF71_POINT(localAfter),
            r.nextFrame,r.nextUpdate,r.nextLevel,int(r.nextValid),WOF71_POINT(nextWorld),int(r.preValid),
            int(r.postValid),int(r.forwardValid),int(r.hasLens),int(r.hasCameraObject),int(r.fieldValid),
            WOF71_POINT(targetShoulder),WOF71_POINT(rootOffset),WOF71_POINT(sideBlend),
            r.targetZoom,r.currentZoom,r.cameraHeight,r.savedZoom,r.pitchZoom);
#undef WOF71_POINT
    }
};
}
