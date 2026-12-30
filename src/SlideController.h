#pragma once
#include "Core.h"
#include "SpeedOwnership.h"
#include "SlideWitness.h"
#include "SlideResume75.h"
#include "Ownership/Recovery75.h"

namespace wof {
// PlayerControls may run on a worker without its own Win32 active window.
// Only the process owning the current foreground window may sample a key.
inline bool inputForeground(unsigned process,unsigned owner,unsigned windowThread,bool minimized){
    return process&&process==owner&&windowThread&&!minimized;
}
// Integrate over the delivered simulation step, including a partial final step.
// Smoothstep into the boost from measured speed, then brake with (1-u^k)^2.
struct SlideCurve {
    double initial=0, duration=0, exponent=1, cooldown=0;
    double ramp=0,from=0,targetArea=0,coast=0,wanted=0,shape=0,boost=0;
    bool timeAdjusted=false;
    float direction=0, entry=0;
    void start(const SlideOptions& o,bool tactical,float sprint,float angle){
        initial=o.peak(tactical,sprint);
        const int span=o.spanMs(tactical,sprint);
        timeAdjusted=span!=o.rawMs(tactical,sprint);
        duration=span/1000.;
        shape=2*(SlideOptions::valid(o.brake,.5,2.,1.)-1.);
        cooldown=tactical?o.tacCooldown:o.cooldown;
        // Inheritance scales peak speed. The distance slider is in world metres.
        wanted=SlideOptions::unitsPerMeter*o.meters(tactical);
        targetArea=SlideOptions::unitsPerMeter*o.previewMeters(tactical,sprint);
        matchEntry(float(initial));
        direction=entry=angle;
    }
    void matchEntry(float measured,bool moving=false){
        from=std::isfinite(measured)?std::clamp(double(measured),0.,initial):initial;
        ramp=std::min(.12,duration*.20);
        const double tail=duration-ramp;
        // Even the shortest target (2 m) exceeds the first half ramp's
        // worst case area (900 * .06). Keep measured entry, ease DOWN to
        // a smaller boost when necessary so the tail still admits k >= 1.
        boost=std::min(initial,(targetArea-ramp*from*.5)/(ramp*.5+tail/3));
        const double mean=(targetArea-ramp*(from+boost)*.5)/tail;
        coast=moving?std::clamp((3*mean-boost)*.5,0.,std::min(150.,boost*.25)):0.;
        const double r=std::clamp((mean-coast)/(boost-coast),.05,.96);
        // Tail mean / peak = 2k^2 / ((k+1)(2k+1)).
        exponent=(3*r+std::sqrt(r*r+8*r))/(4*(1-r));
    }
    double distance(double t)const{
        if(!(duration>ramp&&ramp>0&&t>0))return 0;
        if(t<ramp){
            const double u=t/ramp;
            return ramp*(from*u+(boost-from)*u*u*u*(1-.5*u));
        }
        const double u=std::min(1.,(t-ramp)/(duration-ramp)),k=exponent,v=std::pow(u,k);
        // Tail speed factor (1-v)^2 * (1 + shape*v*(v-q)).
        // q cancels the added integral exactly, preserving distance and peak.
        // shape=0 is E5h. Positive shape brakes sooner, with a gentler tail.
        const double q=(1+k)/(1+4*k);
        const double extra=shape*v*(-q/(k+1)+v*((1+2*q)/(2*k+1)+v*(-(2+q)/(3*k+1)+v/(4*k+1))));
        return ramp*(from+boost)*.5+(duration-ramp)*u*
            (coast+(boost-coast)*(1-2*v/(k+1)+v*v/(2*k+1)+extra));
    }
    float step(double t,double dt)const{
        // The last two analytic distances can differ by a negative ULP.
        return dt>0&&t>=0&&t<duration?float(std::clamp((distance(t+dt)-distance(t))/dt,0.,initial)):0;
    }
    void steer(const SlideOptions& o,float goal,float dt,bool followLook=false){
        if(!std::isfinite(goal)||!(dt>0&&dt<=.166f))return;
        if(o.steeringMode!=-1){
            // Explicit modes supersede *both* legacy switches. Never derive
            // a direction from the camera alone when no movement is held.
            if(followLook)return;
            if(o.steeringMode==2){direction=wrap(goal);return;}
            if(o.steeringMode!=1)return;
            const float limit=float(std::min(15.,SlideOptions::valid(o.steerLimit,0.,30.,15.)))*pi/180;
            const float target=std::clamp(wrap(goal-entry),-limit,limit);
            const float offset=wrap(direction-entry);
            // Legacy strength .25 gives 60 degrees per simulation second.
            const float strength=float(SlideOptions::valid(o.steerStrength,0.,1.,.25));
            const float step=dt*(2*pi/3)*std::sqrt(strength);
            direction=wrap(entry+std::clamp(offset+std::clamp(target-offset,-step,step),-limit,limit));
            return;
        }
        if(!(followLook?!o.independentLook:o.steer))return;
        const float limit=o.steerLimit*pi/180;
        const auto target=std::clamp(wrap(goal-entry),-limit,limit);
        const float offset=wrap(direction-entry);
        direction=wrap(entry+std::lerp(offset,target,1-std::exp(-8*o.steerStrength*dt)));
    }
};

inline bool directionalTicket(const Snapshot& old,const Result& r,U mask,const Settings& cfg){
    // Optional, one crouch edge only. No new ZK input or direction injection.
    auto key=mappedDirection(mask);
    return cfg.slide.selected()==SlideMode::NativeZK&&cfg.slide.ticket&&cfg.slide.omni&&
        key!=None&&key!=F&&(mask&~15u)==80u&&key==old.move.dir&&
        old.zk&&old.player&&old.cell&&old.intent()&&old.unified()&&old.pose.graph==48&&
        old.pose.held&&!old.pose.pending&&!old.vanilla&&!nativeGraph(old)&&!externalAnimation(old)&&
        old.e4.driven==0&&!old.e4.primary&&!old.secondaryHeld&&!old.otherCombatHeld&&
        r.applied&&r.unifiedWrite&&!old.motion.tail()&&old.canSprintAP(old.debit)&&
        r.after>0&&std::isfinite(r.after)&&std::abs(wrap(old.actor+r.local-old.move.angle))<=pi/36;
}

// The engine receives a speed and a local heading, never a position. All
// cost handling happens on the next INPUT tick after the first real receipt.
inline bool slideStartGate(const Snapshot& s){
    if(s.move.dir==F)return startEligible(s);
    return s.sector.poseAllowed&&virtualPoseAxes(s)&&s.intent()&&s.canSprintAP(s.debit)&&
        s.forwardMode==ForwardMode::FullWOFForward&&s.player&&s.cell&&s.form&&
        s.weapon==3&&s.e4.weaponType==9&&!s.vanilla&&!nativeTakeover(s)&&
        !externalAnimation(s)&&!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld&&!(s.buttons&256)&&
        s.e4.camera==0&&s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&
        actorGate(s.flags,s.actions).stop==Stop::ok;
}
inline bool slideUpper(const Snapshot& s){
    // MWB RifleDrawnCurrentState. Reading this state does not initiate an attack.
    switch(s.pose.graph){
    case 0:return true;
    case 1:return s.gun==6||s.gun==8||s.secondaryHeld||s.slide.adsTail;
    case 16:case 17:case 39:return s.e4.primary||s.gun==7||s.gun==8;
    case 4:return s.gun==4;
    default:return false;
    }
}
// A slide uses the same early/final movement pair as SpeedOwnership, but
// has its own lifetime. Never use a prior sprint or a shadow sample as proof.
inline bool linkSlideReceipt(Snapshot& s,const Snapshot& old,const Result& r){
    auto& x=s.slide;
    const auto& p=old.slide;
    const auto& e=r.evidence;
    x.expectedIndex=x.expectedUpdate=0;x.sameDamper=false;
    x.priorCommand=x.priorLocal=nanf32;
    if(!x.id||x.id!=p.id||s.frame!=old.frame+1||s.revision!=old.revision||
       !s.player||s.player!=old.player||!s.cell||(s.cell!=old.cell&&!x.boundaryLinked)||!s.form||s.form!=old.form||
       !s.clock.loaded||s.clock.loaded!=old.clock.loaded||!s.clock.root||s.clock.root!=old.clock.root||
       !s.clock.manager||s.clock.manager!=old.clock.manager||!p.write||!p.authorized||!p.proof||
       !p.lower||!p.reserve||!p.safeGround||p.mask!=1||p.idle!=0||std::strcmp(p.owner,"WOF")||
       externalAnimation(old)||externalAnimation(s)||!r.seen||r.applied||r.unifiedWrite||
       !e.index||!e.update||e.calls!=1||e.earlyCalls!=1||
       !SpeedOwnership::closeSpeed(r.after,p.requested)||
       !(std::abs(wrap(r.local-(p.world-p.basis(old.actor))))<=SpeedOwnership::angleTolerance))return false;
    x.priorCommand=r.after;x.priorLocal=r.local;
    x.expectedUpdate=e.update+1;x.expectedIndex=e.index+1;
    x.sameDamper=s.clock.damperForm&&s.clock.damperForm==old.clock.damperForm&&
        s.clock.dampen==old.clock.dampen&&
        SpeedOwnership::closeSpeed(s.clock.damperReference,old.clock.damperReference);
    return true;
}
// A small foreign impulse can have exactly the same length as legal WASD.
// Demand a full vector match, including when the engine is accelerating
// towards the requested direction or rapidly crossing the previous ray.
inline bool slideInputVector(const Snapshot& s,Result& r,float speed,float local){
    auto& e=r.evidence;
    const auto raw=axis(e.rawLocal),input=axis(local);
    const float x=raw.x*r.controllerSpeed,y=raw.y*r.controllerSpeed;
    const float ix=input.x*speed,iy=input.y*speed;
    constexpr float slack=.001f; // world units/s, Euclidean, not radians
    if(std::hypot(ix-x,iy-y)<=slack)return true;
    e.confidence="SlideInputUnconfirmed";
    if(!(r.previousSpeed>=0&&r.previousSpeed<=900&&std::isfinite(e.previousAngle)&&
         s.clock.damperForm&&s.clock.damperReference>0&&s.clock.damperReference<=900&&
         s.clock.dampen>0&&s.clock.dampen<=1))return false;
    // The first private marker can follow a native input. Subsequent
    // nonzero engine history must still match our own preceding output.
    if(r.previousSpeed>0&&std::isfinite(s.slide.priorCommand)&&
       (!SpeedOwnership::closeSpeed(s.slide.priorCommand,r.previousSpeed)||
        !(std::abs(wrap(s.slide.priorLocal-e.previousAngle))<=SpeedOwnership::angleTolerance)))return false;
    const auto previous=axis(e.previousAngle);
    const float px=previous.x*r.previousSpeed,py=previous.y*r.previousSpeed;
    const float dx=x-px,dy=y-py,length=std::hypot(dx,dy);
    const float step=std::max(r.previousSpeed,s.clock.damperReference)*e.movementDt/s.clock.dampen;
    // Discrete increments observed in 8748/29924/26720/3956/21524.
    // No arbitrary interpolation along the segment. Reaching the target
    // is already covered by the raw-vector check above.
    for(float amount:{step*.2f,step,step*5.f}){
        if(!(length>amount&&amount>0))continue;
        const float t=amount/length;
        const float ax=px+t*dx,ay=py+t*dy;
        const float error=std::hypot(ax-ix,ay-iy);
        if(error<=slack){
            e.predictedX=ax;e.predictedY=ay;e.vectorError=error;
            e.confidence="SlideInputVector";
            return true;
        }
    }
    return false;
}
inline bool slideSingleVector(const Snapshot& s,const Result& r,float speed,float local){
    const auto& e=r.evidence;
    if(!(s.clock.dampen>0&&s.clock.dampen<=1&&s.clock.damperReference>0&&s.clock.damperReference<=900))
        return false;
    const auto raw=axis(e.rawLocal),a=axis(e.previousAngle),b=axis(local);
    const float x0=raw.x*r.controllerSpeed,y0=raw.y*r.controllerSpeed;
    const float budget=std::max(r.previousSpeed,s.clock.damperReference)*e.movementDt/s.clock.dampen;
    return std::isfinite(budget)&&std::hypot(x0-a.x*r.previousSpeed,y0-a.y*r.previousSpeed)<=budget&&
        std::hypot(x0-b.x*speed,y0-b.y*speed)<=.001f;
}
inline bool slideFilterOwned(const Snapshot& s,Result& r,float speed,float local){
    if(!SlideResume75::filter(s,r,speed,local))return false;
    // Compare the input with the actual previous slide receipt, never with
    // the target for this frame. A high unexplained incoming impulse wins.
    const auto& x=s.slide;
    auto& e=r.evidence;
    if(!(r.controllerSpeed>=0&&r.controllerSpeed<=900&&std::isfinite(e.rawLocal)&&
         speed>=0&&speed<=900&&std::isfinite(local)))return false;
    // The physical update that produces this write must be the actual
    // successor, even when ordinary WASD would be slower than the slide.
    if(x.providerVerified&&(!SlideDrive::read(s).clear()||externalAnimation(s)||
       !x.authorized||!x.proof||!x.entryArmed||!x.safeGround||x.mask!=1||x.idle!=0||
       !x.expectedUpdate||!x.expectedIndex||e.index!=x.expectedIndex||e.update!=x.expectedUpdate||
       e.calls!=1||e.earlyCalls!=1))return false;
    // The damper runs in the movement callback's domain. For a split-clock
    // update additionally require the preceding WOF receipt and identical
    // engine history, even if the current vector matches the raw input.
    const bool single=SlideClock67::single(s,e.movementDt);
    if(x.singleStep67a&&!single)return false;
    const bool split=x.providerVerified&&!single&&!SlideClock67::sameStep(s,e.movementDt);
    if(split&&!SlideClock67::transition(s,e.movementDt))return false;
    if((x.boundaryLinked||split||single||x.recheck67a)&&(!x.expectedUpdate||!x.expectedIndex||e.index!=x.expectedIndex||
       e.update!=x.expectedUpdate||e.calls!=1||e.earlyCalls!=1||!x.sameDamper||
       !SpeedOwnership::closeSpeed(r.previousSpeed,x.priorCommand)||
       !(std::abs(wrap(e.previousAngle-x.priorLocal))<=SpeedOwnership::angleTolerance)))return false;
    // A long tick permits only an exact return to the raw vector. Require
    // that the measured damping budget can actually reach that vector.
    if(single){
        if(!slideSingleVector(s,r,speed,local))return false;
        e.confidence="SlideSingleStep";return true;
    }
    if(speed<=r.controllerSpeed*1.05f+.001f)
        return !x.providerVerified||slideInputVector(s,r,speed,local);
    // Record the actual test in the existing vector columns, without
    // minting a unified movement/sprint receipt for a slide.
    e.confidence="SlideUnconfirmed";
    if(!x.expectedUpdate||!x.expectedIndex||e.index!=x.expectedIndex||e.update!=x.expectedUpdate||
       e.calls!=1||e.earlyCalls!=1||!x.authorized||!x.proof||!x.safeGround||x.mask!=1||
       x.idle!=0||externalAnimation(s)||!SpeedOwnership::closeSpeed(r.previousSpeed,x.priorCommand)||
       !(std::abs(wrap(e.previousAngle-x.priorLocal))<=SpeedOwnership::angleTolerance))return false;
    if(SpeedOwnership::closeSpeed(speed,r.previousSpeed)&&
       std::abs(wrap(local-e.previousAngle))<=SpeedOwnership::angleTolerance){
        e.confidence="SlidePrevious";return true;
    }
    const float dt=e.movementDt,damp=s.clock.dampen;
    if(!(dt>0&&dt<damp&&damp<=1&&(split||std::abs(dt-s.gameDt)<.00001f)&&
         s.clock.damperReference>0&&s.clock.damperReference<=900))return false;
    const auto a=axis(e.previousAngle),b=axis(e.rawLocal),c=axis(local);
    const float px=a.x*r.previousSpeed,py=a.y*r.previousSpeed;
    const float dx=b.x*r.controllerSpeed-px,dy=b.y*r.controllerSpeed-py;
    const float len=std::hypot(dx,dy);
    const float step=std::max(r.previousSpeed,s.clock.damperReference)/damp*dt;
    if(!(len>step&&step>0))return false;
    e.predictedX=px+dx*step/len;e.predictedY=py+dy*step/len;
    const float err=e.vectorError=std::hypot(e.predictedX-c.x*speed,e.predictedY-c.y*speed);
    if(err<=.0005f&&err<=speed*.000002f){e.confidence="SlideVector";return true;}
    // Frame 4153: a zero-input 84.22642 vector minus ~80.665 leaves
    // just 3.5614. Float rounding follows the operands, not the tiny
    // remainder. Bound it in both units/s and relative error. The vector
    // test above still rejects a rotated impulse with the same magnitude.
    const float rounding=4*std::numeric_limits<float>::epsilon()*std::max(r.previousSpeed,step);
    if(!r.controllerSpeed&&x.sameDamper&&speed<=.25f*r.previousSpeed&&
       err<=std::min(.00025f,rounding)&&err<=speed*.00001f){
        e.confidence="SlideLowResidual";return true;
    }
    return false;
}
inline bool writeSlide(Snapshot& s,Result& r,float& speed,float& local){
    auto& x=s.slide;
    if(!x.authorized||!x.id||x.write||r.seen||x.mask!=1||x.idle!=0||
       !x.reserve||!slideUpper(s)||s.vanilla||nativeGraph(s)||s.camera!=8||s.ground!=1||
       externalAnimation(s)||s.e4.driven!=0||s.e4.sync!=0||s.e4.sprinting!=0||
       !std::isfinite(speed)||speed<0||speed>900||!std::isfinite(local)||
       !std::isfinite(s.actor)||!std::isfinite(x.world)||!(x.requested>0&&x.requested<=900))return false;
    if(x.singleStep67a){
        if(!SlideClock67::single(s,r.evidence.movementDt)||!slideSingleVector(s,r,speed,local))return false;
        x.driveTiming67="measuredSingleStep";
    }else if(x.providerVerified&&x.policy67>=2&&!SlideClock67::sameStep(s,r.evidence.movementDt)){
        if(!SlideClock67::transition(s,r.evidence.movementDt)||
           !(x.predictedSpeed67>0&&x.predictedSpeed67<=900))return false;
        x.requested=x.predictedSpeed67;
        x.driveTiming67="movementPlateau";
    }else x.driveTiming67="simulation";
    x.writtenDt67=r.evidence.movementDt;
    r.before=r.filterSpeed=speed;r.seen=true;r.speedSkip="slideExclusive";
    local=wrap(x.world-x.basis(s.actor));speed=x.requested;
    r.after=speed;r.local=local;x.write=true;x.owner="WOF";return true;
}

enum class SlidePhase { Idle, Requested, Entering, Sliding, Braking, Cancelling, Recovering, Cooldown, ExternalOwned };
// The high-process dynamic filename can outlive ZK movement. Only tolerate
// a name witnessed on a driven native slide followed by an idle-free,
// grounded quiet interval, and only for the independent MWB layer.
struct SlideFileWitness {
    P player=0,cell=0,root=0,manager=0,file=0;
    U epoch=0,weapon=0;
    uint64_t frame=0;
    double since=-1;
    P loaded=0;
    double lastTime=-1;
    unsigned samples=0;
    P world=0;
    bool moved=false;
    uint64_t qualified=0;
    bool allows(Snapshot& s,U gen,P graph,P name,bool known,bool free){
        auto& x=s.slide;
        x.fileGuard=known?"filenameOnly":"none";
        if(!known||!name||!graph||!s.clock.root||!s.form||!gen||
           s.player!=player||s.clock.root!=root||epoch!=gen||
           !s.clock.loaded||s.clock.loaded!=loaded||s.form!=weapon||graph!=manager||file!=name)*this={};
        const bool native=!x.lower&&!std::strcmp(x.mode,"NativeZK")&&!std::strcmp(x.state,"ExternalOwned");
        if(known&&name&&s.player&&s.cell&&s.clock.root&&s.clock.loaded&&s.form&&graph&&gen&&
           native&&(s.e4.driven==1||s.graphDriven==1)){
            *this={s.player,s.cell,s.clock.root,graph,name,gen,s.form,s.frame,-1,s.clock.loaded};
            world=x.worldspace;
            x.fileGuard="nativeDriven";
            return false;
        }
        if(!file)return false;
        // graph() intentionally skips the supplementary query while zooming.
        // Only a confirmed, running private layer may use the live ADS read.
        const bool zoom=x.lower&&x.reserve&&x.safeGround&&x.mask==1&&s.weapon==3&&
            s.gun>=4&&s.gun<=8&&s.stop==Stop::otherCamera&&s.graphDriven<0&&
            !std::strcmp(s.guard,"zoomAnimationADS")&&s.e4.graphAvailable==1;
        if(!free||s.e4.driven!=0||(!SlideDrive::confirmed(s)&&(!zoom||x.providerVerified))||s.ground!=1||s.jumpEdge||
           s.stop==Stop::loading||s.stop==Stop::actor||s.stop==Stop::invalid||
           !s.cell||s.camera!=8||!std::isfinite(s.time)){
            x.fileGuard=free?"ownerUnknown":"slotOccupied";*this={};return false;
        }
        // 21524 F6690 saw a driven native slide. F7496/F7539 saw new crouch
        // edges three cells later. Retain the origin ONLY in the same exterior
        // world, rig, epoch, actor and weapon. Never migrate a movement permit.
        if(s.cell!=cell||(x.worldspace&&world&&x.worldspace!=world)){
            if(!world||x.worldspace!=world){*this={};return false;}
            cell=s.cell;moved=true;qualified=0;since=-1;
        }
        if(s.sneakEdge||s.external!=Yield::none||s.stop==Stop::external){
            x.fileGuard="externalEdge";
            if(!native){*this={};return false;}
            moved=true;qualified=0;since=-1;return false;
        }
        // A sync transition may invalidate an interval, not the origin.
        if(s.e4.sync!=0||s.stop==Stop::menu||externalAnimation(s)||(!x.mask&&s.e4.primary)){
            x.fileGuard="busy";since=-1;qualified=0;return false;
        }
        if(since<0||s.time<lastTime||s.time-lastTime>.10||s.frame>frame+1||s.frame<frame){
            since=s.time;samples=1;qualified=0;
        }else if(s.frame!=frame&&s.time>lastTime)++samples;
        frame=s.frame;lastTime=s.time;
        if(!x.id||!x.lower||!x.reserve||!x.safeGround||x.mask<0||samples<4||s.time-since<.12){
            x.fileGuard="observeUndriven";return false;
        }
        if(moved){
            if(!x.worldspace||world!=x.worldspace||s.e4.graphAvailable!=1||s.clock.manager!=manager||
               gen!=s.e4.token.generation){x.fileGuard="bindingUnproven";return false;}
            if(qualified!=x.id){
                if(!x.fileMotion||x.mask!=0||std::strcmp(x.state,"Requested")){
                    x.fileGuard="needNativeMotion";return false;
                }
                qualified=x.id;
            }
            x.fileGuard="retiredByMotion";
        }else x.fileGuard="retiredSameBinding";
        return true;
    }
};
// Evidence about the installed lower clip, not a movement grant. Never
// dereference these identities or store them across a load/settings change.
struct LowerWitness {
    P player=0,loaded=0,root=0,manager=0;
    U form=0,revision=0;
    double verified=0;
    unsigned samples=0;
    U generation=0;
    bool isolatedProvider=false,certified=false;
    bool sameRig(const Snapshot& s,P graph)const{
        return player&&loaded&&root&&manager&&player==s.player&&
            loaded==s.clock.loaded&&root==s.clock.root&&manager==graph&&graph==s.clock.manager&&
            (!generation||generation==s.e4.token.generation);
    }
    bool sameBinding(const Snapshot& s,P graph)const{
        return form&&form==s.form&&revision==s.revision&&sameRig(s,graph);
    }
};
// Configuration is a value snapshot, never an engine pointer. Body-only
// changes (e.g. iDemoSerial) do not change the installed private layer.
// The live grant still requires a new settings-era movement/standing sample.
struct SlideCompatibility {
    SlideOptions slide{};
    Backend backend{};
    AnimationMode animation{};
    ForwardMode forward{};
    bool enabled=false,omni=false,speed=false,graph=false,gate=false,parkour=false,ap=false;
    bool operator==(const SlideCompatibility&)const=default;
    static SlideCompatibility read(const Settings& c){
        return {c.slide,c.mode,c.animation,c.forwardMode,c.enabled,c.omnidirectional,c.speed.enabled,
                c.unifiedGraph,c.zkGate,c.parkourProtection,c.apEnabled};
    }
};
struct SlideController {
    // A lost view must retire movement and AP immediately. Only the OFF
    // obligation for a previously witnessed, WOF-armed private layer survives.
    // All handles are identity values, not live references. Load resets the
    // enclosing controller. A new input cannot inherit or replace this debt.
    struct Cleanup {
        uint64_t id=0;
        P player=0,cell=0,loaded=0,root=0,manager=0;
        U form=0,generation=0,revision=0;
        double deadline=0,next=0;
        unsigned attempts=0;
        bool delivered=false;
        bool observeOnly=false;
    } cleanup{};
    double requestSim=0;
    intentbuf::Tick bufferDeadline75=0;
    uint64_t sprintTicket=0;
    uint64_t stopAck=0;
    bool resumeHeld=false,simClockValid=true;
    LowerWitness clip{};
    SlideWitness nativePath{};
    SlideApproach approach{},recoveryApproach{};
    SlideBoundary boundary{};
    SlideClock67 clock67{};
    SlideCompatibility compatible{};
    LowerWitness rejectedLayer{};
    // Timeout quarantines this rig. It cannot certify its own recovery.
    // Store identity values only, never a pointer to dereference later.
    LowerWitness timedOut{};
    bool sawTimedOutMask=false;
    SlideFileMotion fileCheck{};
    SlidePathDrift drift{};
    ownership::Recheck75 retry75{};
    ownership::Watch75 watch75{};
    static bool afterStop75(const Snapshot& s){
        const auto& x=s.slide;const auto& a=s.pose;
        return x.stopProbe75&&s.frame==x.id&&x.lower&&x.reserve&&x.mask==0&&!x.sent&&!x.dispatch&&
            x.proof&&x.safeGround&&x.providerVerified&&x.policy67>=2&&s.unifiedGraph&&
            !s.vanilla&&!s.toggled&&!s.requested&&!s.e4.token.pending&&!externalAnimation(s)&&
            a.sent&&a.accepted==1&&a.pending&&a.held&&a.leaving&&a.request&&a.generation&&
            !a.retries&&a.graph==48&&s.e4.sync==0&&s.e4.camera==0&&s.e4.sprinting==0&&
            s.e4.driven==0&&s.ground==1&&!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld;
    }
    const char* suspendedBy="none";
    double suspendedAt=0;
    void suspend(const Snapshot& s,const char* why){
        if(proof)watch75.lost(s.time,why);
        if(!std::strcmp(suspendedBy,"none")){suspendedAt=s.time;suspendedBy=why;}
        proof=false;
    }
    void forget(Snapshot& s,const char* why){
        retry75.discard("invalidated");watch75.lost(s.time,why);
        proof=false;clip={};approach={};recoveryApproach={};compatible={};suspendedBy="none";
        s.slide.gateCause=why;
    }
    // The manager/root/weapon may be deliberately UNSAMPLED. F1585 still
    // reported camera 8 but capture returned at povOrFrozen *before* yaw,
    // form, gameplay and graph capture. Never interpret those zeroes as a
    // new identity or as authorization. Positive mismatches always win.
    void bindingCheck(Snapshot& s,const Settings& cfg,P graph,bool masks){
        if(!clip.player)return;
        if(!cfg.enabled||cfg.slide.selected()!=SlideMode::WOFControlled||!s.zk||!masks||disabled||
           (clip.isolatedProvider&&!s.slide.providerVerified))
            return forget(s,"providerChanged");
        if(s.stop==Stop::loading||!s.player||s.player!=clip.player||
           (clip.generation&&s.e4.token.generation!=clip.generation))
            return forget(s,"loadOrActor");
        if((s.form&&clip.form!=s.form)||(s.clock.loaded&&s.clock.loaded!=clip.loaded)||
           (s.clock.root&&s.clock.root!=clip.root)||(graph&&graph!=clip.manager)||
           (s.clock.manager&&clip.manager!=s.clock.manager))
            return forget(s,"rigOrWeapon");
        if(clip.revision!=s.revision){
            if(!clip.generation||!compatible.enabled||cfg.revision!=s.revision||
               compatible!=SlideCompatibility::read(cfg))
                return forget(s,"contractChanged");
            suspend(s,"revision");
            clip.revision=s.revision;clip.verified=0;clip.samples=0;approach={};recoveryApproach={};
        }
        if(!clip.generation&&(s.camera!=8||!clip.sameBinding(s,graph)))
            return forget(s,"unversionedBinding");
    }
    bool releaseRequested=false;
    void emergencyRelease(){releaseRequested=true;}
    SlidePhase phase=SlidePhase::Idle;
    SlideOptions opts{};
    SlideMode mode=SlideMode::Disabled;
    SlideCurve curve{},rolling{};
    float carry=0,integrated=0;
    uint64_t id=0,last=0;
    P player=0,cell=0,manager=0,root=0,loaded=0;
    U form=0,revision=0,generation=0;
    Dir key=None;
    double since=0,age=0,elapsed=0,blocked=0,cooldown=0,sprintAge=0,offAt=0;
    float distance=0,entrySpeed=nanf32,cost=0;
    float launchX=nanf32,launchY=nanf32,launchActor=nanf32,launchCamera=nanf32;
    unsigned offAttempts=0,quiet=0;
    bool witnessedOff=false,privateLayer=false,offAccepted=false;
    bool hot=false,armed=false,started=false,charged=false,observed=false,disabled=false;
    bool tactical=false,proof=false,stationary=false,waitRelease=false;
    double neutral=0,maskDeadline=0;
    bool awaitingMask=false,releaseOnLand=false;
    // ZK's registered COM is ~54 units below standing. Check a diffuse
    // threshold across multiple fresh main-loop samples, never write bones.
    float standingZ=nanf32;
    unsigned heightSamples=0,loweredSamples=0;
    // A marker also rises for an unbound reference pose. The installed
    // clip moves COM both down (~54) and forward (>43), even at rest.
    bool poseObserved()const{return loweredSamples>=3;}
    bool idleComparison=false,usingComparison=false;
    const char* ending="none";
    bool owned()const{return phase!=SlidePhase::Idle&&phase!=SlidePhase::ExternalOwned&&phase!=SlidePhase::Cooldown;}
    bool lower()const{return mode==SlideMode::LowerBody||mode==SlideMode::WOFControlled;}
    void retireMask(const Snapshot& old,Snapshot& s){
        const auto& p=old.slide;
        if(!started||!observed||!lower()||!id||p.id!=id||p.mask!=1||p.idle!=0||
           !p.lower||!p.reserve||(!p.entryArmed&&!privateLayer)||!old.clock.loaded||
           !manager||!root||!old.e4.token.generation||!matches(old,old.clock.manager)||
           old.frame+1!=s.frame||!std::isfinite(s.time)||s.time<=old.time||s.time-old.time>12.||
           s.slide.mask==0||s.external!=Yield::none||s.e4.driven==1||s.graphDriven==1||
           s.sneakEdge||s.jumpEdge)return;
        cleanup={id,player,cell,old.clock.loaded,root,manager,form,old.e4.token.generation,
                 revision,s.time+8.};
        // A cell change after a sent event must neither erase the obligation
        // to observe clear nor reset a consumed retry budget.
        cleanup.attempts=offAttempts;
        cleanup.delivered=offAccepted||(p.off&&p.sent&&p.accepted==1);
        if(offAttempts)cleanup.next=s.time+.22;
        s.slide.cleanupID=id;s.slide.cleanup="retained";
    }
    bool cleanupTick(Snapshot& s,const Snapshot& old,P graph,bool same,bool live,bool ready,bool masks){
        auto& x=s.slide;
        auto& d=cleanup;
        if(!d.id)return false;
        x.cleanupID=d.id;
        const auto abandon=[&](const char* reason){
            x.cleanup=reason;d={};return false;
        };
        if(s.time>d.deadline||!std::isfinite(s.time)||s.time<old.time||id!=d.id||
           s.e4.token.generation!=d.generation||s.revision!=d.revision||
           (s.player&&s.player!=d.player)||!masks||!s.zk)return abandon("expiredOrReplaced");
        if(s.sneakEdge||s.jumpEdge||s.external!=Yield::none||s.e4.driven==1||s.graphDriven==1)
            return abandon("externalOwner");
        if(!x.mask)return abandon("released");
        // The receipt may precede a menu/focus gap. Never resend an accepted
        // OFF just because its acknowledgement arrived while invisible.
        const auto& prev=old.slide;
        if(prev.cleanupID==d.id&&prev.id==d.id&&prev.off&&prev.sent&&prev.accepted==1)d.delivered=true;
        // A positive release/identity change ends the old ownership even
        // during focus loss. A later marker rise belongs to another action.
        if((s.form&&d.form!=s.form)||(s.clock.root&&d.root!=s.clock.root)||
           (s.clock.loaded&&d.loaded!=s.clock.loaded)||(graph&&d.manager!=graph)||
           (s.clock.manager&&d.manager!=s.clock.manager))return abandon("bindingChanged");
        if(!live||x.mask<0||!s.form||!s.cell||!s.clock.loaded||!s.clock.root||!graph||!s.clock.manager){
            x.state="RecoveryPending";x.cleanup="awaitVisibility";return true;
        }
        if(d.form!=s.form||!s.cell||d.root!=s.clock.root||d.loaded!=s.clock.loaded||
           d.manager!=graph||graph!=s.clock.manager)return abandon("bindingChanged");
        // F910: an ADS transition crossed a cell with the very same private
        // layer. Rebind only the OFF obligation, not propulsion. Confirm the
        // marker and idle again on the new side before an event is possible.
        const bool migrated=d.cell!=s.cell;
        d.cell=s.cell;
        // Preserve the old slide ID for diagnostics and OFF only. No ON,
        // AP, sound restart, speed or entry curve can be armed from Cleanup.
        x.id=d.id;x.lower=true;x.mode=slideModes[int(mode)];x.trace=opts.trace;x.high=opts.high;
        x.reserve=true;x.state="Cleanup";x.recovery="releaseOnly";x.animation="WOFLower";
        x.dir=labels[key];x.cleanup="verifyMask";x.cancel="contextChanged";
        // A native sprint resumed before streaming. Keep tracking the
        // private marker through its own timer, never send OFF into it.
        if(d.observeOnly){x.cleanup="nativeRetirement";return true;}
        if(migrated){x.cleanup="rebindRelease";return true;}
        if(prev.cleanupID!=d.id||prev.id!=d.id||old.frame+1!=s.frame||!same||
           prev.mask!=1||old.clock.root!=d.root||old.clock.loaded!=d.loaded||
           old.clock.manager!=d.manager)return true;
        if(d.delivered||d.attempts>=2){x.cleanup="awaitOff";return true;}
        if(!ready||s.time<d.next||s.stop!=Stop::ok||s.ground!=1||!x.safeGround||
           prev.idle!=0||s.e4.token.pending||s.e4.graphAvailable!=1||
           !neutralGraph(s)||externalAnimation(s)||!idleDrawnGun(s)||
           s.e4.primary||s.otherCombatHeld||s.secondaryHeld)return true;
        x.dispatch=x.off=true;x.watchdog=d.attempts++>0;
        d.next=s.time+.22;x.cleanup="releaseRequested";
        return true;
    }
    bool matches(const Snapshot& s,P graph)const{
        return player==s.player&&cell==s.cell&&form==s.form&&root==s.clock.root&&manager==graph&&
               (!loaded||loaded==s.clock.loaded)&&(!generation||generation==s.e4.token.generation);
    }
    void stop(SlideSample& x,const char* reason,bool failure=false){
        x.exit=reason;x.state="Recovering";x.recovery="released";x.reserve=true;
        x.authorized=x.dispatch=false;x.watchdog=failure;
        cooldown=std::max(.2,curve.cooldown);
        waitRelease=started&&!opts.resume;
        phase=SlidePhase::Cooldown;started=false;privateLayer=false;resumeHeld=false;
        if(failure){
            disabled=true;proof=false;clip={};approach={};
            if(mode==SlideMode::WOFControlled&&!opts.auditOnlyPreflight){
                timedOut={player,loaded,root,manager,form,revision,0,0,generation,true};
                sawTimedOutMask=observed&&x.mask==1;
            }
        }
    }
    void sample(Snapshot& s,const Snapshot& old,bool same){
        auto& x=s.slide;
        x.deadline75=bufferDeadline75;
        x.id=id;x.mode=slideModes[int(mode)];x.dir=labels[key];x.stamp=since*1000;
        x.requestWallMs=(s.time-since)*1000.;
        if(simClockValid)x.requestSimMs=(s.clock.simTime-requestSim)*1000.;
        x.entrySpeed=entrySpeed;x.entryAngle=curve.entry*180/pi;x.lower=lower();
        x.launchX=launchX;x.launchY=launchY;x.launchActor=launchActor;x.launchCamera=launchCamera;
        x.launchGeneration=generation;
        const auto ray=axis(curve.entry);
        const auto ux=s.pos.x-launchX,uy=s.pos.y-launchY;
        x.along=ux*ray.x+uy*ray.y;x.cross=ux*ray.y-uy*ray.x;
        x.tacticalSlide=tactical;
        if(lower()){
            x.targetDistance=curve.distance(curve.duration);
            x.plannedMs=int(std::lround(curve.duration*1000));
            x.clamped=curve.timeAdjusted||std::abs(x.targetDistance-curve.wanted)>.05;
        }
        x.trace=opts.trace;x.high=opts.high;
        x.fire=s.e4.primary;x.apBefore=old.ap;
        if(same&&s.gameDt>0&&s.gameDt<=.166f){
            const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
            const float d=std::hypot(dx,dy);
            if(std::isfinite(d)&&d<2000*s.gameDt+2){
                const auto dt=old.slide.write&&SlideClock67::transition(old,old.slide.writtenDt67)?
                    old.slide.writtenDt67:old.gameDt>=.001f&&old.gameDt<=.166f?old.gameDt:s.gameDt;
                x.actual=d/dt;
                if(d>.02f){
                    auto yaw=std::atan2(dx,dy);
                    x.actualAngle=yaw*180/pi;x.error=std::abs(wrap(yaw-curve.direction))*180/pi;
                }
                if(started)distance+=d;
            }
        }
        x.distance=distance;x.elapsed=float(elapsed);
        x.progress=float(std::min(elapsed/curve.duration,1.));
        x.shadowSpeed=curve.step(elapsed,s.gameDt);x.shadowDistance=float(curve.distance(elapsed));
    }
    // Pump consumes this publication once, before the next input. If it is
    // superseded, do not construct a new event receipt on a newer frame.
    static bool neutralGraph(const Snapshot& s){
        return !s.vanilla&&!s.toggled&&!s.requested&&s.e4.sprinting==0&&s.e4.sync==0&&
            s.e4.camera==0&&s.e4.driven==0&&s.pose.graph==0&&!s.pose.held&&!s.pose.pending;
    }
    // The legacy forward branch rescales engine sprint speed (unifiedWrite)
    // without authorizing a virtual sprint (applied=false). This is only a
    // ticket to request our OWN stop. It can never authorize a slide write.
    static bool ownedForwardStop(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& t=old.e4.token;
        auto forward=[](const Snapshot& v){
            return !v.unifiedGraph&&v.vanilla&&v.e4.sprinting==1&&v.e4.sync==0&&
                v.e4.camera==0&&v.e4.graphAvailable==1&&v.e4.driven==0&&
                v.pose.names&&v.pose.graph==0&&!v.pose.held&&!v.pose.pending&&
                v.move.dir==F&&mappedDirection(v.buttons)==F&&v.intent()&&
                !v.e4.primary&&!v.secondaryHeld&&!v.otherCombatHeld&&!externalAnimation(v)&&
                !nativeTakeover(v)&&ownsEvents(v.e4.mode)&&idleDrawnGun(v);
        };
        return t.id&&t.proof&&t.confirmed&&t.watchArmed&&!t.pending&&!t.extraStops&&
            !t.stopCancelled&&!std::strcmp(t.owner,"WOF")&&!old.e4.queued&&
            t.generation&&t.generation==s.e4.token.generation&&forward(old)&&forward(s)&&
            old.speed.native&&old.speed.permitted&&r.unifiedWrite&&!r.applied&&
            r.evidence.index&&r.evidence.write==r.evidence.index;
    }
    // Only this exact installed package has a leg generator whose
    // world-from-model weight is zero (neutral reference weight = 1).
    // Check the graph pair, timer/rule, ZK DLL + clip hashes at load, then
    // require the runtime binding and live marker before even evaluating the
    // approach. No playback, AP debit or propulsion at this stage.
    bool bindIsolated(const Snapshot& s,P graph,const Settings& cfg){
        if(!s.slide.providerVerified||cfg.slide.auditOnlyPreflight||
           !s.player||!s.form||!s.cell||!graph||graph!=s.clock.manager||
           !s.clock.root||!s.clock.loaded||!s.e4.token.generation||
           s.revision!=cfg.revision||s.slide.mask!=0||s.weapon!=3||s.e4.weaponType!=9||
           !s.pose.names||!idleDrawnGun(s)||s.stop!=Stop::ok||!s.slide.safeGround||
           s.ground!=1||externalAnimation(s)||!SlideDrive::read(s).clear()||
           s.e4.sync!=0||s.e4.sprinting!=0||s.e4.camera!=0||nativeTakeover(s)||
           (s.pose.graph!=0&&s.pose.graph!=48)||s.vanilla||
           rejectedLayer.sameRig(s,graph))return false;
        clip={s.player,s.clock.loaded,s.clock.root,graph,s.form,s.revision,0,0,s.e4.token.generation,true};
        compatible=SlideCompatibility::read(cfg);
        return true;
    }
    // The XY sample belongs to the preceding filter output. Around a single
    // long tick require agreement on both sides of that tick. Missing hooks,
    // a timer ramp, contact with an obstacle or a change of rig fail closed.
    bool measuredContinuation(const Snapshot& s,const Snapshot& old,const Result& r,P graph)const{
        const auto& x=s.slide;
        const auto& p=old.slide;
        const auto& e=r.evidence;
        const double wall=s.time-old.time;
        if(!(x.policy67>=2&&x.policy67==p.policy67&&started&&charged&&observed&&proof&&
             (phase==SlidePhase::Sliding||phase==SlidePhase::Braking)&&!blocked&&
             mode==SlideMode::WOFControlled&&!opts.auditOnlyPreflight&&opts.steeringMode==0&&
             clip.isolatedProvider&&s.zk&&old.zk&&id&&id==p.id&&last==old.frame&&
             old.frame+1==s.frame&&wall>0&&wall<.12&&revision==s.revision&&revision==old.revision&&
             generation&&matches(s,graph)&&matches(old,graph)&&s.clock.manager==graph&&
             old.clock.manager==graph&&old.clock.loaded&&old.clock.loaded==s.clock.loaded&&
             p.providerVerified&&x.providerVerified&&p.safeGround&&x.safeGround&&p.mask==1&&x.mask==1&&
             p.write&&p.entryArmed&&p.lower&&p.reserve&&p.proof&&p.authorized&&p.idle==0&&
             p.actorBlockFlags==0&&!p.off&&!p.dispatch&&!p.recheck67a&&p.sameDamper&&
             s.ground==1&&s.camera==8&&s.external==Yield::none&&!externalAnimation(s)&&
             SlideDrive::read(s).clear()&&neutralGraph(s)&&!s.jumpEdge&&!s.sneakEdge&&
             s.clock.damperForm&&s.clock.damperForm==old.clock.damperForm&&
             s.clock.dampen==old.clock.dampen&&s.clock.damperReference==old.clock.damperReference&&
             SlideClock67::sameReading(s.clock.scale,old.clock.scale)&&
             r.seen&&!r.applied&&!r.unifiedWrite&&e.index&&e.index==p.expectedIndex&&
             e.update&&e.update==p.expectedUpdate&&e.calls==1&&e.earlyCalls==1&&
             e.index==boundary.index+1&&e.update==boundary.update+1&&
             SlideClock67::sameReading(e.movementDt,p.writtenDt67)&&
             SlideClock67::sameReading(e.movementDt,old.gameDt)&&
             SpeedOwnership::closeSpeed(r.after,p.requested)&&
             std::abs(wrap(r.local-(p.world-p.basis(old.actor))))<=SpeedOwnership::angleTolerance&&
             std::abs(s.pos.z-old.pos.z)<1&&s.ap>=0&&old.ap>=0&&s.ap+.01f>=old.ap))return false;
        if(p.singleStep67a){
            if(!(SlideClock67::single(old,e.movementDt)&&SlideClock67::measured(s)&&
                 s.gameDt<=.04f&&wall<.06))return false;
        }else if(!(SlideClock67::measured(old)&&old.gameDt<=.04f&&SlideClock67::longTick(s)&&
                   std::abs(wall-s.clock.realEngineDt)<=.25*old.clock.realEngineDt&&
                   s.stop==Stop::ok&&idleDrawnGun(s)&&!s.otherCombatHeld&&!s.e4.primary&&!s.secondaryHeld))
            return false;
        // Same XY agreement window as the existing one-step native witness.
        const auto ray=axis(p.world);
        const float expected=r.after*e.movementDt;
        return expected>.25f&&std::hypot(s.pos.x-old.pos.x-ray.x*expected,
            s.pos.y-old.pos.y-ray.y*expected)<=expected*.065f+.03f;
    }
    static bool freshFilter(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& e=r.evidence;
        // Never cross an intervening AP debit that WOF didn't account for.
        return r.seen&&e.update&&e.index&&e.earlyCalls==1&&e.calls==1&&
            SlideClock67::paired(old,e.movementDt)&&
            s.frame==old.frame+1&&s.time>old.time&&
            ((s.time-old.time<.10&&s.gameDt>=.001f&&s.gameDt<=.08f)||
             (s.slide.singleStep67a&&s.time-old.time<.12&&SlideClock67::longTick(s)))&&
            (!old.slide.singleStep67a||s.slide.recheck67a)&&s.ap>=0&&old.ap>=0&&
            old.debit>=0&&s.ap+.01f>=old.ap-old.debit-old.slide.debit&&
            r.after>=0&&r.after<=900;
    }
    void checkTimeout(Snapshot& s,const Snapshot& old,const Settings& cfg,P graph,
                      bool normalPair,const Result& result){
        if(!disabled||!timedOut.player||cfg.slide.selected()!=SlideMode::WOFControlled||
           cfg.slide.auditOnlyPreflight)return;
        const auto& x=s.slide;
        const auto& p=old.slide;
        s.slide.gateCause="watchdogQuarantine";
        if(!normalPair||owned()||phase!=SlidePhase::Idle||cleanup.id||
           !x.providerVerified||!p.providerVerified||!s.zk||!old.zk||
           !s.player||s.player!=old.player||s.cell!=old.cell||!s.form||s.form!=old.form||
           !graph||graph!=s.clock.manager||graph!=old.clock.manager||
           !s.clock.root||s.clock.root!=old.clock.root||!s.clock.loaded||
           s.clock.loaded!=old.clock.loaded||!s.e4.token.generation||
           s.e4.token.generation!=old.e4.token.generation||s.revision!=old.revision||
           s.revision!=cfg.revision||s.stop!=Stop::ok||old.stop!=Stop::ok||
           !x.safeGround||!p.safeGround||x.mask!=0||p.mask!=0||p.reserve||
           s.ground!=1||old.ground!=1||!neutralGraph(s)||!neutralGraph(old)||
           !idleDrawnGun(s)||!idleDrawnGun(old)||!s.pose.names||!old.pose.names||
           !SlideDrive::read(s).clear()||!SlideDrive::read(old).clear()||
           externalAnimation(s)||externalAnimation(old)||!freshFilter(s,old,result))return;
        // A cell, setting or weapon change alone is not a replacement rig.
        // A missing ON followed by arbitrary zeros cannot prove an OFF.
        const bool replaced=!timedOut.sameRig(s,graph);
        if(!replaced&&!sawTimedOutMask)return;
        disabled=false;timedOut={};sawTimedOutMask=false;
        forget(s,replaced?"watchdogNewRig":"watchdogMaskCleared");
    }
    // Called only with an already-certified clip and two consecutive
    // filter receipts. The real filter still checks the new actor/cell,
    // controls and dynamic-idle slot before any write on the new side.
    bool linkBoundary(Snapshot& s,const Snapshot& old,const Result& result,P graph)const{
        const auto& p=old.slide;
        if(!proof||cleanup.id||!matches(old,graph)||!clip.sameBinding(s,graph)||
           !SlideBoundary::compatible(s,old,result))return false;
        const bool direct=SlideBoundary::direct(s,old,result);
        if(!owned())return direct&&phase!=SlidePhase::ExternalOwned&&s.stop==Stop::cell&&old.stop==Stop::ok&&
            !p.reserve&&p.mask==0&&result.unifiedWrite&&!old.e4.token.pending&&
            std::abs(wrap(old.actor+result.local-old.move.angle))<=.09f;
        const bool aim=s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")&&
            (s.secondaryHeld||s.gun==6||s.gun==8);
        if(!(mode==SlideMode::WOFControlled&&(phase==SlidePhase::Sliding||phase==SlidePhase::Braking)&&
             started&&observed&&charged&&last==old.frame&&p.id==id&&p.entryArmed&&p.mask==1&&
             !p.off&&!p.dispatch&&p.actorBlockFlags==0&&p.idle==0&&slideUpper(s)&&
             (s.stop==Stop::cell||aim)))return false;
        if(!direct&&!(s.stop==Stop::cell&&!blocked&&clip.isolatedProvider&&clip.certified&&
            !opts.auditOnlyPreflight&&opts.steeringMode==0&&!opts.steer&&
            neutralGraph(s)&&SlideDrive::read(s).clear()&&SlideDrive::read(old).clear()&&
            boundary.ramp(s,old,result)))return false;
        s.slide.id=id;
        s.slide.boundaryLinked=true;
        const bool linked=linkSlideReceipt(s,old,result)&&s.slide.sameDamper;
        s.slide.boundaryLinked=linked;
        if(linked&&!direct)s.slide.gateCause="pairedRamp";
        return linked;
    }
    static bool passiveWatch(const Snapshot& s,const Snapshot& old){
        const auto& t=old.e4.token;
        return t.pending&&t.watchArmed&&t.proof&&t.id&&t.generation&&
            std::isfinite(t.firstStop)&&std::isfinite(t.actorOff)&&std::isfinite(t.graphOff)&&
            t.actorOff>=t.firstStop&&t.graphOff>=t.firstStop&&!old.e4.queued&&
            old.slide.mask==0&&s.slide.mask==0&&old.slide.idle==0&&
            old.e4.graphAvailable==1&&s.e4.graphAvailable==1&&
            old.clock.manager&&s.clock.manager==old.clock.manager&&
            old.clock.root&&old.clock.root==s.clock.root&&neutralGraph(old)&&neutralGraph(s);
    }
    // At the first dual-zero edge the previous sample can still have BOTH
    // sprint flags. The animation owner records actorOff/graphOff later in
    // this input update. slidePump rechecks the *updated* token, then reads
    // the live actor, graph, idle and lower marker before arming a timeline.
    static bool fallingWatch(const Snapshot& s,const Snapshot& old){
        const auto& t=old.e4.token;
        // A staggered fall can retire on the first fully neutral tick too,
        // but only if the missing flag was observed OFF after the same STOP.
        // The pump must still see both completed stamps before dispatch.
        const bool releasedActor=!old.vanilla&&old.e4.sprinting==1&&
            t.actorOff>=t.firstStop&&t.actorOff<=old.time*1000;
        const bool releasedGraph=old.vanilla&&old.e4.sprinting==0&&
            t.graphOff>=t.firstStop&&t.graphOff<=old.time*1000;
        const bool staggered=(releasedActor||releasedGraph)&&!t.extraStops&&!t.stopCancelled&&
            !nativeTakeover(old)&&!externalAnimation(old)&&!old.pose.held&&!old.pose.pending&&
            !old.e4.primary&&!old.otherCombatHeld&&!old.secondaryHeld&&old.pose.graph==0&&
            old.slide.lower&&old.slide.reserve&&old.slide.id&&old.slide.id==s.slide.id;
        return t.pending&&t.watchArmed&&t.proof&&t.id&&t.generation&&
            t.generation==s.e4.token.generation&&std::isfinite(t.firstStop)&&!old.e4.queued&&
            ((old.vanilla&&old.e4.sprinting==1)||staggered)&&old.e4.sync==0&&old.e4.driven==0&&
            old.slide.mask==0&&s.slide.mask==0&&old.slide.idle==0&&
            old.e4.graphAvailable==1&&s.e4.graphAvailable==1&&neutralGraph(s)&&
            old.clock.manager&&old.clock.manager==s.clock.manager&&
            old.clock.loaded&&old.clock.loaded==s.clock.loaded&&old.clock.root&&old.clock.root==s.clock.root;
    }
    template<class Settle>
    void update(Snapshot& s,const Snapshot& old,const Result& result,const Settings& cfg,
                P graph,bool same,bool focus,bool down,bool ready,bool masks,Settle settle){
        auto& x=s.slide;
        const auto& prev=old.slide;
        const auto selected=cfg.slide.selected();
        x.policy67=cfg.ownershipMode;
        clock67.observe(s,old,result,same);
        const auto drive=SlideDrive::read(s);
        x.drivePath=drive.label();
        const bool emergency=releaseRequested;
        releaseRequested=false;
        if((s.gameDt>.08f||prev.singleStep67a)&&same&&focus&&ready&&masks&&!emergency&&
           cfg.enabled&&selected==SlideMode::WOFControlled&&measuredContinuation(s,old,result,graph)){
            x.recheck67a=prev.singleStep67a;
            x.singleStep67a=!prev.singleStep67a;
        }
        const bool ordered=boundary.capture(s,old,result);
        if(!same&&ordered&&focus&&ready&&masks&&cfg.enabled&&!disabled&&!emergency&&
           selected==SlideMode::WOFControlled&&linkBoundary(s,old,result,graph)){
            same=true;x.boundaryLinked=true;cell=s.cell;
        }
        x.monitored=cfg.slide.trace;
        x.vk=cfg.slide.hotkey;x.foreground=focus;x.down=down;
        x.mode=slideModes[int(selected)];
        const bool previouslyDown=hot;
        const bool fresh=armed&&focus&&same&&!emergency&&s.revision==old.revision;
        retry75.event="none";
        if(emergency||cleanup.id||x.mask!=0)retry75.discard("protected");
        bool edge=fresh&&down&&!hot;
        x.physicalEdge=down&&!previouslyDown;
        x.keyEdge=edge;
        if(!s.sprint||s.sprintRenewed||!same||!cfg.enabled)waitRelease=false;
        const bool validDt=s.gameDt>0&&s.gameDt<=.166f&&std::isfinite(s.gameDt);
        const double dt=validDt?s.gameDt:0.;
        const bool live=s.camera==8&&std::isfinite(s.yaw)&&s.player&&s.cell&&focus&&s.stop!=Stop::loading&&
            s.stop!=Stop::menu&&s.stop!=Stop::controls&&s.stop!=Stop::invalid&&s.stop!=Stop::actor;
        hot=down;armed=live&&same;
        if(disabled)checkTimeout(s,old,cfg,graph,live&&same&&ordered&&ready&&masks&&
             cfg.enabled&&!emergency&&!down&&!previouslyDown&&fresh,result);
        // A long gap invalidates live authority, not static graph evidence.
        const bool binding=cfg.enabled&&selected==SlideMode::WOFControlled&&s.zk&&
            masks&&!disabled&&s.camera==8&&s.stop!=Stop::loading&&s.stop!=Stop::actor&&
            s.stop!=Stop::invalid&&s.stop!=Stop::controls&&s.stop!=Stop::menu;
        bindingCheck(s,cfg,graph,masks);
        if(binding&&live&&same&&ready&&!owned()&&!cleanup.id&&!clip.player&&
           phase!=SlidePhase::ExternalOwned&&!emergency)bindIsolated(s,graph,cfg);
        x.compatibility=clip.player?(clip.isolatedProvider?"isolatedLayer":"clipWitness"):
            !x.providerVerified?"providerUnavailable":rejectedLayer.sameRig(s,graph)?
            "layerRejected":"bindingPending";
        const bool bound=binding&&(!clip.player||clip.sameBinding(s,graph));
        const bool pinned=clip.isolatedProvider;
        const bool liveDrive=drive.clear()||(!pinned&&SlideDrive::confirmed(s));
        const bool clockGap=(!x.singleStep67a&&(s.gameDt>.08f||s.time<=old.time||s.time-old.time>=.10))||
            (prev.singleStep67a&&!x.recheck67a);
        if(proof&&(!bound||!live||!matches(s,graph)||!same||!validDt||!ready||
            s.revision!=revision||externalAnimation(s)||s.ground!=1||
           (pinned&&(!liveDrive||!x.safeGround||x.mask<0||clockGap))||
            (clip.player&&s.clock.loaded!=old.clock.loaded))){
            const char* cause=s.stop==Stop::menu?"menu":s.stop==Stop::otherCamera?"cameraGuard":
                !live?"notLive":externalAnimation(s)?"external":!validDt?"clock":
                !bound||!ready?"binding":!liveDrive?x.drivePath:
                pinned&&clockGap?"clockGap":
                !same?"discontinuity":s.ground!=1||!x.safeGround?"ground":x.mask<0?"maskUnknown":"runtime";
            suspend(s,cause);
        }
        if(!proof&&clip.player){
            if(!std::strcmp(suspendedBy,"none"))suspend(s,"recheck");
            x.gateCause=suspendedBy;
            x.gateAgeMs=float(1000*std::max(0.,s.time-suspendedAt));
        }
        const bool freshReceipt=freshFilter(s,old,result);
        const bool qualifiedPair=!pinned||(freshReceipt&&x.providerVerified&&prev.providerVerified&&
             liveDrive&&SlideDrive::read(old).clear()&&clip.sameBinding(old,old.clock.manager));
        // Never let another owner or a stuck marker trigger a force reset.
        // Refresh only partial evidence during a new healthy observation.
        if(watch75.poll(s.time,bound&&live&&same&&ready&&masks&&binding&&qualifiedPair&&
            !owned()&&!cleanup.id&&phase!=SlidePhase::ExternalOwned&&s.slide.mask==0&&
            s.stop==Stop::ok&&s.ground==1&&s.slide.safeGround&&!externalAnimation(s),
            !proof||watch75.consecutive>=2||watch75.flaps>=3)){
            ++watch75.attempts;
            approach={};recoveryApproach={};fileCheck={};clip.samples=0;clip.verified=0;
            x.recovery="refreshWitnesses";
        }
        const bool ordinary=!proof&&bound&&live&&same&&ready&&!owned()&&!cleanup.id&&qualifiedPair&&
            phase!=SlidePhase::ExternalOwned&&(!down||edge||retry75.pending())&&s.clock.manager==graph;
        if(!ordinary)approach={};
        // Only the same proven isolated rig may requalify on paired virtual
        // sprint windows. No old movement, input or AP grant is inherited.
        const bool returning=ordinary&&pinned&&clip.certified&&ordered;
        if(!returning)recoveryApproach={};
        const bool matchedGait=returning&&recoveryApproach.observe(s,old,result,true);
        const bool movingCheck=(ordinary&&approach.observe(s,old,result))||matchedGait;
        if(movingCheck)x.gate="approachOnly";
        if(!proof&&clip.player){
            const bool freshBinding=bound&&live&&ready&&same&&s.revision==old.revision&&qualifiedPair&&
                (!clip.generation||(s.e4.graphAvailable==1&&liveDrive&&
                 std::isfinite(s.ap)&&s.ap>=0&&s.clock.loaded&&s.clock.root));
            const bool clean=freshBinding&&!owned()&&!cleanup.id&&phase!=SlidePhase::ExternalOwned&&
                old.frame+1==s.frame&&old.cell==s.cell&&s.cell&&clip.sameBinding(old,old.clock.manager)&&
                validDt&&dt<=.08&&s.time>old.time&&s.time-old.time<.10&&s.stop==Stop::ok&&
                !externalAnimation(s)&&s.ground==1&&s.slide.safeGround&&s.weapon==3&&
                s.e4.weaponType==9&&s.slide.mask==0&&prev.mask==0&&!s.e4.primary&&
                !s.otherCombatHeld&&!s.secondaryHeld&&s.gun!=4&&(!s.sprint||pinned)&&!down&&
                s.move.dir==None&&!(s.buttons&15)&&std::abs(s.pos.z-old.pos.z)<4&&
                std::hypot(s.pos.x-old.pos.x,s.pos.y-old.pos.y)<8*dt&&
                neutralGraph(s)&&!old.e4.token.pending&&
                (!pinned||(ordered&&idleDrawnGun(s)&&idleDrawnGun(old)&&!externalAnimation(old)&&
                 neutralGraph(old)&&old.move.dir==None&&old.slide.mask==0&&!old.slide.reserve&&
                 !result.unifiedWrite&&!result.applied&&result.after<=8&&
                 result.controllerSpeed>=0&&result.controllerSpeed<=8));
            clip.verified=clean?clip.verified+dt:0;
            clip.samples=clean?clip.samples+1:0;
            x.recheckMs=float(1000*clip.verified);
            x.gate=clean?"rechecking":"suspended";
            // Either a previously witnessed clip or a verified neutral-root
            // overlay. Never inherit the approach's velocity or AP rights.
            const bool rollingCheck=freshBinding&&movingCheck&&clip.sameBinding(old,old.clock.manager)&&
                !old.e4.token.pending&&!s.requested&&!s.toggled&&!s.pose.pending&&
                (neutralGraph(s)||(s.vanilla&&s.e4.sprinting==1&&old.e4.token.proof)||
                 // poses.queue publishes the current ownership flags AFTER
                 // this controller. Require the previous receipt and a
                 // matching live state read from the very same manager.
                 (!s.vanilla&&!nativeGraph(s)&&s.e4.sprinting==0&&s.e4.camera==0&&
                  s.pose.names&&s.e4.graphAvailable==1&&s.pose.graph==48&&
                  old.pose.held&&!old.pose.pending&&old.pose.request&&old.pose.graph==48&&
                  (s.move.dir!=F||(s.unifiedGraph&&old.unifiedGraph&&virtualPoseAxes(s)))&&
                  s.intent()&&old.intent()));
            if(rollingCheck){
                x.recheckMs=float(1000*(matchedGait?recoveryApproach.elapsed:approach.elapsed));
                if(matchedGait)x.compatibility="isolatedGaitPair";
            }
            if((clip.verified>=(pinned?.18:.22)&&clip.samples>=4)||rollingCheck){
                // The next C edge still needs the normal AP/heading checks,
                // empty dynamic slot, fresh private marker and filter receipt.
                player=s.player;cell=s.cell;revision=s.revision;manager=graph;
                form=s.form;loaded=s.clock.loaded;root=s.clock.root;generation=s.e4.token.generation;
                proof=true;clip.certified=pinned;watch75.recovered(s.time);x.gate="revalidated";suspendedBy="none";
                clip.verified=0;clip.samples=0;
            }
        }else if(proof)x.gate=x.boundaryLinked?"cellLinked":"ready";
        if(idleComparison&&(!live||!same||!matches(s,graph)||s.revision!=revision||!ready||
            !masks||externalAnimation(s)||selected!=SlideMode::WOFControlled))idleComparison=false;
        if(live&&same)cooldown=std::max(0.,cooldown-dt);
        if(phase==SlidePhase::Cooldown&&cooldown<=0)phase=SlidePhase::Idle;
        if(emergency&&owned()){
            sample(s,old,same);
            retireMask(old,s);
            stop(x,"emergencyRelease");return;
        }
        if(cleanupTick(s,old,graph,same,live&&validDt,ready,masks))return;
        if(!owned()&&phase!=SlidePhase::ExternalOwned&&x.mask==1){
            // Unattributed layers are not permission to send a global stop.
            x.state="BindingLost";x.recovery="observeMask";x.reject="noMaskOwner";return;
        }
        if(emergency)return;
        const bool prior=same&&old.intent()&&!old.motion.tail()&&
            (result.applied||(old.vanilla&&old.e4.token.proof&&!old.e4.token.pending));
        // An isolated rejected ray earns zero time and can never launch a slide.
        // Keep previously earned time only across the certified single gap.
        sprintAge=s.sprintRenewed?0:prior?sprintAge+dt:(s.sprintAgePause&&same&&live&&ordered&&validDt?sprintAge:0);
        x.minSprint67a=cfg.slide.minimum;x.sprintAge67a=sprintAge;x.cooldownLeft67a=cooldown;
        x.stepSample=prior&&live&&binding&&proof&&pinned&&ordered&&qualifiedPair&&x.policy67>=2&&
            s.stop==Stop::ok&&sprintAge>0&&SlideStepWitness::paired(s,old,result);
        // E75 C is a press. Preserve a qualified tap through a short
        // revalidation, only while the original sprint and binding survive.
        const bool retained75=cfg.ownershipMode>=2&&binding&&live&&same&&focus&&fresh&&
            !emergency&&!cleanup.id&&phase==SlidePhase::Idle&&ready&&prior&&ordered&&
            pinned&&qualifiedPair&&s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.10&&
            s.intent()&&s.sprint&&!s.sprintRenewed&&!s.vanilla&&s.stop==Stop::ok&&idleDrawnGun(s)&&
            !s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&!s.jumpEdge&&!s.sneakEdge&&
            !externalAnimation(s)&&s.slide.mask==0&&s.slide.safeGround&&s.ground==1&&
            s.move.dir!=None&&s.move.dir==old.move.dir&&s.canSprintAP()&&
            !cfg.slide.auditOnlyPreflight&&s.e4.token.generation;
        const intentbuf::Sample obs75{{s.player,s.clock.root,graph,s.clock.loaded,s.e4.token.generation,1},
            s.frame,s.frame,intentbuf::micros(s.time),s.clock.simTime,down,s.move.dir!=None,unsigned(!retained75)};
        if(edge||!retained75)retry75.discard(edge?"newEdge":"protected");
        if(retry75.pending()&&retry75.offer(obs75,s.cell,s.form,s.move.dir,s.revision,proof)){
            edge=true;x.buffered75=retry75.origin;x.input="slideRecheck";++watch75.attempts;
        }
        const bool nativeEdge=cfg.enabled&&s.zk&&s.sneakEdge&&live&&selected!=SlideMode::Disabled;
        x.nativeEdge=nativeEdge;
        // A crouch edge is an observation, not a 2.5 s exclusive lock.
        // A fresh probe can follow a failed crouch only with a new movement
        // receipt, no external action and a verified empty idle slot.
        const bool clear=phase==SlidePhase::ExternalOwned&&!observed&&prev.id==id&&prev.idle==0&&
            prior&&live&&!externalAnimation(s)&&!s.sneakEdge&&s.intent()&&age>=.2;
        if(phase==SlidePhase::ExternalOwned&&(nativeEdge||age>2.5||!live||!same||clear))phase=SlidePhase::Idle;
        if(s.sneakEdge||(!previouslyDown&&down)){
            x.input=!focus?"background":!cfg.enabled?"disabled":!live?"noPlayerControl":
                nativeEdge?"ZKCrouch":s.sneakEdge?"noNativeRoute":!fresh?"rearmKey":
                selected<SlideMode::Diagnostic?"nativeMode":phase==SlidePhase::ExternalOwned?"nativeBusy":
                owned()?"duringSlide":"probe";
        }
        if(!owned()&&phase!=SlidePhase::ExternalOwned&&(nativeEdge||
           (edge&&selected>=SlideMode::Diagnostic&&cfg.enabled))){
            const bool native=nativeEdge;
            usingComparison=false;
            mode=native?SlideMode::NativeZK:selected;opts=cfg.slide;
            id=s.frame;last=s.frame;key=mappedDirection(s.buttons);
            player=s.player;cell=s.cell;manager=graph;form=s.form;root=s.clock.root;revision=s.revision;
            loaded=s.clock.loaded;generation=s.e4.token.generation;
            launchX=s.pos.x;launchY=s.pos.y;launchActor=s.actor;launchCamera=s.yaw;
            since=s.time;elapsed=age=blocked=neutral=0;distance=0;quiet=offAttempts=0;
            bufferDeadline75=x.buffered75?retry75.queue.get(retry75.key).deadline:0;
            requestSim=s.clock.simTime;sprintTicket=old.e4.token.id;stopAck=0;resumeHeld=false;simClockValid=true;
            stationary=awaitingMask=releaseOnLand=false;
            standingZ=nanf32;heightSamples=loweredSamples=0;
            nativePath={};fileCheck={};drift={};witnessedOff=privateLayer=offAccepted=false;
            observed=started=charged=false;ending="none";
            tactical=old.tactical.active&&opts.tactical;
            cost=opts.ap&&s.godMode!=1?(tactical?opts.apTactical:opts.apNormal)*
                float(SlideOptions::valid(opts.apScale,0.,3.,1.)):0;
            x.cost67a=cost;
            const float speed=tactical?cfg.speed.target[6]:old.speed.ordinarySprint;
            curve.start(opts,tactical,std::isfinite(speed)&&speed>0?speed:cfg.speed.target[tactical?6:5],
                        key!=None?wrap(s.yaw+int(key)*pi/4):s.move.angle);
            entrySpeed=same&&validDt&&old.gameDt>=.001f&&old.gameDt<=.166f?
                std::hypot(s.pos.x-old.pos.x,s.pos.y-old.pos.y)/old.gameDt:nanf32;
            sample(s,old,same);
            if(native){
                phase=SlidePhase::ExternalOwned;x.state="ExternalOwned";
                x.eligible=prior?1:-1;x.reject=prior?"none":"noPriorSprint";
                return;
            }
            const auto reject=[&](const char* why){
                if(x.buffered75)retry75.discard(why);
                x.eligible=0;x.reject=why;x.state="Rejected";
            };
            if(!s.zk||!ready||disabled)return reject(!s.zk?"noZK":disabled?"watchdogDisabled":"bindingsUnavailable");
            if(lower()&&!masks)return reject("noPairedLowerGraph");
            if(mode==SlideMode::WOFControlled&&!proof&&opts.auditOnlyPreflight){
                // A certified clip with suspended *movement* evidence does
                // not benefit from another free-steering, unpowered clip.
                if(clip.player){x.gate="awaitRevalidation";return reject("awaitRevalidation");}
                // Following a measured bind failure, one NEW forward press
                // may compare the original dynamic IDLE, never on the
                // failing input and never with lower-layer propulsion.
                usingComparison=idleComparison&&key==F;
                mode=usingComparison?SlideMode::Diagnostic:SlideMode::LowerBody;
                x.lower=lower();x.mode=slideModes[int(mode)];
                x.recovery=usingComparison?"idleComparison":"preflight";
                if(!usingComparison)x.gate="preflight";
            }
            if(cooldown>0)return reject("cooldown");
            if(!live||!validDt)return reject(!live?"noPlayerControl":"invalidDelta");
            // A live reload owns its weapon graph. Never force Ready or replay reload.
            if(s.gun==4||s.pose.graph==4)return reject("reloadInProgress");
            if(s.otherCombatHeld||s.e4.primary||s.secondaryHeld)return reject("combatInput");
            if(externalAnimation(s)||s.jumpEdge)return reject("externalAction");
            if(!cfg.speed.enabled||!s.speed.ready)return reject("speedUnavailable");
            if(!graph||!root)return reject(!graph?"noGraph":"noRoot");
            if(!s.form||s.weapon!=3||s.e4.weaponType!=9||old.form!=s.form)return reject("weaponNotReady");
            if(s.toggled||(s.vanilla&&!old.e4.token.proof))return reject("unownedSprint");
            if(!prior)return reject("noPriorSprint");
            if(!s.intent())return reject("sprintIntentInvalid");
            if(sprintAge<opts.minimum)return reject("minimumSprint");
            if(key==None||s.move.dir!=key||old.move.dir!=key||(!opts.omni&&key!=F)||
               (mode==SlideMode::Diagnostic&&key!=F))return reject("inputDirection");
            if(!(x.error<=30&&entrySpeed>=80&&entrySpeed<=1200))return reject("actualHeading");
            if(mode==SlideMode::WOFControlled&&cost>0&&s.godMode!=0)return reject("unknownAPPolicy");
            if(mode==SlideMode::WOFControlled&&!(s.ap>=cost))return reject("insufficientAP");
            if((lower()||usingComparison)&&x.mask!=0)return reject("maskUnavailable");
            if(mode==SlideMode::WOFControlled&&!opts.auditOnlyPreflight){
                // Never change a gameplay request to a free-steering pose.
                // Retain only an otherwise qualified same-rig approval gap.
                if(!proof&&retained75&&!x.buffered75&&x.keyEdge&&clip.certified&&
                   clip.sameBinding(s,graph)&&result.unifiedWrite&&result.applied&&
                   retry75.begin(ownership::Action::Slide,obs75,s.cell,s.form,s.move.dir,s.revision,250)){
                    x.buffered75=s.frame;x.gate="awaitRevalidation";x.state="Buffered";
                    x.waiting="recheck75";x.eligible=1;watch75.lost(s.time,"bindingRecheck");
                    return;
                }
                if(!pinned||!x.providerVerified||!proof||!liveDrive||!clip.sameBinding(s,graph)){
                    x.gate="awaitRevalidation";
                    return reject(!liveDrive?x.drivePath:!pinned?x.compatibility:"awaitRevalidation");
                }
                const bool legacyStop=ownedForwardStop(s,old,result);
                if(!ordered||!qualifiedPair||!result.unifiedWrite||(!result.applied&&!legacyStop)||
                   !(result.after>=80&&result.after<=900)||prev.reserve||
                   !old.slide.safeGround||old.slide.mask!=0||externalAnimation(old)){
                    suspend(s,"priorFilter");x.gate="awaitRevalidation";x.gateCause=suspendedBy;
                    return reject("priorFilter");
                }
                const auto commanded=wrap(old.actor+result.local);
                const float observedRay=std::atan2(s.pos.x-old.pos.x,s.pos.y-old.pos.y);
                // Entry input, last actual WOF write and the displacement
                // must agree. Prefer the measured ray over a rotating yaw.
                if(!(std::abs(wrap(commanded-curve.entry))<=pi/6&&
                     std::abs(wrap(observedRay-commanded))<=pi/6&&
                     std::abs(s.pos.z-old.pos.z)<4))return reject("entryDisagreement");
                curve.entry=curve.direction=observedRay;
                x.nativeHandoff=legacyStop;
            }
            if(usingComparison)idleComparison=false;
            // Snapshot both launch plans while STOP is in flight. No speed
            // write or AP authorization occurs here, including on a fast
            // dual-zero handoff. The mask rise can refine the measured speed.
            if(lower()){
                curve.matchEntry(entrySpeed);
                rolling=curve;rolling.matchEntry(entrySpeed,true);
            }
            phase=SlidePhase::Requested;x.eligible=1;
            // Receipt for transfer into Requested only, not propulsion.
            if(x.buffered75)retry75.complete(obs75);
        }
        if(phase==SlidePhase::Idle||phase==SlidePhase::Cooldown)return;
        if(!same||!validDt||s.clock.simTime<requestSim)simClockValid=false;
        const bool continuous=last==old.frame&&old.frame+1==s.frame;
        if(s.frame!=last){
            age+=dt;last=s.frame;
            // The mask rise is t=0. Account only for elapsed steps since
            // that observation, once for geometry, physics and sound.
            if(started&&lower())elapsed+=dt;
        }
        sample(s,old,same);
        const bool receipt=prev.id==id;
        const int idle=receipt?prev.idle:-1;
        if(receipt&&continuous&&prev.off&&prev.sent&&prev.accepted==1)offAccepted=true;
        if(receipt&&continuous&&prev.entryArmed&&prev.lower&&prev.reserve&&prev.mask==1&&
           idle==0&&matches(old,old.clock.manager))privateLayer=true;
        if(!receipt||!continuous||x.mask==0||idle!=0||externalAnimation(s))privateLayer=false;
        if(phase==SlidePhase::ExternalOwned){
            x.state="ExternalOwned";
            if(idle==3){started=observed=true;x.owner=x.animation="ZKClipObserved";x.apOwner="ZKPolicy";}
            if(started)elapsed+=dt;
            if((observed&&idle==0)||age>=2.5){
                x.exit=observed&&idle==0?"nativeIdleOff":"observationEnd";
                phase=SlidePhase::Idle;
            }
            return;
        }
        x.reserve=true;x.eligible=1;x.recovery="pending";
        const auto& retired=old.e4.token;
        if(receipt&&continuous&&lower()&&prev.reserve&&retired.id&&retired.id==sprintTicket&&
           retired.generation&&retired.generation==s.e4.token.generation&&retired.watchArmed&&
           retired.pending&&retired.proof&&!retired.stopCancelled&&!retired.extraStops){
            if(old.e4.exit&&old.e4.exited==1)stopAck=retired.id;
            if(stopAck==retired.id&&prev.entryArmed&&prev.idle==0&&
               ((prev.watchOverlap==retired.id&&prev.sent&&!prev.off&&prev.mask==0)||
                prev.retiredStop==retired.id))x.retiredStop=retired.id;
        }
        if(usingComparison&&id==s.frame)x.input="fullBodyComparison";
        // Crossing a streaming boundary drops physics immediately. If the
        // exact same private mask is still running, retain only the duty to
        // release it in the new cell. Never transfer a pending start or AP.
        if(!same&&live&&validDt&&ready&&masks&&s.zk&&cfg.enabled&&started&&lower()&&
           !offAccepted&&!offAttempts&&phase!=SlidePhase::Recovering&&
           matches(old,graph)&&old.clock.loaded&&old.clock.loaded==s.clock.loaded&&
           s.player==player&&s.form==form&&root==s.clock.root&&s.clock.manager==manager&&
           s.cell&&s.cell!=cell&&s.stop==Stop::cell&&s.time>old.time&&s.time-old.time<.12&&
           receipt&&continuous&&prev.reserve&&prev.mask==1&&x.mask==1&&idle==0&&
           s.revision==revision&&s.ground==1&&x.safeGround&&!externalAnimation(s)&&neutralGraph(s)){
            cell=s.cell;ending="cellBoundary";phase=SlidePhase::Cancelling;
            x.state="Cancelling";x.recovery="releaseOnly";x.cancel=ending;offAt=age;return;
        }
        if(!same&&live&&validDt&&ready&&masks&&s.zk&&cfg.enabled&&started&&lower()&&
           phase==SlidePhase::Recovering&&receipt&&continuous&&matches(old,graph)&&
           old.clock.loaded&&old.clock.loaded==s.clock.loaded&&s.player==player&&s.form==form&&
           root==s.clock.root&&s.clock.manager==manager&&s.cell&&s.cell!=cell&&s.stop==Stop::cell&&
           s.time>old.time&&s.time-old.time<.12&&s.revision==revision&&prev.lower&&prev.reserve&&
           prev.mask==1&&x.mask==1&&idle==0&&old.e4.token.generation&&
           old.e4.token.generation==s.e4.token.generation&&s.vanilla&&old.vanilla&&
           !externalAnimation(s)&&!externalAnimation(old)){
            cleanup={id,player,s.cell,s.clock.loaded,root,manager,form,s.e4.token.generation,
                     revision,s.time+1.};
            cleanup.observeOnly=true;x.cleanupID=id;x.cleanup="nativeRetirement";
            stop(x,"contextChanged");return;
        }
        if(!live||!same||!validDt||!s.zk||s.form!=form||s.player!=player||s.cell!=cell||
           (loaded&&loaded!=s.clock.loaded)||(generation&&generation!=s.e4.token.generation)){
            retireMask(old,s);
            stop(x,"contextChanged");return;
        }
        // The edge has already been withdrawn at the input handler. This is
        // only an intent witness, never permission to toggle the actor. The
        // ordinary sprint pipeline rechecks the current held input on exit.
        if(!s.sprint||s.move.dir==None||!s.canSprintAP()||s.e4.primary||s.otherCombatHeld||
           s.secondaryHeld||s.gun==4||externalAnimation(s))resumeHeld=false;
        else if(s.suppressed&&!std::strcmp(s.admission,"withdrawnSlideExit"))resumeHeld=true;
        x.deferredSprint=resumeHeld;
        const bool changed=s.revision!=revision||!cfg.enabled||!focus;
        const bool outside=s.jumpEdge||s.sneakEdge||s.external!=Yield::none||idle>=2||
            s.ground!=1||s.stop==Stop::air||s.stop==Stop::actor||s.weapon!=3;
        if(phase==SlidePhase::Requested){
            x.state="Requested";
            if(receipt&&continuous&&prev.nativeHandoff)x.nativeHandoff=true;
            if(x.nativeHandoff&&!prev.sent){
                if(s.time-since>.42){stop(x,"legacyStopExpired");return;}
                if(s.unifiedGraph||!sprintTicket||(!continuous&&s.frame!=id)||old.e4.token.stopCancelled||
                   old.e4.token.extraStops||s.requested||s.e4.sync!=0||
                   ((s.vanilla||s.e4.sprinting!=0)&&
                    (!old.e4.token.proof||old.e4.token.id!=sprintTicket))){
                    stop(x,"legacyStopLost");return;
                }
            }
            if(mode==SlideMode::WOFControlled&&!opts.auditOnlyPreflight&&
               (!pinned||!proof||!liveDrive||!freshReceipt||!ordered)){
                stop(x,"requestOwnerLost");return;
            }
            if(receipt&&continuous&&lower()&&prev.idle==-2&&ready&&masks&&same&&!changed&&!outside)
                x.fileMotion=fileCheck.observe(s,old,result);
            else fileCheck={};
            // The first main-loop pump may be busy retiring Sprint_MSG on the
            // C edge. Preserve precisely that edge's receipt one tick longer.
            if(receipt&&continuous&&old.frame==id&&prev.stepSample&&prev.sprintAge67a>=.20&&
               !changed&&!outside&&liveDrive&&pinned&&ordered&&freshReceipt&&x.mask==0&&prev.mask==0)
                x.stepSample=true;
            if(!prev.sent&&((bufferDeadline75&&intentbuf::micros(s.time)>=bufferDeadline75)||
               (x.policy67>=2&&prev.idle==-2&&s.time-since>=.250))){
                stop(x,"requestExpired");return;
            }
            if(!prev.sent&&((edge&&id!=s.frame&&opts.cancel&&opts.second)||
               (sprintTicket&&old.e4.token.id&&old.e4.token.id!=sprintTicket)||
               s.time<since||s.time-since>.50)){
                stop(x,s.time-since>.50?"requestExpired":"requestCancelled");return;
            }
            if(lower()&&old.player==player&&old.cell==cell&&old.form==form&&old.clock.root==root&&
               old.slide.mask==0&&std::isfinite(old.upper.comZ)&&old.upper.comZ>36&&old.upper.comZ<110)
                standingZ=old.upper.comZ;
            // The MWB notification return is not the private layer receipt.
            // E5a observed mask 0 -> 1 two updates after five false returns.
            // Keep the original return; only a fresh, linked mask rise after
            // our own ON can grant the layer. Never resend or infer an IDLE.
            const bool privateOn=lower()&&prev.lower&&prev.mask==0&&!prev.off&&prev.idle==0&&
                prev.reserve&&prev.accepted==0&&continuous&&matches(s,graph)&&
                !changed&&!outside&&ready&&masks;
            if(receipt&&prev.dispatch&&prev.sent&&(prev.accepted==1||privateOn)){
                awaitingMask=prev.accepted==0;
                maskDeadline=old.time+.24;
                phase=SlidePhase::Entering;age=0;
            }else if(changed||outside||(usingComparison&&x.mask!=0)||!s.intent()||!matches(s,graph)||s.move.dir!=key||
               s.secondaryHeld||s.e4.primary||s.otherCombatHeld||s.gun==4||s.toggled||
               externalAnimation(s)||s.time-since>.50){
                if(idle>=2){
                    watch75.lost(s.time,prev.fileGuard);++watch75.consecutive;
                    if(watch75.consecutive>=2)watch75.alarm=true;
                }
                stop(x,"startInvalidated");return;
            }
            // No re-enqueue once the pump has attempted this request.
            else if(receipt&&prev.dispatch&&(prev.sent||std::strcmp(prev.reject,"none"))){
                x.reject=prev.sent?"eventRejected":prev.reject;stop(x,"dispatchFailed");return;
            }else{
                if(lower()&&receipt&&continuous&&(passiveWatch(s,old)||fallingWatch(s,old)))
                    x.watchOverlap=old.e4.token.id;
                // For a clean non-sprinting actor the same publication's
                // main-thread idle check can supply the first idle receipt.
                const bool immediate=lower()&&id==s.frame&&old.e4.graphAvailable==1&&
                    s.e4.graphAvailable==1&&old.slide.mask==0&&old.clock.manager==graph&&
                    s.clock.manager==graph&&old.clock.root==root&&old.clock.loaded&&
                    s.clock.loaded==old.clock.loaded&&!old.e4.token.pending&&neutralGraph(old);
                x.waiting=!neutralGraph(s)?"sprintGraph":old.e4.token.pending&&!x.watchOverlap?"stopReceipt":
                    lower()&&x.mask!=0?"maskUnknown":idle==-2?"zkFilenameUndriven":
                    idle==-3?"zkFormUndriven":idle==-4?"unknownIdleForm":
                    idle==-5?"idleReadFault":idle<0&&!immediate?"idleSample":idle>0?"idleOccupied":"none";
                x.dispatch=!std::strcmp(x.waiting,"none");
                // Eligible for a fresh main-thread neutral read only. Never
                // dispatch from the accepted STOP or from graph 48 itself.
                x.earlyDispatch67=x.policy67>=2&&!x.dispatch&&mode==SlideMode::WOFControlled&&
                    !opts.auditOnlyPreflight&&lower()&&receipt&&continuous&&old.frame==id&&
                    pinned&&liveDrive&&proof&&ordered&&freshReceipt&&masks&&ready&&
                    s.unifiedGraph&&old.unifiedGraph&&s.pose.graph==48&&old.pose.graph==48&&
                    old.pose.sent&&old.pose.held&&old.pose.pending&&old.pose.leaving&&
                    old.pose.accepted==1&&old.pose.request&&old.pose.generation&&
                    !old.e4.token.pending&&!s.e4.token.pending&&s.e4.sprinting==0&&
                    s.e4.sync==0&&s.e4.camera==0&&!s.vanilla&&!s.requested&&x.safeGround&&
                    prev.lower&&prev.reserve&&!prev.dispatch&&!prev.sent&&!x.nativeHandoff&&
                    x.mask==0&&prev.mask==0&&(idle==-1||idle==0)&&clip.sameBinding(s,graph);
                // A same-update STOP is only a reason to sample the
                // graph again on the main loop. It is never proof of neutral.
                x.stopProbe75=x.id==s.frame&&x.policy67>=2&&mode==SlideMode::WOFControlled&&
                    !x.dispatch&&!opts.auditOnlyPreflight&&lower()&&pinned&&ordered&&freshReceipt&&
                    proof&&liveDrive&&ready&&masks&&!x.nativeHandoff&&s.pose.graph==48&&
                    old.pose.graph==48&&old.pose.held&&old.pose.request&&s.unifiedGraph&&old.unifiedGraph;
                if(x.dispatch&&prev.retainedName)x.recovery="retiredZKFilename";
                return;
            }
        }
        const bool layer=lower()?x.mask==1:idle==1;
        if(phase==SlidePhase::Entering){
            x.state="Entering";
            // A reload may start after the accepted ON and before its marker.
            // Observe only the already-bound lower layer. No new weapon event.
            const bool simultaneousReload=lower()&&!opts.reload&&layer&&s.gun==4&&
                (s.pose.graph==4||s.pose.graph==0)&&!s.pose.pending&&!s.pose.held&&
                s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&!s.vanilla&&
                !s.toggled&&!s.requested&&s.slide.safeGround&&s.stop==Stop::combat;
            if(lower()&&(!receipt||!continuous||changed||outside||!ready||!masks||
               !matches(s,graph)||idle!=0||(!neutralGraph(s)&&!simultaneousReload)||externalAnimation(s)||x.mask<0)){
                stop(x,"entryOwnershipChanged");return;
            }
            if(mode==SlideMode::WOFControlled&&!opts.auditOnlyPreflight&&
               (!pinned||!proof||!liveDrive||!prev.entryArmed||!ordered||!freshReceipt||
                (layer&&prev.mask!=0))){
                if(layer&&prev.entryArmed&&prev.mask==0&&idle==0&&liveDrive){
                    // A matching late marker may still need its OFF. Keep
                    // that obligation only, never a movement authorization.
                    started=observed=true;age=0;ending="entryOwnerLost";phase=SlidePhase::Cancelling;
                    awaitingMask=false;
                }else{stop(x,"entryOwnerLost");return;}
            }
            if(awaitingMask){
                if(age>.16||s.time>maskDeadline){
                    x.reject="eventRejected";stop(x,"noMaskRise");return;
                }
                if(!layer){x.waiting="awaitMaskRise";return;}
                x.recovery="maskRiseAfterFalse";
                awaitingMask=false;
            }
            // The previous pump cannot yet see the current tick's driven
            // transition. Allow the read-only probe to observe its IDLE.
            const bool drivenWait=!lower()&&s.external==Yield::traversal&&s.graphDriven==1&&
                !s.jumpEdge&&!s.sneakEdge&&s.ground==1&&s.weapon==3&&idle<2;
            if(layer){
                if(lower()){
                    // F7542: actor yaw changed by 35 degrees while native
                    // sprint stopped. Inherit only momentum along the locked
                    // world ray rather than relaunching at the stale peak.
                    if(x.actual>=0&&x.actual<=1200&&std::isfinite(x.error)){
                        const float measured=x.actual*(x.error<=30?1.f:std::max(0.f,std::cos(x.error*pi/180)));
                        curve.matchEntry(measured);
                        rolling=curve;rolling.matchEntry(measured,true);
                    }
                    carry=0;integrated=0;
                }
                observed=started=true;
                if(phase!=SlidePhase::Cancelling)phase=SlidePhase::Sliding;
                age=0;
            }
            else if(age>.4||changed||(outside&&!drivenWait)){stop(x,"activationUnconfirmed",true);return;}
            else return;
        }
        if(started&&!lower())elapsed+=dt;
        if(!lower()){
            x.animation="WOFIdle";x.state="Sliding";
            if(idle==0&&s.graphDriven!=1&&s.e4.driven!=1){stop(x,"observedIdleOff");return;}
            // If a form or filename lingers after a confirmed dynamic action,
            // end observation only. Never clear it or admit another action
            // while that slot remains occupied.
            if((idle==-2||idle==-3)&&s.graphDriven==0&&s.e4.driven==0&&
               old.graphDriven==0&&old.e4.driven==0&&continuous&&receipt&&
               matches(s,graph)&&!outside){
                stop(x,"driveEndedIdleRetained");return;
            }
            if(age>2.35){stop(x,"idleExitTimeout",true);return;}
            // Never issue a global IdleStop. Native exit owns this whole-body idle.
            if(outside||changed)x.recovery="awaitExit";
            return;
        }
        x.animation="WOFLower";
        const double entryEnd=std::clamp(opts.entryMs,100,500)/1000.;
        const double exitStart=curve.duration-std::clamp(opts.exitMs,100,600)/1000.;
        const bool preflight=selected==SlideMode::WOFControlled&&mode==SlideMode::LowerBody;
        if(preflight&&receipt&&prev.mask==1){
            witnessedOff|=prev.off&&prev.sent;
            if(!continuous||changed||outside||!masks||!ready||!matches(s,graph)||
               idle!=0||externalAnimation(s)||s.vanilla||nativeGraph(s)||s.e4.driven!=0||
               !(s.ap+.01f>=old.ap)||prev.write||prev.debit>0)nativePath.reject("ownerOrAP");
            if(prev.elapsed>=entryEnd&&prev.elapsed<=exitStart&&x.mask==1)
                nativePath.sample(s,old,result,s.stop==Stop::ok);
            x.trialReason=nativePath.reason;
            const auto& saved=nativePath.credit;
            const auto& segment=nativePath.total;
            x.trialMs=float((segment.time+saved.seconds)*1000);
            x.windows=nativePath.blocks+saved.windows;
            x.nativeDistance=float(segment.length+saved.distance);
            if(x.nativeDistance>0)x.nativeError=float((saved.errorDistance+
                segment.error()*segment.length)/x.nativeDistance);
        }
        if(receipt&&continuous&&prev.mask==1&&matches(s,graph)&&std::isfinite(old.upper.comZ)&&
           std::isfinite(old.upper.comForward)&&prev.elapsed>=entryEnd&&prev.elapsed<=exitStart){
            ++heightSamples;
            if((std::isfinite(standingZ)?standingZ-old.upper.comZ>=24.f:old.upper.comZ<36.f)&&
                old.upper.comForward>=20.f)
                ++loweredSamples;
        }
        if(stationary&&(!(x.actual<8)||s.move.dir!=None||(s.buttons&15)||!(s.ap+.01f>=old.ap)||
           s.stop!=Stop::ok||outside||changed))stationary=false;
        if(x.mask==0&&observed){
            const bool clean=!changed&&matches(s,graph)&&idle==0&&!outside&&!externalAnimation(s)&&
                !s.vanilla&&!nativeGraph(s)&&s.e4.driven==0;
            const bool timed=!std::strcmp(ending,"duration");
            if(clean&&(!std::strcmp(ending,"poseNotLowered")||
               (timed&&mode==SlideMode::LowerBody&&!poseObserved()))){
                proof=false;clip={};
                idleComparison=selected==SlideMode::WOFControlled&&heightSamples>=3;
                x.reject=heightSamples>=3?"poseNotLowered":"poseNotSampled";
                stop(x,x.reject);return;
            }
            // No motion grant until a normal end, observed OFF, and a
            // separate press. Moving evidence cannot rescue an active probe.
            const bool moving=preflight&&nativePath.verified()&&prev.reserve&&
                receipt&&continuous&&witnessedOff&&s.slide.safeGround&&ready&&masks&&
                s.clock.loaded&&s.clock.loaded==old.clock.loaded&&neutralGraph(s);
            if(clean&&(stationary||moving)&&timed&&mode==SlideMode::LowerBody&&poseObserved()){
                idleComparison=false;
                if(selected==SlideMode::WOFControlled){
                    clip={s.player,s.clock.loaded,s.clock.root,graph,s.form,s.revision,0,0,s.e4.token.generation};
                    compatible=SlideCompatibility::read(cfg);suspendedBy="none";
                }
                proof=true;x.gate=stationary?"preflightConfirmed":"nativePathConfirmed";
                stop(x,"preflightConfirmed");return;
            }
            stop(x,std::strcmp(ending,"none")?ending:"observedMaskOff");return;
        }
        if(elapsed>curve.duration+.65||age>curve.duration+1.25){stop(x,"maskExitTimeout",true);return;}
        if(!matches(s,graph)||idle!=0||externalAnimation(s)||!layer||s.vanilla||nativeGraph(s)){
            if(phase!=SlidePhase::Recovering&&s.jumpEdge&&matches(s,graph)&&idle==0&&
               layer&&!s.vanilla&&!nativeGraph(s)&&!s.sneakEdge&&!offAttempts)
                releaseOnLand=true;
            if(!matches(s,graph)||idle!=0||s.vanilla||nativeGraph(s)||s.sneakEdge||s.e4.driven!=0)
                releaseOnLand=false;
            if(!std::strcmp(ending,"none"))ending="ownershipChanged";
            phase=SlidePhase::Recovering;x.state="Recovering";x.recovery="awaitExit";return;
        }
        if(receipt&&prev.off&&prev.sent&&prev.accepted==1)phase=SlidePhase::Recovering;
        // A jump temporarily hides the lower layer. It may become visible
        // again on landing (7038). Release only our still-continuous layer,
        // never write during traversal, never resume propulsion.
        if(phase==SlidePhase::Recovering&&releaseOnLand&&!changed&&!outside&&
           live&&ready&&masks&&receipt&&continuous&&prev.mask==1&&x.safeGround&&
           s.stop==Stop::ok&&neutralGraph(s)&&!offAttempts){
            releaseOnLand=false;ending="landedAfterCancel";
            phase=SlidePhase::Cancelling;offAt=age;
        }
        if(phase==SlidePhase::Recovering){x.state="Recovering";x.recovery="awaitExit";return;}
        const bool controllable=mode==SlideMode::WOFControlled;
        if(receipt&&prev.write){
            x.retainedName=prev.retainedName;
            x.retainedStep=prev.retainedStep;x.fileHash75=prev.fileHash75;
            if(continuous&&!changed&&!outside&&proof)linkSlideReceipt(s,old,result);
        }
        const bool isolated=controllable&&!opts.auditOnlyPreflight;
        const bool firstReceipt=receipt&&continuous&&prev.reserve&&prev.mask==0&&
             prev.entryArmed&&!prev.write&&!prev.authorized&&!result.unifiedWrite&&!result.applied;
        if(isolated&&firstReceipt&&freshReceipt&&ordered){
            x.expectedUpdate=result.evidence.update+1;
            x.expectedIndex=result.evidence.index+1;
        }
        // Stationary preflight remains independent of moving evidence.
        if(!controllable&&s.move.dir==None&&!(s.buttons&15)&&x.actual<8&&s.e4.driven==0&&
           s.ap+.01f>=old.ap&&!outside&&!changed&&s.stop==Stop::ok){
            neutral+=dt;if(neutral>=.20&&++quiet>=2)stationary=true;
        }else{neutral=0;quiet=0;stationary=false;}
        const bool fire=s.e4.primary||s.gun==7||s.gun==8;
        // On ADS release the equipped gun may already be Ready while MWB
        // still reports Zoom (30812 F4814). Never infer an ADS transition
        // from graph 1 alone, or carry its exception over an ownership gap.
        const bool adsExit=(old.secondaryHeld&&(old.gun==6||old.gun==8)&&old.pose.graph==1)||prev.adsTail;
        if(isolated&&opts.ads&&adsExit&&receipt&&continuous&&!outside&&!changed&&
           pinned&&liveDrive&&proof&&freshReceipt&&ordered&&x.expectedUpdate&&
           prev.authorized&&prev.write&&prev.entryArmed&&prev.proof&&prev.mask==1&&
           prev.idle==0&&layer&&matches(s,graph)&&x.safeGround&&s.weapon==3&&
           s.gun==5&&!s.secondaryHeld&&!s.otherCombatHeld&&!s.e4.primary&&
           (s.pose.graph==1||s.pose.graph==0)&&
           ((s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS"))||
            (s.stop==Stop::combat&&!std::strcmp(s.guard,"combatCooldown"))||
            (s.stop==Stop::ok&&s.pose.graph==1))){
            x.adsTailStart=prev.adsTail?prev.adsTailStart:old.time;
            x.adsTail=x.adsTailStart>=0&&s.time>=x.adsTailStart&&s.time-x.adsTailStart<=.10;
        }
        const bool ads=s.secondaryHeld||s.gun==6||s.gun==8||x.adsTail;
        // The engine's ReadyWeapon edge also precedes reload. Keep an
        // already-proven lower layer during that short ambiguity only.
        // Never let a repeating key refresh the window, or infer reload
        // from the aggregate combat bit (also melee, throw, use and VATS).
        if(x.policy67>=1&&isolated&&!opts.reload&&receipt&&continuous&&!outside&&!changed&&
           pinned&&liveDrive&&proof&&freshReceipt&&ordered&&x.expectedUpdate&&
           prev.authorized&&prev.write&&prev.entryArmed&&prev.proof&&prev.mask==1&&
           prev.idle==0&&layer&&matches(s,graph)&&x.safeGround&&s.weapon==3&&
           !s.vanilla&&!s.toggled&&!s.requested&&s.gun==5&&s.pose.graph==0&&
           !s.e4.primary&&!s.secondaryHeld&&s.otherCombatHeld&&s.combatButtons==8&&
           s.stop==Stop::combat&&!std::strcmp(s.guard,"combatInput")&&
           (prev.reloadPending67||!(old.combatButtons&8))){
            x.reloadSince67=prev.reloadPending67?prev.reloadSince67:s.time;
            x.reloadCandidate67=x.reloadSince67>=0&&s.time>=x.reloadSince67&&
                s.time-x.reloadSince67<=.10;
            x.reloadPending67=x.policy67>=2&&x.reloadCandidate67;
        }
        if(controllable&&charged&&cost>0)x.apOwner="WOF";
        const bool resumed75=SlideResume75::observe(s,old,result,
            isolated&&charged&&receipt&&continuous&&pinned&&liveDrive&&proof&&ready&&masks&&
            !outside&&!changed&&!blocked&&opts.steeringMode==0&&!opts.steer&&
            (phase==SlidePhase::Sliding||phase==SlidePhase::Braking));
        if(phase!=SlidePhase::Cancelling){
            // A new cancel input may coincide with the first confirmed write.
            // Never bill a failed event, a shadow step, or a foreign owner.
            if(controllable&&receipt&&prev.write&&!charged&&!outside&&!changed&&
               (!isolated||(proof&&pinned&&liveDrive&&freshReceipt&&ordered&&x.expectedUpdate))){
                charged=true;
                if(cost>0){
                    x.proof=proof; // AP settlement revalidates the retained step receipt.
                    x.apOwner="WOF";
                    if(s.ap<cost||s.ap+.01f<old.ap)ending="apConflict";
                    else{
                        x.debit=settle(cost);
                        if(!(x.debit>0))ending="apUnconfirmed";
                    }
                }
            }
            if(std::strcmp(ending,"none")){ /* charge failed, end once */ }
            else if(changed)ending="settingsChanged";
            else if(s.jumpEdge)ending=opts.cancel&&opts.jump&&elapsed>=opts.minCancel?"jumpCancel":"jump";
            else if(outside)ending="external";
            else if(opts.cancel&&opts.second&&edge&&elapsed>=opts.minCancel)ending="secondInput";
            else if(s.gun==4&&opts.reload)ending="reload";
            else if((fire&&!ads&&!opts.hip)||(ads&&!opts.ads))ending="combatPriority";
            else if(elapsed>=entryEnd+.16&&heightSamples>=4&&!loweredSamples){
                if(isolated)rejectedLayer={player,loaded,root,manager,form,revision,0,0,generation,true};
                proof=false;clip={};ending="poseNotLowered";
            }
            // The unpowered check must evaluate the very same pose timeline.
            // dt is float while duration is decimal milliseconds. At 104
            // 20ms steps a released 2.08s glide can end 47 ns short. Do
            // not issue a near-zero extra command or mark it unauthorized.
            else if(elapsed+1e-6>=curve.duration)ending="duration";
            else if(resumed75){ /* One verified gap. No repayment or second launch. */ }
            else if(controllable&&receipt&&prev.authorized&&!prev.write&&(charged||isolated))
                {proof=false;ending="filterOwnershipLost";}
            else if(isolated&&(!liveDrive||!pinned||!freshReceipt||!ordered||!x.expectedUpdate||
                    !x.expectedIndex||!prev.entryArmed||(!firstReceipt&&!prev.write))){
                suspend(s,"slideReceiptLost");ending="slideReceiptLost";
            }
            else if(controllable&&(!proof||!(s.ap>=0)||!(s.speed.ready||x.safeGround)))ending="unsafeMovement";
            else if(controllable&&receipt&&prev.write){
                const auto d=axis(curve.direction);
                const float interval=SlideClock67::transition(old,prev.writtenDt67)?
                    prev.writtenDt67:old.gameDt;
                const float progress=((s.pos.x-old.pos.x)*d.x+(s.pos.y-old.pos.y)*d.y)/interval;
                if(x.error>30&&prev.requested>=80&&x.actual>=40)
                    x.recovery="pathDeviation"; // evidence only, no wall correction
                // The same .02u XY floor is used for direction sampling.
                // During final rise an idle character can already be at
                // rest while the analytic release tail tends to zero. Do
                // not START a blockage timer on a sub-resolution progress
                // threshold. Never erase an existing obstruction sequence.
                x.terminalRest67a=x.policy67>=2&&isolated&&!blocked&&elapsed>=exitStart&&
                    !carry&&x.actual==0&&prev.requested>0&&prev.requested<8&&
                    .22*prev.requested*interval<=.02&&
                    curve.distance(curve.duration)-curve.distance(elapsed)<=.25;
                blocked=!x.terminalRest67a&&progress<.22*prev.requested?blocked+dt:0;
                if(isolated&&opts.steeringMode==0&&prev.requested>=80&&x.actual>=80&&
                   progress<-.20f*prev.requested){
                    suspend(s,"oppositeTravel");ending="oppositeTravel";
                }else if(blocked>=.09){x.collision=1;ending="obstructionSuspected";}
                else if(x.policy67>=2&&isolated&&opts.steeringMode==0&&
                    drift.observe(s.frame,interval,prev.requested,progress*interval,
                        (s.pos.x-old.pos.x)*d.y-(s.pos.y-old.pos.y)*d.x,wrap(s.yaw-old.yaw),
                        !ads&&!fire&&!s.otherCombatHeld&&s.gun!=4&&s.stop==Stop::ok&&
                        same&&s.cell==old.cell&&std::abs(wrap(s.actor-old.actor))<=pi/180&&
                        prev.authorized&&prev.mask==1&&x.mask==1&&std::abs(s.pos.z-old.pos.z)<4)){
                    ending="lateralTravel";
                }
            }
            if(controllable&&elapsed>.12&&!charged&&!prev.write)ending="noFilterReceipt";
            if(controllable&&!std::strcmp(ending,"none")&&opts.minSpeed>0&&elapsed>curve.ramp&&
               std::lerp(x.shadowSpeed,rolling.step(elapsed,dt),carry)<opts.minSpeed)ending="endSpeed";
            if(std::strcmp(ending,"none")){phase=SlidePhase::Cancelling;offAt=age;}
        }
        if(phase==SlidePhase::Cancelling){
            x.state="Cancelling";x.cancel=ending;x.recovery="awaitExit";
            if(offAttempts<2&&age>=offAt&&s.stop==Stop::ok&&!fire&&!ads&&!outside&&
               s.gun!=4&&s.pose.graph==0&&!s.otherCombatHeld){
                x.off=x.dispatch=true;x.watchdog=offAttempts++>0;offAt=age+.22;
            }
            return;
        }
        phase=elapsed<curve.duration*.65?SlidePhase::Sliding:SlidePhase::Braking;
        x.state=phase==SlidePhase::Sliding?"Sliding":"Braking";
        // Independent look always uses the entry world ray unless steering
        // is explicitly requested. Camera-follow also obeys the steering cap.
        if((opts.steeringMode>0||opts.steer)&&s.move.dir!=None)curve.steer(opts,s.move.angle,s.gameDt);
        else if(opts.steeringMode==-1&&!opts.independentLook&&key!=None)
            curve.steer(opts,s.yaw+int(key)*pi/4,s.gameDt,true);
        x.world=curve.direction;
        // Same peak and integral for sustained input and release. Only blend
        // towards the rolling exit while input still agrees with world travel.
        const bool follow=s.move.dir!=None&&std::abs(wrap(s.move.angle-curve.direction))<=pi/6;
        carry=std::clamp(carry+(follow?1.f:-1.f)*s.gameDt/.12f,0.f,1.f);
        const auto window=std::min(dt,curve.duration-elapsed);
        x.shadowSpeed=std::lerp(curve.step(elapsed,dt),rolling.step(elapsed,dt),carry);
        // Preserve the rolling handoff during a fractional last step. A
        // released player gets no floor and no extra impulse.
        if(follow&&window<dt)x.shadowSpeed+=float(rolling.coast*carry*(1-window/dt));
        // Sample the same curve at the same clip phase. Only change the
        // integration window when confirmed by the actual movement hook.
        // Do not make up lost distance or extend the animation deadline.
        if(x.policy67>=2&&x.predictedFilterDt67>=.001f&&x.predictedFilterDt67<=.08f){
            const double step=x.predictedFilterDt67;
            const double span=std::min(step,curve.duration-elapsed);
            x.predictedSpeed67=std::lerp(curve.step(elapsed,step),rolling.step(elapsed,step),carry);
            if(follow&&span<step)x.predictedSpeed67+=float(rolling.coast*carry*(1-span/step));
        }
        integrated+=x.shadowSpeed*s.gameDt;x.shadowDistance=integrated;
        if(controllable&&proof&&!outside&&(!cost||charged||s.ap>=cost)&&
           s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&slideUpper(s)&&
           (s.stop==Stop::ok||(s.stop==Stop::cell&&x.boundaryLinked)||
            // Opposite keys can overlap for a tick. Only an already moving,
            // proven locked session can ignore that input ambiguity.
            (s.stop==Stop::opposed&&isolated&&prev.write&&x.safeGround&&
             opts.steeringMode==0&&liveDrive&&pinned&&freshReceipt&&ordered)||
            (s.stop==Stop::combat&&(fire||ads||s.gun==4||x.reloadPending67||
                !std::strcmp(s.guard,"combatCooldown")))||
            (s.stop==Stop::otherCamera&&ads&&!std::strcmp(s.guard,"zoomAnimationADS")))){
            x.requested=x.shadowSpeed;x.authorized=x.requested>0;
        }
        if(x.paused75&&x.authorized){
            x.authorized=false;x.requested=0;x.recovery="pause75";
            watch75.lost(s.time,"missingFilter");++watch75.attempts;
            return;
        }
        if(x.resuming75)x.recovery="probe75";
        if(isolated&&!x.authorized){
            ending="frameNotAuthorized";phase=SlidePhase::Cancelling;offAt=age;
            x.state="Cancelling";x.cancel=ending;x.recovery="awaitExit";
        }
        // A new crossing cannot participate in its own prediction. Only
        // keep successful prior pairs of this powered, fixed-ray glide.
        if(isolated&&x.authorized&&x.sameDamper&&!x.boundaryLinked&&!blocked&&
           x.policy67>=2&&opts.steeringMode==0&&!opts.steer&&s.stop==Stop::ok)
            boundary.remember(s,old,result);
    }
};
}
