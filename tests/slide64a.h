// Included by slide.cpp. Covers controller decisions, never an engine receipt.
static Trial certificate64a(){
    Trial t;
    t.cfg.slide.applyPreset(3);
    t.s.e4.token.generation=5;
    t.s.e4.graphAvailable=1;
    t.certified();
    t.c.loaded=t.s.clock.loaded;t.c.generation=5;
    t.c.clip={t.s.player,t.s.clock.loaded,t.s.clock.root,t.graph,t.s.form,t.s.revision,0,0,5};
    t.c.compatible=SlideCompatibility::read(t.cfg);
    return t;
}

static void paused64a(Snapshot& s){
    s.stop=Stop::otherCamera;s.guard="povOrFrozen";
    s.yaw=nanf32;s.form=0;s.ap=nanf32;
    s.clock.loaded=s.clock.root=s.clock.manager=0;
    s.e4.graphAvailable=s.e4.driven=s.graphDriven=s.ground=-1;
    s.move={};s.sprint=false;s.buttons=0;
}

static SlideFileWitness origin64a(Snapshot s);
static void recovery64a(){
    // A body-only MCM revision can occur inside a long menu. Missing
    // identifiers neither validate a new binding nor disprove a known one.
    for(int scenario=0;scenario<16;++scenario){
        auto t=certificate64a();
        const auto before=t.s;
        paused64a(t.s);
        t.same=false;t.graph=0;
        if(scenario==1)t.s.stop=Stop::menu;
        if(scenario==2)t.s.camera=0;
        if(scenario==3)t.s.stop=Stop::loading;
        if(scenario==4)++t.s.e4.token.generation;
        if(scenario==5)++t.s.player;
        t.tick(false,-1,0);
        CHECK(!t.c.proof&&!t.s.slide.authorized&&!t.s.slide.dispatch);
        t.s.time+=14.23;
        t.s.revision=++t.cfg.revision;
        ++t.cfg.procedural.demoSerial;
        if(scenario==6)++t.cfg.slide.entryMs;
        if(scenario==7)t.cfg.unifiedGraph=true;
        if(scenario==8)t.masks=false;
        t.tick(true,-1,0);
        CHECK(!t.c.proof&&!t.c.owned()&&!t.s.slide.authorized);
        const auto frame=t.s.frame;
        const double now=t.s.time;
        t.s=before;t.s.time=now;t.s.frame=frame;t.s.revision=t.cfg.revision;
        t.masks=true;t.graph=before.clock.manager;t.s.sprint=false;t.s.buttons=0;t.s.move={};
        t.last={};
        if(scenario==9)++t.s.clock.loaded;
        if(scenario==10)++t.s.clock.root;
        if(scenario==11)t.s.clock.manager=++t.graph;
        if(scenario==12)++t.s.form;
        if(scenario==13)++t.s.cell;
        if(scenario==14)t.s.external=Yield::traversal;
        if(scenario==15)t.s.e4.graphAvailable=-1;
        const bool valid=scenario<3||scenario>=13;
        for(int i=0;i<18;++i){
            auto x=t.tick(true,0,0);
            CHECK(!t.c.owned()&&!x.authorized&&!x.dispatch&&!x.debit&&!t.c.proof);
            t.same=true;
        }
        CHECK(bool(t.c.clip.player)==valid);
        for(int i=0;i<16;++i){
            auto x=t.tick(false,0,0);
            CHECK(!x.authorized&&!x.dispatch&&!x.debit&&!t.c.owned());
            if(i<10)CHECK(!t.c.proof);
        }
        CHECK(t.c.proof==(valid&&scenario<14));
        if(scenario>=14){
            t.s.external=Yield::none;t.s.e4.graphAvailable=1;
            for(int i=0;i<16;++i)t.tick(false,0,0);
            CHECK(t.c.proof);
        }
    }
    auto t=certificate64a();
    for(int i=0;i<10;++i){
        t.s.ap=100;t.settlements=0;
        for(int j=0;j<60;++j)t.tick();
        t.enter();
        for(int j=0;j<18;++j){t.write();CHECK(t.tick(false,1).authorized);}
        t.write();CHECK(t.tick(true,1).off&&t.settlements==1);
        t.s.slide.sent=true;t.s.slide.accepted=1;
        t.tick(false,1);t.tick(false,0);
        CHECK(!t.c.owned()&&t.c.proof&&!t.c.cleanup.id&&t.settlements==1);
    }
    // Run one complete paired request and one continuously ambiguous
    // filename through update() + simulated pump. An expired request never
    // acquires movement, even after later good samples.
    for(bool observed:{false,true}){
        auto a=certificate64a();
        a.s.cell=a.c.cell=9;
        auto file=observed?origin64a(a.s):SlideFileWitness{};
        a.tick(true,0,9,-2);
        CHECK(a.c.phase==SlidePhase::Requested);
        a.last={};
        a.last.seen=true;a.last.local=a.last.evidence.rawLocal=0;
        a.last.evidence.calls=a.last.evidence.earlyCalls=1;
        a.last.evidence.movementDt=.02f;
        a.last.controllerSpeed=a.last.filterSpeed=a.last.after=300;
        bool sent=false;
        for(int i=1;i<30&&a.c.phase==SlidePhase::Requested;++i){
            a.last.evidence.update=a.last.evidence.index=i;
            a.tick(false,0,6,-2);
            auto& y=a.s.slide;
            CHECK(!y.authorized&&!y.debit&&!a.settlements);
            y.worldspace=8;
            if(!file.allows(a.s,5,4,7,true,true))continue;
            CHECK(observed&&y.reserve);
            y.idle=0;y.retainedName=7;
            if(y.dispatch){
                CHECK(!sent);
                sent=y.sent=true;y.accepted=1;
                break;
            }
        }
        if(observed){
            CHECK(sent&&file.qualified==a.c.id);
            CHECK(!a.tick(false,0,6).authorized);
            a.s.slide.worldspace=8;
            CHECK(file.allows(a.s,5,4,7,true,true));
            CHECK(a.tick(false,1,6).authorized);
            a.write();
            a.s.slide.worldspace=8;a.s.guard="zoomAnimationADS";a.s.stop=Stop::otherCamera;
            a.s.gun=6;a.s.graphDriven=-1;
            CHECK(file.allows(a.s,5,4,7,true,true));
            a.s.e4.driven=1;
            CHECK(!file.allows(a.s,5,4,7,true,true));
        }else{
            CHECK(!sent&&!a.c.owned()&&equal(a.s.slide.exit,"requestExpired"));
            for(int i=0;i<25;++i)CHECK(!a.tick().authorized&&!a.s.slide.dispatch);
        }
    }
    // Native movement must match XY, heading, AP, generation, session and
    // filter order. No held mask or independent propulsion in this test.
    for(int k=0;k<12;++k){
        auto a=certificate64a();
        auto& x=a.s.slide;
        x.lower=x.reserve=x.safeGround=true;x.mask=0;x.id=400;
        SlideFileMotion motion{};
        bool good=false;
        for(int j=0;j<10;++j){
            auto old=a.s;
            auto& n=a.s;++n.frame;n.time+=.02;
            const auto ray=axis(old.actor);
            n.pos.x+=ray.x*6;n.pos.y+=ray.y*6;
            Result r{};
            r.seen=true;r.local=r.evidence.rawLocal=0;
            r.evidence.calls=r.evidence.earlyCalls=1;
            r.evidence.update=r.evidence.index=n.frame;
            r.evidence.movementDt=.02f;
            r.controllerSpeed=r.filterSpeed=r.after=300;
            if(k==1)n.ap-=1;
            if(k==2)n.pos.y+=3;
            if(k==3)r.controllerSpeed=250;
            if(k==4)r.applied=true;
            if(k==5)r.evidence.rawLocal=pi;
            if(k==6)n.graphDriven=1;
            if(k==7)++n.e4.token.generation;
            if(k==8)r.evidence.calls=2;
            if(k==9)r.evidence.movementDt=.025f;
            if(k==10)++x.id;
            if(k==11)old.slide.authorized=true;
            good|=motion.observe(n,old,r);
        }
        CHECK(good==(k==0));
    }
}

static SlideFileWitness origin64a(Snapshot s){
    SlideFileWitness witness;
    s.slide={};s.slide.worldspace=8;s.cell=6;
    s.slide.mode="NativeZK";s.slide.state="ExternalOwned";
    s.e4.driven=s.graphDriven=1;
    CHECK(!witness.allows(s,5,4,7,true,false));
    CHECK(equal(s.slide.fileGuard,"nativeDriven"));
    s.cell=9;s.sneakEdge=true;s.e4.driven=s.graphDriven=0;
    CHECK(!witness.allows(s,5,4,7,true,true));
    CHECK(witness.moved&&!witness.qualified);
    return witness;
}

static int replay64a(){
    auto t=certificate64a();
    t.c.cell=t.s.cell=1;
    auto& c=t.c;
    auto old=t.s;
    Result prior{};
    SlideFileMotion motion;
    SlideFileWitness witness;
    uint64_t frame=0,request=0,cleared=0,returned=0;
    while(std::cin>>frame){
        auto s=t.s;
        s.slide={};s.frame=frame;
        Result r{};
        auto& e=r.evidence;
        auto& x=s.slide;
        int dir=0,paused=0;
        if(!(std::cin>>s.time>>s.gameDt>>s.cell>>s.revision>>s.e4.token.generation>>paused))return 2;
        if(paused)paused64a(s);
        else{
            if(!(std::cin>>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.yaw>>dir>>s.gun>>s.weapon>>s.camera
                >>s.ground>>s.ap>>s.pose.graph>>s.e4.primary>>s.secondaryHeld>>s.otherCombatHeld
                >>s.vanilla>>s.toggled>>s.requested>>s.e4.sprinting>>s.e4.sync>>s.e4.camera
                >>s.e4.graphAvailable>>x.safeGround>>x.mask>>s.clock.damperForm>>s.clock.dampen
                >>s.clock.damperReference>>r.unifiedWrite>>r.after>>r.local>>e.update>>e.index
                >>e.earlyCalls>>e.calls>>e.movementDt>>r.controllerSpeed>>r.filterSpeed>>e.rawLocal
                >>s.sprint>>s.run>>x.id))return 2;
            s.buttons=keys[dir];
            if(dir!=None)s.move=resolve(std::sin(dir*pi/4),std::cos(dir*pi/4),s.yaw);
            else s.move={};
            r.seen=e.calls==1;
            if(frame==3750||frame==4649)s.stop=Stop::cell;
        }
        if(frame<=4661){
            t.cfg.revision=s.revision;
            c.update(s,old,prior,t.cfg,s.clock.manager,old.frame+1==frame&&s.cell==old.cell&&
                s.form==old.form,true,false,true,true,[](float){CHECK(false);return 0.f;});
            CHECK(!x.authorized&&!x.dispatch&&!x.debit&&c.clip.player);
            if(paused)CHECK(!c.proof);
            if(c.proof&&!returned)returned=frame;
            if(frame==4661){
                CHECK(returned&&c.proof);
                std::cout<<"binding restored F"<<returned<<" (same rig fixture, no slide resumed)\n";
            }
        }else{
            CHECK(x.id&&s.cell==9);
            if(x.id!=request){
                request=x.id;witness=origin64a(t.s);motion={};cleared=0;
                std::cout<<"request "<<request<<"\n";
            }
            x.worldspace=8;x.lower=x.reserve=true;x.state="Requested";
            x.fileMotion=motion.observe(s,old,prior);
            // No origin, changed pointer, busy slot, world replacement
            // or actual external drive must fail even on a perfect XY match.
            for(int k=0;k<5;++k){
                auto file=witness;
                auto sample=s;
                if(k==0)file={};
                if(k==1)sample.graphDriven=1;
                if(k==2)++sample.slide.worldspace;
                CHECK(!file.allows(sample,5,4,k==3?55:7,true,k!=4));
            }
            if(witness.allows(s,5,4,7,true,true)&&!cleared){
                CHECK(x.fileMotion&&equal(x.fileGuard,"retiredByMotion"));
                cleared=frame;
                std::cout<<"eligible "<<request<<" "<<frame<<"\n";
            }
        }
        old=s;prior=r;
    }
    return std::cin.eof()&&returned&&request?0:2;
}
