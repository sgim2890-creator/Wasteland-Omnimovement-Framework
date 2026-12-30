// Rig65 executes the actual isolated controller. Only engine callback data,
// sampled XY, and the graph's prior idle receipt are fixtures.
static void resume75(){
    using namespace wof::ownership;
    for(float hz:{30.f,45.f,60.f,75.f,90.f,120.f,144.f,165.f})
    for(float scale:{.85f,1.f})for(bool early:{false,true}){
        Rig65 t;
        t.cfg.ownershipMode=3;
        t.s.dt=1.f/hz;t.s.gameDt=scale/hz;
        t.launch();
        for(int i=0;i<int(.25f/t.s.gameDt);++i){t.write65();t.step(false,1);}
        auto& s=t.s;
        const auto start=s.slide;
        const auto age=t.c.elapsed;
        CHECK(t.settlements==1&&start.priorCommand>=80&&start.authorized&&!start.write);
        s.stop=Stop::limited;s.guard="slideExclusive";
        const auto reserveAP=s.ap;
        Manager manager;
        Context ctx{{s.player,s.clock.root,s.clock.manager,s.clock.loaded,s.e4.token.generation,1},
                     s.frame-1,s.time-s.dt,true,false,true};
        const auto lease=manager.TryAcquire(Action::Slide,start.id,Horizontal|Direction|Lower|AP,ctx);
        CHECK(lease&&manager.commit(lease,ctx,true));
        ++ctx.frame;ctx.wall=s.time;CHECK(manager.renew(lease,ctx));
        auto tick=[&](const Result& r,float speed){
            const auto old=s;
            ++s.frame;s.time+=s.dt;s.clock.simTime+=s.gameDt;
            const auto ray=axis(old.slide.world);
            s.pos.x+=speed*s.gameDt*ray.x;s.pos.y+=speed*s.gameDt*ray.y;
            s.stop=Stop::ok;s.guard="none";
            s.slide={};s.slide.safeGround=s.slide.legacyUnavailable=s.slide.providerVerified=true;s.slide.mask=1;
            t.c.update(s,old,r,t.cfg,t.graph,true,true,false,true,true,
                       [&](float amount){++t.settlements;return amount;});
            SlideEntry::plan(s,old,true,t.c.opts);
            s.slide.proof=t.c.proof;s.slide.idle=0;
            ctx.frame=s.frame;ctx.wall=s.time;
            return old;
        };
        Result miss{};
        if(early)SpeedOwnership::begin(miss,start.expectedUpdate,s.gameDt);
        const auto original=tick(miss,early?start.priorCommand:0);
        CHECK(s.slide.paused75&&!s.slide.authorized&&s.slide.reserve&&!s.slide.write);
        CHECK(SlideResume75::renew(manager,lease,ctx,s));
        CHECK(manager.GetSnapshot(lease).suspended&&!manager.CanWrite(lease,Horizontal,ctx));
        CHECK(!manager.charge(lease,ctx,ctx.frame-1));
        for(int i=0;i<18;++i){
            auto copy=s;auto old=original;auto r=miss;
            switch(i){
            case 0:old.slide.reject="slideForeignVelocity";break;
            case 1:old.slide.usedResume75=true;break;
            case 2:old.slide.reject="slideLeaseDenied";break;
            case 3:old.e4.token.generation++;break;
            case 4:old.slide.id++;break;
            case 5:old.guard="limited";break;
            case 6:old.slide.entryArmed=false;break;
            case 7:copy.slide.mask=0;break;
            case 8:copy.stop=Stop::external;break;
            case 9:copy.cell++;break;
            case 10:copy.ap-=1;break;
            case 11:copy.pos.x+=75;break;
            case 12:copy.time=old.time+.12;break;
            case 13:r.evidence.earlyCalls=2;break;
            case 14:r.seen=true;break;
            case 15:copy.e4.driven=1;break;
            case 16:r.failure="staleInput";break;
            case 17:old.slide.retainedName=22;break;
            }
            CHECK(!SlideResume75::observe(copy,old,r,true));
        }
        s.guard="slideExclusive";s.stop=Stop::limited;
        Result probe{};
        probe.seen=true;probe.speedSkip="slideReserved";
        probe.controllerSpeed=probe.after=probe.filterSpeed=probe.before=300;
        probe.previousSpeed=start.priorCommand;probe.local=0;
        auto& e=probe.evidence;
        e.index=start.expectedIndex;e.update=start.expectedUpdate+unsigned(early);
        e.at=s.time+.001;e.earlyCalls=e.calls=1;e.rawLocal=0;e.movementDt=s.gameDt;
        e.previousAngle=start.priorLocal;
        // The zero-input variant still has verified, forward movement
        // from the preceding WOF command under the native damper.
        if(!early){
            probe.controllerSpeed=0;
            probe.after=probe.filterSpeed=probe.before=start.priorCommand-
                std::max(start.priorCommand,s.clock.damperReference)*s.gameDt/s.clock.dampen;
            CHECK(probe.after>80);
        }
        const auto wait=tick(probe,probe.after);
        CHECK(s.slide.resuming75&&s.slide.authorized&&!s.slide.write&&!s.slide.paused75);
        CHECK(SlideResume75::renew(manager,lease,ctx,s));
        CHECK(!manager.GetSnapshot(lease).suspended&&manager.CanWrite(lease,Horizontal,ctx));
        CHECK(t.settlements==1&&s.ap==reserveAP&&std::abs(t.c.elapsed-age-2*s.gameDt)<.00001);
        CHECK(s.slide.id==start.id&&s.slide.world==start.world&&s.slide.usedResume75);
        for(int i=0;i<9;++i){
            auto copy=s;auto r=probe;auto old=wait;
            switch(i){
            case 0:r.evidence.index++;break;
            case 1:r.evidence.update++;break;
            case 2:r.evidence.previousAngle+=.5f;break;
            case 3:r.local=.2f;break;
            case 4:r.speedSkip="slideForeignVelocity";break;
            case 5:r.evidence.calls=2;break;
            case 6:copy.pos=old.pos;break;
            case 7:old.slide.missedAt75=s.time-.101;break;
            case 8:r.previousSpeed*=.5f;break;
            }
            CHECK(!SlideResume75::observe(copy,old,r,true));
        }
        Result r{};
        r.controllerSpeed=300;r.previousSpeed=probe.after;
        auto& live=r.evidence;
        live.update=e.update+1;live.index=e.index+1;live.earlyCalls=live.calls=1;
        live.at=s.slide.missedAt75+.10001;live.movementDt=s.gameDt;
        live.rawLocal=live.previousAngle=0;
        CHECK(!slideFilterOwned(s,r,300,0));
        live.at=s.time+.001;
        CHECK(!slideFilterOwned(s,r,300,.2f)&&!slideFilterOwned(s,r,305,0));
        float v=300,local=0;
        CHECK(slideFilterOwned(s,r,v,local)&&writeSlide(s,r,v,local)&&manager.commit(lease,ctx,true));
        CHECK(!manager.commit(lease,ctx,true)&&v==s.slide.requested);
        tick(r,v);
        CHECK(s.slide.authorized&&s.slide.usedResume75&&!s.slide.resuming75&&t.settlements==1);
        tick(Result{},0);
        CHECK(!s.slide.authorized&&!s.slide.paused75&&equal(s.slide.cancel,"filterOwnershipLost"));
    }
    std::cout<<"E7.5 active slide resume: 32 paid trajectories, bounded probes and denial controls passed\n";
}
