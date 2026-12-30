#pragma once
#include "DynamicCamera.h"
#include "CameraCalibration74.h"

namespace wof::camera7::lab74 {
// Normalized Q1 dynamics. No temporal or optical data inferred from display FPS.
struct Style {
    double side,front,up,accel,stop,turn,gait,micro,weight,slide,land,roll,life;
};
inline Style style(const Options& c,double sprint){
    const bool hybrid=c.look74==7;
    const bool fast=c.look74>=4&&c.look74<=6;
    const bool mw=c.look74?(!fast):c.composition==8;
    Style a=mw?Style{.89,.98,.94,.95,.95,.86,.89,.83,1.08,.92,.94,.84,1.06}
              :Style{1.17,1.09,1.10,1.18,1.28,1.40,1.30,1.20,.96,1.24,1.18,1.17,.86};
    if(hybrid){a.turn=1.4;a.stop=1.28;a.slide=1.24;a.gait+=.24*sprint;a.accel+=.18*sprint;}
    if(c.look74==3||c.look74==6){
        a.front*=1.2;a.side*=1.18;a.up*=1.14;a.micro*=1.32;a.gait*=1.18;a.stop*=1.18;
    }
    return a;
}
inline Fit fit(const Options& c,double run,double dash,double low){
    if(c.look74!=2&&c.look74!=5)return {0,0,1,1};
    const auto& p=profiles[c.look74==5];
    auto blend=[&](double Fit::*m,double home){
        return std::lerp(std::lerp(std::lerp(home,p[0].*m,run),p[1].*m,dash),p[2].*m,low);
    };
    // The optical fit was estimated for one specific character framing.
    // Keep the gait fit with the motion recipe when layouts differ.
    const auto rhythm=blend(&Fit::rhythm,1);
    if(c.composition!=(c.look74==5?2:8))return {0,0,1,rhythm};
    return {blend(&Fit::side,0),blend(&Fit::rise,0),blend(&Fit::depth,1),rhythm};
}
inline double weighted(double mass,int pct,double slope){
    return std::clamp(1.+(mass-1.)*pct*.01*slope,.50,1.85);
}
// Damped second order hold with exact state advance. Transfer velocity
// across retargets, including a second aim press before release settles.
struct Axis {
    double x{},v{};
    double step(double target,double dt,double t90,double damping=1.){
        const double w=3.88972017/std::clamp(t90,.025,1.);
        const auto z=std::clamp(damping,.68,1.24),d=x-target;
        const double a=z*w,b2=w*w-a*a,b=std::sqrt(std::abs(b2)),q=std::exp(-a*dt);
        const double c=b<1e-5?1.:(b2>0?std::cos(b*dt):std::cosh(b*dt));
        const double h=b<1e-5?dt:(b2>0?std::sin(b*dt):std::sinh(b*dt))/b;
        x=target+q*(d*c+(v+a*d)*h);
        v=q*(v*c-(a*v+w*w*d)*h);
        return x;
    }
};
struct Motion {
    Axis strideX,strideZ,shot,breath,steps;
    double phase{},friction{},slow{},raw{},footAge=1.,lastTime{},ax{},ay{},turn{},shotAge=1.;
    double lastFeet[2]{},velocity[2]{};
    int foot{};
    bool feet{};
    // Contact candidates require a minimum, descending then settling foot
    // and temporal separation. A foot position alone is not a contact event.
    void micro(const Options& c,const Sample& s,Demand& d,const Style& a,double dt,
               double movement,double run,double speed,double gait,double amp,double mass,double rhythm,
               double lower,double right,double enabled){
        constexpr double tau=6.28318530718;
        footAge+=dt;shotAge+=dt;
        const auto& f=s.bones;
        const double elapsed=f.time-lastTime;
        const bool pair=f.footValid&&std::isfinite(f.feet[0]+f.feet[1]+f.time);
        const auto gain=std::clamp(amp*.95,0.,7.);
        phase=std::remainder(phase+tau*dt*d.bobHz*movement,tau);
        d.contact=0;
        if(pair&&feet&&elapsed>.001&&elapsed<.085&&movement>.4){
            for(int i=0;i<2;++i){
                const double v=(f.feet[i]-lastFeet[i])/elapsed;
                if(footAge>.145&&f.feet[i]<=f.feet[1-i]+1.0&&std::abs(v)<110&&
                   velocity[i]<-8&&velocity[i]>-390&&v>=-4&&(foot!=i+1||footAge>.5)){
                    foot=i+1;footAge=0;d.contact=foot;
                    const auto diff=std::remainder((i?.5:0.)*tau-phase,tau);
                    phase+=std::clamp(diff*.35,-.38,.38);
                }
                velocity[i]=v;
            }
        }else velocity[0]=velocity[1]=0;
        if(pair){lastFeet[0]=f.feet[0];lastFeet[1]=f.feet[1];lastTime=f.time;}
        feet=pair;
        d.footPhase=phase;
        const double level=s.sprint?(s.tactical?c.tacticalBob:c.sprintBob)*.014:
            std::lerp(c.walkBob*.008,c.bob*.012,run);
        const double sway=movement*level*a.gait*rhythm;
        const double contact=footAge<.46?std::exp(-footAge/.056):0.;
        const double pulse=contact*c.footImpulse*.01*weighted(mass,c.massFoot,.93);
        const auto keep=s.ads?.15*c.adsMicro*.01:1.;
        const double pred=std::sin(phase),beat=std::cos(phase*2+.12);
        const double zWave=std::lerp(.70*beat+.30*pred,gait,feet?.44:.30);
        const double small=enabled*a.micro*keep*gain;
        // Breathing is deterministic, slow and quiet at rest. Do not
        // animate during a scope, recovery guard, or a proof baseline.
        slow=std::remainder(slow+dt*(s.drawn?1.62:1.41),tau);
        const double rest=(1.-sat(speed/75.))*(s.drawn?.107:.065)*c.breath*.01;
        const auto breathY=breath.step(rest*(std::sin(slow)+.18*std::sin(2*slow+.12)),dt,.24);
        const auto lag=c.impactMs*.001*weighted(mass,c.massRecovery,.72);
        const auto impulse=steps.step(pulse*sway,dt,lag*.41);
        friction=std::remainder(friction+std::min(13.,speed*.028)*dt*s.clockRate,tau);
        const auto texture=lower*sat(speed/360.)*(.19*std::sin(friction*2)+.11*std::sin(friction*3+.6));
        const double w=std::sin(phase+.52)+.14*std::sin(3*phase);
        const auto x=strideX.step(.93*sway*w+.22*impulse*(foot==1?1.:-1.)+texture*right,dt,.070);
        const auto z=strideZ.step(1.46*sway*zWave-.83*impulse+texture,dt,.056);
        d.microX=7.5*std::tanh(x*small*c.microSide*.01/7.5);
        d.microZ=9.*std::tanh((z+breathY)*small*c.microUp*.01/9.);
        d.hit=impulse*small;
        if(!c.gunOn()||c.gunPreset!=7)raw=0;
        else if(s.ammoSpent&&s.shooting&&shotAge>.052){
            raw=std::min(1.45,raw+.62+.55*sat((s.mass-4.)/20.)+(s.weaponClass==4?.22:0.));
            shotAge=0;
        }
        raw*=std::exp(-dt/.054);
        const auto cycle=s.reload?std::sin(slow*2)*.29*c.reload*.01*(c.gunPreset==7?1.:c.gunReload*.01):0.;
        d.pulse=2.7*std::tanh(shot.step((raw*c.shotImpulse*.01+cycle),dt,lag*.58)*small/2.7);
    }
};
}
