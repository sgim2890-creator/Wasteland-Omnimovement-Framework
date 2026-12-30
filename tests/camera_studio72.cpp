#include "CameraStudio72.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace wof::camera7;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"studio %d %s\n",__LINE__,#x);std::exit(1);}}while(0)
static Sample initial(){
    Sample s{};s.valid=true;s.fov=100;s.distance=190;s.boom=150;s.aspect=2560./1080;
    s.gun=s.drawn=true;s.weaponClass=3;s.mass=11;
    return s;
}
struct Metrics {
    int n{},pressure{};
    double x{},y{},z{},tilt{},peakLag{},maxCut{},cost{},lift{};
    void add(const Demand& d,double us){
        CHECK(std::isfinite(d.x+d.y+d.z+d.rollDeg+d.fovDelta));
        CHECK(std::abs(d.x)<=118&&std::abs(d.y)<=112&&std::abs(d.z)<=52);
        CHECK(std::abs(d.rollDeg)<=4.501&&d.fovDelta<=7.001);
        x=std::max(x,std::abs(d.x));y=std::max(y,std::abs(d.y));z=std::max(z,std::abs(d.z));
        peakLag=std::max(peakLag,std::abs(d.lateral));
        tilt=std::max(tilt,std::abs(d.rollDeg));lift=std::max(lift,d.fovDelta);
        if(d.refArm>0)maxCut=std::max(maxCut,std::hypot(d.x-d.baseX-d.lateral,d.y-d.baseY-d.longitudinal,d.z-d.tz));
        ++n;pressure+=d.saturated;cost+=us;
    }
    void print(int hz,const Options& o,double t90,double settling,double overshoot){
        std::printf("%d,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%.3f,%.3f,%.4f,%.4f\n",
            hz,int(o.legacy),o.percent(),n,x,y,z,tilt,lift,peakLag,maxCut,double(pressure)/n,
            t90,settling,overshoot,cost/n);
    }
};
static Demand measure(StudioRig& rig,Sample v,const Options& o,Metrics& m){
    auto start=std::chrono::steady_clock::now();
    auto d=rig.step(o,v);
    auto end=std::chrono::steady_clock::now();
    m.add(d,std::chrono::duration<double,std::micro>(end-start).count());
    return d;
}
static void cycle(int hz,Options o){
    Sample s=initial();StudioRig rig;Metrics m;
    double last=0,vy=0,vx=0;
    for(int i=0;i<=13*hz;++i){
        const double t=double(i)/hz,dt=i?t-last:1./hz;last=t;s.wall=t;
        s.clockRate=t>=2&&t<7?.85:1.;
        s.sprint=t>=1&&t<5;s.tactical=s.sprint&&t>4;
        s.vy=t<1?0:t<2?525:t<4?0:t<5?525:t<6?0:t<8.08?420*(8.08-t)/2.08:t<9?-350:0;
        s.vx=t>=2&&t<3?525:t>=3&&t<4?-525:0;
        s.ax=(s.vx-vx)/dt;s.ay=(s.vy-vy)/dt;
        s.brake=t>=5&&t<5.23?1.:0;
        s.heading=t>=2&&t<2.18?5:t>=3&&t<3.18?-5:0;
        s.sliding=t>=6&&t<8.08;s.progress=s.sliding?(t-6)/2.08:0.;
        s.slideHeading=s.sliding;s.yaw=3.14159265*ease((t-6.55)/.45);
        s.air=t>=9&&t<9.36;s.climb=s.air?-330:0;
        auto d=measure(rig,s,o,m);vx=s.vx;vy=s.vy;
        if(!o.percent()||!i)CHECK(!d.ready);
        else CHECK(d.ready);
        if(o.percent()&&!o.legacy&&t>7&&t<7.5)CHECK(d.slideZ<-20);
        if(t>=13){CHECK(std::abs(d.lateral)<.002&&std::abs(d.longitudinal)<.002&&std::abs(d.slideZ)<.002);}
    }
    if(o.percent()&&!o.legacy)CHECK(m.lift>4&&m.peakLag>5);
    else if(!o.percent())CHECK(!m.x&&!m.y&&!m.z);
    // Independent one-unit step from rest and return from settled state.
    double reach=-1,settle=-1,excess=0;
    if(!o.legacy&&o.percent()){
        Track72 a;double duration=StudioRig::recovery(o.percent());
        for(int i=1;i<=hz*3;++i){
            const double x=a.step(1.,1./hz,duration,o.model);
            if(reach<0&&x>=.9-1e-8)reach=double(i)/hz;
            excess=std::max(excess,x-1.);
        }
        for(int i=1;i<=hz*3;++i)if(a.step(0,1./hz,duration,o.model)<=.10000001){settle=double(i)/hz;break;}
        CHECK(std::abs(reach-duration)<=1./hz+.0001&&std::abs(settle-duration)<=1./hz+.0001);
    }
    m.print(hz,o,reach<0?-1:1000*reach,settle<0?-1:1000*settle,excess);
}
static void replay(){
    // Same recorded pose and motion samples, projected through each model.
    // Input gaps are preserved. No synthetic command receipt or collision result.
    for(int id:{-1,0,100,200,300,500,1000}){
        StudioRig r;Metrics m;Options o;o.legacy=id<0;o.preset=6;o.custom=std::max(0,id);
        o.roll=true;Sample s=initial();s.weaponClass=0;
        int gen=0,prior=-1;
        while(std::cin>>gen>>s.wall>>s.yaw>>s.vx>>s.vy>>s.ax>>s.ay>>s.mass>>s.distance
                >>s.fov>>s.boom>>s.nativeX>>s.nativeZ>>s.drawn>>s.sprint>>s.sliding>>s.progress
                >>s.clockRate>>s.tactical>>s.slideYaw>>s.pelvisZ>>s.reload){
            s.slideHeading=s.sliding;s.slideYaw*=.017453292519943;
            s.hasPelvis=s.pelvisZ>0;
            if(prior!=gen)r.reset();
            prior=gen;s.gun=s.mass>0;
            measure(r,s,o,m);
        }
        CHECK(m.n>0);m.print(0,o,-1,-1,0);
        std::cin.clear();std::cin.seekg(0);
    }
}
int main(int argc,char**){
    std::puts("Hz,legacy,percent,n,xPeak,yPeak,zPeak,rollPreview,fovPreview,lagPeak,capCut,softLimitRate,stepMs,returnMs,stepOvershoot,meanUs");
    if(argc>1){replay();return 0;}
    for(int hz:{30,45,60,90,120,144,165}){
        for(int id:{-1,0,100,200,300,500,1000}){
            Options o;o.legacy=id<0;o.preset=6;o.custom=std::max(0,id);o.fov=o.roll=true;
            cycle(hz,o);
        }
        for(int model:{0,1,2}){
            Options o;o.model=model;
            auto s=initial();StudioRig a,b;
            o.shoulder=0;s.yaw=.42;
            for(int i=0;i<hz*10;++i){
                s.wall+=(1.+.23*std::sin(i*.17))/hz;
                s.vx=420*std::sin(s.wall*2);s.vy=420*std::cos(s.wall*2);
                s.heading=2.;
                auto t=s;t.vx=-s.vx;t.yaw=-s.yaw;t.heading=-s.heading;
                auto d=a.step(o,s),e=b.step(o,t);
                CHECK(std::abs(d.x+e.x)<1e-6&&std::abs(d.y-e.y)<1e-6);
            }
            s.wall+=.8;CHECK(!a.step(o,s).ready);s.wall+=.01;CHECK(a.step(o,s).ready);
            CHECK(!a.step(o,s).ready);s.yaw=std::numeric_limits<double>::quiet_NaN();CHECK(!a.step(o,s).ready);
        }
    }
    auto s=initial();StudioRig r;Options o;
    // E7.2 full-width custom geometry remains selectable. Default framing
    // uses viewport height and has a separate calibration test.
    o.composition=7;o.aspectAuto=false;
    Demand d;auto run=[&](int n){while(n--){s.wall+=.01;d=r.step(o,s);}};
    run(300);CHECK(std::abs(d.x/d.span/.95-.12)<.001&&std::abs(d.y-7.5)<.02);
    const double initialX=d.x;
    s.distance=250;run(150);CHECK(std::abs(d.x-initialX)<.001);
    o.shoulder=2;run(6);CHECK(d.x>0);o.shoulder=1;run(140);CHECK(d.x>50);
    o.autoShoulder=true;s.compression=16;run(600);CHECK(d.x<-30&&d.clearance<.7&&d.shoulder==2);
    s.compression=0;run(180);s.compression=16;run(150);CHECK(d.x>30&&d.clearance<.7&&d.shoulder==1);
    s.compression=50;run(1);CHECK(d.clearance==0&&!d.x&&!d.y&&!d.z);
    s.compression=0;run(1);CHECK(d.clearance>0&&d.clearance<.1);
    run(160);CHECK(d.clearance>.999);
    const double span=d.span;
    s.projectedTan=1.5;run(1);CHECK(std::abs(d.span-450)<.01);
    s.projectedTan=0;run(80);CHECK(std::abs(d.span-span)<.01);
    s.projectedTan=5;run(1);CHECK(std::abs(d.span-span)<.01);
    s.projectedTan=0;
    s.ads=true;o.fov=true;run(180);CHECK(!d.fovDelta&&d.y>20&&!d.rollDeg);
    s.ads=false;s.mass=36;s.weaponClass=7;run(120);CHECK(d.massFactor>1.3);
    s.weaponClass=1;s.mass=3;run(150);CHECK(d.massFactor<.85);
    o.legacy=true;run(200);CHECK(!d.x&&!d.y&&!d.z);
    o.enabled=false;run(1);CHECK(!d.ready);
}
