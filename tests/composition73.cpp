#include "CameraStudio72.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <cstdio>
using namespace wof::camera7;
using namespace wof::camera7::composition;
#define CHECK(e) do{ if(!(e)){std::fprintf(stderr,"framing %d %s\n",__LINE__,#e);std::exit(1);} }while(0)

static Sample start(double aspect){
    Sample s{};s.aspect=aspect;s.valid=true;s.distance=190;s.boom=150;s.drawn=true;s.fov=100;
    s.gun=true;s.mass=11;s.weaponClass=3;
    return s;
}
static void stepTrials(){
    constexpr double pi=3.141592653589793;
    unsigned long long n=0,ads=0;
    const auto t=std::chrono::steady_clock::now();
    for(int hz:{30,45,60,90,120,144,165})
    for(double aspect:{1.6,16./9.,2560./1080,32./9.})
    for(int pct:{100,300,500,1000})
    for(int direction=0;direction<8;++direction){
        StudioRig rig;
        auto s=start(aspect);
        Options o;o.custom=pct;o.preset=6;o.fov=o.roll=true;
        for(int i=0;i<9*hz;i++){
            const double time=double(i)/hz;
            s.wall+=(1+.18*std::sin(i*.35))/hz;
            s.clockRate=time<4||time>8?.85:1.;
            s.sprint=time>1&&time<2;
            s.ads=(time>=2&&time<3)||(time>=4&&time<5)||(time>=6&&time<7&&int(time*12)%2==0);
            s.sliding=time>=3.25&&time<5.33;s.progress=(time-3.25)/2.08;
            s.reload=time>=5&&time<5.33;
            s.returning=!s.ads&&((time>=3&&time<3.25)||(time>=5&&time<5.4)||(time>=6&&time<7.5));
            s.yaw=s.sliding?(time-3.25)*pi/2:0.;
            const auto speed=s.sprint?525.:s.sliding?420.*(1.-s.progress):time<6?0.:time<7?170.:0.;
            s.vx=speed*std::sin(direction*pi/4);s.vy=speed*std::cos(direction*pi/4);
            if(i%hz==0){s.weaponClass=(i/hz)%8;s.mass=s.weaponClass*4.+1;}
            if(i==6*hz)o.shoulder=2;
            const auto d=rig.step(o,s);++n;
            if(!i)continue;
            CHECK(d.ready&&d.refArm==150&&std::isfinite(d.x+d.y+d.z));
            if(s.ads||s.returning){
                CHECK(d.framing.valid&&d.framing.aim==s.ads);
                for(double arm:{-5.,0.,18.,98.,151.}){
                    const auto a=resolve(d.framing,arm,0,0,s.ads?50.:100.);
                    CHECK(a.valid&&arm-a.y>=99.999&&arm-a.y<=260.001);
                }
                if(s.ads){CHECK(d.fovDelta==0&&d.rollDeg==0);++ads;}
            }else CHECK(!d.framing.valid);
        }
        s.wall+=1.;CHECK(!rig.step(o,s).ready);
        s.wall+=1./hz;CHECK(rig.step(o,s).ready);
    }
    const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count();
    std::printf("matrix updates=%llu ADS=%llu mean_us_incl_test=%f\n",n,ads,us/n);
}
static void profile(){
    for(int profile:{1,2,3,4,5,6,7,8}){
        double prior=0;
        for(double aspect:{16./9.,1.6,2560./1080.,32./9.})
        for(int pct:{50,100,300,500,1000}){
            auto s=start(aspect);Options o;o.composition=profile;o.preset=6;o.custom=pct;
            StudioRig rig;Demand d;
            for(int i=0;i<300;++i){s.wall+=.01;d=rig.step(o,s);}
            CHECK(d.ready);
            if(profile==1)CHECK(!d.x&&!d.y&&!d.z);
            if(prior)CHECK(std::abs(d.x-prior)<.01);
            prior=d.x;
            const auto x=d.x,y=d.y,z=d.z;
            s.ads=true;s.boom=0;
            for(int i=0;i<90;++i){s.wall+=.01;d=rig.step(o,s);}
            auto a=resolve(d.framing,0,0,0,100);
            CHECK(a.valid&&std::abs(a.y+110)<.01&&std::abs(a.x-38)<.01);
            CHECK(!resolve(d.framing,0,NAN,0,100).valid);
            CHECK(!resolve(d.framing,0,0,0,NAN).valid);
            if(aspect>2&&aspect<3&&pct==500)
                std::printf("profile=%d ready side=%.2f rear=%.2f dz=%.2f ADS side=%.2f rear=%.2f dz=%.2f\n",
                    profile,x,150.-y,z,a.x,-a.y,a.z);
        }
    }
    CHECK(!Lens::from(0,100).project(1,5,0).good());
    CHECK(!Lens::from(2,100).project(1,-5,0).good());
    CHECK(!ordinaryFov(100,1,1.,0)&&!ordinaryFov(100,1,-70,0));
    Trim trim; Observation p;p.measured=p.lens=true;p.errorX=.2;p.errorY=.3;
    Options o;o.calibrate=true;
    for(int i=0;i<600;i++)trim.advance(o,p,.01,110,100,.67,2,true);
    CHECK(std::abs(trim.x-5.896)<1e-6&&std::abs(trim.z+5.896)<1e-6);
    p.lens=false;
    for(int i=0;i<600;i++)trim.advance(o,p,.01,110,100,.67,2,true);
    CHECK(std::abs(trim.x)<.00001);
}
static void replay(){
    // Measured E7.2 zoom, FOV and wall clock. Native 150*zoom arm here
    // is a declared sensitivity scenario, not an observed engine field.
    int window,frame,pct,prior=-1;double ms,zoom,fov,distance;
    Options o;StudioRig rig;int n=0;
    std::puts("window,frame,ms,zoom,armScenario,targetArm,side,up,phase");
    while(std::cin>>window>>frame>>pct>>ms>>zoom>>fov>>distance){
        if(prior!=window){rig.reset();prior=window;}
        o.preset=6;o.custom=pct;
        auto s=start(2560./1080.);s.wall=ms/1000.;s.ads=ms>=0;s.distance=distance;s.fov=fov;
        s.boom=s.ads?0:150;
        const auto d=rig.step(o,s);
        if(!s.ads)continue;
        CHECK(d.ready&&d.framing.valid);
        const double arm=zoom*150;
        const auto a=resolve(d.framing,arm,0,0,fov);
        CHECK(a.valid&&arm-a.y>=99.999);++n;
        std::printf("%d,%d,%.3f,%.4f,%.3f,%.3f,%.3f,%.3f,%.4f\n",window,frame,ms,zoom,arm,arm-a.y,a.x,a.z,d.framing.alpha);
    }
    CHECK(n>0);
}
int main(int argc,char**){
    if(argc>1){replay();return 0;}
    profile();stepTrials();
}
