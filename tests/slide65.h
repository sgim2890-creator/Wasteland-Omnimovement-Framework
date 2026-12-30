// Synthetic movement callbacks and marker receipts. Exercise E6.5's installed
// path from a cold start, never the historical unpowered audit mode.
struct Rig65 : Trial {
    bool provider=true,unavailable=true;
    explicit Rig65(Dir d=F):Trial(d){
        cfg.slide.auditOnlyPreflight=false;cfg.slide.applyPreset(3);cfg.slide.steeringMode=0;
        cfg.unifiedGraph=s.unifiedGraph=true;s.e4.token.generation=3;
        s.e4.graphAvailable=1;s.pose.names=true;s.graphDriven=-1;
        s.gun=1;s.actions=6u|(1u<<14);
        s.clock.damperReference=365;s.clock.dampen=.05f;s.clock.damperForm=219149;
        s.upper.comZ=15;s.upper.comForward=68;
        s.slide.legacyUnavailable=s.slide.providerVerified=true;
        c={};
    }
    SlideSample step(bool down=false,int mask=0,float scale=1,bool releaseADS=false,float foreignDebit=0){
        auto old=s;
        s.ap-=foreignDebit;
        if(releaseADS){s.secondaryHeld=false;s.gun=5;}
        const auto& p=old.slide;
        ++s.frame;s.time+=s.dt;s.clock.simTime+=s.gameDt;
        s.slide={};auto& x=s.slide;
        x.mask=mask;x.safeGround=true;x.legacyUnavailable=unavailable;x.providerVerified=provider;
        Result r{};auto& e=r.evidence;
        e.movementDt=old.gameDt;e.calls=e.earlyCalls=1;e.index=e.update=old.frame;r.seen=true;
        r.applied=r.unifiedWrite=!p.reserve&&old.move.dir!=None;
        if(old.speed.native&&r.unifiedWrite){r.applied=false;e.write=e.index;}
        r.after=r.filterSpeed=r.controllerSpeed=p.write?p.requested:p.reserve?300.f:r.unifiedWrite?525.f:0.f;
        r.local=e.rawLocal=wrap((p.write?p.world:old.move.dir==None?old.actor:old.move.angle)-old.actor);
        const auto a=axis(old.actor+r.local);
        s.pos.x+=scale*a.x*r.after*old.gameDt;s.pos.y+=scale*a.y*r.after*old.gameDt;
        c.update(s,old,r,cfg,graph,same,focus,down,ready,masks,[&](float amount){
            ++settlements;spent+=amount;s.ap-=amount;return amount;
        });
        SlideEntry::plan(s,old,same,c.opts);
        x.proof=c.proof;x.idle=0;
        if(x.dispatch){x.sent=true;x.accepted=x.off?1:0;if(!x.off)x.entryArmed=true;}
        return x;
    }
    void write65(){
        Result r{};r.controllerSpeed=300;auto& e=r.evidence;
        e.update=e.index=s.frame;e.earlyCalls=e.calls=1;e.movementDt=s.gameDt;e.rawLocal=0;
        float speed=300,local=0;
        ++e.index;CHECK(!slideFilterOwned(s,r,speed,local));--e.index;
        CHECK(slideFilterOwned(s,r,speed,local));
        CHECK(writeSlide(s,r,speed,local));
        CHECK(std::abs(wrap(local+s.actor-c.curve.entry))<.0001f);
        CHECK(!writeSlide(s,r,speed,local));
    }
    void warm(){for(int n=0;n<1+int(.24/s.gameDt);++n)step();}
    void launch(){
        warm();CHECK(c.proof&&c.clip.isolatedProvider);
        auto x=step(true);
        CHECK(x.dispatch&&!x.authorized&&x.entryArmed);
        x=step();CHECK(!x.authorized&&x.entryArmed);
        x=step(false,1);CHECK(x.authorized&&x.entryArmed&&x.proof);
        CHECK(!settlements);
    }
};
static void ownership65(){
    {
        Rig65 t;t.launch();
        auto& s=t.s;
        Result r{};r.controllerSpeed=300;
        auto& e=r.evidence;
        s.gameDt=e.movementDt=.01f;e.earlyCalls=e.calls=1;
        e.index=s.slide.expectedIndex;e.update=s.slide.expectedUpdate;
        e.rawLocal=e.previousAngle=0;r.previousSpeed=100;
        CHECK(slideFilterOwned(s,r,300,0));
        CHECK(!slideFilterOwned(s,r,300,pi)); // same magnitude, foreign heading
        CHECK(slideFilterOwned(s,r,114.6f,0));
        CHECK(!slideFilterOwned(s,r,114.6f,.2f));
        CHECK(slideFilterOwned(s,r,173.f,0));
        CHECK(!slideFilterOwned(s,r,174.f,0)); // not a measured increment
        r.previousSpeed=300;e.previousAngle=pi;
        CHECK(slideFilterOwned(s,r,65,0)); // reversal step
        CHECK(!slideFilterOwned(s,r,65,pi));
        s.slide.priorCommand=200;s.slide.priorLocal=pi;
        CHECK(!slideFilterOwned(s,r,65,0));
    }
    for(int k=0;k<6;++k){
        Rig65 t;
        if(k==0)t.provider=false;
        if(k==1)t.unavailable=false; // unexpected read failure
        if(k==2)t.s.graphDriven=1; // conflict with primary
        if(k==3)t.s.e4.driven=1;
        if(k==4)t.s.e4.driven=-1;
        if(k==5)t.s.e4.graphAvailable=0;
        t.warm();
        auto x=t.step(true);
        CHECK(!t.c.proof&&!x.authorized&&!x.reserve&&!x.dispatch);
    }
    for(int k=0;k<5;++k){
        Rig65 t;
        t.warm();CHECK(t.c.proof);
        if(k==0)t.s.stop=Stop::menu;
        if(k==1)t.s.yaw=nanf32;
        if(k==2)++t.s.e4.token.generation;
        if(k==3)t.s.stop=Stop::loading;
        if(k==4)t.s.e4.driven=1;
        auto x=t.step(true);CHECK(!t.c.proof&&!x.dispatch&&!x.reserve);
        t.s.stop=Stop::ok;t.s.yaw=t.s.actor;t.s.e4.driven=0;
        t.warm();CHECK(t.c.proof&&!t.c.owned()&&!t.s.slide.dispatch);
        CHECK(t.step(true).dispatch);
    }
    {
        Rig65 t(None);t.s.buttons=0;t.warm();CHECK(t.c.proof);
        CHECK(!t.step(true).dispatch);
    }
    for(float fps:{30.f,60.f,90.f,120.f,144.f,165.f})for(float scale:{.85f,1.f}){
        Rig65 t;t.s.dt=1/fps;t.s.gameDt=scale/fps;
        t.launch();t.write65();
        t.s.move=resolve(0,-1,t.s.yaw);t.s.buttons=2u;
        t.s.sprint=false;t.s.yaw=wrap(t.s.yaw+pi);
        for(int j=0;j<6;++j){
            if(j==1){t.s.move={};t.s.buttons=3u;t.s.stop=Stop::opposed;}
            if(j==2){t.s.move={};t.s.buttons=0;t.s.stop=Stop::ok;}
            if(j==3){t.s.secondaryHeld=true;t.s.gun=6;t.s.pose.graph=1;
                t.s.stop=Stop::otherCamera;t.s.guard="zoomAnimationADS";}
            if(j==4){t.s.secondaryHeld=false;t.s.e4.primary=true;t.s.gun=7;
                t.s.pose.graph=17;t.s.stop=Stop::combat;}
            if(j==5){t.s.e4.primary=false;t.s.gun=4;t.s.pose.graph=4;}
            auto x=t.step(false,1);CHECK(x.authorized&&x.along>0&&std::abs(x.cross)<.001f);
            t.write65();
        }
        CHECK(t.settlements==1&&t.spent==20);
    }
    {
        Rig65 t;t.launch(); // physical callback failed to write
        auto x=t.step(false,1);CHECK(x.off&&!x.authorized&&!t.settlements);
    }
    {
        Rig65 t;t.launch();t.write65();
        auto x=t.step(false,1,-1);
        CHECK(!x.authorized&&x.off&&equal(x.cancel,"oppositeTravel"));
    }
    {
        Rig65 t;t.launch();t.write65();t.s.e4.driven=1;
        auto x=t.step(false,1);CHECK(!x.authorized&&!x.dispatch&&!t.settlements);
    }
    {
        Rig65 t;t.s.upper.comZ=65;t.s.upper.comForward=0;t.launch();
        for(int n=0;n<35&&t.s.slide.authorized;++n){t.write65();t.step(false,1);}
        CHECK(t.s.slide.off&&equal(t.s.slide.cancel,"poseNotLowered"));
        t.step();t.s.revision=++t.cfg.revision;
        for(int n=0;n<50;++n)t.step();
        CHECK(!t.c.proof&&equal(t.s.slide.compatibility,"layerRejected")&&!t.step(true).dispatch);
        ++t.s.clock.root;t.warm();CHECK(t.c.proof);
    }
    {
        // A marker that outlasts the watchdog may only authorize a fresh
        // passive check after it actually clears and the key is released.
        Rig65 t;t.launch();t.write65();
        for(int n=0;n<180;++n)t.step(false,1);
        CHECK(t.c.disabled&&!t.c.proof&&!t.c.owned());
        for(int n=0;n<30;++n)CHECK(!t.step(true).dispatch);
        CHECK(t.c.disabled);
        t.step();t.step();CHECK(!t.c.disabled&&!t.c.proof);
        t.warm();CHECK(t.c.proof&&!t.c.owned());
        CHECK(t.step(true).dispatch);
    }
    {
        // An accepted event without a marker never proves a later clear.
        Rig65 t;t.warm();CHECK(t.step(true).dispatch);
        t.s.slide.accepted=1;
        for(int n=0;n<60;++n)t.step();
        CHECK(t.c.disabled&&!t.c.proof&&!t.step(true).dispatch);
        ++t.s.clock.root;
        for(int n=0;n<4;++n)t.step();
        CHECK(!t.c.disabled&&!t.c.proof);
        t.warm();CHECK(t.c.proof&&t.step(true).dispatch);
    }
    {
        Rig65 t;
        for(int run=1;run<=10;++run){
            t.s.ap=100;
            for(int n=0;n<30;++n)t.step();
            CHECK(t.step(true).dispatch);
            t.step();CHECK(t.step(false,1).authorized);
            const auto id=t.s.slide.id;
            for(int n=0;n<120&&t.s.slide.authorized;++n){
                CHECK(t.s.slide.id==id);
                t.write65();t.step(false,1);
            }
            CHECK(t.s.slide.off&&equal(t.s.slide.cancel,"duration"));
            CHECK(!t.step().authorized&&!t.c.owned()&&t.settlements==unsigned(run));
        }
    }
}
// Stop at the first divergent decision. The old capture cannot supply
// coordinates, AP or filter results for a newly authorized write.
static int replay65(bool certifiedRig=false){
    Rig65 t;
    auto& c=t.c;
    auto old=t.s;
    Result prior{};
    uint64_t frame=0;
    bool first=true;
    while(std::cin>>frame){
        auto s=t.s;s.slide={};s.frame=frame;
        Result r{};auto& e=r.evidence;auto& x=s.slide;
        bool down=false,held=false,pending=false,sent=false,armed=false;
        int dir=0,idle=-1,accepted=-1,guard=0;
        uint64_t ticket=0;
        if(!(std::cin>>s.time>>s.gameDt>>s.cell>>s.revision>>s.e4.token.generation
             >>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.yaw>>dir>>s.gun>>s.weapon>>s.camera
             >>s.ground>>s.ap>>s.pose.graph>>s.e4.primary>>s.secondaryHeld>>s.otherCombatHeld
             >>s.vanilla>>s.toggled>>s.requested>>s.e4.sprinting>>s.e4.sync>>s.e4.camera
             >>s.e4.graphAvailable>>x.safeGround>>x.mask>>s.clock.damperForm>>s.clock.dampen
             >>s.clock.damperReference>>r.unifiedWrite>>r.after>>r.local>>e.update>>e.index
             >>e.earlyCalls>>e.calls>>e.movementDt>>r.controllerSpeed>>r.filterSpeed>>e.rawLocal
             >>s.sprint>>s.run>>r.applied>>s.buttons>>s.forward>>s.right>>ticket>>held>>pending
             >>s.pose.names>>s.e4.driven>>s.graphDriven>>s.debit>>sent>>accepted>>armed>>idle
             >>down>>guard))return 2;
        r.seen=e.calls==1;
        s.actions=6u|(U(s.gun)<<14);
        s.stop=guard==1?Stop::cell:guard==2?Stop::opposed:Stop::ok;
        s.move=dir!=None?resolve(std::sin(dir*pi/4),std::cos(dir*pi/4),s.yaw):decltype(s.move){};
        t.cfg.revision=s.revision;
        x.providerVerified=true; // exact E6.5 package and unchanged rig are fixture assumptions
        x.legacyUnavailable=true; // ID 2268720 disabled at initialization
        if(first&&certifiedRig){
            // Conditional only. The importer checks a prior revalidation,
            // generation, WOF installation, same rig and an empty mask.
            // Rebuild static identity, never restore proof or authorize.
            c.clip={s.player,s.clock.loaded,s.clock.root,s.clock.manager,s.form,s.revision,
                    0,0,s.e4.token.generation,true,true};
            c.compatible=SlideCompatibility::read(t.cfg);
        }
        if(!first){
            CHECK(old.frame+1==s.frame);
            const bool same=s.cell==old.cell;
            c.update(s,old,prior,t.cfg,s.clock.manager,same,true,down,true,true,
                [](float){CHECK(false);return 0.f;});
            SlideEntry::plan(s,old,same,c.opts);
            x.proof=c.proof;
            if(c.proof&&!old.slide.proof)std::cout<<"ready "<<frame<<"\n";
            if(x.keyEdge)std::cout<<"press "<<frame<<" "<<x.state<<" "<<x.reject<<" "<<x.waiting<<"\n";
            if(sent)CHECK(x.dispatch);
            if(x.dispatch)std::cout<<"event "<<frame<<"\n";
            x.sent=sent;x.accepted=accepted;x.idle=idle;
            if(sent)x.entryArmed=armed;
            if(x.authorized){
                CHECK(x.entryArmed&&armed);
                CHECK(slideFilterOwned(s,r,r.filterSpeed,r.local));
                std::cout<<"filter "<<frame<<"\n";
            }
            CHECK(!x.write&&!x.debit);
        }
        // The pose controller publishes after SlideController::update.
        s.pose.request=ticket;s.pose.held=held;s.pose.pending=pending;
        old=s;prior=r;first=false;
    }
    return !first&&std::cin.eof()?0:2;
}

// E5h..E6.4 recorded input LENGTH and final (written) angle. Reconstruct
// candidate directions only. Never count this as a measured input angle.
static int replayInputs65(){
    Rig65 t;t.launch();
    auto& s=t.s;
    unsigned samples=0;
    Result r{};
    auto& e=r.evidence;
    e.index=s.slide.expectedIndex;e.update=s.slide.expectedUpdate;
    e.earlyCalls=e.calls=1;
    float length=0;
    while(std::cin>>length>>r.controllerSpeed>>e.rawLocal>>r.previousSpeed>>e.previousAngle
          >>s.clock.damperReference>>s.clock.dampen>>e.movementDt){
        s.gameDt=e.movementDt;
        const auto a=axis(e.previousAngle),b=axis(e.rawLocal);
        const float x=a.x*r.previousSpeed,y=a.y*r.previousSpeed;
        const float dx=b.x*r.controllerSpeed-x,dy=b.y*r.controllerSpeed-y;
        bool match=slideFilterOwned(s,r,length,e.rawLocal);
        for(float factor:{.2f,1.f,5.f}){
            const float step=std::max(s.clock.damperReference,r.previousSpeed)*factor*e.movementDt/s.clock.dampen;
            if(std::hypot(dx,dy)>step){
                const float scale=step/std::hypot(dx,dy);
                match|=slideFilterOwned(s,r,length,std::atan2(x+dx*scale,y+dy*scale));
            }
        }
        CHECK(match);++samples;
    }
    std::cout<<"low-speed compatible magnitudes "<<samples<<" (incoming angles inferred)\n";
    return samples&&std::cin.eof()?0:2;
}
