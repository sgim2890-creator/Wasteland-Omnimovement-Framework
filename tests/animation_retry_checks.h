#pragma once
// 20261229-125312-401-12956. Times, directions and applied/denied outcomes
// are from the capture. Event responses after the denial are synthetic.
inline int animationRetryChecks(){
    Settings config;
    Result written,miss;
    written.seen=written.applied=written.unifiedWrite=true;written.speedSkip="none";
    miss.seen=true;miss.speedSkip="externalSpeed";
    auto sample=[](uint64_t frame,double ms,uint64_t session=94){
        auto s=run();
        s.frame=frame;s.time=.001*ms;s.sector.session=session;
        s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.speed.active=s.speed.virtualRun=s.speed.permitted=true;
        s.pose.names=true;s.pose.graph=0;
        return s;
    };
    auto step=[](Animation& a,AnimationMail& job,Snapshot& s,const Snapshot& old,
                 const Result& last,const Settings& cfg,P identity=9){
        a.update(s,old,last,identity,true,[&](const Snapshot&,P,bool,int&){
            s.e4.queued=true;return false;
        },cfg);
        if(s.e4.queued)job.post(s,identity,true,7,11);
    };
    Animation bridge;AnimationMail mail;
    auto old=sample(273,10544.4883);old.pose.graph=48;
    auto first=sample(274,10561.1066);
    step(bridge,mail,first,old,written,config);
    CHECK(first.e4.queued&&first.e4.token.id==274);
    CHECK(!mail.claim(first,9,7,11,11,first.time+.002,true,false));
    CHECK(mail.collect(first,bridge,&miss));
    CHECK(first.e4.waitingForValidWrite&&!bridge.accepted&&!bridge.inhibit&&!bridge.token.id);
    CHECK(!std::strcmp(first.e4.noCurrentWriteReason,"externalSpeed")&&!bridge.watch.id);
    for(int n=0;n<5;n++){
        auto cfg=config;auto denial=miss;Animation a;AnimationMail task;
        auto s=sample(274,10561.1066);
        switch(n){
        case 0:cfg.retryOnValidWrite=false;break;
        case 1:cfg.maxAnimationRetries=0;break;
        case 2:denial.speedSkip="actorChanged";break;
        case 3:denial.speedSkip="externalOrAction";break;
        case 4:denial.speedSkip="gameplayRestriction";break;
        }
        step(a,task,s,old,written,cfg);
        CHECK(!task.claim(s,9,7,11,11,s.time+.002,true,false));
        CHECK(task.collect(s,a,&denial)&&!a.retry.waiting&&a.inhibit&&!a.watch.id);
    }
    auto next=sample(275,10578.8551);
    step(bridge,mail,next,first,miss,config);
    CHECK(next.e4.waitingForValidWrite&&!next.e4.queued);
    auto retry=sample(276,10600.5331);
    const auto waiting=bridge;
    step(bridge,mail,retry,next,written,config);
    CHECK(retry.e4.queued&&retry.e4.token.id==276&&retry.e4.retries==1);
    {
        auto valid=mail;auto a=bridge;auto live=retry;
        CHECK(valid.claim(live,9,7,11,11,live.time+.002,false,true));
        CHECK(!valid.claim(live,9,7,11,11,live.time+.003,false,true));
        valid.result.enter=true;valid.result.entered=1;valid.result.token.start=10602.5331;
        valid.state=AnimationMail::State::completed;
        CHECK(valid.collect(live,a,&written));
        CHECK(a.accepted&&a.watch.tracks(a.token)&&!a.retry.waiting&&!a.retry.session);
        CHECK(!std::strcmp(live.e4.animationRetryResult,"accepted")&&!live.e4.token.proof);
        auto observed=sample(277,10620.84);
        observed.e4.sprinting=1;
        step(a,valid,observed,live,written,config);
        CHECK(observed.e4.token.confirmed&&!observed.e4.queued);
        auto released=sample(278,10638.06);
        released.e4.sprinting=1;released.vanilla=true;released.buttons=1;released.sprint=false;
        int stopsSent=0;
        a.update(released,observed,written,9,true,[&](const Snapshot&,P,bool entering,int& accepted){
            if(!entering)++stopsSent;
            accepted=1;return true;
        },config);
        CHECK(stopsSent==1&&a.watch.tracks(a.token)&&a.token.id==276&&a.token.pending);
    }
    // Session cancellation before re-admission. Positive speed never
    // authorises a retry through an unrelated direction or protected state.
    for(int scenario=0;scenario<19;scenario++){
        Animation a=waiting;AnimationMail job;
        auto s=sample(276,10600.5331);P id=9;
        switch(scenario){
        case 0:s.sprint=false;break;
        case 1:s.buttons=16;s.move={};break;
        case 2:s.stop=Stop::exhausted;s.ap=0;break;
        case 3:s.e4.primary=true;break;
        case 4:s.secondaryHeld=true;break;
        case 5:s.gun=4;break;
        case 6:s.external=Yield::slide;break;
        case 7:s.external=Yield::traversal;break;
        case 8:s.e4.sprinting=1;break;
        case 9:s.vanilla=true;break;
        case 10:s.pose.graph=48;break;
        case 11:s.e4.token.generation++;break;
        case 12:s.sector.session++;break;
        case 13:s.player++;break;
        case 14:s.cell++;break;
        case 15:s.form++;break;
        case 16:id++;break;
        case 17:s.stop=Stop::menu;break;
        case 18:s.camera=0;break;
        }
        step(a,job,s,next,written,config,id);
        CHECK(!a.retry.waiting&&!s.e4.queued&&!a.accepted&&!a.token.id);
    }
    for(int scenario=0;scenario<7;scenario++){
        auto job=mail;auto s=retry;
        switch(scenario){
        case 0:s.sprint=false;break;
        case 1:s.sector.session++;break;
        case 2:s.pose.graph=48;break;
        case 3:s.speed.permitted=false;break;
        case 4:s.e4.sprinting=1;break;
        case 5:job.result.retryDeadline=s.time+.001;break;
        case 6:break; // no current filter callback
        }
        CHECK(!job.claim(s,9,7,11,11,s.time+.002,false,scenario!=6));
    }
    {
        auto job=mail;auto a=bridge;auto s=retry;
        CHECK(job.claim(s,9,7,11,11,s.time+.002,false,true));
        job.result.enter=true;job.result.entered=0;
        job.state=AnimationMail::State::completed;
        CHECK(job.collect(s,a,&written)&&!a.retry.waiting&&a.inhibit&&!a.accepted);
    }
    // Two denied retry reservations are the maximum, including when
    // decisions alternate accepted/denied for every other filter call.
    CHECK(!mail.claim(retry,9,7,11,11,retry.time+.002,true,false));
    CHECK(mail.collect(retry,bridge,&miss)&&bridge.retry.waiting);
    auto n=sample(277,10620.84);step(bridge,mail,n,retry,miss,config);
    auto m=sample(278,10638.06);step(bridge,mail,m,n,written,config);
    CHECK(m.e4.queued&&m.e4.retries==2);
    CHECK(!mail.claim(m,9,7,11,11,m.time+.002,true,false));
    CHECK(mail.collect(m,bridge,&miss)&&!bridge.retry.waiting&&bridge.inhibit);
    CHECK(!std::strcmp(m.e4.animationRetryResult,"retryLimit"));
    {
        auto a=waiting;AnimationMail job;auto prev=next;
        for(int i=0;i<10;i++){
            auto now=sample(276+i,10600.53+i*20.);
            step(a,job,now,prev,miss,config);prev=now;
            CHECK(!now.e4.queued);
        }
        CHECK(!a.retry.waiting&&a.inhibit);
    }
    // The second NoCurrentWrite was followed immediately by FR. Cancel
    // native admission and leave that new direction to the private pose.
    {
        Animation a;AnimationMail job;
        auto prev=sample(2247,54121.4302,2114);prev.pose.graph=48;
        auto s=sample(2248,54138.0618,2114);
        step(a,job,s,prev,written,config);
        CHECK(!job.claim(s,9,7,11,11,s.time+.002,true,false));
        CHECK(job.collect(s,a,&miss)&&a.retry.waiting);
        auto right=sample(2249,54161.1461,2114);
        right.buttons=25;right.right=1;right.move=resolve(1,1,0);
        right.sector.virtualDiagonal=right.sector.virtualPose=right.sector.fallback=true;
        step(a,job,right,s,miss,config);
        CHECK(!a.retry.waiting&&!a.inhibit&&!right.e4.queued&&!a.token.id);
    }
    std::puts("E46a NoCurrentWrite: #274 eligible again at #276; #2248 cancelled on FR; bounded retry, no replay of sent events.");
    return 0;
}
