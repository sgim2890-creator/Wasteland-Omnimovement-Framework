#pragma once
#include "Core.h"

namespace wof {
// Pure per-input envelope. No callbacks into the weapon, MWB or game sound manager.
// The retiring voice may ring out briefly, but can never follow another slide.
struct SlideMix {
    uint64_t session=0;
    float hit=0,friction=0,gear=0,exitGain=0;
};
struct SlideFeedback {
    uint64_t id=0;
    double enter=-1,physical=-1,exitAt=-1,off=-1,tail=-1,contactAt=-1;
    double layerSeconds=0,exitSeconds=0,postSeconds=0;
    float velocity=0,peak=0,fadeStart=0;
    bool normal=false,silenced=false,started=false,gearStarted=false;
    float risingGain=1;
    static bool is(const char* a,const char* b){return a&&!std::strcmp(a,b);}
    static float unit(double x){return float(std::clamp(x,0.,1.));}
    static const char* returning(const Snapshot& s){
        if(s.gun==4||s.pose.graph==4)return "Reload";
        if(s.gun==6||s.gun==8)return "ADS";
        if(s.gun==7)return "Attack";
        if(s.stop==Stop::stance)return "Stance";
        if(s.move.dir==None)return "Idle";
        return s.intent()?"SprintIntent":"Movement";
    }
    SlideMix update(Snapshot& s,const Snapshot& old,bool same,const Settings& cfg,unsigned available){
        auto& x=s.slide;
        if(x.cleanupID){*this={};x.audioReason="contextEnded";return {};}
        const auto& previous=old.slide;
        const auto& opt=cfg.slide;
        if(x.id&&x.id!=id){
            *this={};id=x.id;
        }
        if(!id)return {};
        const bool linked=x.id==id&&previous.id==id&&same&&s.frame==old.frame+1;
        const double now=s.time;
        const bool safe=same&&cfg.enabled&&s.zk&&s.revision==old.revision&&s.camera==8&&s.ground==1&&
            s.player&&s.cell&&s.form&&s.weapon==3&&s.clock.root&&s.clock.root==old.clock.root&&
            s.clock.manager&&s.clock.manager==old.clock.manager&&s.gameDt>0&&s.gameDt<=.166f&&
            x.foreground&&!externalAnimation(s)&&!s.sneakEdge&&!s.jumpEdge&&s.e4.driven==0&&
            s.e4.sync==0&&s.stop!=Stop::actor&&s.stop!=Stop::controls&&s.stop!=Stop::loading&&
            s.stop!=Stop::menu&&s.stop!=Stop::invalid&&s.stop!=Stop::air&&
            (s.stop!=Stop::otherCamera||(x.safeGround&&is(s.guard,"zoomAnimationADS")));
        if(!safe||(!x.id&&tail<0)||(now>tail+6&&tail>=0)){*this={};x.audioReason="contextEnded";return {};}
        if(x.id&&!x.lower)return {};
        if(!tailActive()&&x.id&&x.reserve&&linked&&previous.mask==0&&x.mask==1&&
           is(x.animation,"WOFLower")&&previous.lower&&previous.reserve){
            x.graphEnter=true;enter=now;
        }
        if(enter<0)return {};
        if(linked&&!x.graphEnter)layerSeconds+=s.gameDt;
        if(linked&&previous.write&&physical<0)physical=old.time;
        if(linked&&previous.off&&previous.sent&&off<0)off=old.time;
        if(linked&&x.mask==0&&previous.mask==1){
            x.graphExit=true;tail=now;
            if(off<0)off=now;
            normal=normal||is(x.exit,"duration")||is(x.exit,"preflightConfirmed");
        }
        if(x.id&&x.reserve&&x.mask==1&&is(x.cancel,"duration"))normal=true;
        if(tailActive()){
            postSeconds+=s.gameDt;
            x.transitionTrace=postSeconds<=.65;
        }
        const bool lowering=x.id&&x.mask==1&&linked&&previous.mask==1&&!x.rising&&
            contactAt<0&&off<0&&previous.idle==0&&std::isfinite(old.upper.comForward)&&
            std::isfinite(old.upper.comZ)&&!x.off&&is(x.cancel,"none");
        if(lowering&&old.upper.comZ<52&&old.upper.comForward>12)gearStarted=true;
        if(lowering&&
           previous.idle==0&&((previous.entryArmed&&previous.entryCurve>=0)?
               (old.upper.comZ<=24&&old.upper.comForward>=42):
               (old.upper.comZ<36&&old.upper.comForward>=20))&&
           (!x.totalMs||previous.elapsed>=x.entryMs*.00065f))contactAt=now;
        x.combatSession=id;
        x.contact=contactAt>=0;
        x.resume=tailActive()?returning(s):"none";
        if(x.id){
            if(off>=0)exitSeconds+=s.gameDt;
            x.entryWeight=x.entryArmed&&std::isfinite(x.entryTarget)?
                x.entryTarget:unit(layerSeconds/.12);
            x.exitWeight=x.graphExit?1.f:x.rising&&std::isfinite(x.riseTarget)?
                x.riseTarget:unit(exitSeconds/.16);
            if(x.rising&&std::isfinite(x.riseTarget)){
                // Prefer the last verified lower-layer contribution over a
                // position timer. Never bring friction back after fading it.
                const float gain=linked&&previous.rising&&previous.entryRead>=0&&previous.entryRead<=1?
                    unit((previous.entryRead-.01f)/.99f):1-x.riseTarget;
                risingGain=std::min(risingGain,gain);
            }
            x.animationElapsed=float(now-enter);
            if(physical>=0){
                x.physicalElapsed=float(now-physical);
                x.deltaMs=float(1000*(physical-enter));
            }
        }
        x.feedbackTrace=opt.audioLog&&opt.trace;
        x.audioSession=id;x.available=available;
        if(contactAt<0&&lowering&&gearStarted&&opt.audio&&opt.master>0&&
           (available&4)&&opt.gear>0&&!silenced){
            x.audioReason="lowering";
            return SlideMix{id,0,0,opt.gear,0};
        }
        if(contactAt<0||!opt.audio||!(opt.master>0)||!available||silenced){
            x.audioReason=silenced?"ended":!opt.audio||!(opt.master>0)?"disabled":
                          !available?"noProvider":"awaitLowering";
            return {};
        }
        // Fade a controlled exit. A lost identity, native slide or foreign action
        // goes through the unconditional immediate release above.
        if(exitAt<0&&(tailActive()||x.watchdog||x.collision==1||is(x.state,"Cancelling")||
           is(x.state,"Recovering")||!x.reserve||x.mask!=1)){
            exitAt=now;fadeStart=velocity;
        }
        if(exitAt>=0&&now-exitAt>.12&&(!normal||!(available&8)||opt.exitGain<=0||
           (tailActive()&&now-tail>.65)||now-exitAt>1.1)){
            silenced=true;x.audioReason="ended";return {};
        }
        if(!started&&exitAt>=0){silenced=true;x.audioReason="lateContact";return {};}
        started=true;
        const float measured=x.actual>=0&&x.actual<=1200?x.actual:0;
        peak=std::max({peak,measured,80.f});
        if(exitAt<0)velocity=std::lerp(velocity,measured,1-std::exp(-s.gameDt/.035f));
        const float fade=exitAt<0?1.f:unit(1-(now-exitAt)/.12);
        const float moving=exitAt<0?velocity:fadeStart;
        const float friction=unit((now-contactAt+.001)/.04)*fade*risingGain*
            std::pow(std::clamp(moving/peak,0.f,1.f),.7f);
        const bool ending=(normal&&tailActive())||
            (x.rising&&risingGain<.3f&&(is(x.cancel,"none")||is(x.cancel,"duration")));
        x.audioReason=ending?"exit":exitAt>=0?"fade":"contact";
        SlideMix m{id};
        if(available&1)m.hit=opt.hit*fade;
        if((available&2)&&moving>2)m.friction=opt.moving*friction;
        if(available&4)m.gear=opt.gear*fade;
        if((available&8)&&ending)m.exitGain=opt.exitGain;
        x.frictionVolume=m.friction*opt.master;
        return m;
    }
    bool tailActive()const{return tail>=0;}
};
}
