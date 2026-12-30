#pragma once
#include "MovementSpeed.h"
#include "ActionPoints.h"

// The importer has already required adjacent same-binding F+Shift rows,
// complete live gates, a private state at rest and a prior E2 write.
// Absent raw actor flags and pointer identity are represented by run().
// Compare only the input decisions. There is no graph or AP receipt here.
int replay641route(){
    Settings cfg;
    cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
    cfg.animation=AnimationMode::OwnedSprintDirectional;
    cfg.diagonalPose=cfg.apEnabled=cfg.speed.enabled=true;
    unsigned rows=0,legacyStarts=0,unifiedStarts=0,privateProposals=0;
    uint64_t frame,session;
    U oldButtons;
    float oldAP,ap,before,after;
    double oldMs,ms;
    while(std::cin>>frame>>session>>oldMs>>ms>>oldButtons>>oldAP>>ap>>before>>after){
        CHECK(frame>1&&session&&ms>oldMs&&ms-oldMs<120&&before>0&&after>0);
        Result written;written.applied=written.seen=written.unifiedWrite=true;
        written.before=before;written.after=after;
        for(bool unified:{false,true}){
            UnifiedSprintRoute route;
            Animation native;
            PoseBridge arms;
            auto old=run();
            old.e4.mode=cfg.animation;old.e4.graphAvailable=1;
            old.pose.names=true;old.pose.graphKey=1;old.pose.graph=0;old.sector.session=session;
            old.slide.mask=0;
            auto s=old;
            old.frame=frame-1;old.time=oldMs*.001;old.ap=oldAP;old.buttons=oldButtons;
            s.frame=frame;s.time=ms*.001;s.ap=ap;
            cfg.unifiedGraph=unified;
            route.select(old,Snapshot{},cfg,true,true);selectPosePolicy(old,Snapshot{},cfg);
            route.select(s,old,cfg,true,true);selectPosePolicy(s,old,cfg);
            auto intercept=[&](const Snapshot&,P,bool entry,int& result){
                if(entry)++(unified?unifiedStarts:legacyStarts);
                result=-1;return false;
            };
            native.update(s,old,written,9,true,intercept,cfg);
            const auto queued=arms.queue(s,9,7,true,written.applied&&poseSector(old),false);
            CHECK(queued==unified);
            if(queued&&arms.start)++privateProposals;
        }
        ++rows;
    }
    CHECK(std::cin.eof()&&rows&&legacyStarts==rows&&!unifiedStarts&&privateProposals==rows);
    std::printf("E641 replay rows %u legacy native starts %u unified native starts %u private proposals %u. Decision only.\n",
        rows,legacyStarts,unifiedStarts,privateProposals);
    return 0;
}

// Mocked acknowledgements only. Exercise the same intent, speed, AP, private
// state and native watchdog decisions used by the input and dispatch pumps.
int unifiedGraphChecks(){
    Settings cfg;
    CHECK(!cfg.unifiedGraph);
    cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
    cfg.animation=AnimationMode::OwnedSprintDirectional;
    cfg.diagonalPose=cfg.apEnabled=cfg.speed.enabled=cfg.unifiedGraph=true;
    std::fill_n(cfg.omni.direction,8,true);
    cfg.speed.rearMode=1;
    auto input=[](U mask,unsigned i=0,int hz=100,float scale=.85f){
        auto s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.frame+=i;s.time+=double(i)/hz;s.dt=1.f/hz;s.gameDt=scale/hz;
        s.e4.graphAvailable=1;s.pose.names=true;s.pose.graphKey=1;s.pose.graph=0;
        s.yaw=s.actor=0;s.pos={0,0,0};s.slide.mask=0;
        s.speed.ready=true;s.speed.modifier=1;s.speed.gameplay="ok";
        s.speed.encumbered=s.speed.injured=0;
        s.buttons=mask;s.sprint=(mask&16u)!=0;
        auto axes=mappedAxes(mask&15u);
        s.right=axes.x;s.forward=axes.y;s.move=resolve(s.right,s.forward,0);
        return s;
    };
    Result last;last.applied=last.seen=last.unifiedWrite=true;last.before=350;last.after=525;
    for(int hz:{30,60,90,120,144,165})for(float scale:{.85f,1.f}){
        UnifiedSprintRoute mode;
        PoseBridge arms;
        Animation native;
        ForwardSector sector;
        Snapshot old;
        int calls=0,grants=0,exits=0;
        auto send=[&](const Snapshot&,P,bool,int& result){++calls;result=1;return true;};
        unsigned i=0;
        for(unsigned key:{1u,5u,1u,9u,1u,2u,6u,4u,5u,1u,9u,8u,10u,2u,10u,8u,9u,1u,5u,4u,6u,2u,1u,0u}){
            const int count=key==1?hz/2:3;
            for(int j=0;j<count;++j){
                auto s=input(key?key|16u:0u,i++,hz,scale);
                s.pose.graph=arms.grant&&!arms.stopping?48:0;
                if(old.frame){
                    s.pos.x=old.pos.x+old.move.unit.x*350*s.gameDt;
                    s.pos.y=old.pos.y+old.move.unit.y*350*s.gameDt;
                }
                CHECK(!std::strcmp(mode.select(s,old,cfg,true,true),"none")&&s.unifiedGraph);
                selectPosePolicy(s,old,cfg);checkPoseSample(s,old);
                sector.update(s,old,old.frame!=0,false);
                native.update(s,old,last,9,old.frame!=0,send,cfg);
                CHECK(!native.token.id&&!native.accepted&&!native.watch.sent&&!calls);
                if(key){
                    CHECK(s.sector.session==99&&s.sector.virtualPose&&wantArms(s));
                    CHECK(ActionPoints::candidate(s,cfg));
                    DirectionalPace pace;
                    CHECK(!std::strcmp(MovementSpeedController::classify(s,old,cfg,pace),"none"));
                    CHECK(s.speed.virtualRun&&!s.speed.native&&s.speed.state==Pace::Sprint);
                    const float expected=key==2?420.f:key==6||key==10?472.5f:525.f;
                    CHECK(std::abs(s.speed.target-expected)<.005f);
                }
                bool written=old.frame&&poseSector(old)&&old.sector.session==s.sector.session;
                if(arms.queue(s,9,7,true,written,false,cfg.poseOptions)){
                    CHECK(arms.start==bool(key));
                    CHECK(arms.claim(s,9,7,s.time,false,true));
                    if(arms.start)++grants;else ++exits;
                    arms.receipt(s,9,true,1,"accepted",s.pose);
                }
                if(key&&old.frame)CHECK(arms.grant==100&&s.pose.held&&!arms.stopping);
                old=s;
            }
        }
        CHECK(!calls&&grants==1&&exits==1&&!arms.grant&&!arms.locked);
    }
    // The real speed path supplies one eligible write, not two AP sources.
    for(int gate=0;gate<13;++gate){
        auto prior=input(17),s=input(17,1);s.pos.y=4.f;
        s.unifiedGraph=true;prior.unifiedGraph=true;
        prior.sector.virtualPose=true;prior.sector.session=99;
        s.sector=prior.sector;
        switch(gate){
        case 0:break;
        case 1:s.vanilla=true;break;
        case 2:s.e4.sprinting=1;break;
        case 3:s.toggled=true;break;
        case 4:s.camera=0;break;
        case 5:s.ap=0;break;
        case 6:s.e4.driven=1;break;
        case 7:s.secondaryHeld=true;break;
        case 8:s.stop=Stop::limited;s.slide.reserve=true;break;
        case 9:s.jumpEdge=true;break;
        case 10:s.sneakEdge=true;break;
        case 11:s.e4.primary=true;break;
        case 12:s.buttons=29;break;
        }
        CHECK(wantArms(s)==(gate==0));
        PoseBridge privateState;
        CHECK(privateState.queue(s,9,7,true,true,false)==(gate==0));
        if(gate==12)continue; // opposed axes prohibit entry, AP checked separately
        ActionPoints points;int charges=0;
        auto quote=[](P,float){return .5f;};
        auto debit=[&](P,float due){++charges;return due;};
        points.update(s,prior,last,true,cfg,true,1,quote,debit);
        points.update(s,prior,last,true,cfg,true,1,quote,debit);
        CHECK(charges==(gate?0:1));
        if(!gate)CHECK(s.e4.apDuplicatePrevented);
    }
    {
        // Repeated short Shift cycles, C handoff and zeroed axes. A valid
        // receipt may be retired once. It must not leak into the next cycle.
        Snapshot old;
        ForwardSector sector;
        UnifiedSprintRoute mode;
        PoseBridge arms;
        Animation native;
        int entered=0,exited=0,calls=0;
        auto send=[&](const Snapshot&,P,bool,int&){++calls;return false;};
        for(unsigned cycle=0;cycle<12;++cycle){
            for(unsigned tick=0;tick<7;++tick){
                auto s=input(tick<4?17u:tick==4?(cycle%3==0?17u:cycle%3==1?1u:16u):0u,
                             cycle*7+tick);
                s.pose.graph=tick>=2&&tick<=4?48:0;
                if(tick==4&&cycle%3==0){
                    s.slide.id=s.frame;s.slide.reserve=true;s.stop=Stop::limited;
                    s.guard="slideExclusive";s.slide.keyEdge=true;
                }
                mode.select(s,old,cfg,true,true);selectPosePolicy(s,old,cfg);
                checkPoseSample(s,old);sector.update(s,old,bool(old.frame),false);
                native.update(s,old,last,9,true,send,cfg);
                const bool written=poseSector(old)&&old.sector.session==s.sector.session;
                const bool queued=arms.queue(s,9,7,true,written,false,cfg.poseOptions);
                CHECK(queued==(tick==1||tick==4));
                if(queued){
                    CHECK(arms.claim(s,9,7,s.time,false,tick==1));
                    if(arms.start)++entered;else ++exited;
                    arms.receipt(s,9,true,1,"accepted",s.pose);
                }
                if(tick==4)CHECK(!ActionPoints::candidate(s,cfg)&&arms.stopping);
                if(tick>4)CHECK(!arms.grant&&!s.pose.held);
                old=s;
            }
        }
        CHECK(!calls&&entered==12&&exited==entered);
    }
    {
        // Switching a live LegacyForward ticket cannot orphan a STOP debt.
        auto legacy=cfg;legacy.unifiedGraph=false;
        Snapshot old=input(17),current=input(17,1);
        ForwardSector sector;UnifiedSprintRoute mode;Animation native;
        int starts=0,stopsSent=0;
        auto send=[&](const Snapshot&,P,bool entry,int& result){
            if(entry)++starts;else ++stopsSent;result=1;return true;
        };
        mode.select(current,old,legacy,true,true);
        selectPosePolicy(current,old,legacy);sector.update(current,old,true,false);
        native.update(current,old,last,9,true,send,legacy);
        CHECK(!current.unifiedGraph&&starts==1&&native.accepted);
        AnimationMail mail;mail.post(current,9,true,7,4);
        auto stale=current;stale.unifiedGraph=true;
        CHECK(mail.check(stale,9,current.time)!=nullptr);
        old=current;current=input(17,2);
        current.vanilla=true;current.e4.sprinting=1;
        mode.select(current,old,cfg,true,true);
        selectPosePolicy(current,old,cfg);sector.update(current,old,true,false);
        native.update(current,old,last,9,true,send,cfg);
        CHECK(!wantArms(current)&&stopsSent==1&&native.token.proof&&native.token.pending);
        for(unsigned n=3;n<18;++n){
            old=current;current=input(17,n);
            mode.select(current,old,cfg,true,true);
            selectPosePolicy(current,old,cfg);sector.update(current,old,true,false);
            native.update(current,old,last,9,true,send,cfg);
        }
        CHECK(starts==1&&stopsSent==1&&!native.token.id&&canStartPose(current));
    }
    {
        // No native takeover while state 48 is unconfirmed or still active.
        UnifiedSprintRoute mode;
        Snapshot old=input(17),s=input(17,1);
        mode.select(s,old,cfg,true,false);CHECK(!s.unifiedGraph);
        mode.select(s,old,cfg,false,true);CHECK(!s.unifiedGraph);
        mode.select(s,old,cfg,true,true);CHECK(s.unifiedGraph);
        s.pose.reason="attemptLimit";
        for(unsigned i=2;i<=5;++i){
            old=s;s=input(i==2?17:0,i);
            if(i==3)s.pose.graph=48;
            mode.select(s,old,cfg,true,true);
            CHECK(s.unifiedGraph==(i!=5));
        }
        old=s;s=input(17,6);s.e4.token.generation=8;
        mode.select(s,old,cfg,true,true);CHECK(s.unifiedGraph&&!mode.fallback);
    }
    return 0;
}
