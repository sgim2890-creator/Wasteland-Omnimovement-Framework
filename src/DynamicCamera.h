#pragma once
#include "CameraOptions.h"
#include "Gunplay75.h"
#include "CameraBones74.h"
#include "CameraComposition73.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wof::camera7 {
// t85 is the time to 15% residual after a step from rest, in wall seconds.
// The analytic critically damped solution remains stable at variable dt.
struct Channel {
    double value=0,velocity=0;
    double follow(double target,double dt,double t85,double limit){
        const double k=3.37244154/std::clamp(t85,.06,.9);
        const double e=std::exp(-k*dt);
        target=std::clamp(target,-limit,limit);
        const double error=value-target, c=velocity+k*error;
        velocity=(velocity-c*k*dt)*e;
        value=target+(error+c*dt)*e;
        if(std::abs(value)>limit){value=std::copysign(limit,value);velocity=0;}
        if(std::abs(target)<.00001&&std::abs(value)<.0001&&std::abs(velocity)<.001)value=velocity=0;
        return value;
    }
};
struct Sample {
    double wall=0,yaw=0,vx=0,vy=0,ax=0,ay=0,climb=0,heading=0,brake=0;
    double distance=0,fov=0,aspect=16./9,mass=0,progress=0,body=0;
    bool sprint=false,tactical=false,sliding=false,ads=false,valid=false,gun=false;
    // Only observations from this binding. Boom is pre-collision, not
    // distance to the camera already modified in the preceding frame.
    double projectedTan=0,boom=0,pitchZoom=0,nativeX=0,nativeZ=0,compression=0,pelvisZ=0;
    double entry=.34,glide=1.35,exit=.39,clockRate=1,slideYaw=0;
    bool hasPelvis=false,drawn=false,reload=false,air=false,slideHeading=false;
    int weaponClass=0;
    bool returning=false;
    bool shooting{},ammoSpent{},handoff{};
    double eyeX{},eyeZ{},eyeArm{};
    bones74::Frame bones{};
    unsigned spent{},weaponForm{};
    std::uint64_t stack{};
    double pitch{};
};
struct Demand {
    double x=0,y=0,z=0,tx=0,ty=0,tz=0,massFactor=1,span=0;
    bool ready=false;
    double baseX{},baseY{},baseZ{},lateral{},longitudinal{},rhythm{},slideZ{},landing{},fovDelta{},rollDeg{};
    double clearance=1,refArm{},t90{},bobHz{},slideBlend{};
    bool saturated=false;
    int shoulder{};
    composition::Goal framing{};
    bones74::Output skeletal{};
    double microX{},microZ{},hit{},pulse{},rawX{},rawY{},rawZ{},massLife{},footPhase{};
    int contact{},look{},group{};
    gun75::Pulse gun{};
};
inline double sat(double x){return std::clamp(x,0.,1.);}
inline double ease(double x){x=sat(x);return x*x*(3-2*x);}
struct Rig {
    Channel horizontal{},depth{},height{};
    double time=0,meanX=0,meanY=0,phase=0,weight=1,grade=0,width=0;
    bool primed=false;
    void reset(){*this={};}
    Demand step(const Options& cfg,const Sample& s){
        Demand d;
        if(!cfg.percent()||!s.valid||!std::isfinite(s.wall+s.yaw+s.vx+s.vy+s.ax+s.ay+s.heading+
           s.climb+s.brake+s.progress+s.distance+s.fov+s.aspect+s.mass+s.body)||
           s.distance<25||s.distance>800||s.fov<30||s.fov>145||s.aspect<1||s.aspect>4||
           std::hypot(s.vx,s.vy)>1250||std::abs(s.climb)>650){
            reset();return d;
        }
        const double dt=s.wall-time;
        // Measured world FOV is a framing proxy, never written. Bound the projected
        // width by avatar scale (4.3 x 120 units) even at ultrawide/large zoom.
        const double span=std::clamp(2*s.distance*std::tan(s.fov*.00872664626),90.,516.);
        if(!primed||dt<=0||dt>.10){
            reset();primed=true;time=s.wall;meanX=s.vx;meanY=s.vy;width=span;
            return d;
        }
        time=s.wall;
        const auto alpha=[&](double tau){return -std::expm1(-dt/tau);};
        width+=(span-width)*alpha(.30);
        d.span=width;
        const double scale=std::clamp(width/485.,.48,1.06);
        const double verticalScale=std::clamp((width/s.aspect)/226.,.50,1.12);
        // Only Gun is established by the validated WEAP classifier. Use
        // continuous instance mass, never guess a specific weapon from form ID.
        double w=1;
        if(cfg.weight&&s.gun&&s.mass>=.1&&s.mass<=200)
            w=std::clamp(std::sqrt(std::sqrt(s.mass/12.)),.70,1.42);
        w=std::lerp(1.,w,cfg.weightInfluence*.01);
        weight+=(w-weight)*alpha(.18);
        d.massFactor=weight;
        const double lifetime=.55+.45*weight;
        const double g=.01*cfg.percent()*(.50+.50*weight);
        const double speed=std::hypot(s.vx,s.vy);
        const double sn=std::sin(s.yaw),cs=std::cos(s.yaw);
        const double sideA=std::clamp((s.ax*cs-s.ay*sn)/3300.,-1.,1.);
        const double frontA=std::clamp((s.ax*sn+s.ay*cs)/3300.,-1.,1.);
        // Build the residual in WORLD space before projection. Mouse movement
        // alone cannot inject velocity or a turning impulse.
        const double brake=sat(s.brake);
        const double residualTau=(.110-.040*brake)*lifetime;
        const double a=alpha(residualTau);
        meanX+=(s.vx-meanX)*a;meanY+=(s.vy-meanY)*a;
        const double dx=(meanX-s.vx)/525.,dy=(meanY-s.vy)/525.;
        const double corner=std::clamp(s.heading/4.,-1.,1.)*sat(speed/450.);
        const double moving=ease((speed-12)/155.);
        const double launch=sat((s.vx*s.ax+s.vy*s.ay)/(std::max(20.,speed)*2500.));
        const double momentum=1.+brake*(cfg.stop*.01-1)+(1.-brake)*launch*(cfg.accel*.01-1);
        const bool slide=cfg.slide&&s.sliding;
        const double low=slide?ease(s.progress/.163)*ease((1.-s.progress)/.1875):0.;
        const double track=1-.65*low;
        const double side=cfg.side*.01*(14*(dx*cs-dy*sn)-sideA*2.)*momentum-
                          cfg.turn*.01*3.2*corner;
        const double push=cfg.forward*.01*(13*(dx*sn+dy*cs)-frontA*2.)*momentum;
        const double pull=cfg.distance*.01*moving*(slide?5.6:s.tactical?9.:s.sprint?6.8:
                           1.1+2.1*ease((speed-125)/225.));
        grade+=(sat(std::abs(s.climb)/70.)-grade)*alpha(.050);
        phase=std::remainder(phase+dt*6.28318530718*(1.12+.65*sat(speed/525.)),6.28318530718);
        const double bob=moving*(s.sprint?cfg.sprintBob:cfg.bob)*.01*.60*
                         std::sin(phase)*(1-grade)*(1-low);
        const double riseBlend=ease((s.progress-.8125)/.1875);
        const double riseShape=slide?std::clamp(low+(cfg.rise*.01-1.)*riseBlend*(1.-riseBlend),0.,1.):0.;
        const double sink=riseShape*6.+cfg.stop*.01*(1.5*brake+.7*sat(s.body));
        // No aim smoothing. Actual ADS write permission is separately gated.
        const double drive=g*(s.ads?1.-cfg.ads*.01:1.);
        d.tx=side*scale*drive*track;
        d.ty=(push*track-pull)*scale*drive;
        d.tz=(bob-sink)*cfg.vertical*.01*verticalScale*drive;
        const auto duration=[&](int ms){return lifetime*.001*std::lerp(double(ms),double(cfg.stopMs),brake);};
        d.x=horizontal.follow(d.tx,dt,duration(cfg.horizontalMs),std::min(double(cfg.limitX),width*.059));
        d.y=depth.follow(d.ty,dt,duration(cfg.depthMs),std::min(double(cfg.limitY),s.distance*.20));
        d.z=height.follow(d.tz,dt,lifetime*.001*cfg.verticalMs,std::min(double(cfg.limitZ),width/s.aspect*.094));
        d.ready=true;return d;
    }
};
}
