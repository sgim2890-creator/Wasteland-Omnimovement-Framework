#pragma once
#include "CameraStudio72.h"
#include "FireEvidence75.h"
#include "MotionFrame66a.h"
#include "CameraProof71.h"
#include "CameraTrace71.h"
#include <cstdio>

namespace wof::camera7 {
struct Runtime {
    StudioRig rig{};
    struct Comparison {
        unsigned serial{},id{},phase{};
        double elapsed{};
        bool active=false,framing=false;
        static int percent(unsigned p,int custom){
            constexpr int steps[]{0,100,200,300,500};
            return p<5?steps[p]:custom;
        }
        template<class Log> void event(Log& log,const Snapshot& s,const char* what,int pct){
            if(framing){
                log.log("E73Compare frame=%llu time=%.6f id=%u event=%s stage=%u profile=%s",
                    s.frame,s.time,id,what,phase,phase==0?"Native":phase==1?"MWII":phase==2?"BO6":"Selected");
                return;
            }
            log.log("E72Compare frame=%llu time=%.6f id=%u event=%s stage=%u percent=%d",
                s.frame,s.time,id,what,phase,pct);
        }
    } comparison{};
    int switchSide=-1,menuSide=-1;
    bool keyHeld=false,externalAim=false;
    composition::Landmarks joints;
    bones74::Frame bones;
    Magazine75 magazine{};
    int shot{};
    composition::Trim trim;
    bool entered=false;
    double holdBack{},lastSeen=-100,zoomHome=1.;
    char info[145]{};
    std::uint64_t traceUpdate{};
    void key(int side,bool down,bool allowed){
        if(menuSide!=side){menuSide=side;switchSide=-1;}
        if(down&&!keyHeld&&allowed)switchSide=(switchSide<0?side:switchSide)==1?2:1;
        keyHeld=down;
    }
    Proof proof{};
    CameraAuthority owner{};
    CameraTrace trace{};
    std::uint32_t epoch=0;
    double lastAim=-100,previousX=0,previousY=0,previousTime=0,lastSummary=0,lastHud=0;
    double total=0,maximum=0,noticeUntil=0;
    unsigned samples=0,proposals=0;
    bool hasPrevious=false,on=false;
    int command=0,priorComposition=-1,priorAim=-1;
    const char* gate="startup";
    Options lastConfig{};
    bool announced{};
    Sample sent{};
    Demand demand{};
    void stop(){
        rig.reset();hasPrevious=false;entered=false;trim={};holdBack=0;info[0]=0;sent={};demand={};owner.release();
        submit({});
    }
    static const char* check(const Snapshot& s,const Snapshot& old,bool safe,bool combat=false,bool air=false,bool migrate=false){
        if(!safe)return "disabledOrBackground";
        if(s.camera!=8||old.camera!=8)return "otherView";
        if(s.stop!=Stop::ok&&!combat&&!air)return "playerGuard";
        if(s.external!=Yield::none||s.e4.driven==1||s.graphDriven==1)return "external";
        if(!air&&((s.ground!=1&&!(combat&&s.camSample.detached))||s.jumpEdge))return "offGround";
        if(!combat&&(s.otherCombatHeld||s.e4.primary||s.gun==7||s.gun==4))return "combat";
        if(!s.frame||s.frame!=old.frame+1||!s.player||s.player!=old.player||
           (!migrate&&s.cell!=old.cell)||!s.cell||!loaded3D(s)||loaded3D(s)!=loaded3D(old)||
           !cameraRoot(s)||cameraRoot(s)!=cameraRoot(old)||cameraManager(s)!=cameraManager(old))return "binding";
        if(!std::isfinite(s.yaw)||!std::isfinite(s.actor)||!std::isfinite(s.cameraPitch))return "orientation";
        if(!(s.gameDt>0&&s.gameDt<=.1f&&old.gameDt>0&&old.gameDt<=.10f&&
             s.time>old.time&&s.time-old.time<=.10))return "clock";
        return nullptr;
    }
    template<class Log,class Timer,class Panel>
    void update(const Snapshot& s,const Snapshot& old,const Result& prior,const MotionFrame66a& prev,
            const Options& prefs,unsigned generation,bool safe,double aspect,Log& log,Timer now,Panel panel){
        const int edge=command;command=0;
        auto opt=prefs;
        // The MCM may select a matched pair or an explicit cross-profile
        // setup. Never change framing as a side effect of motion strength.
        if(opt.preset==10)opt.legacy=false;
        if(!opt.legacy&&switchSide>=0)opt.shoulder=switchSide;
        if(comparison.active&&(generation!=epoch||edge||!prefs.cameraOn()||!prefs.composition)){
            comparison.event(log,s,"cancel",prefs.percent());comparison.active=false;
        }
        if(!opt.cameraOn()||!opt.composition){
            if(on||edge){
                proof.cancel(log,s,"cameraOff");stop();on=false;
                if(edge)proof.request(edge,log,s,false);
                log.log("E71Gate frame=%llu state=OFF valid=%d",s.frame,int(opt.valid));
            }
            return;
        }
        const double start=now();
        if(generation!=epoch||!on){
            proof.cancel(log,s,"epoch");stop();samples=proposals=0;total=maximum=0;
            trace={};lastAim=-100;epoch=generation;lastSummary=start;on=true;gate="startup";
            noticeUntil=lastHud=0;
        }
        if(!announced||!(opt==lastConfig)){
            lastConfig=opt;announced=true;
            log.log("E74Setup frame=%llu look=%d layout=%d pct=%d mode=%d bone=%d gain=%d preventCenter=%d mass=%d shot=%d",
                s.frame,opt.look74,opt.composition,opt.percent(),opt.boneMode,opt.bonePercent(),
                opt.boneGain,int(opt.preventCenter),opt.weightInfluence,opt.shotImpulse);
        }
        if(priorComposition!=opt.composition||priorAim!=opt.adsComposition){
            log.log("E73Setup frame=%llu profile=%d motion=%d ADS=%d min=%d externalAim=%d guard=%d correction=%d",
                s.frame,opt.composition,opt.percent(),opt.adsComposition,opt.adsMin,int(externalAim),
                int(opt.framingGuard),int(opt.calibrate));
            priorComposition=opt.composition;priorAim=opt.adsComposition;
        }
        const auto r=latest();
        trace.read(log,r,opt.detail||comparison.active);
        if(r.frame&&r.update!=traceUpdate){
            traceUpdate=r.update;
            const auto& p=r.projection;
            const auto& g=r.goal;
            if(opt.detail||comparison.active||(g.valid&&(p.risk||!r.accepted||r.update%6==0))){
                log.log("E73Frame frame=%llu update=%llu generation=%llu profile=%d adsProfile=%d aim=%d returning=%d alpha=%.4f native=%.4f goal=%.4f arm=%.4f proposal=%.4f,%.4f,%.4f post=%.4f,%.4f,%.4f fov=%.3f certified=%d accepted=%d level=%d reason=%s collision=%.3f limited=%d risk=%d",
                    r.frame,r.update,r.generation,opt.composition,opt.adsComposition,int(g.aim),int(g.retiring),g.alpha,r.distance,g.depth,r.distance-r.y,
                    g.right,g.depth,g.up,r.fx,r.fy,r.fz,p.fov,int(p.lens),int(r.accepted),r.level,r.reason,r.collision,int(r.limited),int(p.risk));
                log.log("E73Points frame=%llu update=%llu head=%.4f,%.4f,%.2f left=%.4f,%.4f,%.2f right=%.4f,%.4f,%.2f shoulder=%.4f,%.4f,%.2f gunNode=%.4f,%.4f,%.2f pelvis=%.4f,%.4f,%.2f targetH=%.4f,%.4f errH=%.4f,%.4f trim=%.2f,%.2f",
                    r.frame,r.update,p.head.x,p.head.y,p.head.depth,p.left.x,p.left.y,p.left.depth,p.right.x,p.right.y,p.right.depth,p.shoulder.x,p.shoulder.y,p.shoulder.depth,
                    p.weapon.x,p.weapon.y,p.weapon.depth,p.pelvis.x,p.pelvis.y,p.pelvis.depth,g.targetX,g.targetY,p.errorX,p.errorY,trim.x,trim.z);
            }
        }
        if(edge){
            if(edge==6||edge==7){
                log.log("E73Experiment frame=%llu id=%u mode=%s profile=%d motion=%d",s.frame,comparison.serial+1,edge==7?"composition":"motion",prefs.composition,prefs.percent());
                comparison.framing=edge==7;
                proof.cancel(log,s,"comparison");
                comparison.active=true;comparison.elapsed=0;comparison.phase=0;
                comparison.id=++comparison.serial;comparison.event(log,s,"pending",0);
            }else{stop();proof.request(edge,log,s,true);}
            noticeUntil=start+2;lastHud=0;
        }
        const bool aim=s.secondaryHeld||s.gun==6||s.gun==8;
        if(s.gun==6||s.gun==8)lastAim=s.time;
        const bool studio=!opt.legacy&&!proof.busy();
        const auto& probe=s.camSample;
        const bool eligible=studio&&opt.adsComposition&&!externalAim&&probe.safeWeapon&&
            composition::ordinaryFov(probe.worldFOV,probe.adjustEnabled,probe.adjust,probe.animator)>0;
        const bool ordinaryADS=eligible&&(s.gun==6||s.gun==8);
        const bool recovering=eligible&&entered&&s.time-lastAim<=std::max(.55,opt.adsOut*.001+.12)&&(s.gun==5||s.gun==4||s.gun==7)&&
            s.time>=lastSeen&&s.time-lastSeen<.10;
        const bool hasAim=ordinaryADS||recovering;
        const bool weapons=studio&&s.camSample.safeWeapon&&
            (s.stop==Stop::ok||s.stop==Stop::combat||
             (hasAim&&s.stop==Stop::otherCamera&&s.guard&&!std::strcmp(s.guard,"zoomAnimationADS")))&&
            (s.gun==4||s.gun==7||hasAim||
             (s.gun==5&&!s.otherCombatHeld&&(s.e4.primary||
               (s.guard&&!std::strcmp(s.guard,"combatCooldown")))));
        const bool air=studio&&s.stop==Stop::air&&s.ground==0&&s.guard&&!std::strcmp(s.guard,"offGround");
        // A continuous scoped-over-shoulder update can cross an exterior
        // cell seam. Reissue against the CURRENT cell, never reuse a ticket
        // or any old-cell bones. Identity, clock and player guards still run.
        const bool migrate=s.cell!=old.cell&&s.cell&&old.cell&&opt.preventCenter&&
            hasAim&&weapons&&entered&&owner.held&&s.form==old.form&&
            cameraManager(s)&&old.camSample.safeWeapon&&
            (old.gun==6||old.gun==8)&&s.time-old.time<=.05&&
            std::hypot(s.pos.x-old.pos.x,s.pos.y-old.pos.y,s.pos.z-old.pos.z)<40.;
        const char* block=check(s,old,safe,weapons,air,migrate);
        if(migrate&&!block){
            owner.release();trim={};holdBack=0;rig.boneFilter={};
            log.log("E74Cell frame=%llu event=rebindADS",s.frame);
        }
        if(aim&&!hasAim)block="adsYield";
        if(r.fault)block="adapterFault";
        if(edge==5)block="restore";
        if(comparison.active&&!block){
            auto& lab=comparison;
            if(!lab.elapsed&&!lab.phase)lab.event(log,s,"start",0);
            lab.elapsed+=s.time-old.time;
            if(lab.elapsed>=5.){
                lab.event(log,s,"end",lab.percent(lab.phase,opt.custom));
                if(++lab.phase>=(lab.framing?4u:6u)){lab.active=false;lab.event(log,s,"complete",prefs.percent());}
                else{lab.elapsed-=5.;lab.event(log,s,"start",lab.percent(lab.phase,opt.custom));}
            }
            if(lab.active){
                opt.legacy=false;
                if(lab.framing){
                    if(lab.phase<3){opt.look74=0;opt.composition=lab.phase==0?0:lab.phase==1?8:2;}
                    if(!lab.phase)block="compositionOff";
                }else{opt.preset=6;opt.custom=lab.percent(lab.phase,opt.custom);}
                if(!opt.cameraOn())block="comparisonOff";
            }
        }
        if(!block){
            if(!produce(s,old,prior,prev,opt,generation,aspect,r,log))block=proof.waiting?"settling":"priming";
        }else{
            if(proof.active)noticeUntil=start+2;
            if(proof.busy())proof.step(log,s,false,opt,demand);
            stop();
        }
        const char* status=block?block:proof.active?"proof":"dynamic";
        if(std::strcmp(status,gate)){
            gate=status;
            if(opt.detail||proof.busy()||!samples)log.log("E71Gate frame=%llu time=%.6f state=%s guard=%s safe=%d camera=%d ground=%d stop=%d ads=%d external=%d proof=%llu generation=%llu",
                s.frame,s.time,status,s.guard?s.guard:"unknown",int(safe),int(s.camera),int(s.ground),
                int(s.stop),int(aim),int(s.external),proof.busy()?proof.id:0ULL,owner.serial);
        }
        if((opt.hud||opt.compositionHUD||comparison.active||proof.busy()||start<noticeUntil)&&start>=lastHud&&s.camera==8&&safe){
            lastHud=start+.20;
            const bool current=owner.held&&r.generation==owner.serial&&r.frame&&r.frame<=s.frame&&s.frame-r.frame<=4;
            const auto* why=proof.busy()||start<noticeUntil?proof.label:block?block:current?r.reason:"noReceipt";
            if(comparison.active){
                static constexpr const char* test[]{"Compare OFF","Compare 100%","Compare 200%","Compare 300%","Compare 500%","Compare Custom"};
                constexpr const char* layouts[]{"Native","MWII Reference","BO6 Reference","Selected"};
                why=comparison.framing?layouts[comparison.phase]:test[comparison.phase];
            }
            info[0]=0;
            if(opt.compositionHUD&&current){
                const auto& p=r.projection;
                std::snprintf(info,sizeof(info),"arm%.0f FOV%.1f%s H%.2f,%.2f S%.2f,%.2f goal%.2f,%.2f err%.2f,%.2f",
                    r.distance-r.y,p.fov,p.lens?"":"~",p.head.x,p.head.y,p.shoulder.x,p.shoulder.y,
                    .5+r.goal.targetX/aspect,r.goal.targetY,p.errorX,p.errorY);
            }
            panel(current?r.level:0,why,current?r.x:0.f,current?r.y:0.f,current?r.z:0.f);
        }
        const double us=(now()-start)*1e6;
        ++samples;total+=us;maximum=std::max(maximum,us);
        if(start-lastSummary>=3.){
            log.log("E71Cost frame=%llu n=%u meanUs=%.4f maxUs=%.4f hooks=%llu placements=%llu proposed=%u matched=%u accepted=%u gaps=%u gate=%s reason=%s fault=%d strength=%d",
                s.frame,samples,total/samples,maximum,r.hooks,r.placements,proposals,trace.matched,
                trace.accepted,trace.dropped,gate,trace.reason,int(r.fault),opt.percent());
            samples=proposals=trace.accepted=trace.matched=trace.dropped=0;
            total=maximum=0;lastSummary=start;
        }
    }
    template<class Log>
    bool produce(const Snapshot& s,const Snapshot& old,const Result& prior,const MotionFrame66a& prev,
             const Options& opt,unsigned generation,double aspect,const Receipt& witness,Log& log){
        Sample in;
        in.wall=s.time;in.yaw=s.yaw;in.aspect=aspect;in.ads=false;
        const double dt=old.gameDt;
        const bool fresh=prev.valid&&prev.generation==generation&&prev.rig&&prev.frame==old.frame&&
            s.time>=prev.wall&&s.time-prev.wall<.075&&
            prev.revision==s.revision&&prev.weapon==s.form;
        in.vx=(s.pos.x-old.pos.x)/dt;in.vy=(s.pos.y-old.pos.y)/dt;
        in.climb=(s.pos.z-old.pos.z)/dt;
        if(!std::isfinite(in.vx+in.vy)||std::hypot(in.vx,in.vy)>1250){proof.cancel(log,s,"velocity");stop();return false;}
        if(fresh&&prev.velocityValid){in.vx=prev.velocity.x;in.vy=prev.velocity.y;}
        if(hasPrevious&&s.time-previousTime>0&&s.time-previousTime<=.1){
            in.ax=(in.vx-previousX)/dt;in.ay=(in.vy-previousY)/dt;
            in.brake=sat((std::hypot(previousX,previousY)-std::hypot(in.vx,in.vy))/(dt*3000));
            if(std::hypot(previousX,previousY)>40&&std::hypot(in.vx,in.vy)>40){
                const double angle=std::atan2(in.vx*previousY-in.vy*previousX,in.vx*previousX+in.vy*previousY);
                if(std::abs(angle)<2.98)in.heading=angle/dt;
            }
        }
        if(fresh&&prev.accelerationValid){
            in.ax=prev.acceleration.x;in.ay=prev.acceleration.y;
            in.heading=prev.headingRate;in.brake=prev.brake;
            in.body=prev.compression;
        }
        in.drawn=s.weapon==3;in.reload=s.gun==4;
        in.ads=s.gun==6||s.gun==8;in.air=s.ground==0;
        if(!entered&&std::isfinite(old.camSample.zoom)&&old.camSample.zoom>0.)
            zoomHome=old.camSample.zoom;
        if(in.ads)entered=true;
        if(!opt.adsComposition||externalAim||opt.legacy||!s.camSample.safeWeapon||
           (!in.ads&&(s.time-lastSeen>=.1||s.time-lastAim>std::max(.55,opt.adsOut*.001+.12)||
            (s.time-lastAim>=opt.adsOut*.001&&s.camSample.zoom>=zoomHome-.012))))entered=false;
        in.returning=entered&&!in.ads;
        lastSeen=s.time;
        in.clockRate=std::clamp(dt/(s.time-old.time),.25,1.5);
        in.hasPelvis=fresh&&std::isfinite(prev.pelvisZ);
        if(in.hasPelvis)in.pelvisZ=prev.pelvisZ;
        in.weaponClass=s.dynamicsMass.cameraClass;
        if(owner.held&&witness.generation==owner.serial&&witness.frame&&witness.frame<=s.frame&&
           s.frame-witness.frame<=4&&!witness.external&&!witness.goal.valid&&witness.distance>24&&witness.distance<900){
            in.pitchZoom=std::isfinite(witness.pitchZoom)?witness.pitchZoom:0;
            in.boom=witness.distance-in.pitchZoom;in.nativeX=witness.bx;in.nativeZ=witness.bz;
            if(witness.observed)in.compression=witness.collision;
            if(witness.hasLens&&witness.tanX>0&&witness.tanY>0&&
               std::abs(witness.tanX/witness.tanY-aspect)<.025&&!opt.fov&&!in.ads)
                in.projectedTan=witness.tanX;
        }
        if(in.ads||in.returning){
            in.nativeX=std::isfinite(witness.bx)?witness.bx:0;
            in.nativeZ=std::isfinite(witness.bz)?witness.bz:0;
        }
        if(joints.frame==old.frame&&joints.epoch==generation&&joints.player==s.player&&
           joints.cell==s.cell&&joints.loaded==loaded3D(s)&&joints.weaponForm==s.form)
            in.bones=bones;
        if(owner.held&&witness.generation==owner.serial&&witness.frame==old.frame&&
           witness.observed&&!witness.external&&witness.accepted&&witness.collision<.25f){
            // The impulse has its own decay. Hand off the underlying pose once.
            in.eyeX=witness.bx+witness.x-witness.gunX;
            in.eyeZ=witness.bz+witness.z-witness.gunZ;
            in.eyeArm=witness.distance-witness.y+witness.gunY;
            in.handoff=std::isfinite(in.eyeX+in.eyeZ+in.eyeArm)&&in.eyeArm>=30&&in.eyeArm<=800;
        }
        in.shooting=s.gun==7||s.gun==8;
        in.ammoSpent=shot>0&&shot<=4&&in.shooting;
        in.spent=shot>0&&shot<=8&&in.shooting?unsigned(shot):0u;
        in.pitch=s.cameraPitch;in.weaponForm=s.form;in.stack=magazine.stack;
        in.gun=s.e4.weaponType==9;
        if(fresh&&prev.massValid)in.mass=prev.weaponMass;
        else if(s.dynamicsMass.massValid)in.mass=s.dynamicsMass.weaponMass;
        previousX=in.vx;previousY=in.vy;previousTime=s.time;hasPrevious=true;
        in.sprint=s.vanilla||(prior.unifiedWrite&&old.speed.state==Pace::Sprint);
        in.tactical=in.sprint&&old.tactical.active;
        in.sliding=s.slide.lower&&s.slide.reserve&&s.slide.mask==1&&s.slide.id&&
            std::isfinite(s.slide.progress);
        in.progress=in.sliding?sat(s.slide.progress):0;
        if(in.sliding){
            if(s.slide.entryMs>0&&s.slide.exitMs>0&&s.slide.totalMs>s.slide.entryMs+s.slide.exitMs){
                in.entry=.001*s.slide.entryMs;in.exit=.001*s.slide.exitMs;
                in.glide=.001*(s.slide.totalMs-s.slide.entryMs-s.slide.exitMs);
            }
            in.slideHeading=std::isfinite(s.slide.world);
            if(in.slideHeading)in.slideYaw=s.slide.world;
        }
        const auto& c=s.camSample;
        in.distance=std::hypot(c.x-s.pos.x,c.y-s.pos.y,c.z-s.pos.z);
        in.fov=c.worldFOV;
        in.valid=true;
        sent=in;
        const bool testing=proof.busy();
        if(testing){
            rig.reset();
            const bool still=std::hypot(s.right,s.forward)<.03&&std::hypot(in.vx,in.vy)<5&&
                std::abs(in.climb)<6&&!s.slide.reserve&&!s.vanilla&&!s.sprint&&
                !s.e4.primary&&in.distance>25&&in.distance<800&&in.fov>=30&&in.fov<=145;
            if(!proof.step(log,s,still,opt,demand)){
                if(!proof.waiting){noticeUntil=s.time+2;lastHud=0;}
                stop();return false;
            }
        }else{
            demand=rig.step(opt,in);
            if(!opt.adsComposition&&!in.ads&&s.time>=lastAim&&s.time-lastAim<.22){
                const double gain=1.-opt.ads*.01*(1.-ease((s.time-lastAim)/.22));
                demand.x*=gain;demand.y*=gain;demand.z*=gain;
            }
        }
        if(!demand.ready){owner.release();submit({});return false;}
        owner.acquire(s,generation);
        trace.submitTicket({s.frame,owner.serial,in,demand,s.actor,s.cameraPitch,opt.percent()});
        Command request{s.frame,s.player,float(demand.x),float(demand.y),float(demand.z),true,in.ads,
            opt.collision,s.cell,loaded3D(s),owner.serial,testing?proof.id:0ULL,testing?proof.phase:0U,
            float(testing||in.ads||s.time-lastAim<.3?0.:demand.fovDelta),
            demand.framing.valid&&!externalAim,!opt.legacy&&!testing};
        auto& g=request.goal;
        g=demand.framing;g.aspect=aspect;
        if(request.studio){
            request.gun=demand.gun;
            request.weaponForm=s.form;
            if(opt.preventCenter&&opt.framingGuard&&opt.adsComposition&&!externalAim&&
               s.form&&in.drawn&&s.camSample.safeWeapon&&std::abs(rig.shoulder.v)>.96)
                request.stableShoulder=demand.shoulder==1&&rig.shoulder.v>0?1:
                    demand.shoulder==2&&rig.shoulder.v<0?-1:0;
            if(joints.frame==old.frame&&joints.epoch==generation&&joints.player==s.player&&
               joints.cell==s.cell&&joints.loaded==loaded3D(s)&&joints.weaponForm==s.form){
                request.calibrate=opt.calibrate;request.joints=joints;request.watchHead=opt.correctHead;request.watchShoulder=opt.correctShoulder;
            }
            const auto& p=witness.projection;
            const bool matched=witness.frame==old.frame&&witness.generation==owner.serial&&
                !witness.external&&witness.accepted&&witness.level>=5&&witness.collision<.25f&&
                witness.goal.aim==g.aim&&!in.returning;
            const auto delta=s.time-old.time;
            const bool stable=matched&&!in.sliding&&std::hypot(in.vx,in.vy)<12&&
                std::abs(s.yaw-old.yaw)<.003&&std::abs(s.cameraPitch-old.cameraPitch)<.003&&
                (!in.ads||g.alpha>.99);
            trim.advance(opt,p,delta,witness.distance-witness.y,p.fov,witness.tanY,aspect,stable);
            if(g.valid){
                if(opt.framingGuard&&matched&&p.risk){
                    holdBack=std::min(22.,holdBack+60.*delta);
                }else holdBack=std::max(0.,holdBack-12.*delta);
                g.depth=std::min(800.,g.depth+holdBack);
                g.right+=trim.x;g.up+=trim.z;
            }else{
                holdBack=0;
                if(opt.composition!=1){request.x+=float(trim.x);request.z+=float(trim.z);}
            }
        }
        submit(request);
        ++proposals;
        return true;
    }
};
}
