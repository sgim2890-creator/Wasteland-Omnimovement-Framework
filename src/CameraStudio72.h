#pragma once
#include "CameraDynamics74.h"

namespace wof::camera7 {
// Closed-form step, real seconds. Parameter is time to 90% after a step
// from rest. Underdamped mode intentionally allows a small overshoot.
struct Track72 {
    double v{}, rate{};
    double step(double goal,double dt,double t90,int model=1){
        const double u=std::clamp(t90,.028,1.5);
        const double x=v-goal;
        if(model==0){
            v=goal+x*std::exp(-2.302585093*dt/u);
            rate=0;
        }else if(model==2){
            constexpr double z=.80,b=.60;
            const double w=2.981035/u,t=w*dt,q=std::exp(-z*t);
            const double sn=std::sin(t*b)/b,cs=std::cos(t*b);
            v=goal+q*(x*cs+(rate/w+z*x)*sn);
            rate=q*(rate*cs-(z*rate+w*x)*sn);
        }else{
            const double k=3.88972017/u, a=rate+k*x, e=std::exp(-k*dt);
            v=goal+(x+a*dt)*e;
            rate=(rate-a*k*dt)*e;
        }
        if(std::abs(v-goal)<1e-5&&std::abs(rate)<.0001){v=goal;rate=0;}
        return v;
    }
};

struct StudioRig {
    gun75::History fire{};
    Rig old{};
    lab74::Motion motion{};
    lab74::Axis trackX{},trackY{},aimX{},aimY{},aimZ{};
    bones74::Filter boneFilter{};
    bool wasAiming{};
    double lastArm{},lastSide{},lastUp{},drift{},depthRate{},liftRate{};
    Track72 shoulder,offset,boom,height,lagX,lagY,sink,rhythm,impact,roll,fov,slidePull;
    bool primed=false,oldMode=false,wasAir=false,hipValid=false;
    double wall{},avgX{},avgY{},grade{},phase{},mass=1,hipSlow{},hipFast{};
    double rebound{},ref{},speedBefore{},slideLevel{},groundImpulse{},fall{};
    double squeezeTime{},swapUntil{},lastValid{},userGain=1,weightClass=1;
    double aimPhase{};
    double lensScale=1.,lensUntil{},release=1.,heightScale=1.;
    int autoSide{},manual=-1;
    bool triedSwap=false;
    void reset(){*this={};}
    static double recovery(int pct){
        // Piecewise linear interpolation keeps Custom and named presets equal.
        if(pct<=100)return .22+.0006*pct;
        if(pct<=200)return .28+.0006*(pct-100);
        if(pct<=300)return .34+.0006*(pct-200);
        return std::min(.60,.40+.00055*(pct-300));
    }
    static double saturate(double value,double cap,bool& limited){
        if(!(cap>0))return 0;
        const double a=std::abs(value),k=.78*cap;
        if(a<=k)return value;
        limited=true;
        return std::copysign(k+(cap-k)*std::tanh((a-k)/(cap-k)),value);
    }
    Demand step(const Options& c,const Sample& s){
        if(c.legacy&&c.preset!=10){
            if(!oldMode){reset();oldMode=true;}
            auto cfg=c;
            cfg.limitX=26;cfg.limitY=38;cfg.limitZ=21;
            return old.step(cfg,s);
        }
        if(oldMode)reset();
        Demand d{};
        const bool dyn=c.dynamicsOn()&&c.percent()>0;
        const auto pct=dyn?c.percent():0;
        d.look=c.look74;d.group=c.boneMode;
        const auto speed=std::hypot(s.vx,s.vy);
        if(!c.cameraOn()||!c.composition||!s.valid||!std::isfinite(s.wall+s.yaw+s.vx+s.vy+s.ax+s.ay+s.climb+s.brake+
            s.heading+s.progress+s.body+s.distance+s.aspect+s.fov+s.mass+s.compression+s.boom+
            s.pitchZoom+s.nativeX+s.nativeZ+s.entry+s.exit+s.glide+s.clockRate+s.pelvisZ+s.slideYaw)||
            s.fov<30||s.fov>145||s.aspect<1||s.aspect>4||speed>1250||std::abs(s.climb)>1050||
            s.distance<20||s.distance>1024){reset();return d;}
        const double dt=s.wall-wall;
        if(!primed||dt<0||dt>.10){
            reset();primed=true;wall=s.wall;avgX=s.vx;avgY=s.vy;
            speedBefore=speed;ref=s.ads||s.returning?150.:(s.boom>25?s.boom:std::clamp(s.distance,60.,550.));
            if(s.ads)aimPhase=1.;
            shoulder.v=c.shoulder==1?1.:c.shoulder==2?-1.:0.;
            return d;
        }
        if(dt==0)return d;
        wall=s.wall;
        auto alpha=[&](double tau){return -std::expm1(-dt/tau);};
        const double sn=std::sin(s.yaw),cs=std::cos(s.yaw);
        const auto lateral=[&](double x,double y){return x*cs-y*sn;};
        const auto forward=[&](double x,double y){return x*sn+y*cs;};
        const bool slide=c.slide&&s.sliding;
        const double move=ease((speed-14)/120),run=ease((speed-120)/150);
        const double dash=s.sprint?move:0;
        const double brakes=sat(s.brake);
        const auto style=lab74::style(c,dash);
        const auto weighted=lab74::weighted;
        const double turn=std::clamp(s.heading/4.8,-1.,1.)*move;
        const double gradeTarget=s.air?0.:sat(std::abs(s.climb)/65.);
        grade+=(gradeTarget-grade)*alpha(.058);
        // Only the detached native arm can refresh the reference. Never use
        // the previous frame's actor-to-eye distance as a new target.
        if(!s.ads&&!s.returning&&s.boom>=24&&s.boom<=900)ref+=(s.boom-ref)*alpha(.068);
        const auto arm=std::clamp(ref,24.,800.);
        d.refArm=arm;
        const double tangent=std::tan(s.fov*.00872664625997);
        const double expectedX=tangent*s.aspect/(16./9.);
        if(s.projectedTan>0&&std::abs(s.projectedTan/expectedX-1.)<.15){
            lensScale=s.projectedTan/expectedX;lensUntil=wall+.65;
        }
        if(wall>lensUntil||s.ads||c.fov)lensScale=1.;
        const double projectedHeight=2*arm*tangent*lensScale/(16./9.);
        const double span=std::clamp(projectedHeight*s.aspect,48.,1400.);
        const double scale=std::clamp(arm/150.,.42,1.5);
        d.span=span;
        const double g=pct*.01;
        // A true zero is handled by Runtime. Above 100% the reference
        // framing stays readable while the transient response increases.
        const double intensity=g<1?g:1.+.69*(g-1.);
        const double frameGain=c.composition==1?0.:1.;
        const double amp=std::sqrt(std::clamp(intensity,0.,6.3));
        double desiredMass=s.drawn?1.:.78;
        if(s.gun&&s.mass>.1&&s.mass<200)
            desiredMass=std::clamp(std::pow(s.mass/11.,.245),.69,1.52);
        // Class is secondary to the equipped instance. No inference from form ID.
        constexpr double classes[]{1.,.89,.955,1.,1.105,.98,1.12,1.17};
        const double weaponStyle=s.drawn&&s.weaponClass>=0&&s.weaponClass<=7?classes[s.weaponClass]:1.;
        weightClass+=((c.weight?weaponStyle:1.)-weightClass)*alpha(.20);
        const double factor=c.weight?c.weightInfluence*.01*style.weight:0.;
        mass+=(std::clamp(1+(desiredMass*weightClass-1)*factor,.62,1.6)-mass)*alpha(.19);
        d.massFactor=mass;
        const double life=weighted(mass,c.massFrequency,.58)*weighted(mass,c.massRecovery,.38);
        d.massLife=life;
        const double combat=s.ads?std::clamp(1.-c.ads*.01,0.,.25):s.reload?c.reload*.01:1.;
        userGain+=((c.weight?c.classGain(s.drawn?s.weaponClass:0):1.)-userGain)*alpha(.19);
        const double gain=intensity*(.54+.46*mass)*combat*userGain;
        const double duration=(s.ads?.125:recovery(pct)*c.horizontalMs/280.*style.life)*life;
        d.t90=duration;
        const double enter=std::max(.05,s.entry),out=std::max(.05,s.exit);
        const double all=enter+std::max(.02,s.glide)+out;
        const double t=sat(s.progress)*all;
        const double slideGoal=slide?ease(t/enter)*ease((all-t)/out):0.;
        const double lower=sink.step(slideGoal,dt,slideGoal>sink.v?.082+.00155*c.slideDelay:(.092+.0012*c.riseDelay)*100./std::max(30,c.rise));
        d.slideBlend=lower;
        const double steady=1.-sat(c.slideStability*.01)*lower;
        // Each switch has a dedicated 155 ms t90 independent of translation lag.
        if(manual!=c.shoulder||!c.autoShoulder){
            manual=c.shoulder;autoSide=manual;triedSwap=false;squeezeTime=0;
        }
        if(c.autoShoulder&&autoSide&&s.compression>12&&!s.ads&&!slide){
            squeezeTime+=dt;lastValid=0;
            if(!triedSwap&&squeezeTime>.48&&wall>swapUntil){
                autoSide=3-autoSide;triedSwap=true;swapUntil=wall+3.;
            }
        }else{
            squeezeTime=0;
            if(s.compression<=1){lastValid+=dt;if(lastValid>.90)triedSwap=false;}
            else lastValid=0;
        }
        d.shoulder=autoSide;
        const double sign=shoulder.step(autoSide==1?1:autoSide==2?-1:0,dt,.155);
        const double idle=s.drawn?c.readySide:c.idleSide;
        const double base=s.drawn?c.readyDistance:c.idleDistance;
        const double sprintWidth=s.tactical?c.tacticalSide:c.sprintSide;
        const double sprintRange=s.tactical?c.tacticalDistance:c.sprintDistance;
        const double sidePct=std::lerp(std::lerp(std::lerp(idle,double(c.runSide),run),sprintWidth,dash),double(c.slideSide),lower);
        const double rangePct=std::lerp(std::lerp(base,double(c.runDistance),run),sprintRange,dash);
        const int layout=c.look74==5&&c.composition==2?3:c.composition;
        auto profile=composition::layout(layout,run,dash,lower,s.drawn);
        const auto fit=lab74::fit(c,run,dash,lower);
        profile.sideH+=fit.side;
        profile.rise+=fit.rise;
        // Reference scale is an offline area prior, bounded for differences
        // between armor silhouettes. Preserve the user's zoom wheel.
        const double nativeFactor=c.baseDistance/double(std::max(75,c.charScale))*
            (layout==8?.84:layout==2?.92:1.)*fit.depth;
        const double change=(rangePct-100.)*.01*(c.distance*.01);
        const double ratio=std::clamp(nativeFactor*profile.range*(1.+change),.60,1.65);
        const double center=s.nativeX;
        const double slideRatio=std::clamp(nativeFactor*(1.+
            (c.slideDistance-100.)*.01*c.distance*.01*(.7+.3*sat(speed/380.))),.65,1.65);
        const double framing=std::lerp(ratio,slideRatio,lower);
        // Standing pelvis height is a bounded size proxy, not a screen box.
        // Never learn body scale from a crouch, airborne pose or slide.
        if(s.hasPelvis&&!s.air&&!slide&&move<.05&&s.pelvisZ>48&&s.pelvisZ<98)
            heightScale+=(std::clamp(s.pelvisZ/56.225,.85,1.15)-heightScale)*alpha(.85);
        const double sizeAllowance=std::clamp((heightScale-1.)*.045,-.006,.006);
        const auto referenceSide=std::lerp(std::lerp(std::lerp(s.drawn?12.:8.,10.,run),s.tactical?8.:9.,dash),10.,lower);
        const auto norm=profile.sideH>0?profile.sideH*sidePct/referenceSide:sidePct*.01*(16./9.);
        const auto width=projectedHeight*(c.aspectAuto?1.:s.aspect/(16./9.));
        const double absX=std::clamp(width*(norm+sizeAllowance)*framing*c.baseSide*.01,0.,arm*.49);
        d.baseX=offset.step((absX*sign-center)*frameGain,dt,.073);
        const double depthGoal=arm*(1.-ratio)*frameGain;
        d.baseY=boom.step(depthGoal,dt,c.depthMs*.001,c.model);
        const double lift=profile.sideH>0?std::clamp(projectedHeight*framing*profile.rise-19.,-5.,20.)-8.:0.;
        d.baseZ=height.step((c.baseHeight+lift)*frameGain,dt,.235);
        // The slide envelope uses engine progress. Early cancellation feeds
        // zero back to the same tracks without resetting or extending time.
        const double desiredSlide=arm*(1.-slideRatio)*frameGain;
        const double slideY=slidePull.step(slideGoal*(desiredSlide-depthGoal),dt,.19);
        d.baseY+=slideY;
        // Lag follows world momentum, not camera angular velocity.
        const double smoothing=alpha((.105+.014*amp)*weighted(mass,c.massLag,.72));
        avgX+=(s.vx-avgX)*smoothing;avgY+=(s.vy-avgY)*smoothing;
        const double dx=(avgX-s.vx)/525.,dy=(avgY-s.vy)/525.;
        // Acceleration outliers use a saturating prefilter. A turn may
        // reverse the velocity completely without changing the binding.
        const double k=alpha(.044);
        motion.ax+=(std::clamp(s.ax,-6500.,6500.)-motion.ax)*k;
        motion.ay+=(std::clamp(s.ay,-6500.,6500.)-motion.ay)*k;
        motion.turn+=(turn-motion.turn)*alpha(.064);
        const double da=std::tanh(lateral(motion.ax,motion.ay)/2650.);
        const double fa=std::tanh(forward(motion.ax,motion.ay)/2650.);
        const double momentum=std::lerp(c.accel*.01*style.accel*weighted(mass,c.massAccel,.52),
            c.stop*.01*style.stop*weighted(mass,c.massStop,.85),brakes);
        const double right=lateral(s.vx,s.vy)/525.;
        const double slideRight=s.slideHeading?std::sin(s.slideYaw-s.yaw):right;
        const double sideLag=c.side*.01*style.side*(23*lateral(dx,dy)-5.8*da)*momentum-
            c.turn*.01*style.turn*weighted(mass,c.massTurn,.8)*(6.3*motion.turn+1.8*right)*move;
        const double push=c.forward*.01*style.front*(24*forward(dx,dy)-5.6*fa)*momentum;
        const auto gradeFilter=(1.-.65*grade);
        const auto lagGain=gain*scale*steady;
        const auto sx=lagGain*(c.weight&&s.weaponClass==5?.79:1.)*sideLag-
            6.2*gain*c.slideSideLag*.01*slideRight*slideGoal*(1.-.80*lower)*style.slide;
        const auto sy=lagGain*push;
        d.rawX=sx;d.rawY=sy;
        const double depthTime=life*std::lerp(c.depthMs*.001,c.stopMs*.001,brakes);
        const double damp=(c.model==2?.79:.95)*weighted(mass,c.massDamping,-.20);
        d.lateral=c.model==0?lagX.step(sx,dt,duration,0):trackX.step(sx,dt,duration*.71,damp);
        d.longitudinal=c.model==0?lagY.step(sy,dt,depthTime,0):trackY.step(sy,dt,depthTime*.78,damp);
        if(!dyn){d.lateral=d.longitudinal=0;lagX=lagY={};trackX=trackY={};}
        // Bounded negative lobe after braking. Never inject velocity at rest.
        rebound+=(std::max(0.,forward(avgX,avgY)/525.)*brakes-rebound)*alpha(.105);
        d.longitudinal-=rebound*gain*c.rebound*.01*5.2;
        const double peak=std::clamp(speed/525.,.12,1.45);
        const double freq=s.sprint?1./.542:std::lerp(1.18,1./.534,run);
        d.bobHz=freq*std::clamp(peak/(s.sprint?1.:run>.5?.67:.25),.64,1.22)*
            std::clamp(s.clockRate,.35,1.40)*100./std::max(20,c.period);
        phase=std::remainder(phase+6.28318530718*dt*d.bobHz*move,6.28318530718);
        double hip=0;
        if(s.hasPelvis&&s.pelvisZ>8&&s.pelvisZ<140){
            if(!hipValid)hipSlow=hipFast=s.pelvisZ;
            hipValid=true;hipSlow+=(s.pelvisZ-hipSlow)*alpha(.35);
            hipFast+=(s.pelvisZ-hipFast)*alpha(.060);
            hip=std::clamp((hipFast-hipSlow)/3.5,-1.,1.);
        }else hipValid=false;
        const double wave=.78*std::sin(phase)+.22*std::sin(2.*phase+.45);
        const double gait=std::lerp(wave,hip,hipValid?sat(.56*c.pelvis*.01):0.);
        const double moving=move*(1.-lower)*(s.air?0.:1.)*gradeFilter;
        d.skeletal=boneFilter.step(c,s.bones,dt,s.yaw,speed,s.sprint,slide,s.ads,s.shooting,s.reload);
        const double coupling=1.-.70*sat(c.boneGain*c.bonePercent()*.00032)*sat(std::sqrt(d.skeletal.shift.sq())/.08);
        motion.micro(c,s,d,style,dt,moving,run,speed,gait*coupling,intensity,mass,fit.rhythm,
            lower,right,dyn&&c.composition!=1?1.:dyn?moving:0.);
        d.gun=fire.step(c,s,dt,amp);
        if(!autoSide)d.microX=0;
        if(s.air)fall=std::max(fall,-s.climb);
        if(wasAir&&!s.air){groundImpulse=std::clamp(fall/360.,.15,1.);fall=0;}
        wasAir=s.air;
        groundImpulse*=std::exp(-dt/.125);
        const double floating=s.air?std::clamp(-s.climb*.015,-4.,4.):-6.5*groundImpulse;
        d.landing=impact.step(floating*c.landing*.01*amp*style.land,dt,.135,c.model);
        const double verticalTime=.001*c.verticalMs*life;
        const double load=c.stop*.01*brakes*3.7+sat(s.body)*c.pelvis*.01*1.35*coupling+1.2*std::abs(motion.turn);
        d.rawZ=-load*gain*style.up;
        d.rhythm=rhythm.step(d.rawZ,dt,verticalTime,c.model)+d.microZ;
        if(!dyn){d.rhythm=d.landing=0;impact=rhythm={};}
        const double rise=slide?ease((t-all+out)/out):0.;
        d.slideZ=dyn?lower*(-c.slideDrop*(.57+.43*amp)*style.slide+c.riseBounce*.01*rise*(1.-rise)*14.):0.;
        d.tx=d.baseX+sx;d.ty=d.baseY+sy;
        d.tz=d.baseZ+(d.rhythm+d.slideZ+d.landing)*c.vertical*.01;
        const double capX=std::min({double(c.limitX),arm*.58,(c.aspectAuto?projectedHeight*1.6:span)*.205,std::max(0.,138.-std::abs(s.nativeX))});
        const double capY=std::min(double(c.limitY),arm*.52);
        const double capZ=std::min({double(c.limitZ),arm*.35,projectedHeight*.28});
        // Yield quickly on compression. Open up slowly on the way out, so
        // repeated contact cannot alternate a full proposal and a zero one.
        const double room=c.collision?sat((36.-s.compression)/32.):1.;
        release=room<release?room:release+(room-release)*alpha(.155);
        d.clearance=release;
        // Preserve headroom for small motion near a saturated static shoulder.
        const auto residual=d.skeletal.shift;
        const double composed=saturate(d.baseX,capX,d.saturated);
        d.x=std::clamp(composed+saturate(d.lateral+d.microX+residual.x,
            std::min(capX*.48,std::max(0.,capX-std::abs(composed))+capX*.14),d.saturated),-capX,capX);
        d.y=saturate(d.baseY+d.longitudinal-d.pulse+residual.y,capY,d.saturated);
        d.z=saturate(d.tz+residual.z,capZ,d.saturated);
        if(c.preventCenter&&c.framingGuard&&autoSide&&c.adsComposition)
            d.x=composition::roomForAim(composed,d.x,sign);
        d.x*=release;d.y*=release;d.z*=release;
        const double fTarget=std::lerp(std::lerp(c.fovRun*run,(s.tactical?c.fovTactical:c.fovSprint)*1.,dash),
            c.fovSlide*(1.-.40*sat(s.progress)),slideGoal);
        d.fovDelta=dyn&&c.fov&&!s.ads?fov.step(std::clamp(.1*fTarget,0.,7.),dt,.25):0.;
        if(!c.fov||s.ads)fov={};
        // Offline roll demand only. No verified rotation writer on this runtime.
        const double maxRoll=std::min(c.rollLimit*.1,pct<=50?.01*pct:pct<=100?.5+.014*(pct-50):pct<=200?1.2+.008*(pct-100.):pct<=300?2.+.01*(pct-200.):std::min(4.5,3.+.0075*(pct-300.)));
        d.rollDeg=roll.step(!c.roll||s.ads?0.:std::clamp((-turn-.46*da-.20*slideGoal*slideRight)*c.rollScale*.01*gain*style.roll+d.skeletal.roll,
            -maxRoll,maxRoll),dt,.22);
        if(s.ads||!c.roll||(!dyn&&!c.bonePercent())){roll={};d.rollDeg=0.;}
        // ADS is an absolute arm target in the engine placement basis.
        // Preserve the detached hip reference until the native zoom recovers.
        const bool own=(s.ads||s.returning)&&c.adsComposition!=0;
        const double hipX=s.nativeX+d.x,hipZ=s.nativeZ+d.z,hipArm=arm-d.y;
        if(!own){
            aimPhase=0.;
            if(lastArm>0){
                drift+=(std::clamp((hipX-lastSide)/dt,-85.,85.)-drift)*alpha(.043);
                depthRate+=(std::clamp((hipArm-lastArm)/dt,-110.,110.)-depthRate)*alpha(.043);
                liftRate+=(std::clamp((hipZ-lastUp)/dt,-80.,80.)-liftRate)*alpha(.043);
            }
            lastSide=hipX;lastUp=hipZ;lastArm=hipArm;
            aimX={hipX,drift};aimZ={hipZ,liftRate};aimY={hipArm,depthRate};
        }else{
            const auto seconds=(s.ads?c.adsIn:c.adsOut)*.001;
            aimPhase=std::clamp(aimPhase+dt*(s.ads?1.:-1.)/seconds,0.,1.);
            const auto a=ease(aimPhase);
            const bool custom=c.adsComposition==3,tactical=c.adsComposition==2;
            const bool activeBO=c.composition==2&&c.look74>=4&&c.look74<=6;
            const auto target=std::clamp((custom?arm*c.adsDistance*.01:activeBO?116.:tactical?110.:102.)*
                (100./c.adsZoom)*heightScale,double(c.adsMin),250.);
            const double side=custom?target*2*tangent*c.adsSide*.01:(activeBO?41.:tactical?38.:36.)*heightScale;
            const double riseAim=custom?c.adsHeight:activeBO?1.:tactical?3.:0.;
            auto& goal=d.framing;
            goal.valid=true;goal.aim=s.ads;goal.guard=c.framingGuard;goal.retiring=!s.ads;
            goal.continuous=c.preventCenter;
            if(autoSide&&std::abs(sign)>.96&&!custom)goal.slideReserve=sat(lower);
            goal.aspect=s.aspect;goal.alpha=a;goal.minimum=c.adsMin;
            const auto keep=std::clamp((100.-c.ads)*.01,0.,.20);
            const auto zoomSide=side*sign+std::clamp(d.lateral,-25.*keep,25.*keep)+d.microX+residual.x;
            const auto zoomDepth=target-std::clamp(d.longitudinal,-35.*keep,25.*keep)+d.pulse-residual.y;
            // Follow the lower-body envelope even when the normal gait is
            // suppressed. The old -15 floor dropped most of the slide descent.
            const auto zoomZ=riseAim+std::clamp(d.rhythm,-15.*keep,15.*keep)+
                std::clamp(d.slideZ*.91,-37.,5.)+residual.z;
            if(!(aimY.x>24)){
                aimX={side*sign,0};aimY={target,0};aimZ={zoomZ,0};
            }else if(s.ads&&!wasAiming&&s.handoff){
                // A delivered depth change does not prove lateral handoff.
                // Retain the last same-side spring on a zeroed receipt.
                if(!c.preventCenter||!autoSide||std::abs(sign)<=.96||zoomSide*hipX<=0.||
                    s.eyeX*sign>=std::min(12.,std::abs(hipX)))aimX.x=s.eyeX;
                aimY.x=s.eyeArm;aimZ.x=s.eyeZ;
            }
            goal.right=aimX.step(s.ads?zoomSide:hipX,dt,seconds);
            goal.up=aimZ.step(s.ads?zoomZ:hipZ,dt,seconds);
            goal.depth=std::clamp(aimY.step(s.ads?zoomDepth:hipArm,dt,seconds),60.,800.);
            if(c.preventCenter&&autoSide&&std::abs(sign)>.96&&zoomSide*hipX>0.){
                const auto floor=std::min({12.,std::abs(zoomSide),std::abs(hipX)});
                if(goal.right*sign<floor*.95){
                    goal.right=std::copysign(floor,sign);aimX={goal.right,0};
                }
            }
            d.x=goal.right-s.nativeX;d.y=arm-goal.depth;d.z=goal.up-s.nativeZ;
        }
        wasAiming=own;
        const auto targetSide=own?d.framing.right:absX*sign;
        const auto effectiveDepth=own?d.framing.depth:framing*arm;
        d.framing.targetX=-targetSide/(projectedHeight*effectiveDepth/arm);
        d.framing.targetY=own?.70:profile.rise>0?.5+profile.rise:.63;
        d.ready=std::isfinite(d.x+d.y+d.z+d.fovDelta);
        return d;
    }
};
}
