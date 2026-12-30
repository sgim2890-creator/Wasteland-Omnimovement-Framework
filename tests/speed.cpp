#include "Inertia.h"
#include "MovementSpeed.h"
#include <cstdio>
#include <iostream>

// Pure snapshots and filter arguments only. None of the assertions certify
// actual coordinate speed, playback rate, AP cost or an in-game animation.
using namespace wof;
namespace {
#define CHECK(x) do { if(!(x)){std::printf("Speed failure L%d: %s\n",__LINE__,#x);return 1;} } while(0)
constexpr U key[]{1,9,8,10,2,6,4,5};
bool near(float x,float y){return std::isfinite(x)&&std::abs(x-y)<.001f;}
Settings settings(){
    Settings c;
    c.speed.enabled=true;c.mode=Backend::E2;c.forwardMode=ForwardMode::FullWOFForward;
    c.animation=AnimationMode::OwnedSprintDirectional;c.diagonalPose=true;
    return c;
}
Snapshot sample(Pace pace,Dir d){
    Snapshot s;
    s.frame=60;s.time=1;s.gameDt=s.dt=1.f/60;s.player=1;s.cell=2;s.form=3;
    s.camera=8;s.stop=Stop::ok;s.ground=1;s.weapon=3;s.gun=5;s.ap=20;
    s.yaw=s.actor=.6f;s.pos={0,0,0};s.actions=(3u<<1)|(5u<<14);
    s.forwardMode=ForwardMode::FullWOFForward;
    s.e4.mode=AnimationMode::OwnedSprintDirectional;s.e4.weaponType=9;
    s.e4.camera=s.e4.sprinting=s.e4.sync=s.e4.driven=0;
    s.e4.token.generation=7;s.graphDriven=0;s.graphSprint=0;
    s.pose.graphKey=1;s.pose.graph=0;s.pose.names=true;
    s.speed.gameplay="ok";s.speed.ready=true;s.speed.modifier=1;
    s.speed.injured=s.speed.encumbered=0;
    s.run=pace!=Pace::Walk;s.sprint=pace==Pace::Sprint;
    s.buttons=(d==None?0u:key[d])|(s.sprint?16u:0u);
    const Vec v=mappedAxes(s.buttons);
    s.right=v.x;s.forward=v.y;s.move=resolve(v.x,v.y,s.yaw);
    if(pace==Pace::Crouch){s.actions|=0x800;s.stop=Stop::stance;s.guard="actorStance";}
    if(pace==Pace::ADS){
        s.gun=6;s.actions=(3u<<1)|(6u<<14);s.stop=Stop::combat;s.guard="aim";
        s.secondaryHeld=true;s.buttons|=256;
    }
    s.motion.enabled=true;
    s.motion.phase=s.sprint?Phase::Cruise:Phase::Idle;
    s.motion.entry=s.sprint?1.f:0.f;
    return s;
}
void classify(Snapshot& s,const Settings& cfg){
    auto old=s;--old.frame;old.time-=s.dt;
    MovementSpeedController controller;
    controller.update(s,old,{},true,cfg);
}
Result filter(const Snapshot& s,float input,float& out){
    Result r;r.controllerSpeed=input;
    applyUnified(s,r,out,wrap(s.move.angle-s.actor));
    return r;
}

int modes(){
    auto cfg=settings();
    for(Dir d:{FR,R,BR,B,BL,L,FL}){
        auto s=sample(Pace::Sprint,d);classify(s,cfg);
        s.pose.pending=true;s.pose.graph=48;s.pose.cause="reverseHeading";
        float out=337.25f;
        auto blocked=filter(s,out,out);
        CHECK(!blocked.unifiedWrite&&near(out,337.25f)&&!std::strcmp(blocked.speedSkip,"reverseHeading"));
        s.pose.graph=0;
        CHECK(filter(s,out,out).unifiedWrite&&near(out,525));
    }
    for(Dir d:{F,FR,R,BR,B,BL,L,FL}){
        for(Pace pace:{Pace::Walk,Pace::Crouch,Pace::ADS,Pace::Run,Pace::Sprint}){
            auto s=sample(pace,d);
            classify(s,cfg);
            const float expected=cfg.speed.target[int(pace)];
            CHECK(s.speed.state==pace&&s.speed.permitted&&near(s.speed.target,expected));
            CHECK(s.speed.virtualRun==(pace==Pace::Sprint));
            float out=pace==Pace::Sprint?337.25f:expected*.85f;
            const auto r=filter(s,out,out);
            CHECK(r.unifiedWrite&&near(out,expected)&&near(r.after,out));
            CHECK(r.applied==(pace==Pace::Sprint)&&!r.virt);
            CHECK(s.move.dir==d&&near(s.ap,20)&&s.debit==0);
        }
    }
    auto idle=sample(Pace::Sprint,None);
    classify(idle,cfg);
    CHECK(!idle.speed.permitted&&idle.speed.state!=Pace::Sprint);
    // A held sprint key must not turn active aim or stealth into a sprint.
    for(auto p:{Pace::ADS,Pace::Crouch}){
        auto s=sample(p,FR);s.sprint=true;s.buttons|=16;
        classify(s,cfg);
        CHECK(!s.speed.virtualRun&&!s.speed.native&&s.speed.state==p);
    }
    auto zoom=sample(Pace::ADS,BR);
    zoom.stop=Stop::otherCamera;zoom.guard="zoomAnimationADS";
    classify(zoom,cfg);
    CHECK(zoom.speed.permitted&&zoom.speed.ads&&!zoom.speed.virtualRun&&near(zoom.speed.target,205));
    for(auto selection:{SpeedOptions::Combined::Lower,SpeedOptions::Combined::Crouch,
                         SpeedOptions::Combined::ADS}){
        auto s=sample(Pace::ADS,L);
        s.actions|=0x800;s.stop=Stop::stance;s.guard="actorStance";
        cfg.speed.combined=selection;
        classify(s,cfg);
        CHECK(s.speed.ads&&s.speed.crouch&&!s.speed.virtualRun);
        CHECK(near(s.speed.target,selection==SpeedOptions::Combined::ADS?205.f:160.f));
    }
    auto native=sample(Pace::Sprint,F);
    native.vanilla=true;native.e4.sprinting=1;
    native.e4.token.id=123;native.e4.token.proof=true;native.e4.token.owner="WOF";
    for(int condition=0;condition<6;++condition){
        auto s=native;
        switch(condition){
            case 1:s.e4.token.owner="Vanilla";break;
            case 2:s.e4.token.pending=true;break;
            case 3:s.e4.token.proof=false;break;
            case 4:s.pose.graph=48;break;
            case 5:s.sprint=false;break;
        }
        classify(s,cfg);
        float out=433;
        const auto r=filter(s,out,out);
        CHECK(s.speed.native==(condition==0)&&r.unifiedWrite==(condition==0));
        CHECK(!s.speed.virtualRun&&!r.applied&&near(out,condition==0?525.f:433.f));
    }
    return 0;
}

int safeguards(){
    // No setting, status or external action may accidentally create authority.
    for(int gate=0;gate<24;++gate){
        auto cfg=settings();
        auto s=sample(Pace::Sprint,R);
        switch(gate){
            case 0:cfg.speed.enabled=false;break;
            case 1:cfg.mode=Backend::Observe;break;
            case 2:cfg.enabled=false;break;
            case 3:s.camera=0;break;
            case 4:s.ground=0;s.stop=Stop::air;break;
            case 5:s.stop=Stop::menu;break;
            case 6:s.stop=Stop::loading;break;
            case 7:s.external=Yield::slide;break;
            case 8:s.external=Yield::traversal;break;
            case 9:s.speed.ready=false;break;
            case 10:s.speed.injured=1;break;
            case 11:s.speed.encumbered=1;break;
            case 12:s.speed.modifier=nanf32;break;
            case 13:s.speed.modifier=0;break;
            case 14:s.gun=4;s.actions=(3u<<1)|(4u<<14);s.stop=Stop::combat;break;
            case 15:s.e4.driven=1;break;
            case 16:s.graphDriven=1;break;
            case 17:s.stop=Stop::controls;break;
            case 18:s.stop=Stop::actor;break;
            case 19:s.stop=Stop::invalid;break;
            case 20:cfg.forwardMode=ForwardMode::Legacy;break;
            case 21:s.stop=Stop::otherCamera;break;
            case 22:s.player=0;break;
            case 23:s.vanilla=true;s.e4.sprinting=1;break;
        }
        classify(s,cfg);
        float out=337.25f;
        auto r=filter(s,out,out);
        if(s.speed.permitted||r.unifiedWrite)std::printf("guard %d (%s)\n",gate,s.speed.reject);
        CHECK(!s.speed.permitted&&!r.unifiedWrite&&near(out,337.25f));
    }
    const auto cfg=settings();
    for(int god:{-1,0,1}){
        auto s=sample(Pace::Sprint,B);s.ap=0;s.godMode=god;
        classify(s,cfg);
        CHECK(s.speed.virtualRun==(god==1)&&s.ap==0&&s.debit==0);
    }
    auto exhausted=sample(Pace::Sprint,FR);
    exhausted.stop=Stop::exhausted;exhausted.ap=0;
    classify(exhausted,cfg);
    float normal=337.25f;
    const auto walkBack=filter(exhausted,normal,normal);
    CHECK(!walkBack.applied&&!exhausted.speed.virtualRun&&normal<=350.f);
    auto s=sample(Pace::Sprint,FL);
    classify(s,cfg);
    CHECK(s.speed.permitted);
    for(float bad:{nanf32,0.f,-1.f,std::numeric_limits<float>::infinity()}){
        float out=337.25f;
        CHECK(!filter(s,bad,out).unifiedWrite&&near(out,337.25f));
        out=bad;
        CHECK(!filter(s,337.25f,out).unifiedWrite);
    }
    for(float angle:{nanf32,pi/2,pi}){
        Result r;r.controllerSpeed=337.25f;
        float out=r.controllerSpeed;
        applyUnified(s,r,out,angle);
        CHECK(!r.unifiedWrite&&near(out,337.25f));
    }
    struct Veto {float raw,output;const char* reason;};
    for(auto gate:{Veto{337.25f,1,"lowFilterOutput"},Veto{100,100,"restrictedRequest"},
                   Veto{337.25f,380,"externalSpeed"},Veto{600,600,"engineAhead"}}){
        float out=gate.output;
        const auto r=filter(s,gate.raw,out);
        CHECK(!r.unifiedWrite&&near(out,gate.output)&&!std::strcmp(r.speedSkip,gate.reason));
    }
    float damped=125;
    auto once=filter(s,250,damped);
    CHECK(once.unifiedWrite&&near(damped,262.5f));
    applyUnified(s,once,damped,wrap(s.move.angle-s.actor));
    CHECK(near(damped,262.5f)&&near(once.before,125));
    return 0;
}

int calibration(){
    // A synthetic linear response can reveal a wall/simulation clock mix-up.
    // The samples use the previous filtered command, never this tick's target.
    for(bool adapt:{false,true})for(float response:{.84f,.95f,1.17f}){
        auto c=settings();
        c.speed.calibration=true;c.speed.adaptive=adapt;
        MovementSpeedController controller;
        auto old=sample(Pace::Run,R);
        Result prior{};
        for(int i=0;i<300;++i){
            auto s=sample(Pace::Run,R);
            s.dt=i%2==0?.014f:.020f;s.gameDt=.85f*s.dt;
            s.time=old.time+s.dt;s.frame=old.frame+1;
            const float velocity=i?prior.after*response:0;
            s.pos.x=old.pos.x+velocity*s.gameDt*s.move.unit.x;
            s.pos.y=old.pos.y+velocity*s.gameDt*s.move.unit.y;
            controller.update(s,old,prior,true,c);
            CHECK(s.speed.permitted&&std::abs(s.speed.sim-velocity)<.02f);
            CHECK(std::abs(s.speed.wall-.85f*velocity)<.02f);
            CHECK(std::abs(s.speed.lateral-velocity)<.02f&&std::abs(s.speed.longitudinal)<.02f);
            if(!adapt||s.speed.blocks<4)CHECK(near(s.speed.correction,1));
            CHECK(std::abs(s.speed.correction-old.speed.correction)<=.0801f*s.gameDt);
            float out=280;
            prior=filter(s,out,out);
            CHECK(prior.unifiedWrite&&!prior.applied);
            old=s;
        }
        const float expected=std::clamp(1.f/response,.90f,1.12f);
        CHECK(old.speed.blocks==4&&near(old.speed.estimate,expected));
        CHECK(near(old.speed.correction,adapt?expected:1.f));
        for(int hazard=0;hazard<8;++hazard){
            auto branch=controller;auto last=prior;
            auto s=sample(Pace::Run,R);
            s.frame=old.frame+1;s.time=old.time+s.dt;s.pos=old.pos;
            s.pos.x+=350*s.dt*s.move.unit.x;s.pos.y+=350*s.dt*s.move.unit.y;
            switch(hazard){
                case 0:s.pos=old.pos;break; // no displacement
                case 1:s.pos.z+=3;break;
                case 2:s.yaw+=.2f;break;
                case 3:last.before*=.75f;break;
                case 4:s.pos.x+=1000;break;
                case 5:s.form++;break;
                case 6:s.pos.x=old.pos.x;s.pos.y=old.pos.y+350*s.gameDt;break;
                case 7:s.gameDt*=.5f;break;
            }
            branch.update(s,old,last,true,c);
            CHECK(!s.speed.eligible&&s.speed.blocks==0&&near(s.speed.correction,1));
            if(hazard==0||hazard==6)CHECK(s.speed.collision==1);
            if(hazard==4)CHECK(!std::isfinite(s.speed.sim));
        }
    }
    return 0;
}

int scaling(){
    auto cfg=settings();
    cfg.speed.direction[BR]=.9f;
    cfg.speed.target[int(Pace::Run)]=360;
    for(float magnitude:{.1f,.25f,.5f,.9f,1.f}){
        auto s=sample(Pace::Run,BR);
        s.buttons=0;s.right=magnitude/std::sqrt(2.f);s.forward=-s.right;
        s.move=resolve(s.right,s.forward,s.yaw);
        s.speed.modifier=1.1f;
        classify(s,cfg);
        const float expected=360.f*.9f*1.1f*magnitude;
        CHECK(s.speed.permitted&&near(s.speed.target,expected));
        float out=300*magnitude;
        CHECK(filter(s,out,out).unifiedWrite&&near(out,expected));
    }
    for(int invalid=0;invalid<8;++invalid){
        auto c=cfg;
        auto s=sample(Pace::Run,BR);
        switch(invalid){
            case 0:c.speed.direction[BR]=1.16f;break;
            case 1:c.speed.direction[BR]=.84f;break;
            case 2:c.speed.target[int(Pace::Run)]=nanf32;break;
            case 3:s.move.angle=nanf32;break;
            case 4:s.move.magnitude=1.01f;break;
            case 5:s.buttons=key[R];break;
            case 6:s.gameDt=0;break;
            case 7:s.gameDt=nanf32;break;
        }
        classify(s,c);
        CHECK(!s.speed.permitted);
    }
    return 0;
}

int releaseHandoff(){
    for(int fps:{60,120,165}){
        const auto cfg=settings();
        MovementSpeedController controller;
        Inertia inertia;
        Snapshot old=sample(Pace::Run,F);
        Result last{};
        bool tail=false;
        for(int i=0;i<=fps;++i){
            const bool held=i<fps/2;
            const bool engine=i>=4&&i<fps/2+2;
            auto s=sample(held?Pace::Sprint:Pace::Run,F);
            s.frame=old.frame+1;s.time=old.time+1./fps;s.dt=s.gameDt=1.f/fps;
            s.vanilla=engine;s.e4.sprinting=engine||i==fps/2+2;
            if(engine){
                s.e4.token.id=8;s.e4.token.proof=true;
                s.e4.token.owner="WOF";s.e4.token.pending=!held;
            }
            inertia.update(s,old,last,true,cfg);
            controller.update(s,old,last,true,cfg);
            float out=engine?433.f:337.f;
            last=filter(s,out,out);
            if(engine&&held)CHECK(!last.applied&&last.unifiedWrite);
            if(!held&&(engine||s.e4.sprinting))CHECK(!last.unifiedWrite&&!last.applied);
            if(s.speed.tail){CHECK(!held&&!engine&&out>350&&out<525);tail=true;}
            if(i==fps)CHECK(near(out,350)&&!s.speed.tail);
            old=s;
        }
        CHECK(tail);
    }
    return 0;
}

int timing(){
    // Drive both clocks independently. Entry/turn/release follow real time.
    for(int fps:{30,60,90,120,144,165}){
        const auto cfg=settings();
        MovementSpeedController controller;
        Inertia inertia;
        Snapshot prior=sample(Pace::Run,R);
        Result last{};
        const double dt=1./fps;
        for(int i=0;i<=fps;++i){
            const double t=i*dt;
            auto s=sample(t<.55?Pace::Sprint:Pace::Run,t<.25?R:L);
            s.time=prior.time+dt;s.frame=prior.frame+1;
            s.dt=float(dt);s.gameDt=float(.85*dt);
            inertia.update(s,prior,last,true,cfg);
            controller.update(s,prior,last,true,cfg);
            float out=337.25f;
            last=filter(s,out,out);
            CHECK(std::isfinite(out)&&out>0&&out<=525.001f);
            if(t>=.12&&t<.25)CHECK(near(out,525));
            if(s.motion.edge)CHECK(near(s.motion.angle,180)&&s.motion.entry==1&&out<525);
            if(t>=.45&&t<.55)CHECK(near(out,525));
            if(t>=.75)CHECK(near(out,350)&&s.speed.state==Pace::Run);
            prior=s;
        }
    }
    return 0;
}

int directional(){
    auto c=settings();
    c.speed.rearMode=1;
    for(Dir d:{F,FR,R,BR,B,BL,L,FL}){
        const float k=d==B?.8f:rearDiagonal(d)?.9f:1.f;
        for(Pace pace:{Pace::Walk,Pace::ADS,Pace::Crouch,Pace::Run,Pace::Sprint,Pace::TacticalSprint}){
            const bool tactical=pace==Pace::TacticalSprint;
            auto s=sample(tactical?Pace::Sprint:pace,d);
            s.tactical.active=tactical;s.tactical.blend=tactical?1.f:0.f;
            classify(s,c);
            const bool fast=pace==Pace::Run||pace==Pace::Sprint||tactical;
            const float goal=c.speed.target[int(pace)]*(fast?k:1.f);
            CHECK(s.speed.permitted&&near(s.speed.target,goal)&&near(s.speed.command,goal));
            float out=goal*.85f;
            const auto r=filter(s,out,out);
            CHECK(r.unifiedWrite&&near(out,goal)&&s.move.dir==d&&s.ap==20&&s.debit==0);
        }
    }
    // No time filter, no quantisation when crossing an octant. Test
    // different actor and camera headings and both sides of the pi seam.
    for(float actor:{-3.13f,.37f,3.13f}){
        float old=1;
        for(int i=0;i<=1800;++i){
            const float angle=i*(pi/1800);
            float right=0;
            for(float sign:{1.f,-1.f}){
                auto s=sample(Pace::Run,F);s.actor=actor;
                s.yaw=wrap(actor+sign*angle);
                s.move=resolve(0,1,s.yaw);
                classify(s,c);
                const float v=s.speed.dir;
                CHECK(s.speed.permitted&&v>=.79999f&&v<=1.00001f);
                if(i<=900)CHECK(near(v,1));
                if(i==1350)CHECK(near(v,.90f));
                if(i==1800)CHECK(near(v,.8f));
                CHECK(v<=old+.00001f&&std::abs(old-v)<.0004f);
                if(sign>0)right=v;else CHECK(near(v,right));
            }
            old=right;
        }
    }
    // An explicit gait profile replaces rear/side slots exactly once,
    // even if the old directional bank still has non-unity multipliers.
    c.speed.wideDirections=true;
    c.speed.direction[B]=.6f;c.speed.direction[F]=1.1f;c.speed.direction[R]=.8f;
    c.speed.target[4]=360;c.speed.target[5]=500;c.speed.target[6]=640;
    c.speed.rearRun=.7f;c.speed.rearSprint=.8f;c.speed.rearTactical=.95f;c.speed.side=.75f;
    for(int mode:{0,1,2}){
        c.speed.rearMode=mode;
        for(Dir d:{F,R,B}){
            auto s=sample(Pace::Run,d);
            classify(s,c);
            const float k=mode==0?c.speed.direction[d]:mode==2?1.f:d==R?.75f:d==F?1.1f:.7f;
            CHECK(s.speed.permitted&&near(s.speed.command,360*k));
        }
        auto ads=sample(Pace::ADS,B);classify(ads,c);
        CHECK(near(ads.speed.command,205*.6f));
    }
    c.speed.rearMode=1;
    for(int i=0;i<=16;++i){
        const float t=i/16.f;
        for(bool active:{true,false}){
            auto s=sample(Pace::Sprint,B);
            s.tactical.active=active;s.tactical.blend=t;
            classify(s,c);
            CHECK(s.speed.permitted&&near(s.speed.base,252));
            CHECK(near(s.speed.command,std::lerp(400.f,608.f,t)));
        }
        auto ramp=sample(Pace::Sprint,B);ramp.motion.amount=t;
        classify(ramp,c);
        CHECK(near(ramp.speed.command,std::lerp(252.f,400.f,t)));
    }
    c.speed.smoothRear=false;
    auto stick=sample(Pace::Run,BR);
    stick.buttons=0;stick.move=resolve(.6f,-.8f,stick.yaw);
    classify(stick,c);CHECK(near(stick.speed.dir,.9f));
    for(float invalid:{.49f,1.21f,nanf32,std::numeric_limits<float>::infinity()}){
        c.speed.rearRun=invalid;
        auto s=sample(Pace::Run,B);classify(s,c);CHECK(!s.speed.permitted);
    }
    c.speed.rearRun=1.2f;c.speed.rearSprint=.5f;
    auto slow=sample(Pace::Sprint,B);classify(slow,c);float raw=300;
    CHECK(filter(slow,raw,raw).unifiedWrite&&near(raw,250));
    // A requested reduction gives no authority over an unowned speed.
    raw=330;
    CHECK(!filter(slow,300,raw).unifiedWrite&&near(raw,330));
    return 0;
}

int rearTiming(){
    for(int hz:{30,60,90,120,144,165})for(float scale:{.85f,1.f}){
        auto cfg=settings();cfg.speed.rearMode=1;
        Snapshot old=sample(Pace::Run,B);Result last;
        Inertia inertia;MovementSpeedController controller;
        bool release=false;
        for(int i=0;i<hz;++i){
            auto s=sample(i<hz/2?Pace::Sprint:Pace::Run,B);
            s.frame=old.frame+1;s.time=old.time+1./hz;s.dt=1.f/hz;s.gameDt=scale*s.dt;
            inertia.update(s,old,last,true,cfg);controller.update(s,old,last,true,cfg);
            float v=242.25f;last=filter(s,v,v);
            CHECK(last.unifiedWrite&&v>=279.999f&&v<=420.001f);
            if(i==0||i==hz-1)CHECK(near(v,280));
            if(i>=hz*.16f&&i<hz/2)CHECK(near(v,420));
            if(s.speed.tail)release=true;
            old=s;
        }
        CHECK(release);
        auto neutral=sample(Pace::Run,None);classify(neutral,cfg);
        float v=0;
        CHECK(!filter(neutral,242.25f,v).unifiedWrite&&v==0);
        auto resume=sample(Pace::Run,B);classify(resume,cfg);
        CHECK(near(resume.speed.command,280));
    }
    return 0;
}

int invertedTactical(){
    // The tactical target may be above, equal to or below the ordinary
    // run goal. Receipts must describe the ramp that actually ran.
    for(bool custom:{false,true})for(float blend:{0.f,.125f,.625f,1.f}){
        auto c=settings();c.speed.rearMode=1;
        c.speed.rearRun=1.2f;c.speed.rearSprint=custom?1.f:.5f;c.speed.rearTactical=1;
        if(custom){c.speed.preset=3;c.speed.target[4]=500;}
        const float base=custom?600.f:420.f;
        const float full=std::lerp(custom?525.f:262.5f,635.f,blend);
        Inertia inertia;MovementSpeedController controller;
        Snapshot old=sample(Pace::Run,B);Result last;
        float previous=0;
        for(int i=0;i<=36;++i){
            const bool sprint=i<=16;
            auto s=sample(sprint?Pace::Sprint:Pace::Run,B);
            s.frame=old.frame+1;s.time=old.time+s.dt;
            s.tactical.active=sprint;s.tactical.blend=sprint?blend:0;
            inertia.update(s,old,last,true,c);
            controller.update(s,old,last,true,c);
            float speed=300;
            last=filter(s,speed,speed);
            CHECK(s.speed.permitted&&last.unifiedWrite);
            if(sprint){
                CHECK(near(s.speed.target,635)&&near(last.fullTarget,full)&&last.applied);
                CHECK(near(speed,std::lerp(base,full,s.motion.amount)));
                CHECK(near(last.fraction,s.motion.amount));
                if(!custom&&blend==0)CHECK(s.speed.requestedReduction);
            }else if(i==17){
                CHECK(s.speed.tail&&near(speed,previous)&&near(last.fullTarget,full));
            }else{
                CHECK(std::abs(speed-base)<=std::abs(previous-base)+.001f);
                if(i==36)CHECK(!s.speed.tail&&near(speed,base));
            }
            previous=speed;old=s;
        }
    }
    return 0;
}

// Only replay pace selection on already-granted samples. Keep the logged
// E3 envelope fixed. This does not re-create engine grants, physics or AP.
int replayProfile(){
    unsigned long long frame;
    int pace,dir,tail;
    float x,y,actor,yaw,weight;
    std::cout.precision(9);
    while(std::cin>>frame>>pace>>dir>>x>>y>>actor>>yaw>>weight>>tail){
        CHECK(pace>=1&&pace<=5&&dir>=0&&dir<8&&weight>=0&&weight<=1);
        std::cout<<frame;
        for(int mode:{0,1}){
            auto c=settings();c.speed.rearMode=mode;
            auto s=sample(Pace(pace),Dir(dir));
            s.right=x;s.forward=y;s.yaw=yaw;s.actor=actor;s.move=resolve(x,y,yaw);
            s.motion.amount=weight;
            if(tail)s.motion.phase=Phase::Release;
            classify(s,c);
            CHECK(s.move.dir==Dir(dir)&&s.speed.permitted&&s.speed.state==Pace(pace));
            std::cout<<' '<<s.speed.target<<' '<<s.speed.command;
        }
        std::cout<<'\n';
    }
    return std::cin.eof()?0:2;
}
}

int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--replay-profile"))return replayProfile();
    CHECK(!modes());
    CHECK(!safeguards());
    CHECK(!scaling());
    CHECK(!timing());
    CHECK(!releaseHandoff());
    CHECK(!calibration());
    CHECK(!directional());
    CHECK(!rearTiming());
    CHECK(!invertedTactical());
    std::puts("Legacy and E6.3 movement speed, tactical/release and actor-relative profile checks passed.");
    return 0;
}
