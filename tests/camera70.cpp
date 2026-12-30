#include "DynamicCamera.h"
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace wof::camera7;
#define REQUIRE(x) do{ if(!(x)){std::fprintf(stderr,"camera test %d: %s\n",__LINE__,#x);std::abort();}}while(0)

int main(){
    Options cfg; cfg.preset=4; cfg.limitX=26;cfg.limitY=38;cfg.limitZ=21; REQUIRE(cfg.percent()==200);
    Sample s{};s.distance=217.49;s.fov=100;s.aspect=2560./1080;s.valid=true;
    for(int hz:{30,45,60,75,90,120,144,165}){
        const double dt=1./hz;
        for(double response:{.18,.22,.235,.280,.30}){
            Channel spring{1,0};
            int frame=0;
            while(spring.value>.15&&frame<2*hz){
                auto before=spring.value;spring.follow(0,dt,response,10);
                REQUIRE(spring.value>=0&&spring.value<before);++frame;
            }
            REQUIRE(frame*dt>=response-1e-5&&frame*dt<=response+dt+1e-5);
        }
        for(int preset=0;preset<=6;++preset){
            auto options=cfg;options.preset=preset;options.custom=500;
            Rig a,b;double peak=0;
            for(int i=0;i<6*hz;++i){
                auto v=s;v.wall=i*dt;
                v.vx=i>hz&&i<2*hz?450:i>=2*hz&&i<3*hz?-450:0;
                v.vy=v.vx?.5*std::abs(v.vx):0;
                v.sprint=v.vy>0;
                const auto right=a.step(options,v);
                v.vx=-v.vx;
                const auto left=b.step(options,v);
                REQUIRE(std::abs(left.x+right.x)<1e-8&&std::abs(left.y-right.y)<1e-8);
                REQUIRE(std::abs(right.x)<=26&&std::abs(right.y)<=38&&std::abs(right.z)<=21);
                peak=std::max(peak,std::abs(right.x));
                if(i==6*hz-1)REQUIRE(right.x==0&&right.y==0&&right.z==0);
            }
            REQUIRE((peak>0)==(preset>0));
        }
        for(double scale:{.85,1.}){
            Rig rig;double low=0,turn=0;
            for(int i=0;i<hz*6;++i){
                auto v=s;v.wall=i*dt;v.mass=16;v.gun=true;
                double sim=std::min(v.wall,2.)*scale+std::max(0.,v.wall-2.)*(scale==1?.85:1.);
                v.sliding=sim<2.08;v.progress=sim/2.08;
                v.vy=420;v.heading=sim>=2.08?4:0;
                auto out=rig.step(cfg,v);
                low=std::min(low,out.z);turn=std::min(turn,out.x);
            }
            REQUIRE(low<-5&&turn<-1);
        }
    }
    Rig a;
    for(int i=0;i<400;++i){
        auto v=s;v.wall=i/100.;v.yaw=i*.15;v.vy=300;
        REQUIRE(a.step(cfg,v).x==0);
    }
    auto v=s;v.wall=9;REQUIRE(!a.step(cfg,v).ready);
    v.wall=9.01;v.ax=std::numeric_limits<double>::quiet_NaN();
    REQUIRE(!a.step(cfg,v).ready&&!a.primed);
    auto start=std::chrono::steady_clock::now();double digest=0;
    for(int i=0;i<500000;++i){
        v=s;v.wall=i*.008;v.vy=400;v.vx=std::sin(i*.008)*240;
        v.mass=i%2?20:7;v.gun=true;
        auto d=a.step(cfg,v);digest+=d.x+d.y+d.z;
    }
    REQUIRE(std::isfinite(digest));
    std::printf("500000 synthetic ticks mean %.5f us digest %.5f. No host calls.\n",
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()*2,digest);
}
