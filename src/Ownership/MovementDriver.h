#pragma once
#include "MovementOwnership.h"
#include "../MovementSpeed.h"
#include "../SlideController.h"

namespace wof::ownership {
enum class Environment { Grounded, Jumping, Airborne, Falling, Landing, Swimming, WaterExit,
    ExternalMovement, Loading, Suspended, Recovering };
inline const char* name(Environment e){
    constexpr const char* values[]{"Grounded","Jumping","Airborne","Falling","Landing","Swimming",
        "WaterExit","ExternalMovement","Loading","Suspended","Recovering"};
    return values[unsigned(e)];
}
inline const char* modeName(int mode){
    constexpr const char* values[]{"Legacy","Shadow","ManagedSlide","ManagedFull"};
    return mode>=0&&mode<=3?values[mode]:"Unknown";
}
struct Surface {
    Environment state=Environment::Loading;
    double changed=0,airStart=0,airMs=0;
    float vertical=nanf32;
    bool wet=false;
    unsigned dry=0;
    void observe(const Snapshot& s,const Snapshot& old,const Result& last,bool same){
        const bool link=same&&s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.12&&
            s.e4.token.generation==old.e4.token.generation&&s.clock.root&&s.clock.root==old.clock.root;
        vertical=link&&old.gameDt>=.001f&&old.gameDt<=.08f?(s.pos.z-old.pos.z)/old.gameDt:nanf32;
        const bool filter=link&&last.seen&&last.evidence.calls==1&&last.evidence.earlyCalls==1&&
            last.evidence.movementDt>=.001f&&last.evidence.movementDt<=.08f;
        const auto was=state;
        if(!s.player||s.stop==Stop::loading){state=Environment::Loading;wet=false;}
        else if(!std::strcmp(s.guard,"inWater")){
            wet=true;dry=0;state=Environment::Swimming;
        }else if(s.camera!=8||s.stop==Stop::menu||s.stop==Stop::controls||s.ground<0)
            state=Environment::Suspended;
        else if(s.external!=Yield::none||s.stop==Stop::external||externalAnimation(s))
            state=Environment::ExternalMovement;
        else if(!s.ground||s.jumpEdge){
            state=s.jumpEdge?Environment::Jumping:vertical<-40?Environment::Falling:Environment::Airborne;
            if(!link||old.ground!=0||!airStart)airStart=s.time;
        }else if(wet){
            // A dry player may propose normal locomotion on the first fresh
            // sample. The final filter must still prove this update in decide.
            // A slide requires the subsequent linked dry receipt.
            const bool clear=s.speed.ready&&s.e4.graphAvailable==1&&s.e4.driven==0&&
                s.stop==Stop::ok&&!s.vanilla&&!nativeGraph(s)&&!s.toggled&&
                s.e4.sprinting==0&&s.e4.sync==0&&s.clock.root&&s.clock.manager;
            dry=clear?(filter&&old.ground==1&&old.clock.manager==s.clock.manager?dry+1:1):0;
            state=dry?Environment::Recovering:Environment::WaterExit;
            if(dry>=2){wet=false;state=Environment::Grounded;}
        }else state=link&&old.ground==0?Environment::Landing:Environment::Grounded;
        if(was!=state)changed=s.time;
        if(s.ground!=0)airStart=0;
        airMs=airStart>0?(s.time-airStart)*1000:0;
    }
    bool safe()const{return state==Environment::Grounded||state==Environment::Landing;}
};
struct Travel {
    Id session=0;
    unsigned adverse=0;
    float along=nanf32,cross=nanf32,angle=nanf32;
    bool observe(const Snapshot& s,const Snapshot& old,bool same){
        const auto& x=old.slide;
        along=cross=angle=nanf32;
        const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
        const float d=std::hypot(dx,dy);
        const float dt=SlideClock67::transition(old,x.writtenDt67)?x.writtenDt67:old.gameDt;
        if(!same||!x.id||!x.write||!x.authorized||!x.lower||s.frame!=old.frame+1||
           !(dt>=.001f&&(dt<=.08f||(x.singleStep67a&&dt<.12f))&&d>=80*dt&&d<=1200*dt&&d>.2f)||
           !std::isfinite(x.world)||s.ground!=1||s.clock.root!=old.clock.root||
           s.clock.manager!=old.clock.manager||s.e4.token.generation!=old.e4.token.generation){
            adverse=0;return false;
        }
        if(session!=x.id){session=x.id;adverse=0;}
        const auto ray=axis(x.world);
        along=dx*ray.x+dy*ray.y;cross=dx*ray.y-dy*ray.x;
        angle=std::atan2(std::abs(cross),along)*180.f/pi;
        // A sideways deflection can be a collision. Do not rotate the lock
        // towards it or add missed distance. Retire sustained backward motion.
        adverse=along<-.25f*d?adverse+1:0;
        return adverse==2;
    }
};
struct Receipt {
    Id frame=0,session=0,previous=0,id=0,lastWrite=0;
    Action action=Action::None;
    const char *event="inspect",*reason="none",*leaseReason="none";
    Mask resources=0;
    double since=0,us=0,wallDeltaMs=nanf32;
    int mode=0,legacy=-1,allow=-1;
    bool write=false,compare=false,ap=false,maskDuty=false;
    float input=nanf32,local=nanf32,output=nanf32,angle=nanf32;
    bool diff()const{return legacy>=0&&allow>=0&&legacy!=allow;}
};
struct Driver {
    Manager manager{};
    Binding bound{};
    Token ticket{};
    Context context{};
    Surface surface{};
    Travel travel{};
    Receipt receipt{};
    unsigned rig=0,epoch=0;
    Id retiredSlide=0;
    bool enabled=false,reversal=false;
    double actionSince=0;
    Action current=Action::None;
    const char* lastLoss="none";
    const char* recovery="initial";
    bool matches(const Snapshot& s)const{
        return s.player&&bound==Binding{s.player,s.clock.root,s.clock.manager,s.clock.loaded,
                                       s.e4.token.generation,rig};
    }
    void close(const char* why,bool invalid=false){
        if(!ticket)return;
        const auto old=manager.GetSnapshot(ticket);
        if(old.action==Action::Slide)retiredSlide=old.session;
        if(invalid)manager.Invalidate(why);else manager.Release(ticket,why);
        receipt.event=invalid?"invalidate":"release";
        receipt.leaseReason=receipt.reason=why;ticket={};
        if(invalid){lastLoss=why;recovery="rechecking";}
    }
    void begin(const Snapshot& s,const Snapshot& old,const Result& last,const Settings& cfg,bool same){
        const auto gen=s.e4.token.generation;
        receipt={};receipt.frame=s.frame;receipt.previous=ticket.id;receipt.mode=cfg.ownershipMode;
        if(old.frame&&s.frame==old.frame+1&&s.time>old.time)
            receipt.wallDeltaMs=1000.*(s.time-old.time);
        enabled=unifiedSpeed(cfg)&&receipt.mode!=0;
        if(gen!=epoch){surface={};travel={};epoch=gen;recovery="newEpoch";}
        surface.observe(s,old,last,same);
        reversal=travel.observe(s,old,same);
        const bool linked=s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.12;
        if(!matches(s)||!linked||s.revision!=old.revision){
            close(!linked?"clockGap":s.revision!=old.revision?"settings":"binding",true);
            if(!matches(s))++rig;
            bound={s.player,s.clock.root,s.clock.manager,s.clock.loaded,gen,rig};
        }
        // Ground and external state are observed independently of combat.
        context={bound,s.frame,s.time,s.player&&s.camera==8&&s.cell&&s.e4.graphAvailable==1&&
            s.e4.driven==0&&s.gameDt>0&&s.gameDt<.12f,
            s.external!=Yield::none||s.stop==Stop::external||externalAnimation(s),surface.safe()||surface.state==Environment::Recovering};
        if(!enabled)close("legacy");
        else if(ticket&&(!context.ok()||!context.ground))
            close(context.external?"external":!context.ground?name(surface.state):"unverifiedGraph",true);
    }
    bool manages(bool slide)const{return enabled&&receipt.mode>=(slide?2:3);}
    // Only the final cleanup receipt of a verified, previously powered
    // lease can bridge the next physical Shift edge. No grant or retry.
    Id completedMask(const Snapshot& s,const Snapshot& old,const Result& last)const{
        if(!manages(false)||!ticket||!surface.safe()||!context.ok()||!matches(s)||!matches(old)||
            context.frame!=s.frame||!old.slide.id||old.slide.id!=retiredSlide||
            !((old.slide.mask==0&&s.slide.mask==0)||(old.slide.mask==1&&(s.slide.mask==1||s.slide.mask==0)&&
              !std::strcmp(old.slide.state,"Cancelling")&&normalLowerRetirement(old.slide.cancel)&&
              !std::strcmp(old.slide.recovery,"awaitExit")))||!last.seen||last.applied||
            last.evidence.calls!=1||last.evidence.earlyCalls!=1||
            !last.evidence.index||!last.evidence.update||!(last.evidence.movementDt>=.001f&&
            last.evidence.movementDt<=.08f))return 0;
        const auto l=manager.GetSnapshot(ticket);
        return l.action==Action::Slide&&l.binding==bound&&l.session==old.slide.id&&
            l.cleanup&&!l.suspended&&l.resources==Lower&&l.lastWrite>=l.session&&
            l.lastWrite<old.frame?l.session:0;
    }
    bool pauseSprintAge(const Snapshot& s,const Snapshot& old,const Result& last)const{
        const auto& e=last.evidence;
        if(!manages(false)||!ticket||!context.ok()||!surface.safe()||!matches(old)||
           !matches(s)||s.frame!=old.frame+1||!old.intent()||!s.intent()||s.sprintRenewed||
           old.cell!=s.cell||!s.unifiedGraph||!old.unifiedGraph||old.form!=s.form||
           old.move.dir!=s.move.dir||old.move.dir!=F||old.vanilla||s.vanilla||
           s.toggled||s.e4.sprinting||s.e4.sync||s.e4.driven||old.slide.reserve||
           !last.seen||last.applied||last.unifiedWrite||!e.previous||!e.detected||e.bypassed||
           e.priorFrame+1!=old.frame||e.calls!=1||e.earlyCalls!=1||!e.index||!e.update||
           std::strcmp(e.reason,"rawAngle")||!(e.movementDt>0&&e.movementDt<=.05f)||
           old.pose.graph!=48||!old.pose.held||s.pose.graph!=48||!s.canSprintAP()||
           !(std::abs(e.rawLocal)<.001f&&std::abs(wrap(old.actor-old.yaw))<pi/8))return false;
        const auto l=manager.GetSnapshot(ticket);
        return l.action==Action::Sprint&&l.binding==bound&&l.session==old.sector.session&&
            l.lastFrame==old.frame&&l.lastWrite==e.priorFrame&&!l.suspended&&!l.cleanup;
    }
    bool payment(bool slide,const Snapshot& s,const Snapshot& old){
        if(!enabled)return true;
        const auto l=manager.GetSnapshot(ticket);
        const bool own=slide?l.action==Action::Slide&&l.session==old.slide.id&&old.slide.write&&
            s.slide.id==old.slide.id:(l.action==Action::Sprint||l.action==Action::TacticalSprint);
        const bool ok=own&&manager.charge(ticket,context,old.frame);
        receipt.ap=ok;
        if(!ok)receipt.leaseReason=receipt.reason="apReceipt";
        return ok||!manages(slide);
    }

    void plan(const Snapshot& s){
        const auto& x=s.slide;
        const auto before=manager.GetSnapshot(ticket);
        const bool ending=x.off||x.cleanupID||!std::strcmp(x.state,"Cancelling")||
            !std::strcmp(x.state,"Recovering")||!std::strcmp(x.state,"BindingLost");
        const bool slide=surface.safe()&&x.id&&x.id!=retiredSlide&&x.lower&&x.reserve&&!ending&&
            !std::strcmp(x.mode,"WOFControlled");
        const bool cooling=before.action==Action::Slide&&(x.cleanupID==before.session||
                            (x.id==before.session&&(ending||before.cleanup)));
        receipt.maskDuty=ending&&x.lower;
        Action a=Action::None;
        Mask need=0;
        Id session=0;
        if(slide&&!cooling){
            a=Action::Slide;session=x.id;need=Horizontal|Direction|AP|Lower;
        }else if(!x.reserve&&s.speed.active&&s.speed.permitted){
            const bool sprint=s.speed.state==Pace::Sprint;
            a=sprint?(s.tactical.active?Action::TacticalSprint:Action::Sprint):
                s.speed.state==Pace::Run?Action::Run:s.speed.state==Pace::ADS?Action::Aim:
                s.speed.state==Pace::Crouch?Action::Crouch:Action::Walk;
            need=Horizontal;
            if(sprint&&!s.speed.native)need|=AP|SprintState;
            session=sprint&&s.sector.session?s.sector.session:
                before.action==a&&before.resources==need?before.session:s.frame;
        }
        if(!enabled){receipt.action=a;return;}
        if(cooling&&ticket&&!before.cleanup){
            retiredSlide=before.session;
            manager.ReleasePartial(ticket,before.resources&~Lower,true);
            receipt.event="partial";receipt.leaseReason=receipt.reason="pendingMask";
        }
        // Cleanup has its own generation checked event queue. It can outlive
        // propulsion and must never withhold ordinary movement on its own.
        if(ticket&&manager.GetSnapshot(ticket).cleanup&&(!cooling||need))close("maskRetired");
        if(slide&&x.id!=s.frame&&(!ticket||before.action!=Action::Slide||before.session!=x.id)){
            close("expiredSlide",true);receipt.leaseReason=receipt.reason="expiredSlide";receipt.event="reject";return;
        }
        if(!need){
            if(!cooling)close(x.id?"slideEnd":"idle");
        }else if(ticket&&before.action==a&&before.session==session&&before.resources==need){
            if(!SlideResume75::renew(manager,ticket,context,s))close("stale",true);
            else receipt.event=x.paused75?"suspend75":x.resuming75?"resume75":"retain";
        }else{
            if(ticket&&before.action==a&&before.session==session)close("newPolicy");
            const bool change=bool(ticket);
            const auto next=change?manager.TryTransfer(ticket,a,session,need,context):
                                   manager.TryAcquire(a,session,need,context);
            if(next){
                if(before.action==Action::Slide&&before.session!=session)retiredSlide=before.session;
                ticket=next;receipt.event=change?"transfer":"acquire";recovery="verified";
            }else{
                close("handoffFailed");
                receipt.event="reject";lastLoss=receipt.leaseReason=receipt.reason=manager.GetRejectReason();
                recovery="rechecking";
            }
        }
        auto l=manager.GetSnapshot(ticket);
        receipt.id=ticket.id;receipt.action=ticket?l.action:a;
        receipt.resources=l.resources;receipt.lastWrite=l.lastWrite;
        receipt.session=ticket?l.session:session;receipt.since=l.since;
        if(current!=receipt.action||ticket.id!=receipt.previous){
            actionSince=s.time;current=receipt.action;
        }
    }
    bool lower(const Snapshot& s)const{
        if(!manages(true)||s.slide.off||(!s.slide.dispatch&&!s.slide.earlyDispatch67)||std::strcmp(s.slide.mode,"WOFControlled"))return true;
        auto l=manager.GetSnapshot(ticket);
        return l.action==Action::Slide&&l.session==s.slide.id&&context.frame==s.frame&&matches(s)&&
               manager.CanWrite(ticket,Lower,context);
    }
    // Both decisions are computed before committing the single engine write.
    // The legacy path never depends on the shadow grant.
    bool decide(const Snapshot& s,const Result& r,bool slide,bool legacy,bool candidate,
                float input,float local,float speed,float angle,const char* why){
        auto& q=receipt;
        // A repeated filter callback cannot replace a settled first writer.
        if(manages(slide)&&q.write&&q.frame==s.frame&&q.lastWrite==s.frame)return false;
        const auto& e=r.evidence;
        q.input=input;q.local=local;q.legacy=legacy;q.compare=true;
        const bool seq=(!slide||surface.safe())&&e.index&&e.update&&e.calls==1&&e.earlyCalls==1&&
            e.movementDt>0&&e.movementDt<.12f;
        const bool match=s.frame==context.frame&&matches(s)&&q.id==ticket.id&&
            (slide?(q.action==Action::Slide&&s.slide.id==q.session):q.action!=Action::Slide);
        const bool pass=candidate&&seq&&match&&manager.CanWrite(ticket,Horizontal,context)&&
            (!slide||manager.CanWrite(ticket,Direction,context));
        q.allow=enabled?int(pass):-1;
        bool write=manages(slide)?pass:legacy;
        if(pass&&write&&!manager.commit(ticket,context,slide)&&manages(slide))write=false;
        if(enabled&&!pass&&candidate)q.reason=!seq?"order":!match?"stale":"leaseDenied";
        else if(!candidate&&why)q.reason=why;
        q.write=write;q.output=write?speed:input;q.angle=write?angle:local;
        if(write&&pass)q.lastWrite=s.frame;
        return write;
    }
};
}
