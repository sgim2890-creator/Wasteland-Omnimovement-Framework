#include "Core.h"
#include <cstdio>
#include <cstring>
using namespace wof;
#define TEST(x) do{if(!(x)){std::printf("E2 line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static bool closeTo(float a,float b){return std::abs(a-b)<.001f;}
static Snapshot input(Dir dir,float yaw=0){
    Snapshot s;
    s.actor=s.yaw=yaw;s.camera=8;s.stop=Stop::ok;s.ground=1;s.sprint=s.run=true;
    s.player=s.cell=1;s.ap=99;s.weapon=3;s.gun=5;
    if(dir!=None){
        s.right=std::round(std::sin(float(dir)*pi/4));s.forward=std::round(std::cos(float(dir)*pi/4));
    }
    s.move=resolve(s.right,s.forward,yaw);
    return s;
}
int main(){
    Settings cfg;cfg.mode=Backend::E2;
    Controller ctrl;
    auto run=[&](Snapshot s,float raw=100.f,float speed=100.f,float offset=0.f){
        Decision d=ctrl.update(s,cfg,false);
        Result r;
        float angle=wrap(s.move.angle-s.actor)+offset;
        observeE2Request(s,d,r,raw,cfg);
        adjust(s,d,r,speed,angle,cfg.mode);
        return r;
    };
    for(unsigned keys=0;keys<16;++keys){
        const float x=float(bool(keys&8))-float(bool(keys&4));
        const float y=float(bool(keys&1))-float(bool(keys&2));
        constexpr Dir expected[]={None,F,B,None,L,FL,BL,L,R,FR,BR,R,None,F,B,None};
        auto m=resolve(x,y,0);
        TEST(m.dir==expected[keys]);
        if(x||y){
            TEST(m.magnitude==1&&closeTo(std::hypot(m.unit.x,m.unit.y),1));
            TEST(closeTo(m.unit.x,x/std::hypot(x,y))&&closeTo(m.unit.y,y/std::hypot(x,y)));
            auto normalized=resolve(m.unit.x,m.unit.y,0);
            TEST(normalized.dir==m.dir&&closeTo(normalized.magnitude,1));
        }else TEST(!m.magnitude&&!m.unit.x&&!m.unit.y);
    }
    for(float bad:{nanf32,INFINITY,-INFINITY,1.1f}){
        TEST(resolve(bad,1,0).dir==None&&resolve(1,bad,0).dir==None);
        if(!std::isfinite(bad)){
            TEST(resolve(0,1,bad).dir==None);
            TEST(!run(input(FL),bad).applied&&!run(input(BR),100,bad).applied);
            TEST(!run(input(R),100,100,bad).applied);
        }
    }
    TEST(!run(input(None)).applied&&!run(input(F)).applied);
    TEST(!run(input(B),0).applied&&!run(input(B),100,0).applied);
    TEST(!run(input(BL),100,100,pi/4).applied&&!run(input(L),100,100,pi).applied);
    TEST(!run(input(BR),std::numeric_limits<float>::max()).applied);
    for(Dir dir:{B,BL,BR,L,R,FL,FR}){
        auto s=input(dir);
        auto result=run(s);
        TEST(result.applied&&!result.virt&&closeTo(result.after,dir==B?150.f:rearDiagonal(dir)?140.f:125.f));
        s.referenceCap=134;
        TEST(closeTo(run(s).after,134)&&!run(s,134).applied&&!run(s,145).applied);
        s.referenceCap=222;
        TEST(closeTo(run(s).after,dir==B?180.f:150.f));
        cfg.forwardDiagonals=false;
        TEST(run(s).applied==!frontDiagonal(dir));
        cfg.forwardDiagonals=true;cfg.backOnly=true;
        TEST(run(s).applied==(dir==B));cfg.backOnly=false;
        s.camera=0;TEST(!run(s).applied);s.camera=8;
        s.external=Yield::slide;TEST(!run(s).applied);s.external=Yield::none;
        s.ground=0;TEST(!run(s).applied);s.ground=1;
        s.vanilla=true;TEST(!run(s).applied);s.vanilla=false;
        s.run=false;TEST(!run(s).applied);s.run=true;
        s.sprint=false;TEST(!run(s).applied);s.sprint=true;
        for(int i=1;i<=int(Stop::stale);++i){s.stop=Stop(i);TEST(!run(s).applied);}
    }
    for(int hz:{30,60,120,165})for(int step:{-1,1}){
        ForwardResume resume;
        ForwardRequestLimit limit;
        auto old=input(F);
        old.vanilla=true;
        bool applied=false;
        int requests=0;
        for(int i=0;i<9*hz;++i){
            const Dir dir=Dir((8+step*(i/hz))%8);
            auto s=input(dir,wrap(4.f*i/hz));
            s.cameraPitch=i%2?pi/2:-pi/2;s.dt=1.f/hz;s.time=old.time+s.dt;
            s.vanilla=i<hz;
            limit.observe(s,old,true,140);
            if(resume.update(s,old,true,applied)){++requests;TEST(i==8*hz);}
            auto d=ctrl.update(s,cfg,false);Result r;
            float speed=i%2?98.f:140.f,angle=wrap(s.move.angle-s.actor);
            const float local=angle;
            observeE2Request(s,d,r,100,cfg);
            adjust(s,d,r,speed,angle,cfg.mode);
            TEST(r.applied==(dir!=F)&&local==angle&&!r.virt&&!d.virt);
            if(dir!=F)TEST(closeTo(speed,140));
            float second=10.f;
            observeE2Request(s,d,r,second,cfg);
            adjust(s,d,r,second,angle,cfg.mode);
            TEST(second==10&&r.controllerSpeed==100);
            old=s;applied=r.applied;
        }
        TEST(requests==1);
    }
    ForwardResume resume;
    auto f=input(F),b=input(B),idle=input(None);
    idle.time=1;f.time=1.1;
    TEST(!resume.update(idle,b,true,true)&&resume.update(f,idle,true,false));
    f.time=2;TEST(!resume.update(idle,b,true,true)&&!resume.update(f,idle,true,false));
    f.toggled=true;TEST(!resume.update(f,b,true,true));f.toggled=false;
    f.ap=0;TEST(!resume.update(f,b,true,true));f.ap=1;
    TEST(!resume.update(f,b,false,true));
    f.sprint=false;TEST(!resume.update(f,b,true,true));
    TEST(!ctrl.latched&&!ctrl.budget);
    std::puts("E2 axes, direction handoffs, speed limits, guards, releases and 30/60/120/165 Hz passed.");
}
