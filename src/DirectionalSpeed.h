#pragma once
#include "Core.h"
#include <array>

namespace wof {
// Input thread only. Learn a single, feed-forward transfer from established
// *unmodified* outputs to wall-clock XY. No proportional/integral feedback.
// Geometry guards are conservative observations, not a collision API.
struct DirectionalSpeed {
    struct Sample {
        float xy=0,raw=0,output=0,clockRate=0;
        double at=0;
        int posture=-1;
        bool suspended=false;
        bool valid(double now)const{return xy>0&&now>=at&&now-at<75.;}
    };
    std::array<Sample,8> samples{};
    // Only complete, undisturbed blocks survive a turn. No position,
    // timestamp delta or fractional distance bridges the gap. Block response
    // lives in XY / command units, so capped and uncapped runs can coexist.
    struct Bank {
        float raw=0;
        int posture=-1;
        double last=0;
        unsigned n=0;
        std::array<float,4> response{},rates{},times{};
        float duration() const {return times[0]+times[1]+times[2]+times[3];}
        void push(float xy,float rate,float seconds,double now){
            if(n==4){
                for(unsigned i=1;i<4;++i){
                    response[i-1]=response[i];rates[i-1]=rates[i];times[i-1]=times[i];
                }
                --n;
            }
            response[n]=xy;rates[n]=rate;times[n]=seconds;++n;last=now;
        }
    };
    std::array<Bank,8> history{};
    struct Window {
        Dir dir=None;
        double pending=0,burst=0,distance=0,rise=0,warm=0,elapsed=0,path=0,z=0,yaw=0,err=0,game=0;
        float raw=0,out=0;
        void clearBlock(){elapsed=path=z=yaw=err=game=0;}
    } w;
    double monitorTime=0,monitorXY=0,clockTime=0,clockGame=0;
    float recentRate=0;
    Dir monitoring=None,changed=None;
    float changedRaw=0;
    double changedFor=0;
    static bool sameSpeed(float a,float b){
        return a>0&&b>0&&std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.015f*b;
    }
    static bool inputCompatible(const Result& r){
        // Slot 7 can be slightly higher than slot 1 (e.g. 352 vs 324.77)
        // even when the final scalar and measured XY response are steady.
        // Never use a damped or already faster external command for training.
        return r.before>=r.controllerSpeed*.985f&&r.before<=r.controllerSpeed*1.10f&&
            r.before<=r.after&&std::isfinite(r.before);
    }
    static bool sampleable(const Snapshot& s,Dir dir){
        if(!s.intent()||s.move.dir!=dir||mappedDirection(s.buttons)!=dir||
           !s.player||!s.form||!s.cell||s.weapon!=3||s.e4.weaponType!=9||
           s.camera!=8||!s.pose.graphKey||externalAnimation(s)||nativeTakeover(s)||
           s.e4.primary||s.secondaryHeld||s.otherCombatHeld||(s.buttons&256)||
           s.e4.driven!=0||s.e4.camera!=0||s.e4.sync!=0||s.motion.tail()||
           s.motion.edge||s.motion.entry<.999f||s.motion.recovery<.999f||
           !(s.canSprintAP(s.debit))||!s.run)return false;
        if(dir==F)return s.vanilla&&s.e4.sprinting==1&&s.motion.phase==Phase::Vanilla&&
            (s.buttons&15)==1&&s.forward>=.95f&&std::abs(s.right)<=.05f;
        return frontDiagonal(dir)&&s.sector.virtualDiagonal&&diagonalAxes(s)&&
            !s.vanilla&&s.e4.sprinting==0&&s.pose.graph==48&&s.pose.names&&
            s.motion.phase==Phase::Cruise;
    }
    static float middle(std::array<float,4> a){
        std::sort(a.begin(),a.end());
        return (a[1]+a[2])*.5f;
    }
    void resetWatch(){monitorTime=monitorXY=0;monitoring=None;}
    void update(Snapshot& b,const Snapshot& a,const Result& r,bool same,const Settings& cfg){
        auto& e=b.alignment;
        if(!cfg.enabled||!cfg.measuredCorrection||!cfg.normalization||
           cfg.mode!=Backend::E2||cfg.forwardMode!=ForwardMode::FullWOFForward||
           !cfg.forwardDiagonals||!cfg.diagonalPose||cfg.nativeDiagonalProbe||
           cfg.animation!=AnimationMode::OwnedSprintDirectional||!cfg.dynamics.active())return;
        const double dt=b.time-a.time;
        if(!b.player||b.player!=a.player||b.form!=a.form||b.weapon!=a.weapon||
           b.inCombat!=a.inCombat||b.camera!=8||a.camera!=8||!b.form||!b.cell||
           b.frame!=a.frame+1||!(dt>0&&dt<.12)||b.stop==Stop::menu||b.stop==Stop::loading||
           b.stop==Stop::controls||b.stop==Stop::actor||b.stop==Stop::invalid||
           !b.pose.graphKey||a.pose.graphKey!=b.pose.graphKey){
            *this={};e.state="context";return;
        }
        if(!(b.gameDt>0&&b.gameDt<=.10f)){
            *this={};e.state="invalidClock";return;
        }
        clockTime+=dt;clockGame+=b.gameDt;
        if(clockTime>=.5){
            recentRate=float(clockGame/clockTime);
            clockTime=clockGame=0;
        }
        // A clean Shift release may coincide with a scheduled pose exit.
        // Carry only a previously applied command and never extend the
        // original E3 tail. No calibration or pose ownership is acquired.
        if(b.motion.tail()&&same&&a.cell==b.cell&&a.gun==b.gun&&a.move.dir==b.move.dir&&
           !b.sprint&&b.stop==Stop::ok&&b.ground==1&&diagonalAxes(b)&&
           b.pose.graph>=0&&b.pose.names&&!externalAnimation(b)&&!nativeTakeover(b)&&
           !b.vanilla&&!b.e4.primary&&!b.otherCombatHeld&&!b.secondaryHeld&&
           b.e4.sprinting==0&&b.e4.camera==0&&b.e4.sync==0&&b.e4.driven==0&&
           b.motion.release>=0&&b.motion.release<1&&r.applied&&
           !std::strcmp(r.source,"measuredXY")&&r.fullTarget==b.motion.priorFull&&
           r.controllerSpeed==b.motion.priorBase&&r.after==b.motion.priorOutput){
            e.raw=a.alignment.raw;e.forwardCommand=a.alignment.forwardCommand;
            e.baseline=a.alignment.baseline;e.diagonalXY=a.alignment.diagonalXY;
            e.goal=r.fullTarget;e.ramp=1;e.state="release";
            w={};resetWatch();return;
        }
        auto& f=samples[F];
        if(f.xy&&(!f.valid(b.time)||(recentRate>0&&std::abs(recentRate-f.clockRate)>.10f*f.clockRate)||(b.referenceCap>0&&!sameSpeed(f.raw,b.referenceCap))||
           (a.vanilla&&a.move.dir==F&&r.controllerSpeed>0&&!sameSpeed(r.controllerSpeed,f.raw)))){
            *this={};e.state="referenceChanged";return;
        }
        const Dir dir=b.move.dir;
        const bool diag=frontDiagonal(dir);
        const bool supported=diag||dir==F;
        if(supported&&samples[dir].xy&&!samples[dir].valid(b.time))samples[dir]={};
        if(f.valid(b.time)){e.baseline=f.xy;e.forwardCommand=f.output;}
        e.state=f.xy?"awaitDiagonal":"awaitForward";
        const double dx=double(b.pos.x)-a.pos.x,dy=double(b.pos.y)-a.pos.y;
        const double length=std::hypot(dx,dy);
        const double dz=std::abs(double(b.pos.z)-a.pos.z);
        const double turn=std::abs(double(wrap(b.yaw-a.yaw)))*180/pi;
        const double error=std::abs(std::remainder(std::atan2(dx,dy)-a.move.angle,2.*pi))*180/pi;
        const bool motion=same&&a.cell==b.cell&&supported&&a.move.dir==dir&&a.gun==b.gun&&
            a.pose.graphKey==b.pose.graphKey&&a.sector.session&&a.sector.session==b.sector.session&&
            dt<=.075&&b.gameDt>0&&b.gameDt<=.10f&&std::isfinite(length)&&
            sampleable(a,dir)&&sampleable(b,dir)&&r.seen&&
            !std::strcmp(r.failure,"none")&&!std::strcmp(r.cancel,"none");
        // A one-way fuse. A low or inconsistent response can never
        // increase a coefficient and can never train a second correction.
        if(motion&&diag&&f.xy&&r.applied&&!std::strcmp(r.source,"measuredXY")){
            if(monitoring!=dir){resetWatch();monitoring=dir;}
            monitorTime+=dt;monitorXY+=length;
            if(monitorTime>=.4){
                if(monitorXY>monitorTime*f.xy*1.055)samples[dir].suspended=true;
                resetWatch();
            }
        }else resetWatch();
        const float out=r.applied?r.after:r.before;
        // A different sustained controller speed on the same weapon can
        // indicate equipment or effects. Never re-learn a transient slowdown.
        if(motion&&diag&&samples[dir].xy&&!samples[dir].suspended&&
           !sameSpeed(r.controllerSpeed,samples[dir].raw)&&!r.virt&&r.applied&&
           inputCompatible(r)&&r.controllerSpeed>=f.raw*.62f&&
           r.controllerSpeed<=f.raw&&std::strcmp(r.source,"measuredXY")){
            if(changed!=dir||!sameSpeed(r.controllerSpeed,changedRaw)){
                changed=dir;changedRaw=r.controllerSpeed;changedFor=0;
            }
            changedFor+=dt;
            if(changedFor>=.4){samples[dir]={};history[dir]={};changedFor=0;}
        }else{changed=None;changedFor=0;}
        const bool clean=motion&&!samples[dir].xy&&
            (dir==F?!r.applied&&sameSpeed(r.controllerSpeed,out):
            (a.pose.held&&!a.pose.pending&&r.applied&&!r.virt&&r.fraction>.999f&&
             cfg.multiplier[dir]==1.f&&r.speedMultiplier==1.f&&
             std::strcmp(r.source,"measuredXY")&&inputCompatible(r)))&&
            out>0&&std::isfinite(out)&&r.controllerSpeed>0&&std::isfinite(r.controllerSpeed)&&
            dz<=.10*length+.25&&
            turn<=dt*40&&(length==0||error<=16)&&std::isfinite(b.actor)&&std::isfinite(a.actor)&&
            std::abs(wrap(a.actor+r.local-a.move.angle))<pi/36;
        if(!clean){
            w={};
            if(motion&&!samples[dir].xy)e.state=diag&&!inputCompatible(r)?"filterMismatch":"unstableInput";
        }
        else{
            if(dir!=w.dir||!sameSpeed(w.raw,r.controllerSpeed)||!sameSpeed(w.out,out)){
                w={};w.dir=dir;w.raw=r.controllerSpeed;w.out=out;
            }
            auto& bank=history[dir];
            if(bank.n&&(!sameSpeed(bank.raw,r.controllerSpeed)||bank.posture!=b.gun||
               b.time-bank.last>30.||b.time<bank.last))bank={};
            bank.raw=r.controllerSpeed;bank.posture=b.gun;
            e.window=bank.duration();
            // Physics and input can be sampled at different rates. Allow
            // at most 40 ms waiting for a distinct XY point. Charge its full
            // elapsed time. Never end a window on a duplicated position.
            w.pending+=dt;w.game+=b.gameDt;w.yaw+=turn;
            const double step=w.pending;
            if(length==0&&step<=.04)e.state="awaitXY";
            else if(!(length>step*out*.25&&length<step*out*1.65)){w={};e.state="invalidXY";}
            else if(w.warm<.30-1.e-6){
                w.warm+=step;w.pending=0;w.clearBlock();e.state="warmup";
            }
            else{
                w.pending=0;w.elapsed+=step;w.path+=length;w.z+=dz;
                // Reject short local stalls and steps even if the complete
                // measurement block would hide them.
                w.burst+=step;w.distance+=length;w.rise+=dz;
                if(w.burst>=.08){
                    if(w.distance<w.burst*out*.60||w.distance>w.burst*out*1.22||
                       w.rise>.05*w.distance){w={};e.state="localDiscontinuity";return;}
                    w.burst=w.distance=w.rise=0;
                }
                w.err+=error*step;
                e.window=bank.duration()+float(w.elapsed);e.state="measuring";
                if(w.elapsed>=.20-1.e-6){
                    const float response=float(w.path/w.elapsed/w.out);
                    const float rate=float(w.game/w.elapsed);
                    if(w.z>.02*w.path||w.yaw>5*w.elapsed||w.err>5*w.elapsed||
                       !(response>=.68f&&response<=1.15f&&rate>=.65f&&rate<=1.25f)){
                        w={};e.state="unstable";e.window=bank.duration();
                    }else{
                        bank.push(response,rate,float(w.elapsed),b.time);
                        w.clearBlock();e.window=bank.duration();
                        if(bank.n==4){
                            const float transfer=middle(bank.response),clock=middle(bank.rates);
                            bool reliable=true;
                            for(unsigned i=0;i<4;++i)
                                if(std::abs(bank.response[i]-transfer)>.07f*transfer||
                                   std::abs(bank.rates[i]-clock)>.06f*clock)reliable=false;
                            if(reliable){
                                samples[dir]={transfer*w.out,w.raw,w.out,clock,b.time,b.gun};
                                e.state="measured";bank={};w={};
                            }else e.state="dispersion";
                        }
                    }
                }
            }
        }
        if(!f.valid(b.time))return;
        e.baseline=f.xy;e.forwardCommand=f.output;
        if(!diag)return;
        const auto& d=samples[dir];
        if(!d.valid(b.time))return;
        e.diagonalXY=d.xy;e.raw=d.raw;
        const auto& other=samples[dir==FL?FR:FL];
        // Only unlock a matched pair. Never correct a single measured side.
        if(!other.valid(b.time)){e.state="awaitOpposite";return;}
        if(d.suspended||other.suspended){e.state="overspeedFuse";return;}
        const float otherResponse=other.xy/other.output,response=d.xy/d.output;
        if(other.posture!=d.posture||!sameSpeed(other.raw,d.raw)||
           std::abs(other.clockRate-f.clockRate)>.05f*f.clockRate||
           std::abs(response-otherResponse)>.05f*std::min(response,otherResponse)||
           other.output>f.output*1.03f||cfg.multiplier[FL]!=1||cfg.multiplier[FR]!=1){
            e.state="unmatchedPair";return;
        }
        if(d.posture!=b.gun||f.posture!=d.posture||std::abs(d.clockRate-f.clockRate)>.05f*f.clockRate||
           !(recentRate>0&&std::abs(recentRate-f.clockRate)<=.08f*f.clockRate)||
           !(d.raw>=f.raw*.62f&&d.raw<=f.raw&&d.output<=f.output*1.03f)){
            e.state="mismatchedContext";return;
        }
        if(!same||b.stop!=Stop::ok||!b.pose.graphKey||b.pose.graph!=48||
           externalAnimation(b)||b.vanilla||nativeGraph(b)||b.ground!=1||b.e4.driven!=0||
           (!b.sprint&&!b.motion.tail())||b.e4.primary||b.otherCombatHeld||b.secondaryHeld||
           b.e4.sprinting!=0||b.e4.sync!=0||b.e4.camera!=0||!diagonalAxes(b)){
            e.state="yield";return;
        }
        // Estimate once using the uncorrected matched measurements. Never
        // re-fit to boosted output. Enforce hard bounds again at slot 1.
        if(std::min(d.xy,other.xy)>=.95f*f.xy||std::max(d.xy,other.xy)>=f.xy){
            e.state=std::max(d.xy,other.xy)>1.05f*f.xy?"aboveBand":"withinBand";return;
        }
        e.goal=d.output*(f.xy/d.xy);
        if(b.motion.tail()){e.goal=nanf32;e.state="yield";return;}
        e.ramp=std::clamp(float((b.time-std::max({f.at,d.at,other.at}))/.40),0.f,1.f);
        // Ease the handover from nominal speed to the calibrated target.
        e.ramp=e.ramp*e.ramp*(3.f-2.f*e.ramp);
        e.state=e.ramp<1?"ramping":"qualified";
    }
};
}
