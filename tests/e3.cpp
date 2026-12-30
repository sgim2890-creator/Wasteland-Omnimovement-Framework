#include "Inertia.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
using namespace wof;
#define CHECK(x) do{if(!(x)){std::printf("E3 line %d: %s\n",__LINE__,#x);return 1;}}while(0)
namespace {
bool nearValue(float a,float b){return std::abs(a-b)<.002f;}
Snapshot frame(Dir dir,double t,bool held=true){
    Snapshot s;
    s.player=1;s.cell=2;s.form=3;s.gun=5;s.weapon=3;s.camera=8;s.ap=100;
    s.ground=1;s.run=true;s.stop=Stop::ok;s.sprint=held;s.time=t;s.yaw=s.actor=0;
    s.right=float((dir==R||dir==FR||dir==BR)-(dir==L||dir==FL||dir==BL));
    s.forward=float((dir==F||dir==FR||dir==FL)-(dir==B||dir==BR||dir==BL));
    s.move=resolve(s.right,s.forward,0);s.referenceCap=140;
    return s;
}
struct Sim {
    Snapshot old=frame(B,0,false);
    Inertia inertia;
    TraversalGuard guard;
    Controller controller;
    Result last;
    Settings cfg;
    float speed=0,angle=0;
    Sim(Preset preset=Preset::Arcade){
        cfg.mode=Backend::E2;cfg.dynamics.preset=preset;cfg.dynamics.curve=presetCurve(preset);
    }
    void tick(Snapshot s,float original=100,float raw=100){
        s.dt=float(s.time-old.time);s.frame=old.frame+1;
        guard.update(s,old,last,true,cfg.parkourProtection&&cfg.dynamics.active());
        inertia.update(s,old,last,true,cfg);
        auto d=controller.update(s,cfg,false);
        Result r;
        observeE2Request(s,d,r,raw,cfg);speed=original;angle=wrap(s.move.angle-s.actor);
        adjust(s,d,r,speed,angle,cfg.mode);
        last=r;old=s;
    }
    void warm(Dir dir=B){
        for(int i=1;i<=50;++i)tick(frame(dir,i*.01));
    }
};
}
#include "directional_checks.h"
#include "directional_replay.h"
#include "upper_probe_checks.h"
int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--xy-replay"))return replayDirectional();
    CHECK(!probeChecks());
    CHECK(!directionalChecks());
    for(int fps:{30,60,90,120,144,165,0})for(auto p:{Preset::Legacy,Preset::Arcade,Preset::Tactical,Preset::Heavy}){
        Sim a(p);const auto c=presetCurve(p);
        double t=.01;
        auto dt=[&](int i){return fps?1./fps:i%3==0?.007:i%3==1?.033:.014;};
        for(int i=0;t<.47;t+=dt(i++)){
            a.tick(frame(B,t));
            const float want=100+40*smooth(progress(t-.01,c.entry));
            CHECK(nearValue(a.speed,want)&&a.speed>=100&&a.speed<=140);
        }
        const auto stop=t;
        for(int i=0;t-stop<.45;t+=dt(i++)){
            a.tick(frame(B,t,false));
            const float want=140-40*smooth(progress(t-stop,c.release));
            CHECK(nearValue(a.speed,want));
            if(t-stop>=c.release)CHECK(!a.last.applied);
        }
        for(int k=0;k<=4;++k){
            Sim b(p);b.warm();
            const auto dir=Dir((4+k)%8);
            for(int i=0; i<100; ++i){
                const auto now=b.old.time+(i==0?.01:dt(i));
                b.tick(frame(dir,now));
                if(p!=Preset::Legacy)CHECK(std::abs(b.old.motion.angle-45*k)<.05);
                if(dir==F)CHECK(!b.last.applied);
                else{
                    const float gain=k?std::lerp(c.retention[k-1],1.f,smooth(progress(now-.51,c.recovery[k-1]))):1.f;
                    CHECK(nearValue(b.speed,std::max(100.f,140*gain)));
                }
                if(now-.51>.4)break;
            }
        }
    }
    for(int k=0;k<4;++k){
        Sim x;x.warm(L);
        if(k==1||k==2){
            auto q=frame(None,.51);if(k==2){q.stop=Stop::opposed;q.buttons=28;}
            x.tick(q,0,0);CHECK(!x.last.applied);
        }
        if(k==3){
            for(int j=1;j<=10;++j)x.tick(frame(None,.50+.01*j),0,0);
        }
        x.tick(frame(R,x.old.time+.01));
        CHECK(k==3?x.old.motion.phase==Phase::Entry:
            nearValue(x.old.motion.angle,180)&&nearValue(x.speed,109.2f));
    }
    Sim loop;loop.warm(L);
    for(int i=0;i<70;++i){
        loop.tick(frame(i%2?L:R,loop.old.time+.01));
        CHECK(nearValue(loop.speed,109.2f));
    }
    loop.tick(frame(L,loop.old.time+.01,false));
    const float mid=loop.speed;CHECK(loop.old.motion.tail()&&mid<140);
    loop.tick(frame(L,loop.old.time+.01));
    CHECK(loop.speed<=mid+.01f&&loop.speed>=100);
    for(int i=0;i<50;++i){
        loop.tick(frame(L,loop.old.time+.01,i%2!=0));
        CHECK(loop.speed>=100&&loop.speed<=140);
    }
    for(int i=0;i<60;++i){
        auto s=frame(L,loop.old.time+.01);s.yaw=s.actor=.6f*i;s.move=resolve(-1,0,s.yaw);
        loop.tick(s);CHECK(!loop.old.motion.edge&&loop.old.motion.angle==0);
    }
    CHECK(nearValue(loop.speed,140));
    for(int i=0;i<19;++i){
        Sim a;a.warm();
        if(i%2)a.tick(frame(B,.51,false));
        auto s=frame(B,.52,i%2==0);
        switch(i){
        case 0:s.stop=Stop::combat;break;
        case 1:s.camera=0;break;
        case 2:s.external=Yield::slide;break;
        case 3:s.jumpEdge=true;break;
        case 4:s.external=Yield::traversal;break;
        case 5:s.ap=0;break;
        case 6:s.stop=Stop::menu;break;
        case 7:s.stop=Stop::loading;break;
        case 8:s.form=6;break;
        case 9:s.stop=Stop::air;break;
        case 10:s.time=NAN;break;
        case 11:s.time=a.old.time;break;
        case 12:s.time=1.0;break;
        case 13:s.yaw=NAN;break;
        case 14:s.right=INFINITY;break;
        case 15:s.move={};s.forward=0;break;
        case 16:s.sneakEdge=true;break;
        case 17:s.buttons=256;break;
        case 18:s.ap=NAN;break;
        }
        a.tick(s);CHECK(!a.last.applied&&a.speed==100&&!a.inertia.active);
    }
    Sim combat;combat.tick(frame(B,.01));combat.tick(frame(B,.06));CHECK(combat.last.applied);
    auto zoom=frame(B,.07);zoom.stop=Stop::combat;zoom.guard="aim";
    combat.tick(zoom);CHECK(!combat.last.applied&&!combat.inertia.active);
    Sim z;z.warm(FR);z.old.zk=true;
    auto step=frame(FR,.51);step.zk=true;step.ap=92;
    z.tick(step);CHECK(!z.last.applied&&z.old.external==Yield::traversal&&!z.inertia.active);
    step.time=.59;step.gun=0;z.tick(step,8);CHECK(!z.last.applied);
    for(int n=1;n<=18;++n){
        step.time=.59+.025*n;step.gun=5;
        z.tick(step,9);CHECK(!z.last.applied);
    }
    for(int n=1;n<=38;++n){step.time+=.01;z.tick(step);}
    CHECK(z.last.applied&&nearValue(z.speed,140));
    Sim v;v.warm();
    auto q=frame(F,.51);q.vanilla=true;v.tick(q,180,180);CHECK(!v.last.applied&&v.speed==180);
    v.tick(frame(B,.52));CHECK(nearValue(v.old.motion.angle,180)&&nearValue(v.speed,109.2f));
    v.tick(frame(B,.53),180);CHECK(!v.last.applied&&v.speed==180);
    Sim x;x.warm();x.tick(frame(B,.51,false),90,90);CHECK(!x.last.applied);
    x.tick(frame(None,.52,false),0,0);CHECK(!x.last.applied&&x.speed==0);
    CHECK(!std::isfinite(inputAngle({0,0},{1,0})));
    Sim digital;digital.warm();digital.old.buttons=18;
    digital.tick(frame(B,.51,false));CHECK(!digital.last.applied&&!digital.inertia.active);
    Sim keep;keep.warm();keep.old.buttons=18;
    auto kept=frame(B,.51,false);kept.buttons=2;
    keep.tick(kept);CHECK(keep.last.applied&&keep.old.motion.tail());
    kept.time=.52;kept.zk=true;kept.ap=90;keep.tick(kept);
    CHECK(!keep.last.applied&&!keep.inertia.active);
    Sim spike;spike.tick(frame(B,.01));spike.tick(frame(B,.02),130);
    CHECK(!spike.last.applied&&spike.speed==130);
    Sim sw;sw.warm();sw.tick(frame(B,.51,false));sw.tick(frame(R,.52,false));
    CHECK(!sw.last.applied&&!sw.inertia.active);
    Sim l(Preset::Legacy);l.warm();l.tick(frame(L,.51));CHECK(l.last.applied&&nearValue(l.speed,140));
    l.tick(frame(L,.52,false));CHECK(!l.last.applied);
    Sim heavy(Preset::Heavy);heavy.warm(L);heavy.tick(frame(R,.51));
    CHECK(heavy.speed==100&&!heavy.last.applied);
    auto f=std::filesystem::absolute("e3-bad-settings.ini");
    std::ofstream(f)<<"[Movement]\nBackend=E2\n[Inertia]\nPreset=Custom\nEnableDirectionalInertia=0\n"
        "[Acceleration]\nAccelerationTime=nan\nDecelerationTime=.16\nDirectionMemoryTime=-1\n"
        "[DirectionalInertia]\nRetention90=.88\nRecovery180=9\n[Diagnostics]\nEnableTransitionCSV=1\n";
    auto c=readSettings(f.c_str());CHECK(std::filesystem::remove(f));
    CHECK(c.errors==3&&c.transitions&&c.dynamics.preset==Preset::Custom&&!c.dynamics.turns&&
          nearValue(c.dynamics.curve.entry,.12f)&&nearValue(c.dynamics.curve.release,.16f)&&
          nearValue(c.dynamics.curve.retention[1],.88f));
    std::puts("E3 scalar dynamics, safety, input space, presets and elapsed-time tests passed.");
}
