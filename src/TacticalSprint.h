#pragma once
#include "Core.h"
#include "Ownership/InputBuffer.h"

namespace wof {
// A modifier of an existing sprint, never an input, movement or animation owner.
// Sample once on the input producer, after AP/animation and before speed selection.
class TacticalSprint {
    double remaining=0, cooldown=0;
    intentbuf::Gesture gesture{};
    intentbuf::Key request{};
    double blend=0, rampFrom=0, rampElapsed=0;
    uint64_t session=0;
    bool keyHeld=false,bindChanged=false;

    static bool allowed(const Snapshot& s){
        const auto& v=s.speed;
        return s.player&&s.cell&&s.camera==8&&s.ground==1&&s.stop==Stop::ok&&
            s.canSprintAP(s.debit)&&actorGate(s.flags,s.actions).stop==Stop::ok&&
            !externalAnimation(s)&&!s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&
            !(s.buttons&(64u|128u|256u))&&s.e4.driven==0&&s.e4.sync==0&&
            s.e4.sprinting>=0&&s.e4.camera<=0&&!s.requested&&!s.resumeAttempt&&
            v.encumbered==0&&v.injured==0&&!std::strcmp(v.gameplay,"ok")&&
            v.modifier>=.5f&&v.modifier<=1.5f;
    }

    void changeRamp(){rampFrom=blend;rampElapsed=0;}
    void ramp(double dt,float ms){
        rampElapsed+=dt;
        const double x=ms>0?std::min(1.,rampElapsed*1000./ms):1.;
        blend=std::lerp(rampFrom,remaining>0?1.:0.,x*x*(3.-2.*x));
    }

public:
    intentbuf::Key intentKey()const{return request;}
    void abortUnwritten(){remaining=blend=0;session=0;request={};}
    // No resets of live timers or held keys on an unrelated menu edit.
    void reconfigure(const Settings& from,const Settings& to){
        const auto& a=from.tactical;
        const auto& b=to.tactical;
        if(a.activation!=b.activation||a.hotkey!=b.hotkey||a.enabled!=b.enabled||
           from.enabled!=to.enabled||from.speed.enabled!=to.speed.enabled){
            bindChanged=true;
            gesture={};
            if(!remaining&&!blend)session=0;
        }
    }
    void update(Snapshot& s,const Snapshot& old,bool same,const Settings& cfg,
                bool sprintPressed,bool hotkeyHeld,intentbuf::InputBufferManager& buffer,
                const ownership::Binding& binding,bool renewed=false,bool paired=false){
        auto& out=s.tactical;
        out={};
        const auto& opt=cfg.tactical;
        const bool hotEdge=hotkeyHeld&&!keyHeld&&!bindChanged;
        if(bindChanged){buffer.cancel(request,"reconfigured");request={};}
        bindChanged=false;
        keyHeld=hotkeyHeld;
        const bool clock=s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.12&&
            s.gameDt>0&&s.gameDt<.12f&&s.stop!=Stop::menu&&s.stop!=Stop::loading;
        const double dt=clock?s.gameDt:0.;
        cooldown=std::max(0.,cooldown-dt);
        auto cancel=[&](const char* why){
            if(remaining>0)cooldown=opt.cooldown;
            remaining=blend=0;session=0;gesture={};
            buffer.cancel(request,why);request={};
            out.cooldown=float(cooldown);out.reason=why;
        };
        if(!opt.enabled||!cfg.enabled||!cfg.speed.enabled||cfg.mode!=Backend::E2||
           cfg.backOnly||cfg.forwardMode!=ForwardMode::FullWOFForward)return cancel("disabled");
        if(!same||!clock||s.player!=old.player||s.cell!=old.cell||s.form!=old.form||
           s.weapon!=old.weapon||s.clock.manager!=old.clock.manager||
           s.clock.root!=old.clock.root||s.clock.loaded!=old.clock.loaded||
           s.e4.token.generation!=old.e4.token.generation)
            return cancel("context");
        if(!allowed(s))return cancel(s.stop==Stop::ok?"restricted":stops[int(s.stop)]);

        const auto& t=s.e4.token;
        const bool owned=t.id&&t.proof&&!std::strcmp(t.owner,"WOF");
        const bool native=s.vanilla||s.e4.sprinting!=0;
        if(native&&!owned)return cancel("externalSprint");
        const bool pressed=sprintPressed&&s.sprint&&(!old.sprint||renewed);
        const auto now=intentbuf::micros(s.time);
        const intentbuf::Sample signal{binding,s.frame,s.frame,now,s.clock.simTime,s.sprint,
            mappedDirection(s.buttons)!=None&&s.move.dir!=None};
        if(gesture.tap>=0&&now-gesture.tap>intentbuf::Tick(opt.windowMs)*1000)gesture.tap=-1;
        bool trigger=false;
        if(!remaining&&!cooldown){
            if(opt.activation==0&&pressed){
                trigger=gesture.observe(intentbuf::Trigger::DoubleTap,{true,false,true},now,opt.windowMs);
                if(paired){trigger=true;gesture={};}
            }else if(opt.activation==1&&opt.hotkey>0)trigger=hotEdge;
        }
        // A first tap must survive its own release. It never delays or
        // requests ordinary sprint, nor can it extend the current session.
        if(!s.sprint||!(s.buttons&16u)||mappedDirection(s.buttons)==None||
           s.move.dir==None){
            if(remaining||blend||buffer.get(request).live())return cancel("released");
            out.cooldown=float(cooldown);
            out.reason=gesture.tap>=0?"firstTap":cooldown>0?"cooldown":"inactive";
            return;
        }
        if(!s.speed.ready||!s.intent()||!std::isfinite(s.move.angle)||
           mappedDirection(s.buttons)!=s.move.dir||s.motion.tail()||
           (!cfg.omnidirectional&&s.move.dir!=F)||!s.sector.session||
           (session&&s.sector.session!=session))return cancel("intent");

        // The native graph can lead its actor by one tick and outlive a
        // direction change. Keep time during this WOF-owned handoff only.
        // Never turn a pending engine start into a virtual speed grant.
        const bool grant=native?(s.vanilla&&s.e4.sprinting==1&&s.move.dir==F&&
            !t.pending&&s.pose.graph!=48):(!s.toggled&&s.managedRun()&&e2Direction(s,cfg));
        if(!grant&&!owned&&!(s.toggled&&pressed&&!native))return cancel("unowned");
        if(trigger){
            // B/L/R in the E4.6a trace had one toggled tick at the edge
            // (1999/2644/3388). Revalidate the actual sprint on the next tick.
            const int window=cfg.ownershipMode==3?(cfg.reentry.enabled?cfg.reentry.tacticalMs:0):(owned?400:120);
            request=buffer.submit(ownership::Action::TacticalSprint,{window,2,1},signal,s.sector.session);
            if(!request)return cancel("invalidTrigger");
            session=s.sector.session;
        }
        const float in=cfg.dynamics.active()&&cfg.dynamics.acceleration?opt.inMs:0;
        const float outMs=cfg.dynamics.active()&&cfg.dynamics.deceleration?opt.outMs:0;
        bool expired=false;
        if(remaining>0){
            const double step=std::min(remaining,dt);
            ramp(step,in);
            remaining-=step;
            if(remaining<=1e-7){
                remaining=0;expired=true;changeRamp();
                cooldown=std::max(0.,double(opt.cooldown)-(dt-step));
                ramp(dt-step,outMs);
            }
        }else if(blend>0)ramp(dt,outMs);
        if(buffer.get(request).live()){
            if(!buffer.check(request,signal))return cancel("grantTimeout");
            if(!grant){
                if(!buffer.defer(request,signal,"tacticalHandoff"))return cancel("grantTimeout");
            }else if(buffer.offer(request,signal,true)){
                remaining=opt.duration;
                changeRamp();ramp(0,in);
            }
        }
        if(!remaining&&!blend&&!buffer.get(request).live())session=0;
        out.active=remaining>0;out.remaining=float(remaining);
        out.cooldown=float(cooldown);out.blend=float(blend);
        out.multiplier=out.active?opt.ap:1.f;
        out.reason=out.active?(grant?"active":"handoff"):expired?"expired":
            buffer.get(request).live()?"awaitGrant":gesture.tap>=0?"firstTap":cooldown>0?"cooldown":"inactive";
    }
};
}
