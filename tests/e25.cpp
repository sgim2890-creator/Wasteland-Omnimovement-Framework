#include "Telemetry.h"
#include <cstdio>
using namespace wof;
#define REQUIRE(x) do{if(!(x)){std::printf("E2.5 line %d: %s\n",__LINE__,#x);return 1;}}while(0)
namespace {
Snapshot forward(){
    Snapshot s;s.player=s.cell=1;s.form=0xA1;s.weapon=3;s.ap=80;
    s.actor=s.yaw=0;s.camera=8;s.stop=Stop::ok;s.ground=1;s.pos={0,0,0};
    s.sprint=s.run=s.vanilla=true;s.buttons=17;s.forward=1;s.move=resolve(0,1,0);
    return s;
}
Result command(){
    Result r;r.seen=true;r.controllerSpeed=500;return r;
}
void tick(Telemetry& m,Snapshot& s,double dt,double velocity=320,bool collect=true){
    const auto r=command();s.time+=dt;s.pos.y+=float(velocity*dt);
    m.input(s,r);m.sample(s,r,1,true,collect);
}
}
int main(){
    for(int hz:{30,60,90,120,144,165,0}){
        Telemetry m;auto s=forward();
        for(int i=0;s.time<3.3;i++){
            double dt=hz?1./hz:i%5==0?.036:i%3==0?.008:.013;
            s.time+=dt;s.pos.y=float(320*s.time);s.frame++;
            auto r=command();m.input(s,r);
            if(!m.pointSegment||s.time-m.point.time>=.05)m.sample(s,r,1,true,true);
            if(s.time<2.5)REQUIRE(!m.reference.valid());
        }
        REQUIRE(m.reference.valid()&&std::abs(m.reference.speed-320)<.01);
        REQUIRE(m.reference.form==s.form&&m.reference.acceptedSamples>=16);
        for(double x:m.rolling)REQUIRE(std::abs(x-320)<.01);
        REQUIRE(!m.mixed&&m.mask==1&&m.stable>2);
        s.time+=61;tick(m,s,.01);
        REQUIRE(!m.reference.valid()&&!std::isfinite(m.rolling[0]));
    }
    for(int scenario=0;scenario<8;++scenario){
        auto s=forward();Telemetry m;
        for(int i=0;i<85;++i){
            if(scenario==1)s.pos.z+=.1f;
            if(scenario==2)s.yaw+=.015f;
            if(scenario==3)s.stop=Stop::air;
            if(scenario==4)s.vanilla=false;
            if(scenario==5)s.camera=0;
            if(scenario==6)s.external=Yield::slide;
            tick(m,s,.05,scenario==0&&i%10==0?0:320,scenario!=7);
        }
        REQUIRE(!m.reference.valid());
    }
    Telemetry m;auto s=forward();
    for(int i=0;i<60;++i)tick(m,s,.05);
    REQUIRE(m.reference.valid());
    tick(m,s,.0001);REQUIRE(!std::isfinite(m.rolling[0]));
    tick(m,s,.5);REQUIRE(m.stable==0&&!std::isfinite(m.rolling[2]));
    s.stop=Stop::menu;tick(m,s,.05);REQUIRE(!m.reference.valid());
    // A single anomalous 250 ms block cannot certify a reference, or disappear
    // from the observed history. No speed values are clipped.
    m={};s=forward();
    for(int i=0;i<51;++i)tick(m,s,.05,i>45?840:320);
    REQUIRE(!m.reference.valid()&&m.rolling[0]>839&&m.rolling[2]>500);
    auto r=command();s.time+=.05;s.pos.y+=16;s.sprint=false;
    m.input(s,r);m.sample(s,r,2,true,true);REQUIRE(m.mixed==7);
    s=forward();auto aim=s;
    aim.form=0;aim.gun=6;aim.stop=Stop::otherCamera;aim.guard="zoomAnimationADS";
    aim.buttons=273;aim.ap=nanf32;
    auto first=s;first.stop=Stop::cell;first.vanilla=false;
    auto normal=first;normal.stop=Stop::ok;
    AimResume restore;
    REQUIRE(!restore.update(aim,s,true)&&!restore.update(aim,aim,true));
    REQUIRE(!restore.update(first,aim,true)&&restore.update(normal,first,true));
    REQUIRE(!restore.update(normal,normal,true));
    for(int i=0;i<10;++i){
        auto block=normal;restore={};REQUIRE(!restore.update(aim,s,true));
        if(i==0)block.sprint=false;
        if(i==1)block.cell=3;
        if(i==2)block.toggled=true;
        if(i==3)block.weapon=0;
        if(i==4)block.form=0x22;
        if(i==5)block.camera=0;
        if(i==6)block.ap=0;
        if(i==7)block.stop=Stop::combat;
        if(i==8)block.buttons=273;
        REQUIRE(!restore.update(block,aim,i!=9)&&!restore.update(normal,block,true));
    }
    Settings cfg;cfg.mode=Backend::E2;
    for(Dir dir:{FR,R,BR,B,BL,L,FL}){
        auto q=normal;q.referenceCap=420;
        const float angle=float(dir)*pi/4;
        q.forward=std::round(std::cos(angle));q.right=std::round(std::sin(angle));
        q.move=resolve(q.right,q.forward,0);
        cfg.multiplier[dir]=1.02f;
        Decision d;Result x;
        observeE2Request(q,d,x,320,cfg);
        REQUIRE(d.extend&&std::abs(d.target-428.4f)<.01f&&!d.virt);
        cfg.normalization=false;x={};observeE2Request(q,d,x,320,cfg);
        REQUIRE(d.target==420&&x.speedMultiplier==1);
        cfg.normalization=true;q.referenceCap=nanf32;x={};observeE2Request(q,d,x,320,cfg);
        REQUIRE(x.speedMultiplier==1&&d.extend);
        q.referenceCap=420;x={};observeE2Request(q,d,x,420,cfg);REQUIRE(!d.extend);
        cfg.multiplier[dir]=nanf32;observeE2Request(q,d,x,320,cfg);REQUIRE(!d.extend);
    }
    auto rear=normal;rear.forward=-1;rear.move=resolve(0,-1,0);
    auto overlap=normal;overlap.buttons=29;overlap.time=.1;
    ForwardResume resume;
    REQUIRE(!resume.update(overlap,rear,true,true));
    normal.time=.13;REQUIRE(resume.update(normal,overlap,true,false));
    REQUIRE(!resume.update(normal,normal,true,false));
    auto native=normal;native.vanilla=true;
    auto diagonal=native;diagonal.move=resolve(1,1,0);
    REQUIRE(!resume.update(native,diagonal,true,false));
    normal.time=.18;REQUIRE(resume.update(normal,native,true,false));
    REQUIRE(!resume.update(normal,normal,true,false));
    native.time=1;REQUIRE(!resume.update(native,diagonal,true,false));
    normal.time=1.2;REQUIRE(!resume.update(normal,native,true,false));
    for(float ap:{0.f,-1.f,nanf32,INFINITY}){
        normal.ap=ap;
        REQUIRE(apBlocked(normal,Backend::E2)&&!apBlocked(normal,Backend::E1));
        native.ap=ap;REQUIRE(!apBlocked(native,Backend::E2));
    }
    auto step=forward();step.vanilla=false;step.move=resolve(-1,0,0);step.gun=0;
    step.zk=true;
    Result low;Decision boost;
    cfg={};cfg.mode=Backend::E2;float damped=23.579f,angle=-pi/2;
    observeE2Request(step,boost,low,349.18f,cfg);
    adjust(step,boost,low,damped,angle,cfg.mode);
    REQUIRE(!low.applied&&damped==23.579f&&!std::strcmp(low.failure,"lowFilterOutput"));
    low={};damped=349.18f;observeE2Request(step,boost,low,349.18f,cfg);
    adjust(step,boost,low,damped,angle,cfg.mode);
    REQUIRE(low.applied);
    std::puts("E2.5 timing, reference, invalidation, one-shot return and normalization passed.");
}
