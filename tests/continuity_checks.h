#pragma once
#include "Inertia.h"
#include "ActionPoints.h"
#include "omni_checks.h"
int continuityChecks(){
    PoseOptions options;
    options.graceMs=200;options.maxGraceMs=150;
    CHECK(std::abs(options.grace()-.100)<1.e-6);
    options.maxGraceMs=20;CHECK(std::abs(options.grace()-.020)<1.e-6);
    options={};
    auto input=[](int frame,double t,U mask=21,int graph=48){
        auto s=run();s.frame=frame;s.time=t;s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.sector.session=7;s.buttons=mask;s.sprint=(mask&16)!=0;
        auto v=mappedAxes(mask);s.forward=v.y;s.right=v.x;s.move=resolve(s.right,s.forward,0);
        s.sector.virtualDiagonal=s.sector.fallback=frontDiagonal(s.move.dir);
        s.pose.names=true;s.pose.graph=graph;s.pose.graphKey=1;
        s.yaw=0;s.pos={0,0,0};return s;
    };
    CHECK(!omniPoseChecks(input));
    PoseBridge seed;
    auto s=input(10,1.,21,0);
    CHECK(seed.queue(s,9,7,true,true,false)&&seed.claim(s,9,7,1.,false));
    seed.receipt(s,9,true,1,"accepted",s.pose);
    CHECK(seed.blocksNative(s,9,7)&&!seed.blocksNative(s,8,7));
    auto late=seed;
    s=input(11,1.01,17,0);
    CHECK(!late.queue(s,9,7,true,true,false)&&late.stopping&&late.blocksNative(s,9,7));
    s=input(12,1.04,17);
    CHECK(late.queue(s,9,7,true,true,false)&&s.pose.leaving);
    s=input(11,1.02);CHECK(!seed.queue(s,9,7,true,true,false)&&seed.entered);
    // E4.3g 113244, frames 5948..5950. Use the recorded clocks, AP,
    // state and mapped axes. IDs model equality, never live objects.
    for(int variant=0;variant<26;++variant){
        auto bridge=seed;
        Settings cfg;cfg.diagonalPose=true;cfg.mode=Backend::E2;
        cfg.forwardMode=ForwardMode::FullWOFForward;
        cfg.animation=AnimationMode::OwnedSprintDirectional;
        ForwardSector sector;PoseContext ctx;Inertia curve;ActionPoints ap;
        Result written;written.seen=written.applied=true;
        written.before=337.25f;written.after=421.56247f;
        auto make=[&](int frame,double time){
            auto k=input(frame,time,(variant==1||variant==25)?25:21);k.gun=0;
            k.e4.graphAvailable=1;k.actor=k.yaw=0;k.gameDt=.016f;
            k.ap=17.28366f;return k;
        };
        auto old=make(5948,135.9274523);old.ap=17.448387f;old.debit=.16472626f;
        ctx.sample(old,{},9,true);sector.update(old,{},true,false);
        CHECK(!bridge.queue(old,9,7,true,true,false)&&old.pose.held);
        curve.started=old.time-1;curve.active=true;curve.dir=old.move.dir;
        curve.input={old.right,old.forward};
        old.motion.phase=Phase::Cruise;old.motion.entry=1;
        auto edge=make(5949,136.0698246);
        if(variant==2)edge.time=old.time+.181;
        if(variant==3)edge.cell++;
        if(variant==4)edge.sprint=false;
        if(variant==5)edge.buttons=17;
        if(variant==6)edge.ap=0;
        if(variant==7)edge.secondaryHeld=true;
        if(variant==8)edge.external=Yield::traversal;
        if(variant==9)edge.frame++;
        if(variant==10)edge.e4.graphAvailable=-1;
        if(variant==11)edge.e4.token.generation++;
        if(variant==12)cfg.poseOptions.continuity=false;
        if(variant==23)edge.ap-=2; // unexplained positive-AP drop
        if(variant==25)edge.time=old.time+.4127334; // longer WD break #8924 -> #8925
        edge.stop=variant==13?Stop::menu:Stop::cell;
        ctx.sample(edge,old,9,false);
        int charges=0;
        auto settle=[&](Snapshot& k,const Snapshot& prior,const Result& result,bool same){
            ap.update(k,prior,result,same,cfg,true,1.f,[](P,float){return 1.f;},
                [&](P,float){++charges;return 0.f;});
        };
        settle(edge,old,written,false);
        sector.update(edge,old,false,false);
        curve.update(edge,old,written,false,cfg);
        CHECK(!bridge.queue(edge,9,7,true,false,false,cfg.poseOptions));
        Result skipped;Decision d;
        observeE2Request(edge,d,skipped,337.25f,cfg);
        CHECK(!d.extend&&!charges&&edge.motion.phase==Phase::Cancelled);
        if((variant>=2&&variant<=13)||variant==23||variant==25){
            CHECK(!edge.alignment.carried&&!edge.pose.transient&&bridge.stopping);
            continue;
        }
        CHECK(edge.sector.session==5949&&edge.pose.transient&&edge.pose.held&&!bridge.stopping);
        CHECK(edge.pose.graceLeft>37&&edge.pose.graceLeft<38);
        auto next=make(5950,136.087054);
        if(variant==14)next.time=old.time+.181;
        if(variant==15)next.sprint=false;
        if(variant==16)next.stop=Stop::exhausted;
        if(variant==17)next.stop=Stop::menu;
        if(variant==18)next.e4.primary=true;
        if(variant==19)next.gun=4;
        if(variant==20)next.vanilla=true;
        if(variant==21)next.buttons=17;
        if(variant==24)next.ap-=2;
        const P manager=variant==22?10:9;
        ctx.sample(next,edge,manager,true);
        settle(next,edge,skipped,true);
        sector.update(next,edge,true,false);
        curve.update(next,edge,skipped,true,cfg);
        const bool queued=bridge.queue(next,manager,7,true,false,false,cfg.poseOptions);
        CHECK(!charges);
        if(variant>=14){
            CHECK(!next.alignment.carried&&next.motion.phase==Phase::Cancelled);
            CHECK(!bridge.grant||bridge.stopping);
            continue;
        }
        CHECK(!queued&&!bridge.stopping&&bridge.grant==old.pose.request&&
            next.pose.generation==old.pose.generation&&!std::strcmp(next.pose.gap,"resumed"));
        CHECK(next.motion.phase==Phase::Cruise&&next.motion.entry==1);
        Result fresh;
        observeE2Request(next,d,fresh,300.f,cfg);
        CHECK(d.extend&&fresh.planned==375.f); // 300 from this tick, never 421.56 from the last write
    }
    // E4.3c #12919-23: W was held at +79 ms, then WA at +135 ms.
    {
        auto handoff=seed;
        auto k=input(12920,2.,17);
        CHECK(!handoff.queue(k,9,7,true,true,false));
        k=input(12922,2.0794082,17);
        CHECK(!handoff.queue(k,9,7,true,true,false)&&!handoff.stopping);
        auto sustained=handoff;
        k=input(12923,2.1347,21);
        CHECK(!handoff.queue(k,9,7,true,true,false)&&!handoff.stopping&&handoff.entered);
        k=input(12923,2.101,17);
        CHECK(sustained.queue(k,9,7,true,true,false)&&sustained.stopping);
    }
    for(int fps:{30,60,120,165}){
        double step=1./fps;
        auto b=seed;
        auto last=s;
        for(int n=0;n<fps;++n){
            auto k=input(12+n,1.04+n*step,(n%4==1)?17:(n%4==2)?25:21);
            CHECK(!b.queue(k,9,7,true,true,false)&&b.entered&&!b.stopping&&b.serial==1);
            if(n%4==1)CHECK(!std::strcmp(k.pose.phase,"DirectionBridge"));
            last=k;
        }
        b=seed;
        for(int i=0;i<fps/3;++i){
            auto k=input(12+i,1.04+i*step,21,-1);
            checkPoseSample(k,last);
            CHECK(k.stop==Stop::stale);
            CHECK(!b.queue(k,9,7,true,true,false));
            CHECK(b.stopping==(i*step>=.06-1.e-8));
            last=k;
        }
        auto active=input(100,1.4);
        CHECK(b.queue(active,9,7,true,false,false)&&active.pose.leaving);
        // Even very short grace cannot defer real release or exhaustion.
        for(int kind=0;kind<5;++kind){
            b=seed;auto k=input(12,1.04);k.stop=Stop::cell;k.pose.boundary="cellChanged";k.cell=4;
            CHECK(!b.queue(k,9,7,true,true,false)&&!b.stopping&&k.pose.transient);
            k=input(13,1.04+step,kind==0?5:kind==1?16:kind==3?20:kind==4?18:21);
            k.cell=4;
            if(kind==2){k.ap=.063f;k.stop=Stop::exhausted;}
            CHECK(b.queue(k,9,7,true,false,false)&&k.pose.stopSafe&&k.pose.leaving);
            auto old=k;
            k=input(14,1.04+2*step,25);k.cell=4;
            if(kind!=2){
                CHECK(!b.queue(k,9,7,true,true,false)&&!b.stopping&&b.grant==10);
                CHECK(!b.claim(old,9,7,k.time,false));
            }
        }
        b=seed;
        int calls=0;
        for(int i=0;i<fps;++i){
            auto k=input(12+i,1.05+i*step);k.stop=Stop::exhausted;k.ap=0;
            if(b.queue(k,9,7,true,false,false)){
                CHECK(calls<3&&k.pose.retries==unsigned(calls)&&b.claim(k,9,7,k.time,false));
                double deadline=calls==0?0:calls==1?.08:.2;
                CHECK(i*step>=deadline-1.e-8&&i*step<deadline+step+.0001);
                b.receipt(k,9,true,1,"accepted",k.pose);++calls;
            }
        }
        CHECK(calls==3&&b.locked&&b.stopping);
    }
    // Once an exit ran it cannot be retracted. Wait for state 0, then
    // allow a new generation without the old 180 ms restart delay.
    auto b=seed;
    s=input(12,1.05,5);CHECK(b.queue(s,9,7,true,true,false));
    CHECK(b.claim(s,9,7,s.time,false));b.receipt(s,9,true,1,"accepted",s.pose);
    s=input(13,1.06,25);CHECK(!b.queue(s,9,7,true,true,false)&&b.stopping);
    s=input(14,1.07,25,0);CHECK(!b.queue(s,9,7,true,true,false)&&!b.grant&&!b.blocksNative(s,9,7));
    s=input(15,1.08,25,0);CHECK(b.queue(s,9,7,true,true,false)&&s.pose.generation==2);
    CHECK(b.claim(s,9,7,s.time,false));b.receipt(s,9,true,0,"failed",s.pose);
    s=input(16,1.12,25,0);CHECK(!b.queue(s,9,7,true,true,false)&&s.pose.waitMs>200);
    for(Stop stop:{Stop::external,Stop::menu,Stop::air,Stop::controls,Stop::combat,Stop::loading}){
        b=seed;s=input(12,1.05);s.stop=stop;
        CHECK(!b.queue(s,9,7,true,true,false)&&(!b.grant||b.stopping)&&!s.pose.transient);
    }
    b=seed;s=input(12,1.05);s.stop=Stop::cell;s.pose.boundary="cellChanged";
    options.continuity=false;
    CHECK(!b.queue(s,9,7,true,true,false,options)&&b.stopping);
    b=seed;s=input(12,1.05);s.stop=Stop::loading;s.guard="noController";s.form=0;
    CHECK(!b.queue(s,0,7,true,true,false)&&b.stopping&&b.grant);
    auto replaced=b;
    s=input(13,1.07);
    CHECK(!replaced.queue(s,4,7,true,true,false)&&!replaced.grant);
    s=input(13,1.07);
    CHECK(b.queue(s,9,7,true,true,false)&&s.pose.leaving);
    // No front ticket or diagonal slide claim during observed stance lag.
    for(U mask:{21u,25u}){
        DiagonalCrouchGuard guard;Result r{};r.applied=true;
        auto old=input(11,1.,mask);old.zk=true;
        auto edge=input(12,1.02,mask|64);edge.zk=edge.sneakEdge=true;
        guard.update(edge,old,r,true,true);
        CHECK(!fullSlideSource(old,r,mask|64));
        auto k=input(13,1.16,mask);k.zk=true;
        guard.update(k,edge,r,true,true);CHECK(k.stop==Stop::limited&&canDispatchPoseStop(k));
        auto end=input(14,1.18,mask);end.zk=true;end.stop=Stop::stance;
        guard.update(end,k,r,true,true);CHECK(!guard.until);
        guard.update(edge,old,r,true,true);
        k=input(15,1.33,mask);k.zk=true;guard.update(k,edge,r,true,true);CHECK(k.stop==Stop::ok);
    }
    return 0;
}
