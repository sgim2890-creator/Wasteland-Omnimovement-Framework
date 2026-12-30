#pragma once
// 20261229-175125-206-30204, seven Native -> private gaps. Start/stop
// receipts, native falling edges, buttons, sessions, writes and times are
// transcribed from the high-resolution trace. Object addresses are equality
// fixtures. The replay tests earliest admission, not animation latency.
inline int animationHandoffChecks(){
    struct Gap {
        unsigned frame,request,originalSession,stop,session,oldSent,oldObserved,priorKeys,keys,write;
        double stopMs,priorMs,offMs,nextMs,observedMs;
    };
    constexpr Gap cases[]{
        {462,437,284,445,284,469,471,25,24,0,12594.8786,12903.2469,12923.8277,12940.5181,13094.8569},
        {967,905,904,945,904,975,977,21,21,1,21140.5954,21442.3041,21454.6566,21471.0468,21612.5466},
        {1360,1340,1339,1344,1339,1366,1368,21,21,1,27983.9253,28287.3792,28307.5383,28326.6657,28476.8224},
        {1532,1506,1505,1514,1505,1539,1541,25,25,1,31397.8462,31705.5022,31722.0816,31741.0531,31883.9014},
        {2297,2101,1999,2280,1999,2304,2306,25,25,1,45047.6946,45356.3040,45373.8375,45391.7884,45542.1504},
        {2515,2444,1999,2498,1999,2523,2525,25,25,1,49050.4718,49348.7968,49363.8909,49377.2061,49526.2457},
        {3084,3039,2952,3067,3076,3091,3093,18,18,0,57752.5535,58049.8521,58068.9725,58086.0680,58242.7929}
    };
    auto sample=[](U frame,U session,U mask,double ms){
        auto s=run();
        s.e4.mode=AnimationMode::OwnedSprintDirectional;s.e4.graphAvailable=1;
        s.frame=frame;s.time=ms*.001;s.buttons=mask;s.sprint=(mask&16)!=0;
        const Vec v=mappedAxes(mask);
        s.right=v.x;s.forward=v.y;s.move=resolve(s.right,s.forward,0);
        s.sector.session=session;
        s.sector.virtualPose=s.move.dir!=F&&s.move.dir!=None;
        s.sector.fallback=s.sector.virtualDiagonal=frontDiagonal(s.move.dir);
        s.pose.names=true;s.pose.graphKey=77;s.pose.graph=0;
        s.yaw=0;s.pos={0,0,0};
        return s;
    };
    unsigned immediate=0,nextTick=0,unwanted=0;
    double oldTotal=0.;
    auto trap=[&](const Snapshot&,P,bool,int&){++unwanted;return false;};
    for(const auto& g:cases){
        oldTotal+=g.observedMs-g.offMs;
        auto prior=sample(g.frame-1,g.session,g.priorKeys,g.priorMs);
        prior.vanilla=true;prior.e4.sprinting=1;
        Animation a;
        a.player=prior.player;a.form=prior.form;a.cell=prior.cell;a.identity=9;
        a.accepted=a.actorSeen=true;
        auto& t=a.token;
        t.id=g.request;t.generation=7;t.proof=t.pending=true;
        t.owner="WOF";t.intentSession=g.originalSession;t.actorBefore=t.graphBefore=0;
        if(g.originalSession!=g.session)t.released=g.stopMs;
        a.watch.arm(t);a.watch.linked=true;
        a.watch.sentStop(t,g.stopMs,true);
        prior.e4.token=t;
        CHECK(g.stop<prior.frame);
        PoseBridge bridge;
        auto s=sample(g.frame,g.session,g.keys,g.offMs);
        auto retired=a;
        a.update(s,prior,{},9,true,trap);
        CHECK(s.pose.handoffAuthorized&&a.watch.tracks(a.token)&&a.token.id==g.request);
        CHECK(bridge.queue(s,9,7,true,false,false));
        CHECK(!bridge.claim(s,9,7,s.time,false,false)); // A scheduled write is not a receipt
        CHECK(!std::strcmp(s.pose.handoffReason,"currentWriteUnobserved"));
        CHECK(!bridge.claim(s,9,7,s.time,true,true));
        CHECK(!std::strcmp(s.pose.handoffReason,"currentWriteBlocked"));
        if(!g.write){
            auto next=sample(g.frame+1,g.session,g.keys,g.nextMs);
            a.update(next,s,{},9,true,trap);
            s=next;
            CHECK(bridge.queue(s,9,7,true,false,false));++nextTick;
        }else ++immediate;
        CHECK(s.frame<g.oldSent&&g.oldSent<g.oldObserved);
        CHECK(s.pose.request==s.frame&&s.pose.generation!=0&&s.e4.token.pending);
        for(int i=0;i<9;++i){
            auto wrong=s;
            switch(i){
            case 0:wrong.e4.token.id++;break;
            case 1:wrong.e4.token.generation++;break;
            case 2:wrong.sector.session++;break;
            case 3:wrong.vanilla=true;break;
            case 4:wrong.e4.sprinting=1;break;
            case 5:wrong.external=Yield::slide;break;
            case 6:wrong.secondaryHeld=true;break;
            case 7:wrong.pose.graph=48;break;
            case 8:wrong.e4.token.watchArmed=false;break;
            }
            CHECK(!bridge.claim(wrong,9,7,s.time,false,true));
        }
        CHECK(bridge.claim(s,9,7,s.time,false,true));
        CHECK(!bridge.claim(s,9,7,s.time,false,true));
        // Synthetic receipt, late activation, and graph observations. Never
        // infer actual early acceptance from a historical write.
        bridge.receipt(s,9,true,1,"accepted",s.pose);
        CHECK(bridge.grant==s.frame&&a.watch.tracks(a.token)&&s.pose.held);
        for(int mode=0;mode<4;++mode){
            auto delayed=a;auto arms=bridge;
            auto x=sample(unsigned(s.frame)+1,g.session,mode<2?g.keys:0,g.offMs+85);
            x.pose.graph=48;x.vanilla=mode%2==0;x.e4.sprinting=mode%2;
            delayed.update(x,s,{},9,true,trap);
            CHECK(!x.e4.exit&&!x.e4.token.stopRequest&&!x.pose.handoffAuthorized);
            CHECK(!arms.queue(x,9,7,true,false,false));
            if(mode>=2)CHECK(delayed.watch.tracks(delayed.token)); // still owes cleanup
        }
        auto entered=sample(unsigned(s.frame)+1,g.session,g.keys,g.offMs+40);
        entered.pose.graph=48;
        a.update(entered,s,{},9,true,trap);
        CHECK(!bridge.queue(entered,9,7,true,true,false)&&bridge.entered);
        CHECK(std::abs(entered.pose.handoffDurationMs-40.f)<.01f);
        CHECK(a.watch.tracks(a.token)&&a.token.pending);
        auto cleared=sample(unsigned(s.frame)+2,g.session,g.keys,g.offMs+105);
        cleared.pose.graph=48;
        a.update(cleared,entered,{},9,true,trap);
        CHECK(cleared.e4.token.stopped&&!a.watch.id);
        CHECK(!bridge.queue(cleared,9,7,true,true,false)&&bridge.grant==s.frame);
        // Any missing receipt, continuity break, or foreign action keeps
        // native/weapon routing serialized.
        for(int i=0;i<14;++i){
            auto blocked=retired;
            auto n=sample(g.frame,g.session,g.keys,g.offMs);
            auto p=prior;
            switch(i){
            case 0:blocked.watch.ack=false;break;
            case 1:n.sprint=false;break;
            case 2:n.e4.driven=1;break;
            case 3:n.e4.primary=true;break;
            case 4:n.stop=Stop::exhausted;break;
            case 5:n.stop=Stop::menu;break;
            case 6:n.ground=0;break;
            case 7:n.pose.graphKey++;break;
            case 8:n.pose.names=false;break;
            case 9:p.frame--;break;
            case 10:p.sector.session++;break;
            case 11:p.e4.queued=true;break;
            case 12:n.pose.graph=1;break;
            case 13:n.external=Yield::traversal;break;
            }
            blocked.update(n,p,{},9,true,trap);
            CHECK(!n.pose.handoffAuthorized);
            PoseBridge b;
            CHECK(!b.queue(n,9,7,true,true,false));
        }
    }
    CHECK(immediate==5&&nextTick==2&&!unwanted);
    CHECK(std::abs(oldTotal/7.-166.36)<.01);

    // A live menu toggle is not a renewed Sprint press. Exercise both
    // scheduler and dispatch checks for the held key after a rejected stop.
    for(auto mode:{AnimationMode::OwnedSprintForward,AnimationMode::OwnedSprintDirectional}){
        auto held=[&](U frame,double ms){
            auto s=sample(frame,100,17,ms);
            s.e4.mode=mode;
            s.vanilla=frame>=102;s.e4.sprinting=int(s.vanilla);
            s.sector.poseAllowed=frame<103;
            return s;
        };
        Animation a;
        Result written;written.applied=written.seen=true;
        auto start=held(101,1010);
        auto rejectStop=[](const Snapshot&,P,bool enter,int& result){
            result=int(enter);return true;
        };
        a.update(start,held(100,1000),written,9,true,rejectStop);
        auto live=held(102,1020);
        a.update(live,start,{},9,true,trap);
        CHECK(a.accepted&&a.token.proof&&!a.token.pending);
        auto disabled=held(103,1030);
        a.update(disabled,live,{},9,true,rejectStop);
        CHECK(disabled.e4.exit&&disabled.e4.exited==0&&a.watch.sent==1);
        auto waiting=held(104,1100);
        a.update(waiting,disabled,{},9,true,trap);
        CHECK(!unwanted&&a.token.pending&&!a.watch.pausedForInput);
        auto retry=held(105,1120);
        auto defer=[&](const Snapshot&,P,bool enter,int&){retry.e4.queued=!enter;return false;};
        a.update(retry,waiting,{},9,true,defer);
        CHECK(retry.e4.queued&&retry.e4.token.recover&&retry.e4.token.id==101);
        AnimationMail job;
        job.post(retry,9,false,7,42);
        for(int n=0;n<5;++n){
            auto changed=retry;
            switch(n){
            case 0:changed.sector.session++;break;
            case 1:changed.buttons|=32;break;
            case 2:changed.sector.poseAllowed=true;break;
            case 3:changed.external=Yield::slide;break;
            case 4:changed.toggled=true;break;
            }
            auto stale=job;
            CHECK(!stale.claim(changed,9,7,42,42,1.125,false));
        }
        CHECK(job.claim(retry,9,7,42,42,1.125,false));
    }
    return 0;
}
