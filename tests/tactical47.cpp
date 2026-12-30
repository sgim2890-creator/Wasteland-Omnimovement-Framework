#include "TacticalSprint.h"
#include "MovementSpeed.h"
#include <iostream>
using namespace wof;
namespace {
#define CHECK(expr) do { if(!(expr)){std::cerr<<"tactical failure at "<<__LINE__<<": "<<#expr<<"\n";return 1;} } while(0)
constexpr U keys[]{1,9,8,10,2,6,4,5,0};
struct Input {
    TacticalSprint tactical{};
    intentbuf::InputBufferManager buffer{};
    Snapshot before{};
    Settings cfg{};
    double seconds=.01;
    float scale=.85f;
    Input(){
        cfg.speed.enabled=true;cfg.tactical.enabled=true;
        cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
        tick(false);
    }
    Snapshot next(bool held,Dir dir=F)const{
        Snapshot s;
        s.frame=before.frame+1;s.time=before.time+seconds;s.dt=float(seconds);s.gameDt=s.dt*scale;
        s.player=1;s.cell=2;s.form=3;s.clock.manager=4;s.clock.root=5;s.clock.loaded=6;
        s.e4.token.generation=7;s.ground=1;s.camera=8;s.actor=s.yaw=0;s.ap=60;
        s.stop=Stop::ok;s.weapon=3;s.gun=5;s.actions=6u|(5u<<14);
        s.e4.sync=s.e4.driven=s.e4.camera=s.e4.sprinting=s.graphDriven=0;
        s.forwardMode=cfg.forwardMode;s.sprint=held;s.run=true;
        s.buttons=keys[dir]|(held?16u:0u);
        auto xy=mappedAxes(s.buttons);s.right=xy.x;s.forward=xy.y;
        s.move=resolve(s.right,s.forward,s.yaw);
        if(held&&dir!=None)s.sector.session=before.sector.session?before.sector.session:s.frame;
        auto& v=s.speed;v.ready=true;v.gameplay="ok";v.modifier=1;v.encumbered=v.injured=0;
        return s;
    }
    TacticalSample send(Snapshot s,bool hot=false,bool repeat=false,bool same=true){
        bool edge=s.sprint&&(!before.sprint||repeat);
        if(edge)s.buttons|=32u;
        const ownership::Binding binding{s.player,s.clock.root,s.clock.manager,s.clock.loaded,s.e4.token.generation,1};
        tactical.update(s,before,same,cfg,edge,hot,buffer,binding);
        if(s.tactical.active&&buffer.get(tactical.intentKey()).live())
            buffer.consume(tactical.intentKey(),s.frame,binding);
        before=s;
        return s.tactical;
    }
    TacticalSample tick(bool held,Dir dir=F,bool hot=false){return send(next(held,dir),hot);}
    TacticalSample start(Dir dir=F){tick(true,dir);tick(false,dir);return tick(true,dir);}
};
void owned(Snapshot& s,bool retiring=false){
    s.e4.sprinting=1;s.vanilla=true;
    auto& token=s.e4.token;
    token.owner="WOF";token.id=2;token.proof=true;token.pending=retiring;
}
}

int main(){
    CHECK(!Settings{}.tactical.enabled);
    for(auto preset:{0,1,2,3}){
        for(int k=0;k<8;++k){
            Input x;x.cfg.speed.preset=preset;
            const auto d=Dir(k);
            auto a=x.start(d);
            CHECK(a.active&&a.remaining==4&&a.multiplier==1.8f);
            for(int j=0;j<24;++j)CHECK(x.tick(true,Dir((k+j)%8)).active);
            CHECK(x.before.tactical.blend==1);
            auto b=x.tick(false,d);
            CHECK(!b.active&&b.cooldown==5&&b.blend==0&&b.multiplier==1);
            CHECK(!x.start(d).active);
        }
    }
    // Exercise the real classifier + filter on a clean command. This tests
    // filter targets only, not final game displacement or engine AP behavior.
    for(float target:{560.f,635.f}){
        for(int k=0;k<8;++k){
            Input x;const Dir dir=Dir(k);
            x.cfg.speed.target[6]=target;
            x.cfg.speed.target[5]=target==560?470.f:525.f;
            x.cfg.speed.preset=target==560?1:2;
            x.cfg.tactical.duration=.35f;
            MovementSpeedController controller;
            CHECK(x.start(dir).active);
            for(int i=1;i<=64;++i){
                const Snapshot old=x.before;
                auto s=x.next(true,dir);
                if(dir==F)owned(s);
                x.send(s);
                auto& now=x.before;
                controller.update(now,old,{},true,x.cfg);
                float input=dir==F?410.f:225.f;
                Result r;r.controllerSpeed=input;
                applyUnified(now,r,input,now.move.angle);
                CHECK(now.speed.permitted&&r.unifiedWrite&&r.applied==(dir!=F));
                CHECK(input>=x.cfg.speed.target[5]&&input<=target);
                if(i==20)CHECK(input==target&&now.tactical.active);
                if(i==64)CHECK(input==x.cfg.speed.target[5]&&!now.tactical.active);
            }
        }
    }
    for(int fps:{60,120,165})for(float scale:{1.f,.85f}){
        Input x;x.seconds=1./fps;x.scale=scale;
        auto a=x.start(B);
        const double dt=double(x.before.gameDt);
        const double start=x.before.time;
        int n=0;
        while(a.active&&n<fps*6){
            Snapshot s=x.next(true,B);
            s.godMode=1;s.ap=0;s.debit=0;
            a=x.send(s);++n;
        }
        CHECK(!a.active&&n*dt>=4.-1e-6&&n*dt<4.+dt+1e-6);
        CHECK(std::abs((x.before.time-start)*scale-4.)<dt+1e-6);
        CHECK(a.cooldown>4.9f&&a.blend>.8f&&a.multiplier==1);
        while(a.cooldown>0&&n<fps*12){
            Snapshot s=x.next(true,B);s.e4.apResult="FreeCost";
            a=x.send(s,false,true);CHECK(!a.active);++n;
        }
        CHECK(n*dt>=9.-1e-6&&n*dt<9.+dt+1e-6&&a.cooldown==0&&a.blend==0);
        CHECK(!x.tick(false).active&&x.start().active);
    }
    for(const int interval:{299,300,301,325}){
        Input x;x.seconds=.001;
        CHECK(!x.tick(true).active);
        for(int i=1;i<interval;++i)CHECK(!x.tick(false).active);
        CHECK(x.tick(true).active==(interval<=300));
    }
    {
        Input x;
        CHECK(!x.tick(true).active);
        for(int k=0;k<80;++k)CHECK(!x.send(x.next(true),false,true).active);
        x.cfg.tactical.activation=1;x.cfg.tactical.hotkey=70;x.cfg.tactical.duration=.05f;
        x.cfg.tactical.cooldown=.05f;
        CHECK(x.tick(true,F,true).active);
        for(int k=0;k<90;++k)x.tick(true,F,true);
        CHECK(!x.before.tactical.active&&x.before.tactical.cooldown==0);
        CHECK(!x.tick(true).active&&x.tick(true,F,true).active);
    }
    {
        Input x;
        x.cfg.tactical.activation=1;x.cfg.tactical.hotkey=70;
        CHECK(!x.tick(false,F,true).active);
        CHECK(!x.tick(true,F,true).active);
        CHECK(!x.tick(true).active);
        auto s=x.next(true);owned(s);
        CHECK(x.send(s,true).active);
    }
    // First and second mapped edges can be one frame ahead of the E2 grant.
    for(Dir d:{L,R,B}){
        Input x;
        auto s=x.next(true,d);s.toggled=true;CHECK(!x.send(s).active);
        x.tick(true,d);x.tick(false,d);
        s=x.next(true,d);s.toggled=true;
        CHECK(!x.send(s).active);
        CHECK(x.tick(true,d).active);
    }
    {
        Input x;
        x.tick(true);auto s=x.next(false);owned(s,true);x.send(s);
        s=x.next(true);owned(s,true);CHECK(!x.send(s).active);
        for(int i=0;i<15;++i){
            s=x.next(true);owned(s,true);CHECK(!x.send(s).active);
        }
        CHECK(x.tick(true).active);
        s=x.next(true);owned(s);s.vanilla=false;CHECK(x.send(s).active);
        s=x.next(true);owned(s);CHECK(x.send(s).active);
        s=x.next(true,FR);owned(s,true);CHECK(x.send(s).active);
        CHECK(x.tick(true,FR).active);
        s=x.next(true);s.vanilla=true;s.e4.sprinting=1;
        CHECK(!x.send(s).active);
    }
    {
        Input x;
        x.tick(true);auto s=x.next(false);owned(s,true);x.send(s);
        for(int i=0;i<45;++i){
            s=x.next(true);owned(s,true);CHECK(!x.send(s).active);
        }
        CHECK(!x.tick(true).active); // stale transition cannot start tactical
    }
    {
        Input x;x.cfg.dynamics.enabled=false;x.cfg.tactical.duration=.04f;
        CHECK(x.start().blend==1);
        for(int i=0;i<5;++i)x.tick(true);
        CHECK(!x.before.tactical.active&&x.before.tactical.blend==0);
        const float cooldown=x.before.tactical.cooldown;
        for(int i=0;i<20;++i){
            auto s=x.next(false);s.stop=Stop::menu;
            CHECK(x.send(s).cooldown==cooldown);
        }
    }
    for(int cause=0;cause<24;++cause){
        Input x;CHECK(x.start().active);x.tick(true);
        auto s=x.next(true);
        switch(cause){
        case 0:s.ap=s.debit=1;break;
        case 1:s.ap=0;break;
        case 2:s.e4.primary=true;break;
        case 3:s.secondaryHeld=true;break;
        case 4:s.actions=6u|(4u<<14);break;
        case 5:s.form++;break;
        case 6:s.weapon=0;break;
        case 7:s.external=Yield::slide;break;
        case 8:s.external=Yield::traversal;break;
        case 9:s.stop=Stop::controls;break;
        case 10:s.stop=Stop::menu;break;
        case 11:s.stop=Stop::loading;break;
        case 12:s.camera=0;break;
        case 13:s.clock.manager++;break;
        case 14:s=x.next(true,None);break;
        case 15:s=x.next(false);break;
        case 16:s.gameDt=nanf32;break;
        case 17:s.ground=0;break;
        case 18:s.e4.token.generation++;break;
        case 19:s.sector.session++;break;
        case 20:s.speed.ready=false;break;
        case 21:s.graphDriven=1;break;
        case 22:s.speed.injured=1;break;
        case 23:break;
        }
        auto b=x.send(s,false,false,cause!=23);
        CHECK(!b.active&&b.blend==0&&b.multiplier==1&&b.cooldown==5);
    }
    {
        Input x;x.cfg.enabled=false;
        CHECK(!x.start().active);
        x.cfg.enabled=true;
        CHECK(!x.tick(true).active);
        x.tick(false);CHECK(x.start().active);
        x.cfg.tactical.enabled=false;CHECK(!x.tick(true).active);
        x.cfg.tactical.enabled=true;CHECK(!x.tick(true).active);
    }
    {
        Input x;CHECK(x.start().active);
        auto next=x.cfg;next.log=!x.cfg.log;
        x.tactical.reconfigure(x.cfg,next);x.cfg=next;
        CHECK(x.tick(true).active);
        next.enabled=false;x.tactical.reconfigure(x.cfg,next);x.cfg=next;
        CHECK(x.tick(true).cooldown==5);
        next.enabled=true;x.tactical.reconfigure(x.cfg,next);x.cfg=next;
        CHECK(!x.start().active&&x.before.tactical.cooldown>4.9f);
    }
    {
        Input x;auto next=x.cfg;next.tactical.activation=1;next.tactical.hotkey=67;
        x.tactical.reconfigure(x.cfg,next);x.cfg=next;
        CHECK(!x.tick(true,F,true).active);
        CHECK(!x.tick(true,F,true).active);
        x.tick(true,F,false);CHECK(x.tick(true,F,true).active);
    }
    std::cout<<"tactical47: mapped edges, 8-way, native transfer, AP, controls, 60/120/165 FPS passed\n";
}
