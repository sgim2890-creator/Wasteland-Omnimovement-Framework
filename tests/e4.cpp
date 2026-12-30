#include "AnimationDispatch.h"
#include "DiagonalPose.h"
#include "Combat.h"
#include "ForwardSector.h"
#include <cstdio>
#include <iostream>
#include <filesystem>
#include <fstream>
using namespace wof;
#define CHECK(x) do{if(!(x)){std::printf("E4 failure L%d: %s\n",__LINE__,#x);return 1;}}while(0)
namespace {
Snapshot run(){
    Snapshot s;
    s.frame=99;s.time=.98;s.e4.token.generation=7;s.player=1;s.cell=2;s.form=3;s.weapon=3;s.gun=5;s.camera=8;s.ground=1;s.stop=Stop::ok;
    s.sprint=s.run=true;s.forward=1;s.move=resolve(0,1,0);s.ap=20;s.buttons=17;
    s.forwardMode=ForwardMode::FullWOFForward;
    s.e4.mode=AnimationMode::OwnedSprintForward;s.e4.weaponType=9;
    s.e4.camera=s.e4.sprinting=s.e4.sync=s.e4.driven=0;
    return s;
}
}
// Read-only playback of labelled historical rows. Player/manager identities
// are equality fixtures. A logged start may be acknowledged, but the test
// intercepts a proposed terminal call and never simulates its success.
int replay(){
    Animation a;
    Snapshot old;
    Result r;
    unsigned starts=0,ends=0;
    unsigned long long frame;
    double ms;unsigned begin,buttons,form;
    int held,dir,actor,graph,sync,pending,gun,runFlag,stop,ground,applied;
    float right,forward,ap;int driven,camera;
    while(std::cin>>frame>>ms>>begin>>held>>buttons>>dir>>actor>>graph>>sync>>pending
          >>gun>>runFlag>>stop>>ground>>applied>>form>>right>>forward>>ap>>driven>>camera){
        if(begin==1){old={};a={};r={};}
        auto s=run();s.time=ms*.001;s.frame=frame;s.sprint=held!=0;s.buttons=buttons;
        s.vanilla=actor!=0;s.e4.sprinting=graph;s.e4.sync=sync;s.toggled=pending!=0;
        s.gun=gun;s.run=runFlag!=0;s.stop=Stop(stop);s.ground=ground;s.form=form;
        s.right=right;s.forward=forward;s.move=resolve(right,forward,0);s.move.dir=Dir(dir);
        s.ap=ap;s.e4.driven=driven;s.e4.camera=camera;s.zk=true;
        s.sneakEdge=(buttons&64)!=0;s.jumpEdge=(buttons&128)!=0;
        const bool linked=old.frame+1==s.frame&&s.time>old.time&&s.time-old.time<.12;
        if(begin!=1&&(a.accepted||begin==2)){
            bool stopProposed=false;
            auto intercept=[&](const Snapshot&,P,bool entry,int& outcome){
                if(entry){++starts;outcome=begin==2;return begin==2;}
                stopProposed=true;return false;
            };
            a.update(s,old,r,9,linked,intercept);
            if(begin==2)CHECK(a.accepted);
            if(stopProposed||s.e4.token.stopped){
                CHECK(a.token.proof||s.e4.token.stopped);
                std::printf("Historical %llu -> %llu: %s\n",s.e4.token.id,frame,
                    stopProposed?"would dispatch stop (result unknown)":"observed engine end");
                ++ends;a={};
            }
        }
        old=s;r.applied=applied!=0;r.seen=true;
    }
    CHECK(std::cin.eof()&&starts==7&&ends==starts);
    return 0;
}
#include "replay_e42.h"
#include "replay_e43.h"
#include "pose_checks.h"
#include "continuity_checks.h"
#include "pose_replay.h"
#include "animation_retry_checks.h"
#include "animation_handoff_checks.h"
#include "unified_graph641.h"
int main(int argc,char** argv){
    CHECK(!unifiedGraphChecks());
    if(argc==2&&!std::strcmp(argv[1],"--replay641route"))return replay641route();
    CHECK(!animationHandoffChecks());
    CHECK(!animationRetryChecks());
    CHECK(!poseChecks());
    CHECK(!continuityChecks());
    if(argc==2&&!std::strcmp(argv[1],"--replay43c"))return replay43c();
    if(argc==2&&!std::strcmp(argv[1],"--replay43b"))return replay43b();
    if(argc==2&&!std::strcmp(argv[1],"--replay43"))return replay43();
    if(argc==2&&!std::strcmp(argv[1],"--replay43a"))return replay43a();
    if(argc==2&&!std::strcmp(argv[1],"--replay42"))return replay42();
    if(argc==2&&!std::strcmp(argv[1],"--replay"))return replay();
    Settings cfg;cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
    Result last;last.applied=last.seen=true;
    int enter=0,exit=0;
    bool accepted=true;
    auto send=[&](const Snapshot&,P id,bool start,int& result){
        if(id!=9)return false;
        if(start)++enter;else ++exit;
        result=accepted;return true;
    };
    // Replay 07:07:56.058. Different input and task TIDs are expected.
    // No API success or Graph transition is inferred from queue admission.
    {
        auto old=run();old.frame=328;old.time=1;
        auto s=run();s.frame=329;s.time=1.02;
        Animation a;AnimationMail job;
        auto defer=[&](const Snapshot&,P,bool,int&){s.e4.queued=true;return false;};
        a.update(s,old,last,9,true,defer);
        CHECK(s.e4.queued&&!a.accepted&&!s.e4.enter);
        job.post(s,9,true,7,30524);
        CHECK(!job.matches(8,329)&&job.matches(7,329)&&!job.matches(7,330));
        CHECK(!job.collect(s,a));
        auto invalid=job;
        CHECK(!invalid.claim(s,9,7,30524,27912,1.029,false));
        CHECK(invalid.state==AnimationMail::State::queued&&!invalid.result.failed);
        // E4.1b session 072250: none of these workers own the loop.
        for(U tid:{15072u,26448u,19744u,28536u,33100u,33000u}){
            CHECK(!invalid.claim(s,9,7,tid,18580,1.033,false));
            CHECK(!invalid.collect(s,a)&&invalid.state==AnimationMail::State::queued);
        }
        CHECK(!invalid.claim(s,9,7,18580,0,1.034,false));
        auto expired=invalid;
        CHECK(!expired.claim(s,9,7,18580,18580,1.141,false));
        CHECK(!std::strcmp(expired.result.gateReason,"queueExpired"));
        CHECK(invalid.claim(s,9,7,18580,18580,1.042,false));
        CHECK(invalid.result.taskThread==18580&&!invalid.result.failed);
        CHECK(!invalid.claim(s,9,7,18580,18580,1.043,false));
        CHECK(!job.claim(s,9,8,27912,27912,1.029,false));
        CHECK(job.claim(s,9,7,27912,27912,1.029,false));
        CHECK(!job.claim(s,9,7,27912,27912,1.030,false));
        CHECK(!a.accepted&&!s.e4.enter);
        job.result.token.start=1029;job.result.enter=true;job.result.entered=1;job.state=AnimationMail::State::completed;
        s.e4.apResult="Confirmed";
        CHECK(job.collect(s,a)&&a.accepted&&s.e4.enter&&s.e4.entered==1&&s.e4.transition==-1);
        CHECK(!std::strcmp(s.e4.apResult,"Confirmed")&&s.e4.taskThread==27912&&s.e4.thread==30524);
        CHECK(!job.collect(s,a));
        old=s;s=run();s.frame=330;s.time=1.04;s.e4.sprinting=1;
        a.update(s,old,last,9,true,defer);
        CHECK(a.accepted&&s.e4.transition==1&&!s.e4.queued&&!s.e4.token.pending);
        old=s;s=run();s.frame=331;s.time=1.06;s.e4.sprinting=1;s.vanilla=true;s.sprint=false;s.buttons=1;
        a.update(s,old,last,9,true,defer);
        CHECK(a.accepted&&s.e4.queued&&s.e4.token.pending);
        job.post(s,9,false,7,30524);
        CHECK(job.claim(s,9,7,27912,27912,1.067,true));
        job.result.exit=true;job.result.exited=1;job.result.token.stop=1067;job.state=AnimationMail::State::completed;
        CHECK(job.collect(s,a)&&a.accepted&&s.e4.exit&&s.e4.exited==1&&!s.e4.token.stopped);
    }
    for(auto mode:{AnimationMode::Disabled,AnimationMode::ObserveOnly}){
        enter=exit=0;
        Animation a;auto prev=run();
        for(int i=1;i<=900;++i){
            auto s=run();s.frame=i;s.time=i/60.;s.e4.mode=mode;
            if(i>300)s.sprint=false;
            if(i>500){s.buttons=0;s.move={};}
            a.update(s,prev,last,9,true,send);
            CHECK(!s.e4.queued&&!enter&&!exit&&!a.accepted);prev=s;
        }
    }
    for(int n=0;n<21;++n){
        auto s=run();s.frame=329;s.time=1.;s.e4.token.startRequest=true;s.e4.token.id=329;s.e4.token.generation=77;Animation a;a.token=s.e4.token;
        AnimationMail job;job.post(s,9,true,77,30524);
        auto cur=s;cur.frame++;cur.time=1.01;
        P id=9;
        switch(n){
            case 0:cur.sprint=false;break;
            case 1:cur.stop=Stop::combat;break;
            case 2:cur.camera=0;break;
            case 3:cur.external=Yield::slide;break;
            case 4:cur.external=Yield::traversal;break;
            case 5:cur.e4.driven=1;break;
            case 6:cur.form++;break;
            case 7:cur.cell++;break;
            case 8:id++;break;
            case 9:cur.e4.camera=1;break;
            case 10:cur.ap=0;break;
            case 11:cur.stop=Stop::loading;break;
            case 12:cur.toggled=true;break;
            case 13:cur.vanilla=true;break;
            case 14:cur.e4.primary=true;break;
            case 15:cur.stop=Stop::menu;break;
            case 16:cur.sneakEdge=true;break;
            case 17:cur.time=1.121;break;
            case 18:cur.move.dir=BR;break;
            case 19:cur.player++;break;
            case 20:cur.e4.sprinting=1;break;
        }
        job.watch(cur,id,true,a);
        CHECK(job.revoked&&!job.claim(s,9,77,27912,27912,1.02,false));
        CHECK(!job.result.enter&&!job.result.exit);
    }
    std::puts("E42 deferred graph: separate TIDs, loop thread only, single receipts, 21 cancellation cases.");
    for(int i=0;i<=30;++i){
        auto s=run(),old=s;
        auto r=last;P id=9;
        switch(i){
            case 0:s.camera=0;break;
            case 1:s.vanilla=true;break;
            case 2:s.toggled=true;break;
            case 3:s.sprint=false;break;
            case 4:s.ap=0;break;
            case 5:s.ap=s.debit=3;break;
            case 6:s.ground=0;break;
            case 7:s.e4.camera=-1;break;
            case 8:s.e4.camera=1;break;
            case 9:s.e4.sync=1;break;
            case 10:s.e4.sprinting=1;break;
            case 11:s.e4.driven=1;break;
            case 12:s.graphDriven=1;break;
            case 13:s.external=Yield::slide;break;
            case 14:s.stop=Stop::combat;break;
            case 15:s.stop=Stop::menu;break;
            case 16:s.form++;break;
            case 17:s.weapon=old.weapon=0;break;
            case 18:s.e4.mode=AnimationMode::ObserveOnly;break;
            case 19:s.e4.mode=AnimationMode::Disabled;break;
            case 20:s.stop=Stop::air;break;
            case 21:s.e4.sprinting=s.e4.sync=-1;break;
            case 22:s.e4.driven=-1;break;
            case 23:r.applied=false;break;
            case 24:id=0;break;
            case 25:s.sneakEdge=true;break;
            case 26:s.jumpEdge=true;break;
            case 27:s.external=Yield::traversal;break;
            case 29:s.e4.weaponType=-1;break;
            case 30:s.e4.weaponType=6;break;
            case 28:s.forwardMode=ForwardMode::UnifiedHybrid;break;
        }
        Animation a;
        a.update(s,old,r,id,true,send);CHECK(!a.accepted&&!enter&&!exit);
    }
    // E4.1c: the accepted event led Graph by one input and Actor by two.
    // A STOP receipt does not mean either state has cleared.
    auto native=[](Snapshot& s){s.e4.sprinting=1;s.vanilla=true;s.flags|=0x100;s.gun=0;};
    auto off=[](Snapshot& s){s.buttons=0;s.move={};s.sprint=false;s.forward=0;};
    for(int option=0;option<24;++option){
        Animation a;enter=exit=0;
        auto old=run(),s=run();s.frame=100;s.time=1;
        a.update(s,old,last,9,true,send);
        CHECK(enter==1&&!exit&&a.accepted&&s.e4.token.id==100);
        old=s;s=run();s.frame=101;s.time=1.020;s.e4.sprinting=1;s.gun=0;
        if(option==1){s.e4.sprinting=0;off(s);}
        a.update(s,old,last,9,true,send);
        CHECK(a.accepted&&!exit&&s.e4.token.confirmed==(option!=1));
        old=s;s=run();s.frame=102;s.time=1.040;native(s);
        if(option==1)off(s);
        a.update(s,old,last,9,true,send);
        CHECK(a.accepted&&s.e4.token.id==100&&!std::strcmp(s.e4.token.owner,"WOF"));
        CHECK(s.e4.token.delayed==(option==1));
        old=s;s=run();s.frame=103;s.time=1.06;native(s);
        P manager=9;bool same=true;
        switch(option){
        case 0:case 1:off(s);break;
        case 2:s.sprint=false;s.buttons=1;break;
        case 3:s.forward=0;s.move={};s.buttons=16;break;
        case 4:s.move=resolve(0,-1,0);s.forward=-1;s.buttons=18;break;
        case 5:s.move=resolve(1,0,0);s.forward=0;s.buttons=24;break;
        case 6:s.move=resolve(1,1,0);s.right=1;s.buttons=25;break;
        case 7:s.stop=Stop::combat;s.secondaryHeld=true;break;
        case 8:s.stop=Stop::combat;s.e4.primary=true;break;
        case 9:s.stop=Stop::combat;s.gun=4;break;
        case 10:s.ap=0;s.stop=Stop::exhausted;break;
        case 11:s.sneakEdge=true;s.stop=Stop::external;break;
        case 12:s.external=Yield::slide;break;
        case 13:s.external=Yield::traversal;break;
        case 14:s.jumpEdge=true;s.stop=Stop::air;s.ground=0;break;
        case 15:s.stop=Stop::menu;manager=0;break;
        case 16:s.camera=0;s.stop=Stop::otherCamera;manager=0;break;
        case 17:s.stop=Stop::cell;off(s);same=false;s.time=2.26;break;
        case 18:s.form++;break;
        case 19:manager++;break;
        case 20:s.toggled=true;break;
        case 21:s.e4.sync=1;break;
        case 22:s.e4.token.generation++;break;
        case 23:s.cell++;break;
        }
        a.update(s,old,last,manager,same,send);
        CHECK(enter==1);
        if(option>=18){CHECK(!a.accepted&&!exit);continue;}
        if(option>=11||option==9){
            if(option==9){
                for(int n=0;n<100;++n){
                    old=s;s=run();native(s);s.stop=Stop::combat;s.gun=4;s.frame=old.frame+1;s.time=old.time+.02;
                    a.update(s,old,last,9,true,send);CHECK(!exit&&!a.disabled);
                }
            }
            CHECK(!exit&&a.accepted&&a.token.pending);
            old=s;s=run();s.frame=104;s.time=old.time+.40;native(s);off(s);
            a.update(s,old,last,9,true,send);
        }
        CHECK(exit==1&&a.accepted&&s.e4.token.pending&&!s.e4.token.stopped);
        // Rapid re-press cannot erase a STOP, even while still active.
        for(int i=0;i<10;++i){
            old=s;s=run();s.frame=old.frame+1;s.time=old.time+.02;
            if(i<2)native(s);
            if(i%2)off(s);
            a.update(s,old,last,9,true,send);
            if(i<4)CHECK(a.accepted&&!s.e4.token.stopped);
            CHECK(enter==1&&exit==1);
        }
        CHECK(!a.accepted);
        old=run();s=run();s.frame=201;s.time=3;
        a.update(s,old,last,9,true,send);
        CHECK(enter==2&&a.token.id==201);
    }
    // Release during the Graph-only frame. The actor rises AFTER the stop
    // receipt. Never grant it to Vanilla, and never repeat the first STOP.
    {
        Animation a;auto prev=run();enter=exit=0;
        for(int n=0;n<16;++n){
            auto s=run();s.frame=100+n;s.time=1+n*.02;
            if(n)off(s);
            if(n==1)s.e4.sprinting=1;
            if(n==2){native(s);s.e4.sprinting=0;}
            a.update(s,prev,last,9,true,send);prev=s;
            if(n==1)CHECK(s.e4.token.delayed&&exit==1&&!s.e4.token.stopped);
            if(n==2)CHECK(s.e4.token.pending&&a.accepted&&!std::strcmp(s.e4.token.owner,"WOF"));
        }
        CHECK(enter==1&&exit==1&&!a.accepted&&!a.disabled);
    }
    // A 1.219 s blind interval must not create a grant from an unknown
    // sprint. Retain a prior verified Graph edge even if Actor follows late.
    for(bool linked:{true,false}){
        Animation a;auto prev=run();enter=exit=0;
        for(int n=0;n<4;++n){
            auto s=run();s.frame=100+n;s.time=1+n*.02+(n>=2?1.199:0.);
            if(n==1&&linked)s.e4.sprinting=1;
            if(n>=2){native(s);off(s);}
            if(n==2)s.stop=Stop::cell;
            a.update(s,prev,last,9,n!=2,send);prev=s;
            if(n==2)CHECK(!exit);
        }
        CHECK(enter==1&&exit==int(linked)&&a.disabled==!linked);
    }
    // Continuous external ownership blocks STOP. Natural completion requires
    // stable observations and must not produce a late stop into a slide.
    {
        Animation a;auto p=run();enter=exit=0;
        for(int i=0;i<45;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.02;
            if(i>0&&i<9)native(s);
            if(i==3)s.sneakEdge=true;
            if(i>=3&&i<25){s.external=Yield::slide;s.stop=Stop::external;}
            if(i>=3)off(s);
            a.update(s,p,last,9,true,send);p=s;
            CHECK(!exit);
        }
        CHECK(enter==1&&!a.accepted&&!a.disabled);
    }
    // No-input runaway. The engine "accepts" but both flags stay set.
    for(int fps:{30,60,120,165}){
        Animation a;auto prev=run();enter=exit=0;unsigned recovered=0;
        for(int i=0;i<fps*3;++i){
            auto s=run();s.frame=100+i;s.time=1+i/double(fps);
            if(i>0)native(s);
            if(i>1)off(s);
            a.update(s,prev,last,9,true,send);prev=s;
            recovered+=s.e4.token.recover;
        }
        CHECK(enter==1&&exit==3&&a.disabled&&recovered==2);
        a.resetEpoch();CHECK(a.disabled);
    }
    // Replay an ordinary 346 ms blend, a rejected stop, a cell crossing
    // during acknowledgement, and a real residual requiring a retry.
    for(int scenario=0;scenario<5;++scenario){
        Animation a;auto prev=run();enter=exit=0;
        double dispatched[3]{};
        bool cleared=false;
        for(int i=0;i<155;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.01;
            s.pos={float(i),float(i-4),0};
            if(i>=4&&scenario==2)s.cell=99;
            const bool boundary=i==4&&scenario==2;
            if(boundary)s.stop=Stop::cell;
            const auto quiet=scenario==3?48:scenario==4?92:scenario==1?30:38;
            if(i>0&&i<quiet)native(s);
            if(i>=3)off(s);
            if(i==2)a.token.owner="Vanilla"; // display label is not the receipt
            if(i==3)a.token.owner="None";
            auto respond=[&](const Snapshot&,P,bool entry,int& result){
                if(entry){++enter;result=1;}
                else {
                    if(exit>=3){++exit;return false;}
                    dispatched[exit++]=s.time;
                    result=scenario!=1||exit==3;
                }
                return true;
            };
            a.update(s,prev,last,9,!boundary,respond);prev=s;
            if(boundary)CHECK(s.e4.token.cellHandoff&&a.accepted&&a.token.pending);
            if(s.e4.token.stopped){
                CHECK(s.e4.token.firstStop>=1029&&s.e4.token.firstStop<=1031);
                CHECK(!s.e4.token.watchArmed&&s.e4.token.afterStopXY>0);
                CHECK(int(s.e4.token.extraStops)==exit-1);
                cleared=true;
            }
        }
        CHECK(cleared&&enter==1&&!a.disabled&&exit==(scenario==1||scenario==4?3:scenario==3?2:1));
        if(exit>1)CHECK(dispatched[1]-dispatched[0]>=(scenario==1?.079:.379));
        if(exit>2)CHECK(dispatched[2]-dispatched[0]>=(scenario==1?.199:.759));
    }
    // Release before crossing, on the crossing packet or on the next
    // packet. A different manager, stale input or teleport invalidates it.
    for(int mode=0;mode<9;++mode){
        Animation a;auto prev=run();enter=exit=0;
        for(int i=0;i<8;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.02;
            s.pos={-21401.f,float(i-3)*4.f,950.f};
            if(i)native(s);
            if(i>=3){s.cell=7;if(mode==3)s.form++;if(mode==4)s.pos.z+=500;
                if(mode==5)s.player++;if(mode==6)s.time+=1.;if(mode==7)s.e4.token.generation++;}
            if(i==3)s.stop=Stop::cell;
            if(i>=(mode==0?2:mode==1?3:4))off(s);
            a.update(s,prev,last,mode==8&&i>=3?11:9,i!=3,send);
            if(i==3)CHECK(s.e4.token.cellHandoff==(mode<3));
            prev=s;
        }
        CHECK(enter==1&&exit==(mode<3?1:0));
    }
    // A re-press protects the current grant from a queued or scheduled stop.
    for(bool queued:{true,false}){
        Animation a;AnimationMail job;
        auto prev=run();enter=exit=0;
        bool cancelled=false;
        for(int i=0;i<55;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.02;
            if(i)native(s);
            if(i==2||i==54)off(s);
            if(i==2&&queued){
                auto defer=[&](const Snapshot&,P,bool,int&){s.e4.queued=true;return false;};
                a.update(s,prev,last,9,true,defer);
                job.post(s,9,false,7,33348);
            }else if(i==3&&queued){
                job.watch(s,9,false,a,&prev);
                CHECK(job.revoked&&job.collect(s,a)&&!s.e4.exit);
            }else a.update(s,prev,last,9,true,send);
            cancelled|=s.e4.token.stopCancelled;
            if(i==53)CHECK(!a.disabled&&enter==1&&exit==int(!queued));
            prev=s;
        }
        CHECK(cancelled&&exit==(queued?1:2));
    }
    // Only one handoff for W -> WD -> D while movement is maintained.
    // An actual key-up with residual actor flags still triggers recovery.
    {
        auto prev=run();Animation a;enter=exit=0;
        for(int i=0;i<65;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.02;
            if(i)native(s);
            if(i>=2){s.buttons=i==2?25:24;s.forward=i==2?1.f:0.f;s.right=1;s.move=resolve(1,s.forward,0);}
            if(i==64)off(s);
            a.update(s,prev,last,9,true,send);prev=s;
            if(i==63)CHECK(enter==1&&exit==1&&a.accepted);
        }
        CHECK(exit==2);
    }
    // A new sprint rise during the old quiet window is not ours to stop.
    {
        auto prev=run();Animation a;enter=exit=0;
        for(int i=0;i<13;++i){
            auto s=run();s.frame=100+i;s.time=1+i*.02;
            if(i&&i!=3)native(s);
            if(i==2||i==3||i>=6)off(s);
            a.update(s,prev,last,9,true,send);prev=s;
            if(i==4)CHECK(!a.accepted&&s.e4.token.stopCancelled);
        }
        CHECK(enter==1&&exit==1);
    }
    // After an unambiguous change in actor or graph, refuse scoped stops
    // without an accepted, generation-matched linked request.
    for(int i=0;i<8;++i){
        auto s=run();native(s);off(s);auto& grant=s.e4.token;
        grant.id=70;grant.pending=grant.proof=true;
        if(i==1)grant.proof=false;
        if(i==2)grant.pending=false;
        if(i==3)s.toggled=true;
        if(i==4)s.e4.sync=1;
        if(i==5)s.external=Yield::traversal;
        if(i==6)s.camera=0;
        if(i==7)grant.id=0;
        CHECK(stopEligible(s,grant)==(i==0));
    }
    for(auto mode:{AnimationMode::OwnedSprintDirectional,AnimationMode::OwnedSprintForward}){
        for(auto dir:{F,FR,R,BR,B,BL,L,FL}){
            auto s=run();
            s.e4.mode=mode;s.move.dir=dir;
            if(dir==FR){s.buttons=25;s.right=1;}
            if(dir==FL){s.buttons=21;s.right=-1;}
            bool permitted=dir==F||(mode==AnimationMode::OwnedSprintDirectional&&(dir==FR||dir==FL));
            CHECK(startEligible(s)==permitted);
        }
    }
    // An accepted entry is not sent again in a held window, even if
    // the graph never acknowledges. No unproven exit may be sent.
    for(int rejected=0;rejected<2;++rejected){
        accepted=!rejected;enter=exit=0;Animation a;auto old=run();
        for(int n=0;n<200;n++){
            auto s=run();s.frame=100+n;s.time=1+n*.015;
            a.update(s,old,last,9,true,send);old=s;
        }
        CHECK(enter==1&&!exit&&a.disabled==!rejected);
    }
    accepted=true;
#include "e43.inc"
    std::puts("E42 linked start/stop, delayed activation, 24 handoffs, bounded watchdog, 30-165 FPS checked.");
    for(bool automatic:{true,false})for(int gun:{4,6,7,8}){
        cfg.autoResume=automatic;
        Combat c;
        auto old=run(),s=old;s.gun=gun;s.stop=Stop::combat;
        c.update(s,old,last,true,cfg);CHECK(!s.e4.resumeRequest);
        auto next=run();c.update(next,s,{},true,cfg);
        CHECK(next.e4.resumeRequest==automatic);
        CHECK((next.stop==Stop::ok)==automatic);
        auto again=run();c.update(again,next,last,true,cfg);CHECK(!again.e4.resumeRequest);
        auto released=run();released.sprint=false;c.update(released,again,last,true,cfg);
        CHECK(!c.manual&&!c.waiting);
        s=run();c.update(s,released,{},true,cfg);CHECK(!s.e4.resumeRequest&&s.stop==Stop::ok);
    }
    for(int i=0;i<6;i++){
        cfg.autoResume=true;Combat c;auto old=run(),aim=old;
        aim.stop=Stop::otherCamera;aim.guard="zoomAnimationADS";aim.form=0;aim.gun=6;
        c.update(aim,old,last,true,cfg);CHECK(c.waiting);
        auto end=run();
        if(i==0)end.sprint=false;
        if(i==1)end.camera=0;
        if(i==2)end.external=Yield::traversal;
        if(i==3)end.form++;
        if(i==4)end.stop=Stop::exhausted;
        if(i==5)end.move={};
        c.update(end,aim,{},true,cfg);
        CHECK(!c.waiting&&!end.e4.resumeRequest);
    }
    auto path=std::filesystem::temp_directory_path()/L"WOF-e4-test-options.ini";
    {std::ofstream f(path);f<<"[Movement]\nBackend=E2\n[Animation]\nMode=Automatic\n[CombatTransition]\nAutoResumeSprint=0\n[ActionPoints]\nEnabled=1\nDrainMultiplier=1.5\n";}
    auto ok=readSettings(path.c_str());
    CHECK(!ok.nativeDiagonalProbe);
    CHECK(ok.errors==0&&ok.animation==AnimationMode::ObserveOnly&&ok.legacyAnimationRequested&&
          !ok.autoResume&&ok.apEnabled&&ok.drain==1.5f);
    {std::ofstream f(path);f<<"[Movement]\nBackend=E2\n[Animation]\nMode=PairedProbe\n";}
    const auto probe=readSettings(path.c_str());
    CHECK(probe.errors==0&&probe.animation==AnimationMode::ObserveOnly&&probe.legacyAnimationRequested);
    {std::ofstream f(path);f<<"[Movement]\nBackend=E2\n[Animation]\nMode=Bad\n[CombatTransition]\nAutoResumeSprint=2\n[ActionPoints]\nEnabled=-1\nDrainMultiplier=nan\n";}
    auto bad=readSettings(path.c_str());
    for(auto mode:{AnimationMode::ObserveOnly,AnimationMode::OwnedSprintForward,AnimationMode::OwnedSprintDirectional}){
        {std::ofstream f(path);f<<"[Animation]\nMode="<<animationNames[int(mode)]<<"\n";}
        CHECK(readSettings(path.c_str()).animation==mode);
    }
    for(const auto* raw:{"0","1","2","bad"}){
        {std::ofstream f(path);f<<"[Movement]\nBackend=E2\n[Animation]\nMode=OwnedSprintDirectional\nNativeDiagonalProbe="<<raw<<"\n";}
        const auto v=readSettings(path.c_str());
        CHECK(v.nativeDiagonalProbe==(*raw=='1'));
        CHECK(v.errors==int(*raw!='1'&&*raw!='0'));
    }
    std::filesystem::remove(path);
    CHECK(bad.errors==4&&bad.animation==AnimationMode::Disabled&&bad.autoResume&&!bad.apEnabled&&bad.drain==1);
    puts("E4 event ownership, single requests, direction fallback, manual/automatic combat and INI checks passed");
}
