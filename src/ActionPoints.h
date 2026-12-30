#pragma once
#include "Core.h"

namespace wof {
// One input-thread settlement per confirmed E2 output. No queued costs,
// timers that tick in menus, or AP writes from the movement filter.
// Extremely high Endurance can take the engine's cost expression
// below zero. A finite free interval must not grant AP or signal a
// missing function. Invalid input and failed quotes still return NaN.
inline float nonnegativeSprintCost(float cost){
    return std::isfinite(cost)?std::max(0.f,cost):nanf32;
}
constexpr int tgmFlag(unsigned char observed){return observed<=1?int(observed):-1;}
static_assert(tgmFlag(0)==0&&tgmFlag(1)==1&&tgmFlag(2)==-1&&tgmFlag(255)==-1);
struct ActionPoints {
    // Releasing the mapped Sprint action rearms a depleted hold. This also
    // bounds a continuous sprint if another system regenerates AP in motion.
    bool locked=false;
    float remaining=nanf32;
    double yieldUntil=0;
    uint64_t settled=0;
    // Evidence for a new interval only. Nothing here can reissue an old
    // charge. Elapsed game time, not a count of frames, bounds exposure.
    double unconfirmed=0,blockedFrom=0,recheckAt=0;
    unsigned pauses=0;

    static void verifyPrevious(Snapshot& s,const Snapshot& old){
        if(!(old.charge>0&&std::isfinite(old.e4.debitBefore)&&
             std::isfinite(old.e4.debitAfter)&&std::isfinite(s.ap)))return;
        auto& a=s.e4;
        a.apVerifiedFrame=old.frame;
        a.apNext=s.ap;
        a.apDelta=s.ap-old.e4.debitBefore;
        // This is a signed observation, not proof that the engine regenerated
        // AP or that any particular system changed it.
        a.apRecovery=s.ap-old.e4.debitAfter;
        a.apVerification=old.debit>0?"Confirmed":"Unconfirmed";
    }
    void clearFault(){
        unconfirmed=blockedFrom=recheckAt=0;pauses=0;
    }
    void pause(Snapshot& s,const char* why){
        // A fresh confirmed output, never a queued bill, may be evaluated
        // after 250 ms. Further no-op probes back off to 500 ms then 1 s.
        pauses=std::min(3u,pauses+1);
        blockedFrom=s.time;
        recheckAt=s.time+(pauses==1?.25:pauses==2?.5:1.);
        s.stop=Stop::limited;s.guard=s.e4.apBlocked=why;
    }

    static bool candidate(const Snapshot& s,const Settings& cfg){
        return s.intent()&&s.managedRun()&&e2Direction(s,cfg)&&
            !s.vanilla&&!nativeGraph(s)&&!s.toggled&&!s.requested&&!s.resumeAttempt&&
            !s.motion.tail()&&!s.sneakEdge&&!s.jumpEdge&&!(s.buttons&(64|128|256))&&
            !s.secondaryHeld&&!s.otherCombatHeld&&!s.e4.primary&&s.graphDriven!=1&&s.e4.driven!=1&&
            actorGate(s.flags,s.actions).stop==Stop::ok;
    }
    // quote(player, gameDt) returns the validated perk-adjusted engine cost
    // or NaN on failure. debit(player, amount) must recheck current ownership,
    // then report the measured change. s.ap remains the pre-settlement sample.
    template<class Quote,class Debit>
    const char* update(Snapshot& s,const Snapshot& old,const Result& r,bool same,
                       const Settings& cfg,bool enabled,float multiplier,Quote quote,Debit debit){
        if(!enabled||!cfg.enabled||cfg.mode!=Backend::E2||cfg.forwardMode==ForwardMode::Observation){
            *this={};return "disabled";
        }
        // No settlement across either edge of TGM. A verified active
        // state also clears an earlier depletion or no-receipt latch.
        if(s.godMode==1||old.godMode==1)*this={};
        if(!s.player||s.player!=old.player||!s.cell||s.cell!=old.cell||
           s.camera!=8||s.stop==Stop::menu||s.stop==Stop::loading||s.stop==Stop::controls){
            // Invalidate all pending measurements on a streamed cell change.
            // Keep only the depleted-key latch for the same player and hold.
            const bool exhausted=locked&&s.sprint&&old.sprint&&s.player&&s.player==old.player&&
                s.cell&&old.cell&&s.cell!=old.cell&&s.camera==8&&old.camera==8&&
                (s.stop==Stop::cell||s.stop==Stop::exhausted);
            *this={};locked=exhausted;
            return "none";
        }
        auto& a=s.e4;
        const bool linked=old.godMode!=1&&s.godMode!=1&&same&&old.frame&&s.frame==old.frame+1&&old.form==s.form&&
            old.weapon==s.weapon&&old.camera==8&&s.time>old.time&&s.time-old.time<.12;
        if(linked)verifyPrevious(s,old);
        if(!s.sprint){locked=false;remaining=nanf32;clearFault();}
        // An ordered physical release re-arms the release latch only.
        // Never reset debt, verification cooldown or the observed AP pool.
        if(s.sprintRenewed&&locked&&s.canSprintAP()){locked=false;remaining=nanf32;}
        if(s.vanilla||nativeGraph(s)||s.external!=Yield::none||s.graphDriven==1||a.driven==1||s.stop==Stop::external){
            clearFault();
            a.apResult="BlockedByExternalSystem";
            a.apBlocked=s.vanilla?"vanillaState":nativeGraph(s)?"nativeGraph":"externalState";
            return a.apBlocked;
        }
        if(!s.sprint)return "none";
        if(s.godMode==1){
            if(!candidate(s,cfg))return "none";
            a.apResult="GodMode";
            return "godMode";
        }
        if(std::isfinite(s.ap)&&s.ap<=0)locked=true;
        if(locked&&cfg.recoverAP&&s.ap>=10.f&&s.stop==Stop::ok&&s.ap>old.ap){
            // A genuine recovery from low AP, not a flat pool under a free effect.
            locked=false;remaining=nanf32;clearFault();
        }
        if(locked){
            if(s.stop==Stop::ok){s.stop=Stop::exhausted;s.guard="apReleaseRequired";}
            a.apResult="InsufficientAP";a.apBlocked="apReleaseRequired";
            return "exhausted";
        }
        if(!linked||!candidate(s,cfg)){
            clearFault();
            return "none";
        }
        if(recheckAt>0){
            a.apBlockMs=float(1000.*std::max(0.,s.time-blockedFrom));
            if(s.time<recheckAt){
                s.stop=Stop::limited;s.guard=a.apBlocked="apVerificationCooldown";
                a.apResult="Unconfirmed";
                return "cooldown";
            }
            recheckAt=0;
        }
        if(!candidate(old,cfg)||!r.seen||!r.applied||r.virt||
           !(r.before>0&&(r.after>r.before||(r.unifiedWrite&&old.speed.requestedReduction&&r.after>0))&&std::isfinite(r.after)))return "none";
        if(old.frame<=settled){a.apDuplicatePrevented=true;return "duplicate";}
        settled=old.frame; // Any rejected interval is discarded, never retried.
        if(!(s.gameDt>0&&s.gameDt<=.15f))return "clockGap";
        // A drop beyond our own previous debit is ambiguous. Skip this interval
        // and a short quiet window. It does not establish which mod spent AP.
        if(!(old.debit>=0&&std::isfinite(old.debit))||s.ap<old.ap-old.debit-.0001f)
            yieldUntil=s.time+.20;
        if(s.time<yieldUntil){
            a.apResult="BlockedByExternalSystem";a.apBlocked="unknownDrop";
            return "unknownDrop";
        }
        const float distance=std::hypot(s.pos.x-old.pos.x,s.pos.y-old.pos.y);
        if(!(distance>.001f&&std::isfinite(distance)))return "noDisplacement";
        if(!(multiplier>0&&std::isfinite(multiplier))){
            a.apResult="ActualFailure";a.apFailure="invalidMultiplier";
            pause(s,a.apFailure);return a.apFailure;
        }
        const float quoted=quote(s.player,s.gameDt);
        const float due=quoted*multiplier;
        if(s.clock.apTrace){
            s.cost.quote=quoted;s.cost.final=due;
            if(!std::isfinite(due)||due<0)s.cost.reason="invalidQuote";
            else if(due>0)s.cost.reason="paidQuote";
            else if(quoted>0)s.cost.reason="underflow";
            else if(s.cost.before<0)s.cost.reason="negativeEngineQuote";
            else if(s.cost.before==0&&s.cost.after==0)s.cost.reason="zeroEngineQuote";
            else if(s.cost.before>0&&s.cost.after<=0)s.cost.reason="perkStage";
            else s.cost.reason="zeroUnattributed";
        }
        if(!(due>=0&&std::isfinite(due))||(due==0&&quoted>0)){
            a.apResult="ActualFailure";a.apFailure="costUnavailable";
            pause(s,"apCostUnknown");return a.apFailure;
        }
        if(!due){clearFault();a.apResult="FreeCost";return "freeCost";}
        // A failed low-AP attempt must not pin a new hold to that low
        // reading. Only actual receipts initialize/decrease the budget.
        const float available=std::isfinite(remaining)?std::min(remaining,s.ap):s.ap;
        s.charge=std::min(due,available);
        const float paid=debit(s.player,s.charge);
        if(!(paid>0&&std::isfinite(paid))){
            if(!std::strcmp(a.apFailure,"godModeEdge")){
                *this={};s.godMode=1;s.charge=0;a.apResult="GodModeEdge";
                return "godModeEdge";
            }
            if(!std::strcmp(a.apFailure,"interveningDrop")){
                yieldUntil=s.time+.20;
                a.apResult="BlockedByExternalSystem";a.apBlocked=a.apFailure;
                return "unknownDrop";
            }
            if(!std::isfinite(a.debitBefore)||!std::isfinite(a.debitAfter)||paid!=0){
                a.apResult="ActualFailure";
                if(!std::strcmp(a.apFailure,"none"))
                    a.apFailure=std::isfinite(a.debitBefore)?"invalidReceipt":"debitNotIssued";
                pause(s,"apCallUnavailable");
                return "debitFailure";
            }
            // A real call returned a flat/increased reading. Do not infer
            // exhaustion or repeat the request. Keep checking new intervals.
            a.apResult="Pending";a.apFailure="noImmediateDrop";
            unconfirmed+=s.gameDt;
            if(unconfirmed>=.25||pauses)pause(s,"apUnconfirmedWindow");
            return "debitUnconfirmed";
        }
        a.apResult="Confirmed";
        a.apAutomatic=unconfirmed>0||pauses;
        clearFault();
        s.debit=paid;
        remaining=std::max(0.f,available-paid);
        if(remaining<=.0001f){
            locked=true;s.stop=Stop::exhausted;
            s.guard=s.ap-paid<=.0001f?"apEmpty":"apHoldBudget";
            a.apBlocked=s.guard;
        }
        return "WOF";
    }
};
}
