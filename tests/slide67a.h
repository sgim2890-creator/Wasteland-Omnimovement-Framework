// Simulated AP/graph fixtures. The actual movement and filter predicates
// run on the same receipts as in the game, without dereferencing actors.
static void steady67a(Rig67& t,int policy){
    t.start67(policy);
    t.s.clock.binding="verified";
    for(int i=0;i<5;++i){
        CHECK(t.next67(0).authorized);
        t.write65();
        t.s.slide.actorBlockFlags=0;
    }
}
static void ownership67a(){
    for(int policy=0;policy<4;++policy){
        for(float turn:{-pi,-pi/2,.1f,0.f,pi/2,pi}){
            Rig67 t;steady67a(t,policy);
            CHECK(t.next67(0).authorized);
            auto& s=t.s;
            auto r=t.input(s.gameDt);
            float v=300,angle=0;
            s.slide.filterActor67a=wrap(s.actor+turn);
            CHECK(writeSlide(s,r,v,angle));
            auto now=policy>=2?s.slide.filterActor67a:s.actor;
            CHECK(std::abs(wrap(now+angle-s.slide.world))<.00001f);
            CHECK(!writeSlide(s,r,v,angle));
        }
    }
    for(int policy=0;policy<4;++policy){
        Rig67 t;steady67a(t,policy);
        constexpr float sim=.104f*.85f;
        auto x=t.next67(0,5,0,.104f,sim);
        CHECK(x.singleStep67a==(policy>=2)&&x.authorized==(policy>=2));
        if(policy<2)continue;
        auto r=t.input(sim);
        auto& s=t.s;
        CHECK(slideFilterOwned(s,r,300,0));
        CHECK(!slideFilterOwned(s,r,300,.1f)&&!slideFilterOwned(s,r,315,0));
        CHECK(!slideFilterOwned(s,r,r.previousSpeed,r.evidence.previousAngle));
        auto bad=r;bad.evidence.movementDt+=.00002f;CHECK(!slideFilterOwned(s,bad,300,0));
        bad=r;bad.previousSpeed+=5;CHECK(!slideFilterOwned(s,bad,300,0));
        bad=r;bad.evidence.previousAngle+=.2f;CHECK(!slideFilterOwned(s,bad,300,0));
        bad=r;++bad.evidence.calls;CHECK(!slideFilterOwned(s,bad,300,0));
        bad=r;++bad.evidence.update;CHECK(!slideFilterOwned(s,bad,300,0));
        bad=r;bad.evidence.movementDt=nanf32;CHECK(!slideFilterOwned(s,bad,300,0));
        auto blocked=s;blocked.e4.driven=1;CHECK(!slideFilterOwned(blocked,r,300,0));
        blocked=s;blocked.clock.dampen=.9f;CHECK(!slideFilterOwned(blocked,r,300,0));
        float speed=300,angle=0;
        CHECK(slideFilterOwned(s,r,speed,angle)&&writeSlide(s,r,speed,angle));
        CHECK(equal(s.slide.driveTiming67,"measuredSingleStep"));
        s.slide.actorBlockFlags=0;
        auto repeated=t;
        CHECK(!repeated.next67(0,5,0,.104f,sim).authorized);
        auto wrong=t;CHECK(!wrong.next67(0,5,0,.02f,.017f,.016f).authorized);
        x=t.next67(0);CHECK(x.recheck67a&&x.authorized&&!x.singleStep67a);
        r=t.input(s.gameDt);
        CHECK(slideFilterOwned(s,r,300,0));
        bad=r;bad.previousSpeed+=4;CHECK(!slideFilterOwned(s,bad,300,0));
        speed=300;angle=0;
        CHECK(writeSlide(s,r,speed,angle));
        CHECK(t.next67(0).authorized&&!s.slide.singleStep67a&&!s.slide.recheck67a);
        CHECK(t.settlements==1);
    }
    for(int fault=0;fault<9;++fault){
        Rig67 t;steady67a(t,3);
        auto& s=t.s;
        if(fault==0)s.slide.actorBlockFlags=1;
        if(fault==1)s.clock.binding="timerUnverified";
        if(fault==2)++s.e4.token.generation;
        if(fault==3)s.e4.driven=1;
        if(fault==4)s.clock.scale=.7f;
        if(fault==5)++t.c.boundary.index;
        if(fault==6)s.slide.write=false;
        if(fault==7)s.slide.off=true;
        const float dt=fault==8?.13f:.104f;
        const auto x=t.next67(0,5,0,dt,dt*.85f);
        CHECK(!x.authorized&&!x.singleStep67a&&!x.write);
    }
    // Low progress during real travel still ends the slide. Quantized
    // stationary steps during the final release should complete on time.
    for(int policy:{0,1,2,3})for(bool wall:{false,true}){
        Rig67 t;t.start67(policy);
        t.s.buttons=0;t.s.move={};t.s.sprint=false;
        t.s.dt=.014f;t.s.gameDt=t.s.dt*.85f;
        unsigned rested=0;
        for(int i=0;i<200&&t.s.slide.authorized;++i){
            const bool stopped=wall||t.c.elapsed>=1.97;
            const auto x=t.step(false,1,stopped?0.f:1.f);
            rested+=x.terminalRest67a;
            if(x.authorized)t.write65();
        }
        const bool finish=!wall&&policy>=2;
        CHECK(bool(rested)==finish);
        CHECK(equal(t.s.slide.cancel,finish?"duration":"obstructionSuspected"));
        CHECK(t.s.slide.off&&!t.s.slide.authorized&&t.settlements==1);
        CHECK(!t.step().authorized&&!t.c.owned());
    }
    std::cout<<"E6.7a isolated tick, recheck, engine takeover and terminal rest passed\n";
}
static int replaySlide67a(){
    // Each row starts from the recorded previous receipt. The live graph,
    // pointer identity and provider negotiation are provided by the fixture.
    // No invented post-failure movement, successful lease or contact data.
    unsigned count=0,paused=0,stopped=0,rejected=0;
    CHECK(std::cin>>count&&count>0&&count<1000);
    while(count--){
        int kind;
        Rig67 t;steady67a(t,3);
        auto& c=t.c;
        auto& s=t.s;
        auto& p=s.slide;
        Result r{},live{};
        auto& e=r.evidence;
        auto& f=live.evidence;
        float entry=0,phase=0,angle=0,speed=0,local=0;
        CHECK(std::cin>>kind>>s.frame>>p.id>>s.gameDt>>s.clock.realEngineDt>>s.clock.scale
              >>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.ap>>p.requested>>phase>>entry>>angle
              >>s.clock.dampen>>s.clock.damperForm>>s.clock.damperReference>>p.actorBlockFlags
              >>e.index>>e.update>>e.calls>>e.earlyCalls>>e.movementDt>>r.after>>r.local);
        CHECK(kind>=0&&kind<=2);
        c.id=p.id;c.last=s.frame;c.elapsed=phase;
        p.elapsed=phase;p.world=c.curve.entry=c.curve.direction=angle*pi/180.f;
        c.curve.matchEntry(entry);c.rolling=c.curve;c.rolling.matchEntry(entry,true);
        c.phase=kind==2?SlidePhase::Braking:SlidePhase::Sliding;
        // Reset the rolling exit only on a witnessed non-following tail.
        if(kind==2){
            CHECK(std::abs(c.curve.step(phase,s.gameDt)-p.requested)<.005);
            c.carry=0;
        }
        r.seen=true;r.filterSpeed=r.after;
        p.expectedIndex=e.index;p.expectedUpdate=e.update;p.writtenDt67=e.movementDt;
        c.boundary.index=e.index-1;c.boundary.update=e.update-1;
        auto old=s;
        s.slide={};auto& x=s.slide;
        auto wall=0.;
        CHECK(std::cin>>wall>>s.gameDt>>s.clock.realEngineDt>>s.clock.scale
              >>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.yaw>>s.ap>>s.gun>>s.buttons
              >>x.mask>>s.e4.driven>>live.previousSpeed>>f.previousAngle>>live.controllerSpeed
              >>f.rawLocal>>speed>>local>>f.movementDt>>f.index>>f.update>>f.calls>>f.earlyCalls);
        s.actions=6u|(unsigned(s.gun)<<14);s.sprint=bool(s.buttons&16);
        const auto input=mappedAxes(s.buttons);
        s.move=resolve(input.x,input.y,s.yaw);
        x.safeGround=x.providerVerified=x.legacyUnavailable=true;
        s.frame++;s.time+=wall;s.dt=float(wall);s.clock.simTime+=s.gameDt;
        c.update(s,old,r,t.cfg,t.graph,wall<.12,true,false,true,true,[](float){CHECK(false);return 0.f;});
        SlideEntry::plan(s,old,true,c.opts);x.proof=c.proof;x.idle=0;
        if(kind==0){
            CHECK(!x.authorized&&!x.write&&!x.singleStep67a&&equal(x.exit,"contextChanged"));
            ++rejected;continue;
        }
        CHECK(x.authorized&&x.proof&&x.expectedUpdate==f.update&&x.expectedIndex==f.index);
        CHECK(x.singleStep67a==(kind==1)&&x.terminalRest67a==(kind==2));
        if(kind==1){
            ++paused;
            auto invaded=live;
            CHECK(!slideFilterOwned(s,invaded,speed+10,local));
            CHECK(!slideFilterOwned(s,invaded,speed,local+.1f));
            auto drift=s;drift.pos.x+=3;
            auto invalid=t.c;
            invalid.last=old.frame;invalid.boundary.index=e.index-1;invalid.boundary.update=e.update-1;
            CHECK(!invalid.measuredContinuation(drift,old,r,t.graph));
        }else{
            ++stopped;CHECK(c.blocked==0);
        }
        CHECK(slideFilterOwned(s,live,speed,local));
        CHECK(writeSlide(s,live,speed,local));
        CHECK(std::abs(wrap(local+s.actor-pi*angle/180))<.0001f);
    }
    CHECK(paused==1&&stopped>0&&rejected==3);
    std::cout<<"E6.7a recorded pairs: isolated step="<<paused<<" tail="<<stopped
             <<" retained gap rejection="<<rejected<<". No subsequent XY inferred.\n";
    return 0;
}
