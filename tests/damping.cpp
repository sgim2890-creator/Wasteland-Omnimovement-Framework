#include "MovementSpeed.h"
#include <iostream>
#include <sstream>
#include <string>
using namespace wof;
namespace {
#define VERIFY(x) do {if(!(x)){std::cerr<<"damping failure "<<__LINE__<<" "<<#x<<"\n";return 1;}}while(0)
constexpr U keys[]{1,9,8,10,2,6,4,5};
Snapshot make(uint64_t i,Dir dir,float dt){
    Snapshot s;
    s.actor=s.yaw=0;s.frame=i;s.time=double(i)*dt;s.dt=s.gameDt=dt;
    s.player=1;s.cell=2;s.form=3;s.camera=8;s.ground=1;s.ap=40;
    s.clock.loaded=4;s.clock.root=5;s.clock.manager=6;
    s.clock.realEngineDt=dt;s.clock.scale=1;s.clock.dampen=.05f;
    s.e4.token.generation=1;s.pose.graphKey=7;s.sector.session=9;
    s.forwardMode=ForwardMode::FullWOFForward;
    s.weapon=3;s.gun=5;s.actions=6|(5<<14);s.run=s.sprint=true;s.stop=Stop::ok;
    s.e4.mode=AnimationMode::OwnedSprintDirectional;
    s.e4.sync=s.e4.driven=s.e4.sprinting=s.graphDriven=0;
    s.buttons=keys[dir]|16;const auto input=mappedAxes(s.buttons);
    s.right=input.x;s.forward=input.y;s.move=resolve(s.right,s.forward,s.yaw);
    auto& v=s.speed;v.active=v.ready=v.permitted=v.virtualRun=true;
    v.encumbered=v.injured=0;v.gameplay="ok";v.modifier=1;
    v.state=Pace::Sprint;v.target=v.command=525;v.base=350;v.reject="none";
    return s;
}
Result first(const Snapshot& s,float raw=242.25f){
    Result r;r.controllerSpeed=raw;
    r.evidence.rawLocal=wrap(s.move.angle-s.actor);
    SpeedOwnership::begin(r,s.frame,s.gameDt);
    SpeedOwnership::arrive(r,s.frame,s.time+.001,0);
    applyUnified(s,r,raw,wrap(s.move.angle-s.actor));return r;
}
Result attempt(const Snapshot& prev,const Result& last,const Snapshot& s,float incoming,int mutation=0){
    Result r;Settings cfg;
    if(mutation==1)cfg.recognizeSelfResidual=false;
    SpeedOwnership::prepare(s,prev,last,r,cfg);
    SpeedOwnership::begin(r,s.frame+(mutation==2),s.gameDt+(mutation==3?.004f:0.f));
    if(mutation==4)SpeedOwnership::begin(r,s.frame,s.gameDt);
    SpeedOwnership::arrive(r,s.frame+(mutation==5),s.time+.001,last.evidence.at);
    r.controllerSpeed=last.controllerSpeed+(mutation==6?1:0);
    r.previousSpeed=last.after+(mutation==7?1:0);
    r.evidence.previousAngle=last.local+(mutation==8?pi:0.f);
    if(s.speed.state==Pace::Run&&mutation!=10)r.evidence.rawLocal=wrap(s.move.angle-s.actor);
    applyUnified(s,r,incoming,wrap(s.move.angle-s.actor)+(mutation==9?.01f:0));
    return r;
}
Snapshot ordinary(uint64_t f,Dir dir,float dt,float scale=1.f){
    auto s=make(f,dir,dt);
    s.speed.state=Pace::Run;s.speed.target=s.speed.command=350;
    s.sprint=s.speed.virtualRun=false;s.buttons=keys[dir];
    s.e4.graphAvailable=1;s.e4.camera=0;s.pose.graph=0;
    s.slide.mask=0;s.sector.session=0;
    s.clock.damperForm=72;s.clock.damperReference=377;
    s.clock.scale=scale;s.clock.realEngineDt=dt/scale;
    return s;
}
int runOwnership(){
    int recovered=0,direct=0;
    for(int fps:{30,60,90,120,144,165})for(float scale:{.85f,1.f}){
        const float dt=scale/fps;
        for(Dir d:{B,BL,BR,L,R,FL,FR,F}){
            auto prev=ordinary(20,d,dt,scale);
            auto last=first(prev,165.f);
            for(int frame=21;frame<=80;frame++){
                auto s=ordinary(frame,d,dt,scale);
                float residual=std::max(165.f,last.after-s.clock.damperReference*dt/.05f);
                auto r=attempt(prev,last,s,residual);
                VERIFY(r.unifiedWrite&&!r.applied&&r.after==350&&r.evidence.write==s.frame);
                if(residual>165.f*1.05f){
                    VERIFY(r.evidence.bypassed&&!std::strcmp(r.evidence.confidence,"RunVector"));
                    ++recovered;
                }else{VERIFY(!r.evidence.bypassed);++direct;}
                prev=s;last=r;
            }
        }
    }
    auto a=ordinary(55,B,.01f),b=ordinary(56,B,.01f);
    auto last=first(a);
    float residual=350-a.clock.damperReference*b.gameDt/b.clock.dampen;
    VERIFY(attempt(a,last,b,residual).evidence.bypassed);
    for(int i=1;i<=10;i++)VERIFY(!attempt(a,last,b,residual,i).unifiedWrite);
    for(int i=0;i<36;i++){
        auto x=a,y=b;
        auto z=last;
        switch(i){
        case 0:y.sprint=true;break;
        case 1:y.slide.mask=1;break;
        case 2:y.slide.reserve=true;break;
        case 3:y.slide.authorized=true;break;
        case 4:x.slide.id=54;break;
        case 5:y.tactical.active=true;break;
        case 6:x.speed.tail=true;break;
        case 7:y.external=Yield::traversal;break;
        case 8:x.external=Yield::slide;break;
        case 9:y.vanilla=true;break;
        case 10:y.e4.token.pending=true;break;
        case 11:y.clock.damperForm++;break;
        case 12:y.clock.damperReference=nanf32;break;
        case 13:x.clock.damperForm=y.clock.damperForm=0;break;
        case 14:y.stop=Stop::combat;break;
        case 15:y.player++;break;
        case 16:x.clock.manager++;break;
        case 17:y.revision++;break;
        case 18:y.movementPreset++;break;
        case 19:y=ordinary(56,F,.01f);break;
        case 20:y=ordinary(56,BR,.01f);break;
        case 21:x.e4.token.generation++;break;
        case 22:x.pose.graphKey++;break;
        case 23:z.applied=true;break;
        case 24:z.unifiedWrite=false;break;
        case 25:z.evidence.movementDt=0;break;
        case 26:z.evidence.rawLocal=nanf32;break;
        case 27:z.evidence.calls=2;break;
        case 28:z.evidence.at=b.time;break;
        case 29:z.before=310;break; // no matching prior bypass
        case 30:y.camera=0;break;
        case 31:y.slide.id=3;break;
        case 32:y.speed.state=Pace::ADS;break;
        case 33:y.frame++;break;
        case 34:y.pose.graph=48;break;
        case 35:x.speed.command+=2;break;
        }
        auto r=attempt(x,z,y,residual);
        VERIFY(!r.unifiedWrite&&!r.evidence.valid);
    }
    for(float bump:{-.002f,.002f,12.f})VERIFY(!attempt(a,last,b,residual+bump).unifiedWrite);
    std::cout<<"Run: "<<recovered<<" residuals, "<<direct<<" raw, 49 rejection tests passed\n";
    return 0;
}
int rearRunRecovery(){
    // Only a matched native *vector* between two granted rear knots can
    // retain ownership. Supply a second MOVT and timing distinct from 3956.
    for(Dir dir:{BL,BR})for(int i=0;i<26;i++){
        auto a=ordinary(10,dir,.011f),b=ordinary(11,B,.011f);
        a.revision=b.revision=9;
        a.speed.configured=b.speed.configured=350;
        a.speed.dir=.90f;a.speed.command=a.speed.target=315;
        b.speed.dir=.80f;b.speed.command=b.speed.target=280;
        Result previous=first(a,293.f),res;
        const auto from=axis(previous.local),to=axis(b.move.angle);
        const auto dx=to.x*242-from.x*315,dy=to.y*242-from.y*315;
        const auto scale=b.clock.damperReference*b.gameDt/b.clock.dampen/std::hypot(dx,dy);
        const float x=from.x*315+scale*dx,y=from.y*315+scale*dy;
        Settings cfg;cfg.speed.rearMode=1;
        switch(i){
        case 1:b.cell++;break;
        case 2:b.clock.manager++;break;
        case 3:b.external=Yield::slide;break;
        case 4:b.slide.mask=1;break;
        case 5:b.revision++;break;
        case 6:b.speed.configured++;break;
        case 7:b.speed.target++;break;
        case 8:b.speed.command++;break;
        case 9:a.speed.dir=.91f;break;
        case 10:b.pose.pending=true;break;
        case 11:cfg.speed.rearMode=2;break;
        case 12:cfg.speed.rearRunDiagonal=.85f;break;
        case 13:cfg.speed.target[int(Pace::Run)]+=5;break;
        case 14:previous.unifiedWrite=false;break;
        case 15:b.clock.damperReference+=5;break;
        case 16:b.clock.damperForm=0;break;
        case 17:b.e4.token.generation++;break;
        case 18:b.actor+=.02f;break;
        }
        SpeedOwnership::prepare(b,a,previous,res,cfg);
        SpeedOwnership::begin(res,11+(i==19),b.gameDt+(i==20?.002f:0.f));
        SpeedOwnership::arrive(res,11+(i==21),b.time+.001,previous.evidence.at);
        res.controllerSpeed=242;res.previousSpeed=315.f+(i==22?1.f:0.f);
        res.evidence.previousAngle=previous.local+(i==23?.003f:0.f);
        res.evidence.rawLocal=b.move.angle;
        auto incoming=std::hypot(x,y)+(i==24?.001f:0.f);
        applyUnified(b,res,incoming,std::atan2(x,y)+(i==25?.002f:0.f));
        VERIFY(res.unifiedWrite==(i==0)&&res.evidence.bypassed==(i==0));
        if(!i)VERIFY(res.after==280&&res.evidence.matched&&!res.applied&&res.evidence.turn);
    }
    return 0;
}
int synthetic(){
    VERIFY(runOwnership()==0);
    VERIFY(rearRunRecovery()==0);
    for(int fps:{60,120,165}){
        float dt=1.f/fps;
        for(Dir d:{B,BL,BR,L,R,FL,FR,F}){
            auto old=make(10,d,dt);
            auto last=first(old);
            for(int n=0;n<fps*5;n++){
                auto s=make(old.frame+1,d,dt);
                float speed=last.after*(1-dt/.05f);
                Result r=attempt(old,last,s,speed);
                VERIFY(r.evidence.valid&&r.evidence.bypassed&&r.after==525&&r.applied&&r.unifiedWrite);
                float second=111;
                applyUnified(s,r,second,0);
                VERIFY(second==111);
                old=s;last=r;
            }
        }
    }
    const auto old=make(1145,B,.02125f);
    auto s=make(1146,B,.02125f);
    const auto last=first(old);
    constexpr float residual=301.875f;
    for(int m=1;m<=9;++m)VERIFY(!attempt(old,last,s,residual,m).unifiedWrite);
    for(float v:{301.8754f,312.f,500.f,525.f,nanf32})VERIFY(!attempt(old,last,s,v).unifiedWrite);
    for(int i=0;i<32;++i){
        auto q=s;auto prior=last;
        switch(i){
        case 0:q.sector.session++;break;
        case 1:q.e4.token.generation++;break;
        case 2:q.clock.loaded++;break;
        case 3:q.clock.manager++;break;
        case 4:q.clock.root++;break;
        case 5:q.cell++;break;
        case 6:q.player++;break;
        case 7:q.pose.graphKey++;break;
        case 8:q.stop=Stop::menu;break;
        case 9:q.stop=Stop::loading;break;
        case 10:q.camera=0;break;
        case 11:q.ap=0;break;
        case 12:q.external=Yield::slide;break;
        case 13:q.external=Yield::traversal;break;
        case 14:q.e4.driven=1;break;
        case 15:q.sprint=false;break;
        case 16:q.move={};break;
        case 17:q=make(1146,F,.02125f);break;
        case 18:q=make(1146,L,.02125f);break;
        case 19:q.vanilla=true;break;
        case 20:q.e4.sprinting=1;break;
        case 21:q.clock.scale=.85f;break;
        case 22:q.time+=.5;break;
        case 23:q.frame++;break;
        case 24:q.form++;break;
        case 25:q.e4.primary=true;break;
        case 26:prior.evidence.calls=2;break;
        case 27:prior.unifiedWrite=false;break;
        case 28:q.stop=Stop::controls;break;
        case 29:q.gun=0;break;
        case 30:q.speed.state=Pace::Run;break;
        case 31:prior.evidence.write++;break;
        }
        auto r=attempt(old,prior,q,residual);
        VERIFY(!r.unifiedWrite&&!r.evidence.valid);
    }
    for(float x:{0.f,-.1f,.05f,.8f,nanf32,std::numeric_limits<float>::infinity()}){
        auto q=s;q.clock.realEngineDt=q.gameDt=x;
        VERIFY(!attempt(old,last,q,residual).unifiedWrite);
        q=s;q.clock.dampen=x;
        if(x!=.05f)VERIFY(!attempt(old,last,q,residual).unifiedWrite);
    }
    auto q=s;q.speed.command=899;
    VERIFY(!attempt(old,last,q,residual).unifiedWrite); // original ceiling remains
    auto other=old;other.clock.dampen=s.clock.dampen=.075f;
    VERIFY(attempt(other,last,s,525*(1-s.gameDt/.075f)).evidence.bypassed);
    for(int hz:{60,120,165}){
        const float dt=.85f/hz;
        auto ads=make(10,FL,dt);
        ads.clock.damperReference=333;ads.clock.damperForm=99;ads.clock.realEngineDt=dt/.85f;ads.clock.scale=.85f;
        ads.sprint=false;ads.secondaryHeld=true;ads.buttons=261;ads.gun=6;ads.actions=6|(6<<14);
        ads.sector.session=0;ads.pose.graphKey=0;ads.e4.graphAvailable=1;
        ads.stop=Stop::otherCamera;ads.guard="zoomAnimationADS";ads.speed.state=Pace::ADS;
        ads.speed.command=ads.speed.target=205;ads.speed.ads=true;ads.speed.virtualRun=false;
        auto a=first(ads,93.f);auto b=ads;++b.frame;b.time+=dt;
        VERIFY(a.unifiedWrite&&!a.applied);
        const float incoming=205-333*dt/.05f;
        for(int i=0;i<12;i++){
            auto curr=b;Result res;
            switch(i){
            case 1:curr.clock.damperReference=nanf32;break;
            case 2:curr.clock.damperForm++;break;
            case 3:curr.clock.manager=0;break;
            case 4:curr.external=Yield::slide;break;
            case 5:curr.e4.primary=true;break;
            case 6:curr.secondaryHeld=false;break;
            case 7:curr.speed.state=Pace::Sprint;break;
            case 8:curr.guard="povOrFrozen";break;
            case 9:curr.sprint=true;break;
            case 10:curr.e4.sprinting=1;break;
            }
            SpeedOwnership::prepare(curr,ads,a,res,Settings{});
            SpeedOwnership::begin(res,11,dt);
            SpeedOwnership::arrive(res,11,curr.time+.001,a.evidence.at);
            res.controllerSpeed=93;res.previousSpeed=205;
            res.evidence.previousAngle=a.local;res.evidence.rawLocal=a.local;
            float speed=incoming;applyUnified(curr,res,speed,a.local+(i==11?.02f:0));
            VERIFY(!res.applied&&res.unifiedWrite==(i==0)&&res.evidence.bypassed==(i==0));
        }
    }
    {
        auto a=make(90,BL,.016f),b=make(91,B,.016f);
        a.clock.damperReference=b.clock.damperReference=387;
        a.clock.damperForm=b.clock.damperForm=9;
        Result prev=first(a,293.61f);
        float raw=242.25f;
        auto u=axis(b.move.angle),v=axis(a.move.angle);
        float dx=u.x*raw-v.x*525,dy=u.y*raw-v.y*525;
        float t=525*.016f/.05f/std::hypot(dx,dy);
        float x=v.x*525+t*dx,y=v.y*525+t*dy;
        for(int i=0;i<7;i++){
            auto curr=b;Result res;
            if(i==1)curr.external=Yield::traversal;
            if(i==2)curr.e4.sync=1;
            if(i==3)curr=make(91,F,.016f);
            SpeedOwnership::prepare(curr,a,prev,res,Settings{});
            SpeedOwnership::begin(res,91,.016f);SpeedOwnership::arrive(res,91,curr.time+.001,prev.evidence.at);
            res.controllerSpeed=raw;res.previousSpeed=525;
            res.evidence.previousAngle=prev.local+(i==4?.02f:0);
            res.evidence.rawLocal=b.move.angle+(i==5?.1f:0);
            float incoming=std::hypot(x,y);
            applyUnified(curr,res,incoming,std::atan2(x,y)+(i==6?.06f:0));
            VERIFY(res.evidence.bypassed==(i==0));
        }
    }
    // 26720 had proven vector residuals while changing rear sectors.
    // Different profile knots may qualify, unrelated scale changes may not.
    for(Dir d:{BL,BR}){
        auto a=make(90,d,.016f),b=make(91,B,.016f);
        a.revision=b.revision=1;
        a.clock.damperReference=b.clock.damperReference=365;
        a.clock.damperForm=b.clock.damperForm=9;
        a.speed.dir=.9f;a.speed.target=a.speed.command=472.5f;
        b.speed.dir=.8f;b.speed.target=b.speed.command=420;
        const auto prev=first(a,293.61f);
        const auto u=axis(b.move.angle),v=axis(a.move.angle);
        const float raw=242.25f,prior=prev.after;
        const float dx=u.x*raw-v.x*prior,dy=u.y*raw-v.y*prior;
        const float t=prior*b.gameDt/b.clock.dampen/std::hypot(dx,dy);
        const float x=v.x*prior+t*dx,y=v.y*prior+t*dy;
        for(int i=0;i<11;++i){
            auto curr=b;Result res;Settings cfg;cfg.speed.rearMode=1;
            switch(i){
            case 1:curr.revision++;break;
            case 2:curr.speed.dir=.87f;break;
            case 3:cfg.speed.rearSprintDiagonal=.98f;break;
            case 4:curr.tactical.active=true;break;
            case 5:cfg.speed.rearMode=0;break;
            case 6:curr.movementPreset++;break;
            case 7:curr.external=Yield::traversal;break;
            case 8:curr.clock.damperForm=0;break;
            }
            SpeedOwnership::prepare(curr,a,prev,res,cfg);
            SpeedOwnership::begin(res,91,curr.gameDt);
            SpeedOwnership::arrive(res,91,curr.time+.001,prev.evidence.at);
            res.controllerSpeed=raw;res.previousSpeed=prior;
            res.evidence.previousAngle=prev.local;res.evidence.rawLocal=b.move.angle;
            float incoming=std::hypot(x,y)+(i==9?.002f:0);
            applyUnified(curr,res,incoming,std::atan2(x,y)+(i==10?.001f:0));
            VERIFY(res.evidence.bypassed==(i==0)&&res.unifiedWrite==(i==0));
            if(!i)VERIFY(incoming==420&&res.evidence.matched);
        }
    }
    std::cout<<"13,800 steady virtual updates and ownership rejection regressions passed\n";
    return 0;
}
// E4.6 has no live slot-5 dt, root, filter order or historical +8 angle.
// Use a *conditional* fixture with these preconditions explicitly supplied.
// Never use predicted writes as actual inputs to the next recorded pair.
bool readRow(std::istream& in,Snapshot& s,Result& r){
    uint64_t frame;
    U buttons,epoch,graph,cell,actor,session,form;
    int valid,written,native,vanilla,graphSprint,gun,weapon,external;
    double ms;
    float dt,x,y,yaw,angle,local,raw,before,after,command,ap;
    if(!(in>>frame>>ms>>dt>>buttons>>epoch>>graph>>cell>>actor>>session>>form>>valid
         >>written>>native>>vanilla>>graphSprint>>gun>>weapon>>external>>x>>y>>yaw>>angle
         >>local>>raw>>before>>after>>command>>ap))return false;
    s=make(frame,B,dt);
    s.time=ms*.001;s.buttons=buttons;s.e4.token.generation=epoch;
    s.pose.graphKey=graph;s.cell=cell;s.player=actor;s.sector.session=session;s.form=form;
    s.clock.scale=.85f;s.clock.realEngineDt=dt/.85f;
    s.speed.virtualRun=valid&&!native;s.speed.native=native!=0;s.vanilla=vanilla!=0;
    s.e4.sprinting=graphSprint;s.gun=gun;s.weapon=weapon;
    s.actions=(U(weapon)<<1)|(U(gun)<<14);
    if(external)s.stop=Stop::external;
    s.right=x;s.forward=y;s.yaw=yaw;s.actor=angle;s.move=resolve(x,y,yaw);s.ap=ap;
    s.speed.command=command;
    r.controllerSpeed=raw;r.local=local;r.after=after;r.before=before;
    r.seen=true;r.unifiedWrite=written!=0;r.applied=written&&!native;
    r.evidence.at=s.time+.0001;r.evidence.calls=r.evidence.earlyCalls=1;
    r.evidence.index=r.evidence.update=frame;r.evidence.write=written?frame:0;
    return true;
}
bool extra(std::istream& in,Snapshot& s,Result& r){
    auto& e=r.evidence;
    int state,zoom,shift,aim,applied;float ms,unscaled;
    if(!(in>>state>>zoom>>shift>>aim>>applied>>s.e4.graphAvailable>>s.clock.damperReference
         >>s.clock.damperForm>>s.clock.dampen>>s.clock.scale>>unscaled>>ms>>e.calls>>e.earlyCalls
         >>e.index>>e.update>>e.write>>e.previousAngle>>r.previousSpeed>>e.rawLocal
         >>s.pose.generation>>s.pose.request>>s.pose.held>>s.pose.sent>>s.pose.accepted>>s.pose.graph))return false;
    s.clock.realEngineDt=unscaled*.001f;e.movementDt=ms*.001f;
    s.sprint=shift!=0;s.secondaryHeld=aim!=0;r.applied=applied!=0;
    if(state==2){
        s.speed.state=Pace::ADS;s.speed.ads=true;
        s.stop=zoom?Stop::otherCamera:Stop::combat;s.guard=zoom?"zoomAnimationADS":"aim";
    }else if(state==3){
        int allowed,pending;
        if(!(in>>allowed>>s.revision>>s.slide.mask>>s.slide.id>>s.e4.camera>>s.e4.sync>>pending))return false;
        s.speed.state=Pace::Run;s.speed.target=s.speed.command;
        s.speed.permitted=allowed!=0;s.speed.virtualRun=false;s.e4.token.pending=pending!=0;
    }else if(state!=1)s.speed.permitted=false;
    return true;
}
int replay(bool vector=false,bool rear=false){
    std::string line;
    while(std::getline(std::cin,line)){
        if(line.empty())continue;
        std::istringstream in(line);
        Snapshot old,s;Result prev,logged,r;float receipt;
        if(!readRow(in,old,prev)||!readRow(in,s,logged)||!(in>>receipt))return 2;
        if(vector&&(!extra(in,old,prev)||!extra(in,s,logged)))return 3;
        Settings cfg;
        if(rear){
            auto& c=cfg.speed;
            if(!(in>>c.preset>>c.rearMode>>c.target[int(Pace::Run)]>>c.rearRunDiagonal>>c.rearRun))return 4;
            for(Snapshot* tick:{&old,&s}){
                auto& v=tick->speed;
                if(!(in>>tick->movementPreset>>tick->pose.pending>>v.dir>>v.configured>>v.target>>v.modifier))
                    return 5;
            }
        }
        SpeedOwnership::prepare(s,old,prev,r,cfg);
        if(vector){
            for(U k=0;k<logged.evidence.earlyCalls;k++)
                SpeedOwnership::begin(r,logged.evidence.update,logged.evidence.movementDt);
            for(U k=0;k<logged.evidence.calls;k++)
                SpeedOwnership::arrive(r,logged.evidence.index,s.time+.0001,prev.evidence.at);
            r.evidence.rawLocal=logged.evidence.rawLocal;
        }else{
            SpeedOwnership::begin(r,s.frame,s.gameDt);
            SpeedOwnership::arrive(r,s.frame,s.time+.0001,prev.evidence.at);
        }
        r.controllerSpeed=logged.controllerSpeed;r.previousSpeed=receipt;
        r.evidence.previousAngle=vector?logged.evidence.previousAngle:prev.local;
        float speed=logged.before;
        applyUnified(s,r,speed,logged.local);
        std::cout<<s.frame<<' '<<r.unifiedWrite<<' '<<r.evidence.bypassed<<' '
                 <<r.evidence.reason<<' '<<r.speedSkip<<' '<<speed;
        if(vector)std::cout<<' '<<r.evidence.confidence<<' '<<r.evidence.vectorError;
        std::cout<<'\n';
    }
    return 0;
}
}
int main(int argc,char** argv){
    if(argc==1)return synthetic();
    if(std::string(argv[1])=="--rear-run")return replay(true,true);
    if(std::string(argv[1])=="--vector")return replay(true);
    return std::string(argv[1])=="--replay"?replay():2;
}
