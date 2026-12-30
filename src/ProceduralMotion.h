#pragma once
#include "MotionMath.h"
#include "VisualTransition.h"
#include "ComparePulse.h"
#include "PoseProbe.h"
#include <array>
#include <cstring>
namespace wof::motion {
// Research offsets are in actor-local axes, positive Y forward, Z up.
// Never feed previous outputs back as a new skeleton measurement.
struct CameraSpring {
    V offset{},velocity{};
    V sample(V goal,double dt,double mass,double clearance,bool aiming,bool owner,
             double h=.091,double v=.070){
        if(!owner||!clockOK(dt)||!goal.ok()||!(mass>0&&mass<=2)||!(clearance>0&&clearance<=1)){
            *this={};return {};
        }
        // Visual offsets only. No yaw, pitch, FOV or input path. An external
        // collision solver must supply the allowed fraction of full travel.
        goal=goal.cap(1)*(aiming?.12:1.);
        auto step=[&](double& x,double& speed,double to,double half){
            double u=x-to;decay(u,speed,half*mass,dt);x=to+u;
        };
        step(offset.x,velocity.x,goal.x,h);step(offset.y,velocity.y,goal.y,h);
        step(offset.z,velocity.z,goal.z,v);
        if(offset.length()>clearance){offset=offset.cap(clearance);velocity={};}
        return offset;
    }
};
struct Output {
    V lean{},offset{},shoulder{},weapon{},head{},camera{},force{};
    double gain=0;
    double twist=0,compression=0,turn=0,accel=0,brake=0,speed=0,headingRate=0;
    V worldAccel{};
    bool accelerationValid=false;
    int joints=0,mode=0;
    double turnMs=0;
    bool transition=false;
    double bodyMass=1.;
    double appliedGain=1.,rawDemandDeg=0,softDemandDeg=0;
    U cappedJoints=0;
    int actionIndex=0;
    double actionGain=1.,jointRequested[6]{},jointEffective[6]{};
    bool directionTransition=false;
};
struct BodyMotion {
    static int gait(const Snapshot& s){
        const bool slide=s.slide.mask==1;
        const bool combat=s.secondaryHeld||s.e4.primary||(s.gun>=4&&s.gun<=8&&s.gun!=5);
        return slide?(s.slide.rising?6:5):combat?4:s.tactical.active?3:s.sprint?2:s.move.dir!=None?(s.run?1:7):0;
    }
    static double strength(const MotionOptions& o){
        switch(o.bodyPreset){
        case 1:return .5;
        case 2:return 1.;
        case 3:return 1.25;
        case 4:return o.labCustom?1.50:std::isfinite(o.bodyStrength)?std::clamp(double(o.bodyStrength),0.,1.5):0;
        case 5:case 6:case 7:case 8:case 9:case 10:case 11:case 12:
        case 13:case 14:case 15:case 16:return 1.50; // immutable E6.4a controller
        default:return 0;
        }
    }
    static double responseTime(int i){
        switch(i){
        case 2:return .045;
        case 3:return .065;
        case 4:case 5:return .085;
        case 6:case 7:return .100;
        case 8:case 9:return .055;
        default:return .06;
        }
    }
    struct Joint {
        Inertializer smooth{};
        Pose raw{},result{};
        // Only this additive component may be passed to a graph. The
        // predicted absolute sample may already include a prior pulse.
        V command{},rate{},targetAngle{},localCommand{},projected{},transitionLocal{};
        Q axisFrame{},localPose{};
        double responseHalf=0;
        bool axisReady=false;
        VisualResidual residual{};
        V exitResidual{};
        void follow(V demand,double dt,double half,double damping=1.){
            if(!clockOK(dt)||!demand.ok()||!(half>0&&std::isfinite(half))){
                command=rate={};return;
            }
            auto delta=command-demand;
            // Closed-form solution at fixed target and damping ratio. The
            // critical path stays bit-for-bit identical to E6.5.
            if(!std::isfinite(damping)||std::abs(damping-1.)<.00001)decay(delta,rate,half,dt);
            else{
                const double w=motion::rate(half),d=w*std::clamp(damping,.5,1.5);
                const double u=std::sqrt(std::abs(w*w-d*d));
                const double c=d<w?std::cos(u*dt):std::cosh(u*dt);
                const double z=(d<w?std::sin(u*dt):std::sinh(u*dt))/u;
                const double e=std::exp(-d*dt);
                const auto old=delta;
                delta=(old*(c+d*z)+rate*z)*e;
                rate=(rate*(c-d*z)-old*(w*w*z))*e;
            }
            command=delta+demand;
            bound(command,rate,.05235);
        }
        float degrees(int axis)const{
            return valid?float((axis==0?command.x:axis==1?command.y:command.z)*57.29577951308):0;
        }
        float localDegrees(int axis)const{
            return valid?float((axis==0?localCommand.x:axis==1?localCommand.y:localCommand.z)/radian):0;
        }
        bool valid=false;
    };
    std::array<Joint,PoseProbe::count> joint{};
    CameraSpring camera{};
    TurnResponse heading{};
    TravelReaction travel{};
    DirectionEdge direction{};
    DriveEnvelope thrust{},braking{};
    V lastPos{},lastV{},lag{},lagSpeed{},head{},headSpeed{};
    double sim=0,lastYaw=0;
    double sustainedBend=0,returnPulse=0,sprintLift=0;
    bool priorReload=false;
    P player=0,cell=0,manager=0,root=0;
    uint64_t frame=0,massGen=0;
    U epoch=0,weapon=0,rev=0,rigSerial=0;
    int mode=-1,routeStage=-1;
    bool haveSpeed=false,frontSprint=false;
    GainRamp boost[6]{};
    double reverseHold=0;
    double lastGraph48=-1.,exitWindow=0,exitAge=0;
    bool exitMatched=false;
    // The expanded HKX is independently allowlisted. Until then the old
    // stage/angle limits and old single-channel transport remain in force.
    static double effectiveTarget(const MotionOptions& opt) noexcept {
        if(!opt.expandedGraph||opt.stage!=4||!opt.fullBody||!opt.xyzCalibration)return 1.;
        double top=0;
        for(int n=0;n<6;++n)top=std::max(top,requested(opt,n));
        return std::min(top,opt.extremeGraph?5.:2.);
    }
    static double requested(const MotionOptions& opt,int index) noexcept {
        if(index<0||index>=6)return 0.;
        const auto percent=[](float a){return std::isfinite(a)?std::clamp(double(a)*.01,0.,5.):0.;};
        if(opt.independentGain)return percent(opt.jointPercent[opt.syncCollars&&index==5?4:index]);
        if(opt.bodyPreset==4&&opt.labCustom)return percent(opt.globalPercent);
        return profileGain(opt.bodyPreset,index);
    }
    static ComparePulse testPulse(double elapsed,const MotionOptions& opt) noexcept {
        const auto top=effectiveTarget(opt);
        auto pulse=ComparePulse::at(elapsed,opt.proofMode,opt.proofJoint,opt.proofAxis,opt.proofTimeScale,
            std::max(1.,top));
        if(pulse.mode==5){
            if(!(top>0))return {};
            for(int n=0;n<6;++n)
                pulse.relative[n]=std::min(top,requested(opt,n))/pulse.gain;
        }
        return pulse;
    }
    static int action(const Snapshot& s,const Output& out,bool reversing,double bend,double lateral) noexcept {
        if(s.gun==4)return 13;
        if(s.e4.primary||s.gun==7||s.gun==8)return 12;
        if(s.secondaryHeld||s.gun==6)return 11;
        if(s.slide.rising)return 10;
        if(s.slide.mask==1)return s.slide.elapsed*1000>=s.slide.entryMs?9:8;
        if(s.slide.reserve)return 8;
        if(reversing)return 6;
        if(std::abs(bend)>.22&&out.speed>110)return 7;
        if(out.brake>.12||!out.mode)return 4;
        if(std::abs(lateral)>std::max(30.,.65*out.speed))return 5;
        if(std::abs(out.accel)>.12)return 3;
        return out.mode==7?0:out.mode==2||out.mode==3?2:1;
    }
    static bool tracked(const ProbeTransform& t){
        const double n=t.qx*t.qx+t.qy*t.qy+t.qz*t.qz+t.qw*t.qw;
        return t.valid&&std::abs(n-1)<.001&&std::isfinite(t.x)&&std::isfinite(t.y)&&std::isfinite(t.z);
    }
    static Pose relative(const ProbeTransform& base,const ProbeTransform& b){
        const auto inv=Q{{base.qx,base.qy,base.qz},base.qw}.shortest().inverse();
        return {inv.rotate({b.x-base.x,b.y-base.y,b.z-base.z}),{},
                (inv*Q{{b.qx,b.qy,b.qz},b.qw}.shortest()).shortest(),{}};
    }
    static double proofDuration(const MotionOptions& opt){
        return ProofPulse::duration(opt.jointSet);
    }
    static const char* proofPhase(double elapsed,const MotionOptions& opt){
        return ProofPulse::at(elapsed,opt.jointSet).label;
    }
    // The caller opts in only for a verified pending request. This is a
    // visual preparation signal, never a grant of movement or AP ownership.
    static bool anticipate(const Snapshot& s,const MotionOptions& opt){
        const auto& l=s.slide;
        return opt.slideAnticipation&&opt.enabled&&opt.xyzCalibration&&opt.fullBody&&
            opt.stage>=2&&opt.stage<=4&&!opt.jointSet&&!opt.emergency&&!opt.singleTest&&
            opt.slideBodyStrength>0&&std::isfinite(opt.slideBodyStrength)&&strength(opt)>0&&
            l.state&&!std::strcmp(l.state,"Requested")&&l.id&&l.lower&&l.reserve&&l.eligible==1&&
            l.mask==0&&!l.sent&&!l.off&&!l.authorized&&!l.write&&!externalAnimation(s)&&
            !s.secondaryHeld&&!s.e4.primary&&!s.otherCombatHeld&&(s.gun==0||s.gun==5);
    }
    // Caller owns all stationary, focus, graph and equipment checks. The
    // proof never moves the actor, changes aim, or restarts a graph.
    bool demo(double elapsed,const MotionOptions& opt){
        if(!(elapsed>=0&&elapsed<proofDuration(opt))||!opt.fullBody||opt.stage<2||opt.stage>4||
           !opt.xyzCalibration||opt.jointSet<0||opt.jointSet>6||opt.emergency||opt.singleTest||
           (opt.jointSet?(opt.boneAxis<0||opt.boneAxis>2):opt.stage!=4)||
           !(opt.proofStrength>=.25f&&opt.proofStrength<=1.f)||!torsoCap(opt.torsoDegrees)||
           !opt.enabled||!opt.directBoneAllowed||!opt.directBoneWrite||strength(opt)<=0)return false;
        for(int j:{2,3,4,6,7,8}){
            if(stageFor(j)>opt.stage){
                if(opt.jointSet&&isolatedJoint(opt.jointSet,j))return false;
            }else if(!joint[j].valid||!joint[j].axisReady)return false;
        }
        const auto pulse=ProofPulse::at(elapsed,opt.jointSet);
        const auto degrees=torsoCap(opt.torsoDegrees)/radian;
        for(int i:{2,3,4,6,7,8}){
            auto& j=joint[i];
            if(stageFor(i)>opt.stage)continue;
            j.rate=j.transitionLocal={};j.residual={};
            const auto target=pulse.target(i,opt.jointSet,degrees,opt.proofStrength,opt.boneAxis);
            j.targetAngle=j.command=opt.jointSet?j.axisFrame.rotate(target):target;
            j.localCommand=opt.jointSet?target:JointAxes::decompose(j.axisFrame.inverse().rotate(target));
            j.projected=JointAxes::project(j.axisFrame,j.localCommand);
        }
        return true;
    }
    bool compare(const ComparePulse& pulse,const MotionOptions& opt) noexcept {
        if(!pulse.trial||!(pulse.gain>=1.&&pulse.gain<=(opt.extremeGraph?5.:2.))||!opt.expandedGraph||!opt.fullBody||opt.stage!=4||!opt.xyzCalibration||
           opt.emergency||opt.singleTest||!opt.enabled||!opt.directBoneAllowed||!opt.directBoneWrite||
           !opt.batchAllowed||!(opt.proofStrength>=.25f&&opt.proofStrength<=1.f)||
           !torsoCap(opt.torsoDegrees))return false;
        for(int i:{2,3,4,6,7,8}){
            auto& j=joint[i];
            if(!j.valid||!j.axisReady||!j.axisFrame.valid()||!j.localPose.valid())return false;
            const auto target=pulse.target(i,torsoCap(opt.torsoDegrees)/radian,opt.proofStrength);
            if(!target.ok()||target.length()>fullBodyLimit(i)*5.+1.e-6)return false;
            j.rate=j.transitionLocal=j.exitResidual={};j.residual={};
            j.targetAngle=j.command=pulse.isolated()?j.axisFrame.rotate(target):target;
            j.localCommand=pulse.isolated()?target:JointAxes::decompose(j.axisFrame.inverse().rotate(target),opt.extremeGraph);
            j.projected=JointAxes::project(j.axisFrame,j.localCommand);
        }
        return true;
    }
    Output sample(const Snapshot& s,U generation,const PoseProbeSample& p,const MotionOptions& opt){
        Output out;
        const double dt=s.clock.simTime-sim;
        const V xy{s.pos.x,s.pos.y,0};
        if(!opt.enabled||opt.emergency||s.stop==Stop::armor||s.camera!=8||!s.settingsEnabled||!s.player||!s.cell||!s.clock.root||
           !s.clock.manager||s.ground!=1||externalAnimation(s)||!std::isfinite(s.actor)||!xy.ok()||
           !std::isfinite(s.clock.simTime)||s.stop==Stop::menu||s.stop==Stop::loading||
           s.stop==Stop::controls||s.stop==Stop::actor||s.stop==Stop::invalid){
            *this={};return out;
        }
        if(frame==s.frame&&generation==epoch)return out;
        // A batch failure can route back to the verified single channel
        // without a revision or rig change. Discard the old XYZ spring.
        if(routeStage!=opt.stage||!clockOK(dt)||s.player!=player||s.cell!=cell||s.clock.manager!=manager||
           s.clock.root!=root||s.form!=weapon||s.revision!=rev||generation!=epoch||p.rigSerial!=rigSerial||
           s.dynamicsMass.massGeneration!=massGen||s.frame<frame||
           (xy-lastPos).length()>dt*1400+2)*this={};
        const WeaponDynamics mass=opt.mass?s.dynamicsMass:WeaponDynamics{};
        const bool aim=s.secondaryHeld||s.gun==6||s.gun==8,fire=s.e4.primary||s.gun==7||s.gun==8;
        const bool combat=aim||fire||s.gun==4,slide=s.slide.mask==1;
        out.mode=gait(s);
        const bool calibrated=opt.stage>=1&&opt.xyzCalibration;
        const bool full=calibrated&&opt.fullBody&&opt.stage>=2;
        const bool prepare=anticipate(s,opt);
        const bool showcase=full&&((opt.bodyPreset>=5&&opt.bodyPreset<=16)||
            (opt.labCustom&&opt.bodyPreset==4)||opt.independentGain);
        // The verified tactical/hip/ADS/reload and lower-body paths retain
        // their own limits. No carry-over boost when a weapon takes over.
        const bool lab=showcase&&opt.expandedGraph&&opt.stage==4;
        const bool freePose=lab&&!prepare&&!combat&&!slide&&!combatPelvis(s)&&!s.slide.reserve&&!s.otherCombatHeld;
        const auto gains=[&](){
            for(int n=0;n<6;++n){
                const double base=lab?requested(opt,n):1.;
                const double gain=std::min(base*out.actionGain,opt.extremeGraph?5.:2.);
                out.jointRequested[n]=base;
                if(!lab)boost[n]={};
                const double live=boost[n].update(gain,dt);
                // Protected states may attenuate the pelvis, never boost it.
                out.jointEffective[n]=freePose?live:std::min(1.,gain);
                out.appliedGain=std::max(out.appliedGain,out.jointEffective[n]);
            }
        };
        const double cap=full?torsoCap(opt.torsoDegrees):torsoLimit;
        const auto gainOf=[](float value){return std::isfinite(value)?std::clamp(double(value),0.,1.5):0.;};
        const auto phase=opt.phaseEnabled?gainOf(opt.phaseGain):0.;
        if(!frame||!clockOK(dt))gains();
        const double combatGain=full&&fire?std::min(.25,gainOf(opt.fireStrength)):gainOf(opt.adsStrength);
        out.bodyMass=mass.bodyResponse();
        const bool handoff=calibrated&&frontSprint&&s.sprint&&s.pose.held&&s.pose.graph==48;
        if(!s.sprint||slide||combat||handoff)frontSprint=false;
        else if(s.e4.sprinting==1&&s.pose.graph==0&&!s.pose.pending)frontSprint=true;
        bool changed=(mode>=0&&mode!=out.mode)||handoff;
        // Sprint_MSG may release later than the gait/input edge. Open one
        // short matching window on a witnessed 48 -> 0, even when the
        // previous pose tick was transient. Never hold a gameplay event.
        const bool allowExit=full&&opt.transitions&&!combat&&!slide&&!s.slide.reserve&&
            !s.otherCombatHeld&&s.stop==Stop::ok&&frame&&clockOK(dt);
        if(!allowExit){exitWindow=0;lastGraph48=-1.;exitMatched=false;}
        else {
            exitWindow=std::max(0.,exitWindow-dt);
            if(s.pose.graph==48){
                if(s.pose.held)lastGraph48=s.clock.simTime;
                exitWindow=0;exitMatched=false;
            }
            else if(s.pose.graph==0&&lastGraph48>=0){
                if(s.clock.simTime-lastGraph48<=.12){exitWindow=.065;exitAge=0;exitMatched=false;}
                lastGraph48=-1.;
            }
        }
        if(exitMatched)exitAge+=dt;
        bool contact=false;
        out.transition=changed;
        const double half=opt.bodyHalfMs*.001;
        // XY basis right/forward. FO4 yaw is clockwise, so the inverse
        // world -> actor conversion is the positive right-handed Z rotation.
        const Q toActor=Q::exp({0,0,s.actor});
        if(frame&&clockOK(dt)){
            const auto observed=(xy-lastPos)*(1/dt);
            if(calibrated&&!haveSpeed)heading.filtered=observed;
            heading.advance(observed,dt);
            if(full&&opt.transitions&&direction.advance(heading)){
                out.directionTransition=true;
                out.transition=changed=true;
            }
            out.turnMs=heading.turnMs;
            const auto v=heading.filtered;
            const double sn=std::sin(s.actor),cs=std::cos(s.actor);
            const double lateral=v.x*cs-v.y*sn, forward=v.x*sn+v.y*cs;
            out.speed=v.length();
            out.turn=std::clamp(std::remainder(double(s.actor)-lastYaw,6.28318530718)/dt,-8.,8.);
            if(haveSpeed&&out.speed>35&&lastV.length()>35){
                const auto cross=v.cross(lastV).z;
                const auto dot=v.dot(lastV);
                // At a direct reversal the sign of floating point noise has
                // no physical meaning. Fade yaw through the ambiguous region.
                const double signedTurn=std::atan2(cross,dot);
                const double taper=std::clamp((3.141592653589793-std::abs(signedTurn))/.15,0.,1.);
                out.headingRate=std::clamp(signedTurn/dt,-12.,12.)*taper;
            }
            const V a=haveSpeed?((v-lastV)*(1/dt)).cap(3200):V{};
            out.worldAccel=a;out.accelerationValid=haveSpeed;
            out.accel=(a.x*sn+a.y*cs)/3200;
            out.brake=haveSpeed?std::clamp((lastV.length()-out.speed)/(dt*3000),0.,1.):0;
            // Armed states remain pelvis-only. The independent movement and
            // graph eligibility checks are never derived from these gains.
            const double gain=strength(opt)*(combat?combatGain:slide?.16:s.tactical.active?1.12:1.)*
                (full?1.+.25*(out.bodyMass-1.):mass.bodyInertiaMultiplier);
            out.gain=gain;
            if(calibrated){
                const auto dynamics=travel.sample(v,dt,toActor);
                out.force=dynamics.force;
                out.accel=dynamics.acceleration;
                out.brake=dynamics.braking;
                reverseHold=haveSpeed&&v.dot(lastV)<-625.? .16:std::max(0.,reverseHold-dt);
                out.actionIndex=action(s,out,reverseHold>0,sustainedBend,lateral);
                const float multiplier=opt.actionPercent[out.actionIndex];
                if(lab&&opt.actionsEnabled&&std::isfinite(multiplier))
                    out.actionGain=std::clamp(.01*multiplier,0.,5.);
                gains();
                V tilt{};
                // These are actor-space torso demands, not per-bone gains.
                // Stronger transients have a longer release, never a hold
                // timer. The carrier is measured XY, not the key vector.
                if(full){
                    const bool recoveringSlide=(mode==5||mode==6)&&!slide;
                    // Keep the slide mask and reload entirely in their own
                    // graph. Only after release, transfer measured momentum
                    // to a short visual settling response. No velocity writes.
                    const bool expressive=showcase||opt.bodyPreset==3;
                    const bool sprinting=out.mode==2||out.mode==3;
                    if(combat||slide||s.slide.reserve){
                        returnPulse=sprintLift=0;
                    }else if(recoveringSlide||priorReload){
                        const double response=recoveringSlide?.20*std::min(1.,gainOf(opt.slideBodyStrength)):
                            std::min(.25,gainOf(opt.reloadStrength));
                        returnPulse=response*std::clamp(out.speed/300.,0.,1.);
                    }else returnPulse*=std::exp(-dt/.09);
                    // Carry a measured acceleration into the first sprint step.
                    // The signal decays in parallel with the joint springs and
                    // cannot retrigger on an octant change or camera yaw alone.
                    if(!expressive||!sprinting||combat||slide||s.slide.reserve)sprintLift=0;
                    else if(mode!=2&&mode!=3&&haveSpeed)sprintLift=1.;
                    else sprintLift*=std::exp(-dt/.145);
                    // A signed low pass separates continuous curvature from
                    // a sudden change. Alternating corrections cannot build
                    // sustained lean, even at high frame rates.
                    sustainedBend+=(dynamics.bend-sustainedBend)*(-std::expm1(-dt/.125));
                    const double curve=std::clamp((std::abs(sustainedBend)-.15)/.52,0.,1.);
                    const double turn=(1.-curve)*gainOf(opt.turnGain)+curve*gainOf(opt.curveGain);
                    const double amount=opt.bodyPreset==1?3.4:opt.bodyPreset==3?4.35:
                        showcase?5.5:3.65;
                    const double stride=out.mode==7?.36:1.;
                    const double coast=showcase?.12:.093;
                    const double massDelay=.7+.3*out.bodyMass;
                    const double emphasis=showcase?1.:expressive?.45:0.;
                    const V path=V{lateral,forward,0}*(1./525.);
                    if(opt.acceleration){
                        // A retreat keeps a shallower rearward bias to
                        // preserve the forward-facing weapon carriage.
                        const double launch=1.+emphasis*(.075+.38*sprintLift);
                        tilt=thrust.step(dynamics.direction,toActor,dt,coast+.018*emphasis)
                            *(gainOf(opt.startGain)*launch);
                        if(tilt.y<0)tilt.y*=.74;
                        const double carry=(showcase?.235:.18)+(sprinting?.036*emphasis:0.);
                        tilt.y+=carry*path.y*(path.y<0?.58:1.);
                    }
                    if(opt.braking){
                        const auto stored=braking.step(dynamics.retained,toActor,dt,(coast+.035+.018*emphasis)*massDelay);
                        // The body moves along the old heading when braking.
                        // At a reversal the new acceleration replaces, rather
                        // than adds to, the previous braking impulse.
                        const double oppose=std::clamp(-stored.dot(tilt),0.,1.);
                        tilt=tilt+stored*((1.-oppose)*gainOf(opt.stopGain)*(.93+.06*emphasis+.36*(out.bodyMass-1.)));
                    }
                    if(opt.turning){
                        // Require sustained curvature and actual motion. No
                        // cornering bias on a stationary view or a single flip.
                        const double speed=std::clamp((out.speed-125.)/325.,0.,1.);
                        tilt=tilt+dynamics.lateral*((.85+.22*emphasis*curve*speed)*turn);
                    }
                    if(opt.lateral)tilt.x=(tilt.x+(showcase?.32:.225)*path.x)*gainOf(opt.sideGain);
                    tilt=tilt+path*returnPulse;
                    tilt=tilt*(amount*stride);
                    if(opt.turning)out.twist=-1.85*turn*dynamics.bend*(s.pose.held?.55:1.);
                }else{
                    if(opt.acceleration){
                        tilt=dynamics.direction*3.35;
                        tilt.y+=.47*forward/525.;
                    }
                    if(opt.braking)tilt=tilt+dynamics.retained*2.95;
                    if(opt.turning)tilt=tilt+dynamics.lateral*2.30;
                    if(opt.lateral)tilt.x+=1.05*lateral/525.;
                }
                if(!opt.lateral)tilt.x=0;
                // Right-handed rotation of +Z about -X tips forward; +Y
                // tips right. Actor yaw is positive to the right, twist is
                // therefore negative about Z for a clockwise turn.
                const double yaw=full?out.twist:opt.turning?-1.35*dynamics.bend*(s.pose.held?.55:1.):0.;
                const V raw=V{-tilt.y,tilt.x,yaw}*(gain*radian);
                const V target=full?softenDemand(raw,cap):raw.cap(4.2*radian);
                out.rawDemandDeg=raw.length()*out.appliedGain/radian;
                out.softDemandDeg=target.length()*out.appliedGain/radian;
                out.lean={target.x,target.y,0};
                out.twist=target.z;
                if(prepare){
                    out.lean={-std::min(.95,.72*strength(opt)*opt.slideBodyStrength)*radian,0,0};
                    out.twist=0;
                }
            }else{
                gains();
                out.force=toActor.rotate(a)*(1./3200.);
                if(opt.acceleration)out.lean.x=-gain*(.042*out.accel*(1-out.brake)+.018*forward/525);
                if(opt.braking)out.lean.x-=gain*.026*out.brake;
                if(opt.lateral)out.lean.y=gain*(.028*lateral/525+.015*(a.x*cs-a.y*sn)/3200);
                if(opt.turning&&observed.length()>20)
                    out.twist=std::clamp(gain*std::clamp((out.speed-20.)/130.,0.,1.)*
                        (.004*out.turn+.004*out.headingRate),-.060,.060)*(s.pose.held?.55:1.);
            }
            if(opt.braking)out.compression=std::min(1.,out.brake*gain);
            out.offset={out.lean.y*4,-out.lean.x*3,-out.compression};
            auto follow=[&](V target,V& state,V& speed,double h){
                V difference=state-target;decay(difference,speed,h,dt);state=target+difference;
            };
            V demand{out.lean.x,out.lean.y,out.twist};
            follow(demand,lag,lagSpeed,half*(full?(.9+.65*phase)*out.bodyMass:mass.shoulderLagMultiplier));
            if(full){
                // One inertial lag relative to the torso, plus the normal
                // joint response below. Inverse neck rotation stabilizes
                // only a fraction of the lean, preserving natural head bob.
                if(opt.shoulder){
                    const double stress=std::max({out.brake,out.accel,std::abs(sustainedBend)});
                    const double lagGain=showcase?.99+.17*stress:opt.bodyPreset==3?.68+.08*stress:.60;
                    // Bone limit remains 0.90 degrees. A lighter grip has a
                    // smaller deflection even when the heavy arm reaches it.
                    const double arc=.90*std::min(1.,.58+.42*out.bodyMass)*radian;
                    out.shoulder=((lag-demand)*(lagGain*out.bodyMass)).cap(arc);
                }
                if(opt.headStabilization)out.head=(demand*(-.235)).cap(1.25*radian);
            }else{
                follow(lag,head,headSpeed,half*mass.recoveryMultiplier);
                if(opt.shoulder)out.shoulder=(lag-demand).cap(.04);
                if(opt.headStabilization)out.head=(head-lag-demand*.25).cap(.025);
            }
            out.weapon=out.shoulder*mass.weaponLagMultiplier;
            // Camera model in preview only. No camera ownership is claimed.
            out.camera=camera.sample({-.11*lateral/525,0,-.08*out.compression},dt,mass.cameraLagMultiplier,1.,
                combat,opt.cameraModel,opt.horizontalMs*.001,opt.verticalMs*.001);
            if(full&&(combat||slide||s.slide.reserve)){
                // Don't carry brake/turn energy from a protected animation
                // into the first ordinary motion frame after it releases.
                thrust={};braking={};sustainedBend=0;lag=lagSpeed={};
            }
            lastV=v;haveSpeed=true;
        }
        // Input is expressed in the actor basis (+Y forward, positive FO4
        // yaw turns right). COM/root may already contain a strafe rotation.
        const auto& basisRoot=p.root;
        const Q rootToActor=toActor*Q{{basisRoot.qx,basisRoot.qy,basisRoot.qz},basisRoot.qw}.shortest();
        Q spineChain{};
        for(int i=1;i<PoseProbe::count;++i){
            auto& j=joint[i];
            const int k=jointSetting(i);
            if((!opt.diagnostics||(full&&!opt.detail))&&(k<0||stageFor(i)>opt.stage)){j={};continue;}
            if(!tracked(p.root)||!tracked(p.world[i])||!(p.bones&(1u<<i))){j={};continue;}
            Pose raw=relative(p.root,p.world[i]);
            if(j.valid){
                raw.vel=((raw.pos-j.raw.pos)*(1/dt)).cap(900);
                raw.omega=((raw.rot*j.raw.rot.inverse()).log()*(1/dt)).cap(30);
            }
            j.raw=raw;j.valid=true;
            // Output is an independent preview. The game does not expose
            // the pre-IK local sample here. Never write this world pose.
            Pose target=raw;
            V rot{};
            if(i==2){target.pos=target.pos+out.offset;rot={.25*out.lean.x,.40*out.lean.y,.65*out.twist};}
            if(i>=3&&i<=5)rot=V{out.lean.x,out.lean.y,-.5*out.twist}*(i==3?.50:i==4?.30:.20);
            if(calibrated){
                // Pelvis and Spine1 both descend from COM. Keep the leg
                // branch small, without subtracting a fictitious parent.
                const V desired{out.lean.x,out.lean.y,out.twist};
                if(i==2)rot=V{desired.x*.32,desired.y*.42,desired.z*.65}.cap(1.30*radian);
                const bool split=opt.stage>=2&&opt.jointSet==0;
                if(i==3)rot=desired*(split?.64:.96);
                if(i==4)rot=desired*.32;
                if(full){
                    if(i==2)rot=V{desired.x*.28,desired.y*.32,desired.z*.52};
                    if(i==3)rot=desired*(split?.55:1.);
                    if(i==4)rot=desired*(split?.45:1.);
                }
            }
            if(i==6||i==7)rot=out.shoulder;
            // Reduce twist on the stock side. Collarbone channels use
            // common actor-space axes despite their different bind frames.
            if(full&&i==7)rot=V{rot.x*.88,rot.y*.88,rot.z*.76};
            if(i==8||i==9)rot=out.head;
            if(i==15&&!combat)rot=out.weapon;
            if(i==17||i==20)rot.x=.03*out.compression;
            const bool recovery=out.brake>.03||out.mode==0||out.mode==6;
            const double base=k<0?responseTime(i):.001*std::clamp(opt.jointHalfMs[k],20,200);
            double h=base*half/.055*((i==6||i==7)?mass.shoulderLagMultiplier:1.)*
                (recovery?opt.recoveryStrength*mass.recoveryMultiplier:mass.anticipationMultiplier)*
                (opt.transitions?1.+.45*std::max(0.,out.turnMs-35.)/150.:1.);
            if(full){
                // Weight affects only upper-body response time and settling.
                // Avoid multiplying both phase and shoulder weight twice.
                const double weight=i==6||i==7?out.bodyMass:
                    i==3||i==4?1.+(out.bodyMass-1.)*(recovery?.70:.33):1.;
                const double turnLag=opt.transitions&&i!=2&&i!=8?
                    1.+.20*std::max(0.,out.turnMs-35.)/150.:1.;
                // Parallel responses to the same timestamped movement. Never
                // enqueue frames or feed one joint's lag into the next.
                const double advance=i==2?-.15:i==3?.04:i==4?.13:i==6?.17:i==7?.11:i==8?.71:0.;
                // The clavicles see different inertia on the supporting and
                // stock sides. Keep the chain parallel to avoid cumulative lag.
                const double emphasis=showcase?(i==8?1.36:i==2||i==4?1.28:1.14):1.;
                const double spacing=1.+advance*phase*emphasis;
                h=base*half/.055*weight*turnLag*spacing*(recovery?opt.recoveryStrength:1.);
                if(std::isfinite(opt.timingFactor))h*=std::clamp(double(opt.timingFactor),.5,1.5);
            }
            const double scale=k<0||(lab&&(opt.independentGain||opt.bodyPreset>7||opt.labCustom))?
                1.:std::clamp(double(opt.jointStrength[k]),0.,1.5);
            const bool drawing=prepare&&(i==3||i==4);
            const double limit=drawing?.95*(i==3?.55:.45)*radian:
                full&&k>=0?fullBodyLimit(i):jointLimit(i);
            if(drawing){
                // A previous yaw/roll impulse must not survive the handoff.
                j.command={std::clamp(j.command.x,-limit,0.),0,0};
                j.rate={std::min(0.,j.rate.x),0,0};
            }
            j.responseHalf=h;
            j.targetAngle=(rot*scale).cap(limit);
            if(k>=0&&(rot*scale).length()>limit+1.e-7)out.cappedJoints|=1u<<i;
            j.follow(j.targetAngle,frame?dt:.01,h,full?opt.dampingFactor:1.);
            bound(j.command,j.rate,limit);
            j.axisReady=false;
            j.localCommand=j.projected=j.transitionLocal={};
            if(k>=0){
                const int parent=PoseProbe::parents[i];
                const auto& basis=p.world[parent];
                if(tracked(basis)){
                    const Q q=relative(basis,p.world[i]).rot;
                    j.axisFrame=(rootToActor*raw.rot).shortest();
                    j.localPose=q;
                    j.axisReady=true;
                }
                const bool selected=(opt.stage==0||isolatedJoint(opt.jointSet,i))&&
                    (!full||((opt.shoulder||(i!=6&&i!=7))&&(opt.headStabilization||i!=8)&&
                             (!combat||(i==2&&s.gun!=4&&combatGain>0))&&!slide&&(!s.slide.reserve||drawing)));
                if(full&&(!selected||!j.axisReady||scale<=0||strength(opt)<=0)){
                    j.rate=j.command=j.targetAngle={};
                }
                if(j.axisReady&&selected&&stageFor(i)<=opt.stage&&scale>0&&strength(opt)>0){
                    // Project actor-space demands to the joint's moving axes.
                    // Never send world matrices or preview IK to the graph.
                    const Q axes=j.axisFrame;
                    auto local=axes.inverse().rotate(j.command);
                    if(opt.transitions&&!combat&&!slide&&!s.slide.reserve){
                        const double blend=std::min(1.,scale*strength(opt));
                        // The sample is post-evaluation. Restrict visual
                        // matching to the spinal chain, never estimate a
                        // separate weapon or head angular correction.
                        const bool match=!full||i==3||i==4;
                        if(match){
                            const auto& previous=j.residual;
                            // The raw sample can include a previous pulse or
                            // weapon motion. Respond only to a bounded abrupt
                            // excess over the last angular tangent. Never feed
                            // the residual into a second compensation.
                            if(exitWindow>0&&!exitMatched&&previous.known&&scale>0){
                                const V step=(previous.local.inverse()*j.localPose).log();
                                const V error=previous.rate*dt-step;
                                if(error.length()>1.*radian&&step.length()<.60){
                                    j.exitResidual=error.cap((i==3?1.1:.85)*radian*blend);
                                    contact=true;
                                }else j.exitResidual={};
                            }else if(!exitMatched)j.exitResidual={};
                            j.transitionLocal=j.residual.sample(j.localPose,changed,dt,h,limit*.16*blend);
                            if(exitMatched||j.exitResidual.length()>0)
                                j.transitionLocal=j.exitResidual*(1.-ComparePulse::smooth(exitAge/.14));
                            local=local+j.transitionLocal;
                        }
                    }else j.residual={};
                    if(i==4||i==6||i==7||i==8){
                        const auto total=(spineChain*Q::exp(axes.rotate(local))).log().cap(full?cap:3.5*radian);
                        local=axes.inverse().rotate((spineChain.inverse()*Q::exp(total)).log());
                    }
                    j.localCommand=(calibrated?JointAxes::decompose(local):local).cap(limit);
                    j.projected=JointAxes::project(axes,j.localCommand);
                    if(i==3||i==4)spineChain=(spineChain*Q::exp(j.projected)).shortest();
                    // Scale the local rotation vector once, after the same
                    // calibrated springs and residual as Showcase 100. Do
                    // not multiply three Euler components independently.
                    const auto ratio=out.jointEffective[labIndex(i)];
                    if(ratio!=1.){
                        const auto increment=JointAxes::compose(j.localCommand).log()*ratio;
                        j.localCommand=JointAxes::decompose(increment,opt.extremeGraph);
                        j.projected=JointAxes::project(axes,j.localCommand);
                    }
                }else j.residual={};
            }
            target.rot=Q::exp(rootToActor.inverse().rotate(j.command))*raw.rot;
            j.result=j.smooth.advance(target,changed,frame?dt:.01,half*mass.anticipationMultiplier,h);
            ++out.joints;
        }
        if(contact){exitMatched=true;exitAge=0;exitWindow=0;out.transition=true;}
        if(exitAge>=.14)exitMatched=false;
        priorReload=s.gun==4;
        mode=out.mode;routeStage=opt.stage;player=s.player;cell=s.cell;manager=s.clock.manager;root=s.clock.root;
        sim=s.clock.simTime;epoch=generation;weapon=s.form;rev=s.revision;massGen=s.dynamicsMass.massGeneration;
        lastPos=xy;lastYaw=s.actor;frame=s.frame;rigSerial=p.rigSerial;
        return out;
    }
};
}
