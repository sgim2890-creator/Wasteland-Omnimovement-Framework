#pragma once
#include "Core.h"
#include "MovementTime67.h"

namespace wof {
// Both getters read bAnimationDriven via the same boolean slot. The optional
// legacy getter also constructs/releases a string, and is disabled by a
// failed binding check (2268720). A failed live read is *not* that condition.
enum class GraphDriveState { Unknown, Inactive, Active, Unavailable, InvalidBinding };
struct SlideDrive {
    GraphDriveState primary,legacy;
    static GraphDriveState state(int read){
        return read==1?GraphDriveState::Active:read==0?GraphDriveState::Inactive:GraphDriveState::Unknown;
    }
    static SlideDrive read(const Snapshot& s){
        const bool identity=s.player&&s.form&&s.cell&&s.e4.token.generation&&
            s.clock.manager&&s.clock.root&&s.clock.loaded&&s.e4.graphAvailable==1;
        // graph() intentionally skips the optional getter during zoom.
        // Never use that skip to enter a new slide from an ADS camera.
        const bool zoom=s.stop==Stop::otherCamera&&s.slide.safeGround&&s.camera==8&&
            s.weapon==3&&s.gun>=4&&s.gun<=8&&!std::strcmp(s.guard,"zoomAnimationADS");
        const auto secondary=(s.slide.legacyUnavailable||zoom)&&s.graphDriven==-1?
            GraphDriveState::Unavailable:state(s.graphDriven);
        return {identity?state(s.e4.driven):GraphDriveState::InvalidBinding,secondary};
    }
    bool external()const{
        return primary==GraphDriveState::Active||legacy==GraphDriveState::Active;
    }
    bool clear()const{
        return primary==GraphDriveState::Inactive&&
            (legacy==GraphDriveState::Inactive||legacy==GraphDriveState::Unavailable);
    }
    const char* label()const{
        if(external())return "externalDrive";
        if(primary==GraphDriveState::InvalidBinding)return "invalidBinding";
        if(primary!=GraphDriveState::Inactive)return "unknownPrimary";
        if(legacy==GraphDriveState::Unavailable)return "primaryLegacyUnavailable";
        return clear()?"bothInactive":"unknownLegacy";
    }
    static bool confirmed(const Snapshot& s){
        // Some historical receipts predate the manager-generation field.
        // They require *both* getters. Only a current verified primary read
        // can substitute for an explicitly unavailable secondary getter.
        return (!s.slide.providerVerified&&s.e4.driven==0&&s.graphDriven==0)||read(s).clear();
    }
};
inline bool idleDrawnGun(const Snapshot& s){
    // Same non-combat gun states as actorGate/startEligible. 'Relaxed'
    // does not mean holstered. The weapon-present check is independent.
    return s.weapon==3&&(s.gun==0||s.gun==1||s.gun==3||s.gun==5)&&
           actorGate(s.flags,s.actions).stop==Stop::ok;
}

// A retained HighProcessData filename is independent of a live IDLE form.
// 11456 F3592 and F8547 only reported '2' after StepHighLeft/Right.
// Unknown files and occupied IDLE slots still fail closed. Only the exact
// installed step clips are eligible, with fresh movement evidence as well.
struct SlideStepWitness {
    // 2 remains unknown. A verified canonical animation path can be
    // examined for disconnected metadata. The filename is not a permit.
    static constexpr int left=3,right=4,residual=5;
    static bool known(int kind){return kind==left||kind==right||kind==residual;}
    P actor=0,loaded=0,root=0,manager=0,cell=0,file=0;
    U generation=0,revision=0,weapon=0;
    int type=0;
    uint64_t session=0,lastFrame=0;
    unsigned samples=0;
    double first=0,last=0;
    unsigned digest75{};
    static bool paired(const Snapshot& s,const Snapshot& old,const Result& r){
        if(!(old.intent()&&s.intent()&&old.sprint&&s.sprint&&!s.sprintRenewed&&
             !old.vanilla&&!s.vanilla&&!old.toggled&&!s.toggled&&old.move.dir==s.move.dir&&
             old.move.dir!=None&&old.slide.mask==0&&!old.slide.reserve&&s.slide.mask==0&&
             !externalAnimation(old)&&!externalAnimation(s)&&old.ground==1&&s.ground==1&&
             r.unifiedWrite&&r.applied&&r.seen&&r.after>=80&&r.after<=900&&
             old.gameDt>=.001f&&old.gameDt<=.08f&&s.frame==old.frame+1&&
             s.time>old.time&&s.time-old.time<.10&&std::abs(s.pos.z-old.pos.z)<4))return false;
        const auto d=r.after*old.gameDt;
        const auto a=axis(old.actor+r.local);
        const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
        return std::hypot(dx-d*a.x,dy-d*a.y)<=.12f*d+.08f&&
               std::abs(wrap(old.actor+r.local-old.move.angle))<.18f;
    }
    // Main-loop thread only. Preflight samples are read-only, including AP.
    // With no preflight, require SlideFileMotion's unpowered XY trajectory.
    bool observe(Snapshot& s,U gen,P graph,P name,int kind,bool empty){
        auto& x=s.slide;
        x.retainedStep=0;
        if(!known(kind)||(kind==residual&&!x.fileHash75)||!empty||!name||!gen||gen!=s.e4.token.generation||
           !graph||graph!=s.clock.manager||!s.player||!s.cell||!s.form||!s.frame||
           !s.clock.loaded||!s.clock.root||!x.safeGround||s.camera!=8||s.ground!=1||
           x.policy67<2||!x.providerVerified||!x.proof||!SlideDrive::read(s).clear()||
           externalAnimation(s)||!std::isfinite(s.time)||x.mask<0||
           std::strcmp(x.mode,"WOFControlled")||s.stop==Stop::menu||s.stop==Stop::loading||
           s.stop==Stop::controls||s.stop==Stop::actor||s.stop==Stop::invalid){
            *this={};return false;
        }
        bool same=actor==s.player&&loaded==s.clock.loaded&&root==s.clock.root&&
            manager==graph&&cell==s.cell&&file==name&&type==kind&&(kind!=residual||digest75==x.fileHash75)&&generation==gen&&
            revision==s.revision&&weapon==s.form&&s.frame>=lastFrame&&
            s.time>=last&&s.time-last<.105;
        if(!same)*this={s.player,s.clock.loaded,s.clock.root,graph,s.cell,name,gen,s.revision,
                        s.form,kind,0,0,0,s.time,s.time};
        digest75=x.fileHash75;
        const bool distinct=s.frame!=lastFrame;
        lastFrame=s.frame;last=s.time;
        if(!x.id){
            if(session||!x.stepSample||s.stop!=Stop::ok||!idleDrawnGun(s)||x.mask!=0||
               s.e4.sync!=0||s.e4.sprinting!=0||s.e4.primary||s.secondaryHeld||s.otherCombatHeld){
                *this={};return false;
            }
            if(distinct)++samples;
            return false;
        }
        if(!x.lower||!x.reserve||!x.foreground||s.vanilla||s.toggled||
           (session&&x.id!=session)){*this={};return false;}
        if(!session){
            if(x.mask||std::strcmp(x.state,"Requested")||s.e4.sync||s.e4.sprinting||
               s.e4.primary||s.secondaryHeld||s.otherCombatHeld||!idleDrawnGun(s))return false;
            if(kind==residual){
                // Inactive IDLE lanes, same name & rig and a series of
                // observed paired managed steps, or a complete window of
                // *unmodified* native controller and position agreement.
                const bool approach=samples>=4&&s.time-first>=.18&&x.stepSample&&
                    (x.sprintAge67a>=.20||s.frame==x.id+1);
                if(!approach&&!(x.fileMotion&&s.time-first>=.12))return false;
            }else if(!(((x.sprintAge67a>=.20||s.frame==x.id+1)&&samples>=3&&s.time-first>=.15&&x.stepSample)||
                 (x.fileMotion&&s.time-first>=.12)))return false;
            session=x.id;
        }
        x.retainedStep=kind;
        return true;
    }
    static bool matches(const SlideSample& x,P file,int kind,unsigned digest=0){
        return file&&x.retainedName==file&&x.lower&&x.mask==1&&x.id&&
            (kind!=residual||(digest&&digest==x.fileHash75))&&
            ((kind==1&&!x.retainedStep)||(known(kind)&&x.retainedStep==kind&&
              x.policy67>=2&&x.providerVerified&&x.proof&&x.reserve));
    }
};

// A correct filter ray can still produce a sustained lateral run after the
// engine consumes it. The only safe response without a certified free path
// is to end our own private layer. Never turn into the error or infer a wall.
struct SlidePathDrift {
    uint64_t lastFrame=0;
    unsigned samples=0;
    double elapsed=0,asked=0,along=0,cross=0,length=0,turn=0;
    bool observe(uint64_t frame,float dt,float speed,float forward,float lateral,float yaw,bool clear){
        if(!clear||!frame||!(dt>=.001f&&dt<=.05f&&speed>=160&&speed<=900&&
           forward>0&&std::abs(lateral)>=.781286f*forward&& // at least 38 degrees
           std::hypot(forward,lateral)<=1.8f*speed*dt&&std::abs(yaw)<=pi/180)){
            *this={};return false;
        }
        if(lastFrame&&(lastFrame+1!=frame||cross*lateral<=0))*this={};
        lastFrame=frame;++samples;
        elapsed+=dt;asked+=speed*dt;along+=forward;cross+=lateral;
        length+=std::hypot(forward,lateral);turn+=std::abs(yaw);
        if(elapsed<.30||samples<8)return false;
        const bool lost=turn<=pi/30&&along<.55*asked&&
            std::abs(cross)>.40*asked&&length<.78*asked;
        *this={};return lost;
    }
};

// A streaming cell is not an actor generation. Pair the previous output
// with its *own* movement dt and this tick's displacement. A successful
// comparison can keep an existing environment grant, never create one.
struct SlideBoundary {
    uint64_t index=0,update=0;
    // In a ramp the engine can still be travelling at a speed between the
    // current command and a recent one. Keep only completed, paired steps
    // on this side of the boundary. This history can never grant a write.
    struct Step {
        float speed,dt,dx,dy;
        float distance()const{return speed*dt;}
        float actual()const{return std::hypot(dx,dy)/dt;}
    };
    static constexpr unsigned window=16;
    Step history[window]{};
    uint64_t frame=0,session=0;
    unsigned head=0,count=0;
    const Step& prior(unsigned age)const{return history[(head+window-1-age)%window];}
    static bool trusted(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& p=old.slide;
        const auto& e=r.evidence;
        return p.id&&p.policy67>=2&&s.slide.policy67==p.policy67&&
            p.providerVerified&&s.slide.providerVerified&&p.actorBlockFlags==0&&
            p.mask==1&&p.entryArmed&&p.write&&p.authorized&&p.sameDamper&&!p.boundaryLinked&&
            !p.off&&!p.dispatch&&!p.singleStep67a&&!p.recheck67a&&
            p.expectedIndex==e.index&&p.expectedUpdate==e.update&&
            e.movementDt>=.001f&&e.movementDt<=.04f&&r.after>=80&&r.after<=900&&
            SlideClock67::sameReading(e.movementDt,p.writtenDt67)&&
            SlideClock67::sameReading(e.movementDt,old.gameDt)&&
            SlideClock67::measured(old)&&SlideClock67::measured(s)&&
            SlideClock67::sameReading(old.clock.scale,s.clock.scale)&&
            old.slide.worldspace&&old.slide.worldspace==s.slide.worldspace&&
            s.external==Yield::none&&old.external==Yield::none&&
            !s.jumpEdge&&!s.sneakEdge&&s.ap+.01f>=old.ap&&
            std::isfinite(p.world)&&std::isfinite(s.pos.x)&&std::isfinite(s.pos.y)&&
            std::abs(s.pos.z-old.pos.z)<4;
    }
    static Step step(const Snapshot& s,const Snapshot& old,const Result& r){
        return {r.after,r.evidence.movementDt,s.pos.x-old.pos.x,s.pos.y-old.pos.y};
    }
    void remember(const Snapshot& s,const Snapshot& old,const Result& r){
        if(s.cell!=old.cell||s.slide.world!=old.slide.world||!trusted(s,old,r))return;
        if(frame!=old.frame||session!=old.slide.id)count=0;
        history[head]=step(s,old,r);
        head=(head+1)%window;
        if(count<window)++count;
        frame=s.frame;session=old.slide.id;
    }
    bool ramp(const Snapshot& s,const Snapshot& old,const Result& r)const{
        if(frame!=old.frame||session!=old.slide.id||count<3||!trusted(s,old,r))return false;
        const auto now=step(s,old,r);
        const auto ray=axis(old.slide.world);
        const float actual=now.actual();
        const bool rising=now.speed>prior(0).speed;
        // Both endpoints are float world coordinates. Compare the speed
        // envelope in distance space with at most one coordinate ULP per
        // axis (and never beyond the measured witness noise floor).
        auto ulp=[](float a,float b){
            const float v=std::max(std::abs(a),std::abs(b));
            return std::nextafter(v,std::numeric_limits<float>::infinity())-v;
        };
        const float quant=std::min(.03f,std::hypot(ulp(old.pos.x,s.pos.x),ulp(old.pos.y,s.pos.y)));
        // A real acceleration must lag below its command, a deceleration
        // above. A new impulse, stall, reversal or turn earns no credit.
        if(!(actual>=80&&actual<=900&&now.distance()>.25f&&
             (rising?actual<now.speed:actual>now.speed)))return false;
        float elapsed=0,d=0,x=0,y=0;
        unsigned used=0;
        bool bracket=false;
        for(unsigned i=0;i<count;++i){
            const auto& prev=prior(i);
            const auto& next=i?prior(i-1):now;
            elapsed+=prev.dt;
            if(elapsed>.10f||(rising?prev.speed>=next.speed:prev.speed<=next.speed))break;
            if((rising?prev.speed-actual:actual-prev.speed)*now.dt<=quant)bracket=true;
            if(used<3||elapsed-prev.dt<.03f){
                const float v=prev.actual();
                if(!(v>=80&&v<=900&&(rising?v<next.actual():v>next.actual())))return false;
                d+=prev.distance();x+=prev.dx;y+=prev.dy;++used;
            }
            if(bracket&&used>=3&&elapsed>=.03f)break;
        }
        if(!bracket||used<3||elapsed<.03f||!(d>0))return false;
        // Fit the vector against integrated travel using ONLY prior pairs.
        // Require each prior residual and the independent crossing sample
        // to meet the existing measured-step bound. No gain or heading
        // from this estimate is ever fed back into the actual command.
        auto agrees=[&](const Step& v){
            const float length=v.distance();
            return v.dx*ray.x+v.dy*ray.y>0&&
                std::abs(v.dx*ray.y-v.dy*ray.x)<=.26f*length&&
                std::hypot(v.dx-x*length/d,v.dy-y*length/d)<=.065f*length+.03f;
        };
        for(unsigned i=0;i<used;++i)if(!agrees(prior(i)))return false;
        return agrees(now);
    }
    bool capture(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& e=r.evidence;
        const bool consecutive=update&&index&&e.index==index+1&&e.update==update+1;
        update=index=0;
        if(!r.seen||!e.update||!e.index||e.calls!=1||e.earlyCalls!=1||
           s.frame!=old.frame+1||!(s.time>old.time&&
               (s.time-old.time<.10||(s.slide.singleStep67a&&s.time-old.time<.12)))||
           !SlideClock67::paired(old,e.movementDt))return false;
        index=e.index;update=e.update;
        return consecutive;
    }
    static bool compatible(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& x=s.slide;
        const auto& p=old.slide;
        if(!(old.cell&&s.cell&&s.cell!=old.cell&&p.worldspace&&p.worldspace==x.worldspace&&
             old.player&&old.player==s.player&&old.form&&old.form==s.form&&
             old.revision==s.revision&&old.e4.token.generation&&
             old.e4.token.generation==s.e4.token.generation&&
             s.clock.loaded&&s.clock.loaded==old.clock.loaded&&s.clock.root&&s.clock.root==old.clock.root&&
             s.clock.manager&&s.clock.manager==old.clock.manager&&
             s.clock.damperForm&&s.clock.damperForm==old.clock.damperForm&&
             s.clock.dampen==old.clock.dampen&&s.clock.damperReference==old.clock.damperReference&&
             s.camera==8&&old.camera==8&&s.ground==1&&old.ground==1&&p.safeGround&&x.safeGround&&
             old.zk&&s.zk&&old.e4.graphAvailable==1&&s.e4.graphAvailable==1&&
             !externalAnimation(s)&&!externalAnimation(old)&&s.e4.driven==0&&old.e4.driven==0&&
             s.e4.sync==0&&old.e4.sync==0&&!nativeTakeover(s)&&!nativeTakeover(old)&&
             !s.vanilla&&!old.vanilla&&s.e4.sprinting==0&&old.e4.sprinting==0&&
             s.weapon==3&&old.weapon==3&&s.e4.weaponType==9&&old.e4.weaponType==9&&
             std::isfinite(s.ap)&&s.ap>=0&&old.ap>=0&&s.ap+.01f>=old.ap&&
             p.proof&&p.mask==x.mask&&s.gameDt>=.001f&&s.gameDt<=.08f&&
             r.after>0&&r.after<=900&&std::abs(s.pos.z-old.pos.z)<4))return false;
        return true;
    }
    static bool direct(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& p=old.slide;
        // No carry through an unknown displacement, warp or blocked step.
        const auto a=axis(p.basis(old.actor)+r.local);
        const float d=r.after*r.evidence.movementDt;
        const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
        return d>.25f&&std::hypot(dx-a.x*d,dy-a.y*d)<=.26f*d+.10f;
    }
};

// Passive environment check. Certifies only the matching of normal WOF
// filter writes to unforced XY. It cannot prove lower-layer ownership.
struct SlideApproach {
    double elapsed=0,expected=0,actual=0,ex=0,ey=0,ax=0,ay=0;
    unsigned frames=0;
    uint64_t update=0,index=0;
    // Recovering a previously verified rig is distinct from first binding.
    // F1693-1763 (11820) has repeatable ~1.10 longitudinal XY gain despite
    // stable, aligned 525 receipts. A turn, speed discontinuity or a single
    // contradictory segment starts a fresh pair. Never apply this gain to
    // velocity or accept an unmatched incoming vector at the real filter.
    double firstGain=0,along=0,cross=0,segmentDistance=0,segmentTime=0;
    unsigned count=0;
    uint64_t pose=0;
    bool measured=false;
    bool observe(const Snapshot& s,const Snapshot& old,const Result& result,bool recheck=false){
        const auto& e=result.evidence;
        if(!(s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.10&&
             s.gameDt>=.001f&&s.gameDt<=.08f&&s.revision==old.revision&&
             s.e4.token.generation&&s.e4.token.generation==old.e4.token.generation&&
             s.player&&s.player==old.player&&s.cell&&s.cell==old.cell&&s.form&&s.form==old.form&&
             s.clock.loaded&&s.clock.loaded==old.clock.loaded&&s.clock.root&&s.clock.root==old.clock.root&&
             s.clock.manager&&s.clock.manager==old.clock.manager&&
             s.clock.damperForm&&s.clock.damperForm==old.clock.damperForm&&
             s.clock.dampen==old.clock.dampen&&s.clock.damperReference==old.clock.damperReference&&
             s.camera==8&&old.camera==8&&s.stop==Stop::ok&&old.stop==Stop::ok&&
             s.ground==1&&old.ground==1&&s.slide.safeGround&&old.slide.safeGround&&
             s.slide.mask==0&&old.slide.mask==0&&!old.slide.reserve&&
             !externalAnimation(s)&&!externalAnimation(old)&&!s.e4.primary&&!s.secondaryHeld&&
             !s.otherCombatHeld&&s.e4.driven==0&&old.e4.driven==0&&s.e4.sync==0&&old.e4.sync==0&&
             s.move.dir!=None&&s.move.dir==old.move.dir&&s.run&&old.run&&
             s.canSprintAP()&&old.canSprintAP()&&s.weapon==3&&s.e4.weaponType==9&&
             (!s.vanilla||(old.e4.token.proof&&!old.e4.token.pending))&&
             result.seen&&result.unifiedWrite&&result.after>0&&result.after<=900&&
             e.update&&e.index&&e.earlyCalls==1&&e.calls==1&&
             (!update||(e.update==update+1&&e.index==index+1))&&
             std::abs(wrap(old.actor+result.local-old.move.angle))<=.09f&&
             std::abs(s.pos.z-old.pos.z)<4)){*this={};return false;}
        if(elapsed>.6)*this={};
        const auto dir=axis(old.actor+result.local);
        // Position sampled now describes the preceding filter output. Never
        // charge a hitch on the new frame to the previous shorter command.
        if(!SlideClock67::paired(old,e.movementDt)){*this={};return false;}
        const double dt=SlideClock67::sameStep(old,e.movementDt)?old.gameDt:e.movementDt;
        const double d=result.after*dt;
        const auto dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y;
        if(!(std::hypot(dx,dy)<=d*2.6+1.5)){*this={};return false;}
        // A failed initial turn (23408 F1312-F1316) must neither grant
        // authority nor poison the next straight interval for 600 ms.
        // Begin again from actual matching motion, retaining the aggregate
        // 5% bound below. Never bridge or score a rejected update.
        if(recheck){
            const double fwd=dx*dir.x+dy*dir.y,side=dx*dir.y-dy*dir.x;
            // Only a paired private virtual sprint can use a stable scaled
            // gait. No native handoff, stock locomotion, combat or AP loss.
            // Slight longitudinal scaling is measured per SimDelta, never
            // inferred from the current wall frame or from a single sample.
            if(!(s.slide.providerVerified&&old.slide.providerVerified&&
                 SlideDrive::read(s).clear()&&SlideDrive::read(old).clear()&&
                 !old.vanilla&&!s.vanilla&&!s.toggled&&!s.requested&&!old.toggled&&!old.requested&&
                 old.intent()&&s.intent()&&s.e4.sprinting==0&&old.e4.sprinting==0&&
                 !old.e4.token.pending&&!old.pose.pending&&old.pose.held&&old.pose.request&&
                 (!pose||pose==old.pose.request)&&s.pose.graph==48&&old.pose.graph==48&&
                 s.pose.names&&old.pose.names&&(s.move.dir!=F||(s.unifiedGraph&&old.unifiedGraph))&&
                 result.applied&&result.after>=80&&
                 fwd>=.64*d&&fwd<=1.16*d&&std::abs(side)<=.105*fwd+.02)){
                *this={};return false;
            }
            pose=old.pose.request;update=e.update;index=e.index;elapsed+=dt;
            along+=fwd;cross+=std::abs(side);segmentDistance+=d;segmentTime+=dt;
            if(++count<3||segmentTime<.060||segmentDistance<20)return false;
            const auto gain=along/segmentDistance;
            // In E6.6 straight F measured ~110%, strafes ~97%, B ~72%.
            // Any unknown increase outside the observed F envelope fails.
            const bool forward=s.move.dir==F,back=s.move.dir==B;
            if(!(gain>=(back?.68:.94)&&gain<=(forward?1.115:1.05)&&
                 cross<=.05*along&&(!firstGain||std::abs(gain-firstGain)<=.025))){
                *this={};return false;
            }
            measured=firstGain>0;
            firstGain=gain;count=0;segmentTime=segmentDistance=along=cross=0;
            return measured;
        }
        if(s.slide.providerVerified&&std::hypot(dx-dir.x*d,dy-dir.y*d)>.25*d+.08){
            *this={};return false;
        }
        elapsed+=dt;expected+=d;actual+=std::hypot(dx,dy);
        ex+=dir.x*d;ey+=dir.y*d;ax+=dx;ay+=dy;
        ++frames;update=e.update;index=e.index;
        return frames>=6&&elapsed>=(s.slide.providerVerified?.18:.22)&&expected>40&&actual<1.05*expected&&
            std::hypot(ax-ex,ay-ey)<=.05*expected;
    }
};

// Recheck a previously identified ZK clip on the current lower request.
// A name, elapsed wall time or the mere absence of animation drive is never
// this receipt. Compare *unaltered* raw controller motion with XY, not with
// a predicted WOF boost. No credit for old sprint acceleration/AP or a gap.
struct SlideFileMotion {
    double elapsed=0,length=0,path=0,ex=0,ey=0,ax=0,ay=0;
    uint64_t update=0,index=0;
    unsigned samples=0;
    bool observe(const Snapshot& s,const Snapshot& old,const Result& r){
        const auto& e=r.evidence;
        const auto& p=old.slide;
        const float dt=e.movementDt;
        if(!(p.id&&s.slide.id==p.id&&p.lower&&p.reserve&&!p.write&&!p.authorized&&!p.debit&&
             p.mask==0&&s.slide.mask==0&&p.safeGround&&s.slide.safeGround&&
             s.frame==old.frame+1&&s.time>old.time&&s.time-old.time<.1&&
             s.revision==old.revision&&s.e4.token.generation&&s.e4.token.generation==old.e4.token.generation&&
             s.player&&s.player==old.player&&s.form&&s.form==old.form&&s.cell&&s.cell==old.cell&&
             s.clock.manager&&s.clock.manager==old.clock.manager&&s.clock.loaded&&s.clock.loaded==old.clock.loaded&&
             s.clock.root&&s.clock.root==old.clock.root&&s.camera==8&&old.camera==8&&
             !externalAnimation(s)&&!externalAnimation(old)&&SlideDrive::confirmed(s)&&SlideDrive::confirmed(old)&&
             s.e4.driven==0&&old.e4.driven==0&&s.e4.sync==0&&old.e4.sync==0&&
             s.e4.graphAvailable==1&&old.e4.graphAvailable==1&&
             s.ground==1&&old.ground==1&&s.ap>=0&&old.ap>=0&&s.ap+.01f>=old.ap&&
             s.move.dir!=None&&s.move.dir==old.move.dir&&s.run&&old.run&&
             e.calls==1&&e.earlyCalls==1&&r.seen&&!r.applied&&!r.unifiedWrite&&
             e.update&&e.index&&(!update||(e.update==update+1&&e.index==index+1))&&
             dt>=.001f&&dt<=.08f&&std::abs(dt-old.gameDt)<.00001f&&
             r.after>=80&&r.after<=550&&std::abs(r.after-r.controllerSpeed)<.05f&&
             std::abs(r.after-r.filterSpeed)<.01f&&std::abs(wrap(r.local-e.rawLocal))<.001f&&
             std::abs(wrap(old.actor+e.rawLocal-old.move.angle))<.09f)){
            *this={};return false;
        }
        const double dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y,dz=s.pos.z-old.pos.z;
        const auto a=axis(old.actor+r.local);
        const double d=r.after*dt,measured=std::hypot(dx,dy);
        if(!(measured<2.6*d+1.5&&std::abs(dz)<4)){*this={};return false;}
        ++samples;update=e.update;index=e.index;
        elapsed+=dt;length+=d;path+=measured;
        ex+=a.x*d;ey+=a.y*d;ax+=dx;ay+=dy;
        if(samples<5||elapsed<.12||length<22)return false;
        if(path<=length*1.05&&std::hypot(ex-ax,ey-ay)<=length*.05)return true;
        // Rear sprint -> run may keep a lateral component after graph
        // retirement. A failed window earns no credit. A completely new
        // filter/XY window can qualify only before this input expires.
        *this={};return false;
    }
};

// An alternate *unpowered* preflight for a player who keeps running. Compare
// integrated native filter output against actor XY in the same world basis.
// Never derive a grant from the requested speed or visually low COM alone.
struct SlideWitness {
    struct Window {
        double ex=0,ey=0,ax=0,ay=0,length=0,path=0,time=0;
        double error()const{return length>0?std::hypot(ax-ex,ay-ey)/length:1.;}
        void add(float u,float v,float dx,float dy,float dt){
            ex+=u;ey+=v;ax+=dx;ay+=dy;time+=dt;
            length+=std::hypot(u,v);path+=std::hypot(dx,dy);
        }
    } total,part;
    unsigned blocks=0,frames=0;
    // Never cancel either displacement or error between different headings.
    // Only whole, independently clean segments in THIS probe can be banked.
    struct Credit {
        double seconds=0,distance=0,errorDistance=0;
        unsigned windows=0,frames=0;
    } credit{};
    Window bridge{};
    double quietAfter=0,bridgeTime=0;
    float previousSpeed=nanf32,previousAngle=nanf32;
    bool aimPaused=false,needsRecovery=false;
    // One bounded simulation hitch may be checked against the *preceding*
    // movement receipt. Neither the hitch nor its catch-up earns credit.
    enum class Hitch { none, pending, rechecking } hitch{};
    uint64_t lastUpdate=0,lastCall=0;
    bool failed=false;
    const char* reason="collecting";
    void reject(const char* why){if(!failed)reason=why;failed=true;}
    void step(float dt,float speed,float yaw,float dx,float dy,float dz){
        if(failed)return;
        if(!(dt>=.001f&&dt<=.08f&&speed>=100&&speed<550&&std::isfinite(yaw)&&
             std::abs(dz)<4&&std::hypot(dx,dy)<=speed*dt*2.6+1.5f)){reject("discontinuity");return;}
        const auto a=axis(yaw);
        total.add(a.x*speed*dt,a.y*speed*dt,dx,dy,dt);
        part.add(a.x*speed*dt,a.y*speed*dt,dx,dy,dt);
        ++frames;
        if(part.time>=.18){
            if(part.error()>.095||part.path>part.length*1.10){reject("motionWindow");return;}
            ++blocks;part={};
        }
    }
    bool sound()const{
        return blocks&&total.error()<=.035&&std::hypot(total.ax,total.ay)>.92*total.length&&
               total.path<1.05*total.length;
    }
    void close(){
        // A completed contradictory segment vetoes the entire probe. A
        // turn or ADS can discard an incomplete block, never a bad one.
        if(blocks&&!sound()){reject("segmentMismatch");return;}
        if(sound()){
            credit.seconds+=total.time;credit.distance+=total.length;
            credit.errorDistance+=total.error()*total.length;
            credit.windows+=blocks;credit.frames+=frames;
        }
        total={};part={};blocks=frames=0;
    }
    bool verified()const{
        if(failed||hitch==Hitch::pending||aimPaused||needsRecovery||bridgeTime>.35||
           (bridge.time>=.18&&(bridge.path<.85*bridge.length||bridge.path>1.10*bridge.length)))return false;
        // A short terminal turn is neither a new proof nor a veto. A long
        // inconsistent straight interval, however, always vetoes the probe.
        if(blocks&&!sound())return false;
        const bool add=sound();
        return credit.windows+blocks>=3&&credit.frames+(add?frames:0)>=15&&
               credit.seconds+(add?total.time:0)>=.55&&credit.distance+(add?total.length:0)>80;
    }
    bool turnReceipt(const Snapshot& old,const Result& r)const{
        // During settling only: an unmodified native ray can move BETWEEN
        // the last ray and the raw ray, never behind, beyond or off-axis.
        // This is a rejection bound, NOT a receipt to overwrite a speed.
        const auto& e=r.evidence;
        if(!(old.clock.damperForm&&old.clock.damperReference>0&&old.clock.damperReference<=900&&
             old.clock.dampen>0&&old.clock.dampen<=1&&e.movementDt>0&&
             std::abs(old.gameDt-e.movementDt)<.00001f&&
             std::abs(previousSpeed-r.previousSpeed)<.001f&&
             std::abs(wrap(previousAngle-e.previousAngle))<.001f))return false;
        const auto a=axis(e.previousAngle),b=axis(e.rawLocal),c=axis(r.local);
        const float x=r.previousSpeed*a.x,y=r.previousSpeed*a.y;
        const float u=b.x*r.controllerSpeed-x,v=b.y*r.controllerSpeed-y;
        const float dx=r.after*c.x-x,dy=r.after*c.y-y;
        const auto len=std::hypot(u,v);
        return len>.001f&&dx*u+dy*v>0&&std::abs(dx*v-dy*u)<.001f*len&&
            std::hypot(dx,dy)<=.001f+std::min(len,std::max(old.clock.damperReference,
                r.previousSpeed)*e.movementDt/old.clock.dampen);
    }
    void sample(const Snapshot& s,const Snapshot& old,const Result& r,bool grant){
        if(failed)return;
        const auto& e=r.evidence;
        const bool aim=s.gun==6&&s.secondaryHeld&&(s.pose.graph==0||s.pose.graph==1)&&
            ((s.stop==Stop::combat&&!std::strcmp(s.guard,"aim"))||
             (s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")));
        const bool cool=aimPaused&&s.stop==Stop::combat&&!std::strcmp(s.guard,"combatCooldown");
        if((!aim&&((!grant&&!cool)||!idleDrawnGun(s)||s.pose.graph!=0||s.secondaryHeld))||
           !s.slide.safeGround||!old.slide.safeGround||s.otherCombatHeld||s.e4.primary||
           s.requested||s.toggled||s.vanilla||externalAnimation(s)||
           s.e4.driven!=0||s.e4.sprinting!=0||s.e4.sync!=0||!s.clock.loaded||
           old.clock.loaded!=s.clock.loaded||!(s.ap>=0&&old.ap>=0&&s.ap+.01f>=old.ap)||
           old.slide.write||old.slide.authorized||old.slide.debit>0||r.applied||r.unifiedWrite){
            reject("ownerOrCost");return;
        }
        if(!r.seen||e.earlyCalls!=1||e.calls!=1||!e.update||!e.index||
           !(r.controllerSpeed>0&&r.controllerSpeed<550&&r.after>0&&r.after<550&&
             std::abs(r.after-r.filterSpeed)<.01f&&s.time>old.time&&s.time-old.time<.12)){
            reject("nativeReceipt");return;
        }
        if(lastUpdate&&(e.update!=lastUpdate+1||e.index!=lastCall+1)){
            reject("updateGap");return;
        }
        const bool exact=std::abs(r.after-r.controllerSpeed)<.05f&&std::abs(wrap(r.local-e.rawLocal))<.001f;
        if(old.move.dir==None||s.move.dir==None||
           !(std::abs(wrap(old.actor+e.rawLocal-old.move.angle))<.09f)){
            reject("changingInput");return;
        }
        if(!exact&&(!(quietAfter>0||aimPaused)||!turnReceipt(old,r))){
            reject("nativeVector");return;
        }
        lastUpdate=e.update;lastCall=e.index;
        const float recentSpeed=previousSpeed;
        previousSpeed=r.after;previousAngle=r.local;
        const float dx=s.pos.x-old.pos.x,dy=s.pos.y-old.pos.y,dz=s.pos.z-old.pos.z;
        const auto wall=s.time-old.time;
        if(wall>=.10||s.gameDt>.08f||hitch==Hitch::pending){
            // Audit 26720 F225/F226: 3.92u then 31.67u with preceding
            // receipts of 11.05ms then 93.5ms. Never apply this exception
            // to a missing callback, an actual write or a new owner.
            const bool catchup=hitch==Hitch::pending;
            const auto dt=e.movementDt;
            const float ds=r.after*dt;
            const auto ray=axis(old.actor+r.local);
            const bool phaseOK=catchup?
                (dt>.08f&&dt<=.10f&&s.gameDt>=.001f&&s.gameDt<=.04f&&wall<.06):
                (hitch==Hitch::none&&verified()&&sound()&&dt>=.001f&&dt<=.04f&&
                 s.gameDt>.08f&&s.gameDt<=.10f&&wall>=.08);
            if(!(phaseOK&&exact&&grant&&!aim&&!cool&&!aimPaused&&quietAfter==0&&
                 old.move.dir==s.move.dir&&std::abs(dt-old.gameDt)<.00001f&&
                 std::abs(recentSpeed-r.after)<.01f&&std::abs(r.previousSpeed-r.after)<.01f&&
                 std::abs(wrap(e.previousAngle-r.local))<.001f&&
                 std::abs(dz)<1&&std::hypot(dx-ds*ray.x,dy-ds*ray.y)<=ds*.065f+.03f)){
                reject("hitchMismatch");return;
            }
            if(!catchup){close();needsRecovery=true;}
            hitch=catchup?Hitch::rechecking:Hitch::pending;
            reason=catchup?"hitchRecheck":"hitchPending";
            return;
        }
        // XY describes the preceding receipt. A new direction sampled now
        // closes that interval AFTER accounting for its last step.
        if(aimPaused||quietAfter>0){
            if(!(s.gameDt>=.001f&&s.gameDt<=.08f&&std::abs(dz)<4&&
                 std::hypot(dx,dy)<=std::max(aimPaused?recentSpeed:0.f,r.after)*s.gameDt*2.6f+1.5f)){
                reject("discontinuity");return;
            }
            if(!aimPaused){
                bridge.add(r.after*s.gameDt,0,dx,dy,s.gameDt);
                bridgeTime+=s.gameDt;
            }
            quietAfter=std::max(0.,quietAfter-s.gameDt);
        }else{
            const bool audited=hitch==Hitch::rechecking;
            if(audited&&!(s.gameDt>=.001f&&std::abs(e.movementDt-old.gameDt)<.00001f)){
                reject("hitchClock");return;
            }
            step(audited?e.movementDt:s.gameDt,r.after,old.actor+r.local,dx,dy,dz);
        }
        if(failed)return;
        if(aim||cool){
            // Aiming cannot accumulate positive native evidence. Require
            // another full stable window after aim exits before certifying.
            close();if(failed)return;aimPaused=true;quietAfter=.12;reason="aimPause";
        }else if(aimPaused&&quietAfter<=0&&exact){
            aimPaused=false;reason="aimResumed";needsRecovery=true;
        }else if(old.move.dir!=s.move.dir){
            close();if(failed)return;quietAfter=.12;reason="turnSegment";
        }
        if(needsRecovery&&sound()){
            needsRecovery=false;
            if(hitch==Hitch::rechecking)reason="hitchVerified";
        }
    }
};
}
