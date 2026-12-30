#pragma once
#include "Core.h"
#include "DirectionalPace.h"

namespace wof {
// The previous publication is the entire history. No receipt can skip an
// input tick or migrate to a later generation. Only filters commit receipts.
struct SpeedOwnership {
    using Evidence=Result::Evidence;
    static constexpr float angleTolerance=.001f; // radians, actor-local
    static bool closeSpeed(float x,float y){
        return std::isfinite(x)&&std::isfinite(y)&&x>0&&y>0&&
            std::abs(x-y)<=.00025f&&std::abs(x-y)<=.000001f*y;
    }
    static bool eligible(const Snapshot& s){
        if(!(s.speed.active&&s.speed.permitted&&s.speed.ready&&!s.speed.native&&!s.speed.tail&&
             s.ground==1&&s.camera==8&&s.move.dir!=None&&mappedDirection(s.buttons)==s.move.dir&&
             !s.vanilla&&!s.toggled&&!s.resumeAttempt&&!s.requested&&!s.e4.primary&&!s.otherCombatHeld&&
             !externalAnimation(s)&&s.e4.driven==0&&s.e4.sprinting==0&&s.e4.sync==0&&
             s.speed.encumbered==0&&s.speed.injured==0&&!std::strcmp(s.speed.gameplay,"ok")))return false;
        if(s.speed.state==Pace::ADS){
            // An ADS pair has no sprint session. Require a continuous, live
            // ADS hold, including the real zoom branch, with no stance mix.
            return s.speed.ads&&!s.speed.virtualRun&&!s.speed.crouch&&s.weapon==3&&s.gun==6&&
                s.e4.graphAvailable==1&&s.secondaryHeld&&(s.buttons&~31u)==256u&&
                (s.stop==Stop::combat||(s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")))&&
                actorGate(s.flags,s.actions&~(15u<<14)).stop==Stop::ok;
        }
        if(s.speed.state==Pace::Run){
            // A plain Run has a scalar filter write but no virtual sprint
            // receipt, sprint ticket or AP ownership. A retiring WOF upper
            // pose may overlap that write without driving locomotion.
            return s.settingsEnabled&&s.stop==Stop::ok&&s.run&&!s.sprint&&
                !(s.buttons&~15u)&&!s.speed.virtualRun&&!s.speed.ads&&!s.speed.crouch&&
                !s.secondaryHeld&&!s.motion.tail()&&!s.tactical.active&&s.tactical.blend==0&&
                !s.sector.session&&!s.e4.token.pending&&s.e4.graphAvailable==1&&s.e4.camera==0&&
                (s.pose.graph==0||(s.pose.graph==48&&s.pose.held&&s.pose.request&&s.pose.generation))&&
                !s.slide.reserve&&!s.slide.authorized&&!s.slide.id&&s.slide.mask!=1&&
                actorGate(s.flags,s.actions).stop==Stop::ok;
        }
        return s.speed.state==Pace::Sprint&&s.speed.virtualRun&&s.intent()&&s.canSprintAP(s.debit)&&
            (s.buttons&~15u)==16u&&!s.secondaryHeld&&actorGate(s.flags,s.actions).stop==Stop::ok;
    }
    static bool privateTransition(const Snapshot& prev,const Snapshot& s){
        // 0 <-> 5 may be the accepted WOF weapon-graph edge. Never transfer
        // that authority to another weapon, an unaccepted pose or a new pose.
        return s.weapon==3&&s.form&&s.move.dir==prev.move.dir&&prev.pose.sent&&prev.pose.accepted==1&&
            prev.pose.held&&s.pose.held&&prev.pose.request&&prev.pose.request==s.pose.request&&
            prev.pose.generation&&prev.pose.generation==s.pose.generation&&
            ((prev.gun==5&&s.gun==0&&prev.pose.graph==0&&s.pose.graph==0)||
             (prev.gun==0&&s.gun==5&&prev.pose.graph==48&&s.pose.graph==48));
    }
    // A digital rear-diagonal/back transition changes both the raw ray and
    // the pace knot. Prove each grant against the active Run profile. This
    // only admits a pair for the ordinary filter-order and vector tests.
    static bool rearRunEdge(const Snapshot& a,const Snapshot& b,const SpeedOptions& opt){
        if(opt.rearMode!=1||!a.revision||opt.preset!=a.movementPreset||
           !((a.move.dir==B&&rearDiagonal(b.move.dir))||
             (b.move.dir==B&&rearDiagonal(a.move.dir))))return false;
        auto matches=[&](const Snapshot& tick){
            const auto& v=tick.speed;
            const auto keys=mappedAxes(tick.buttons);
            const float direction=DirectionalPace::read(opt,tick).run;
            const float target=opt.target[int(Pace::Run)]*(v.modifier*direction*tick.move.magnitude);
            return tick.move.magnitude>=.95f&&tick.move.magnitude<=1.f&&
                std::abs(wrap(tick.move.angle-tick.actor-std::atan2(keys.x,keys.y)))<=angleTolerance&&
                closeSpeed(v.configured,opt.target[int(Pace::Run)])&&closeSpeed(v.dir,direction)&&
                closeSpeed(v.target,target)&&closeSpeed(v.command,target)&&!tick.pose.pending;
        };
        return matches(a)&&matches(b);
    }
    static const char* link(const Snapshot& s,const Snapshot& prev,const Result& last,Evidence& e,
                            const SpeedOptions& opt){
        const auto& p=last.evidence;
        if(!last.seen||!last.unifiedWrite||!p.write||!p.index||!p.update||
            !std::isfinite(last.after)||last.after<=0)return "noWrite";
        e.priorWrite=p.write;e.priorFrame=prev.frame;e.priorAt=p.at;
        e.priorSpeed=last.after;e.priorAngle=last.local;e.priorRaw=last.controllerSpeed;
        e.priorMultiplier=prev.speed.dir;e.priorSim=prev.clock.simTime;
        const bool ads=s.speed.state==Pace::ADS&&prev.speed.state==Pace::ADS;
        const bool run=s.speed.state==Pace::Run&&prev.speed.state==Pace::Run;
        if(((ads||run)?last.applied:!last.applied)||last.virt||!(last.after>last.before)||
           p.write!=p.index||p.calls!=1||p.earlyCalls!=1)
            return "priorReceipt";
        if(!prev.frame||s.frame!=prev.frame+1||!s.e4.token.generation||
           s.e4.token.generation!=prev.e4.token.generation||(!ads&&!run&&!s.sector.session)||
           s.sector.session!=prev.sector.session)return "session";
        if(!s.player||s.player!=prev.player||!s.cell||s.cell!=prev.cell||
           !s.clock.loaded||s.clock.loaded!=prev.clock.loaded||!s.clock.root||s.clock.root!=prev.clock.root||
           !s.clock.manager||s.clock.manager!=prev.clock.manager||
           (!s.pose.graphKey&&!ads)||s.pose.graphKey!=prev.pose.graphKey)return "object";
        const bool gunChange=s.gun!=prev.gun;
        if(!eligible(s)||!eligible(prev)||s.speed.state!=prev.speed.state||s.weapon!=prev.weapon||
           (gunChange&&(run||!privateTransition(prev,s)))||
           s.form!=prev.form||s.godMode!=prev.godMode)return "state";
        const bool observed=s.clock.damperForm&&s.clock.damperForm==prev.clock.damperForm&&
            closeSpeed(s.clock.damperReference,prev.clock.damperReference);
        e.sectorChanged=s.move.dir!=prev.move.dir;
        e.turn=e.sectorChanged||std::abs(wrap(prev.actor+last.local-prev.move.angle))>angleTolerance;
        if((s.clock.damperForm||prev.clock.damperForm)&&!observed)return "referenceChanged";
        if((ads||run||gunChange||e.turn)&&!observed)return "referenceUnavailable";
        if(run){
            // Continuity is an adjacent pair of ordinary locomotion grants,
            // never the zero sprint session alone. Reconstruct the last
            // actual capped scalar assignment from its original filter input.
            if(s.revision!=prev.revision||s.movementPreset!=prev.movementPreset||
               prev.clock.damperReference>900||
               s.clock.damperReference>900)return "runContext";
            if(e.turn){
                if(!e.sectorChanged||!rearRunEdge(prev,s,opt))return "runContext";
            }else if(!closeSpeed(s.speed.target,prev.speed.target)||
                     !closeSpeed(s.speed.dir,prev.speed.dir))return "runContext";
            if(!(last.controllerSpeed>0&&std::isfinite(last.controllerSpeed)&&last.before>0&&
                 std::abs(wrap(p.rawLocal-last.local))<=angleTolerance&&
                 closeSpeed(last.after,prev.speed.command*std::min(1.f,last.before/last.controllerSpeed))&&
                 (last.before<=last.controllerSpeed*1.05f||(p.bypassed&&p.valid&&p.matched))&&
                 p.movementDt>0&&std::abs(p.movementDt-prev.gameDt)<.00001f&&
                 p.at>=prev.time&&p.at<s.time))return "runReceipt";
        }
        // The scale knot can change across adjacent Sprint sectors even
        // with unchanged settings. Recompute both approved factors before
        // admitting this pair to the usual angle and vector proof below.
        if(!run&&!closeSpeed(s.speed.dir,prev.speed.dir)){
            if(opt.rearMode!=1||ads||!e.sectorChanged||!observed||
               !s.revision||s.revision!=prev.revision||s.movementPreset!=prev.movementPreset||
               s.tactical.active!=prev.tactical.active||s.tactical.blend!=prev.tactical.blend)
                return "input";
            auto matches=[&](const Snapshot& tick){
                const auto gait=DirectionalPace::read(opt,tick);
                return closeSpeed(tick.speed.dir,tick.tactical.active?gait.tactical:gait.sprint);
            };
            if(!matches(s)||!matches(prev))return "input";
        }
        if((s.buttons&~15u)!=(prev.buttons&~15u)||s.sprint!=prev.sprint||
           (s.buttons&3u)==3u||(s.buttons&12u)==12u||
           (prev.buttons&3u)==3u||(prev.buttons&12u)==12u||
           !closeSpeed(s.move.magnitude,prev.move.magnitude)||
           !closeSpeed(s.speed.modifier,prev.speed.modifier))return "input";
        if(e.sectorChanged){
            // Adjacent sectors only. Do not absorb a reversal, a world-space
            // camera correction or a significant change of movement restriction.
            if(((int(s.move.dir)-int(prev.move.dir)+8)%8!=1&&(int(prev.move.dir)-int(s.move.dir)+8)%8!=1)||
               !(std::abs(wrap((s.move.angle-s.actor)-(prev.move.angle-prev.actor)))<=pi/4+angleTolerance))
                return "sharpTurn";
        }
        if(!(s.time>prev.time&&s.time-prev.time<.10&&s.gameDt>0&&s.gameDt<.10f&&
            s.clock.scale>0&&s.clock.scale<=2&&s.clock.scale==prev.clock.scale&&
            s.clock.dampen==prev.clock.dampen&&s.clock.dampen>0&&s.clock.dampen<=1&&
            std::abs(s.clock.realEngineDt*s.clock.scale-s.gameDt)<.00001f))return "clock";
        e.previous=true;
        return "none";
    }
    static void prepare(const Snapshot& s,const Snapshot& prev,const Result& last,
                        Result& r,const Settings& cfg){
        auto& e=r.evidence;
        if(!cfg.recognizeSelfResidual){e.reason="disabled";return;}
        if(externalAnimation(s)||s.stop==Stop::external){
            e.kind=s.e4.driven==1?"ExternalMovementConfirmed":"ExternalMovementGuard";
            e.reason="movementGuard";return;
        }
        e.reason=link(s,prev,last,e,cfg.speed);
        if(e.previous){
            // The indices identify player-specific early and final calls.
            e.index=last.evidence.index+1;
            e.update=last.evidence.update+1;
        }
    }
    static void begin(Result& r,uint64_t update,float dt){
        auto& e=r.evidence;
        // Keep the identity and dt of the first filter receipt. Extra
        // calls still invalidate proof; they must not relabel a past write.
        if(++e.earlyCalls!=1){e.previous=false;e.reason="multipleEarly";return;}
        if(e.previous&&e.update!=update){e.previous=false;e.reason="updateGap";}
        e.update=update;e.movementDt=dt;
    }
    static void arrive(Result& r,uint64_t index,double time,double previousFilter){
        auto& e=r.evidence;
        if(++e.calls!=1)return;
        if(e.previous&&e.index!=index){e.previous=false;e.reason="filterGap";}
        e.index=index;e.at=time;
        if(previousFilter>0)e.intervalMs=(time-previousFilter)*1000;
        if(e.priorAt>0)e.ageMs=(time-e.priorAt)*1000;
    }
    // Called only for incoming > 105% raw, after the normal live gates.
    static bool confirm(const Snapshot& s,Result& r,float incoming,float local){
        auto& e=r.evidence;
        e.detected=true;
        if(!e.previous)return false;
        e.kind="SelfResidualUncertain";
        auto deny=[&](const char* reason){e.reason=reason;return false;};
        const auto dt=e.movementDt, damp=s.clock.dampen;
        if(e.calls!=1||e.earlyCalls!=1||!e.index||!e.update||!(e.ageMs>0&&e.ageMs<100)||e.at<s.time)
            return deny("updateOrder");
        if(!(dt>0&&dt<damp&&dt<.10f&&damp<=1&&std::abs(dt-s.gameDt)<.00001f))
            return deny("dampingClock");
        if(!closeSpeed(r.previousSpeed,e.priorSpeed))return deny("enginePrevious");
        if(!(std::abs(wrap(e.previousAngle-e.priorAngle))<=angleTolerance))return deny("engineAngle");
        if(!closeSpeed(r.controllerSpeed,e.priorRaw)&&
           !(e.sectorChanged&&r.controllerSpeed>=.70f*e.priorRaw&&r.controllerSpeed<=1.43f*e.priorRaw))
            return deny("rawChanged");
        const bool ads=s.speed.state==Pace::ADS;
        const bool measured=s.clock.damperForm&&s.clock.damperReference>0&&s.clock.damperReference<=900;
        const bool vector=measured&&std::isfinite(e.rawLocal);
        if((measured||ads||e.turn)&&!vector)return deny("noRay");
        // 2196089 uses the actor-local previous ray AS STORED, including
        // lag from the previous turn. No rotation by the camera delta.
        const float rawAngle=vector?e.rawLocal:wrap(s.move.angle-s.actor);
        if(!(std::abs(wrap(s.actor+rawAngle-s.move.angle))<=angleTolerance))return deny("rawAngle");
        if(!e.turn&&!(std::abs(wrap(local-rawAngle))<=angleTolerance))return deny("vector");
        const Vec raw=axis(rawAngle),previous=axis(e.previousAngle),actual=axis(local);
        const float x=e.priorSpeed*previous.x,y=e.priorSpeed*previous.y;
        const float dx=r.controllerSpeed*raw.x-x,dy=r.controllerSpeed*raw.y-y;
        const float distance=std::hypot(dx,dy);
        const float step=(vector?std::max(s.clock.damperReference,e.priorSpeed):e.priorSpeed)/damp*dt;
        if(!(distance>step&&step>0&&std::isfinite(distance)))return deny("noResidual");
        e.predictedX=x+dx*(step/distance);e.predictedY=y+dy*(step/distance);
        e.predicted=std::hypot(e.predictedX,e.predictedY);
        if(!(e.predicted>0&&std::isfinite(e.predicted)))return deny("noResidual");
        e.absolute=std::abs(incoming-e.predicted);
        e.relative=e.absolute/e.predicted;
        e.vectorError=std::hypot(e.predictedX-incoming*actual.x,e.predictedY-incoming*actual.y);
        e.degrees=std::abs(wrap(local-std::atan2(e.predictedX,e.predictedY)))*180/pi;
        if(!closeSpeed(incoming,e.predicted)){e.kind="ExternalSpeedUnknown";return deny("magnitude");}
        if(!(e.vectorError<=.00025f&&e.vectorError<=.000001f*e.predicted))return deny("vector");
        e.matched=true;
        if(!(s.speed.command>incoming))return deny("engineAhead");
        e.confidence=ads?"ADSVector":s.speed.state==Pace::Run?"RunVector":
            e.turn?"TurnVector":vector?"CruiseVector":"CruiseLegacy";
        e.valid=true;e.kind="SelfResidualConfirmed";e.reason="none";
        return true;
    }
};
}
