// Counterfactual input samples only. No native stop, filter callback or
// in-game completion can be inferred from a synthetic receipt.
static Rig65 routeFixture66(){
    Rig65 t;
    auto& cfg=t.cfg;
    cfg.enabled=cfg.apEnabled=cfg.omnidirectional=cfg.poseMaster=cfg.diagonalPose=true;
    cfg.omni.enabled=cfg.omni.direction[F]=true;
    cfg.animation=AnimationMode::OwnedSprintDirectional;
    t.s.pose.graphKey=2;t.s.pose.graph=48;t.s.pose.held=true;
    t.s.speed.active=t.s.speed.virtualRun=t.s.speed.permitted=true;
    t.s.slide.mask=0;
    return t;
}
static void ownership66(){
    for(int gun:{6,8}){
        Rig65 t;t.launch();t.write65();
        t.s.secondaryHeld=true;t.s.gun=gun;t.s.pose.graph=1;
        t.s.stop=Stop::otherCamera;t.s.guard="zoomAnimationADS";
        CHECK(t.step(false,1).authorized);t.write65();
        auto lost=t;lost.s.slide.write=false;
        CHECK(!lost.step(false,1,1,true).authorized);
        auto wrong=t;wrong.s.guard="cameraMode";
        CHECK(!wrong.step(false,1,1,true).authorized);
        auto noADS=t;noADS.s.secondaryHeld=false;
        CHECK(!noADS.step(false,1,1,true).authorized);
        CHECK(t.step(false,1,1,true).authorized&&t.s.slide.adsTail);
        t.write65();
        auto stuck=t;
        for(int i=0;i<8&&stuck.s.slide.write;++i){
            if(!stuck.step(false,1).authorized)break;
            stuck.write65();
        }
        CHECK(!stuck.s.slide.authorized&&!stuck.s.slide.adsTail);
        t.s.stop=Stop::combat;t.s.guard="combatCooldown";t.s.pose.graph=0;
        CHECK(t.step(false,1).authorized);t.write65();
        t.s.stop=Stop::ok;t.s.guard="none";
        CHECK(t.step(false,1).authorized&&!t.s.slide.adsTail&&t.settlements==1);
    }
    {
        Rig65 t;t.launch();t.write65();
        auto old=t.s;old.slide.state="Braking";old.slide.rising=true;
        old.slide.actorBlockFlags=0;old.sprint=false;old.buttons=1;
        auto s=old;++s.frame;s.time+=.016;s.buttons=49;s.sprint=s.toggled=true;
        PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=s.player;
        CHECK(slideResumePress(s,old,pre,true,true));
        auto foreign=old;foreign.slide.actorBlockFlags=4;
        CHECK(!slideResumePress(s,foreign,pre,true,true));
        foreign=old;foreign.slide.providerVerified=false;
        CHECK(!slideResumePress(s,foreign,pre,true,true));
        foreign=old;foreign.slide.rising=false;
        CHECK(!slideResumePress(s,foreign,pre,true,true));
    }
    {
        Rig65 t;t.warm();
        auto& s=t.s;
        s.unifiedGraph=false;s.vanilla=true;s.e4.sprinting=1;
        s.speed.native=s.speed.permitted=true;
        auto& ticket=s.e4.token;
        ticket.confirmed=ticket.proof=ticket.watchArmed=true;
        ticket.owner="WOF";ticket.id=934;
        auto outside=t;outside.s.e4.token.owner="Vanilla";
        CHECK(!outside.step(true).reserve);
        auto missing=t;missing.s.e4.token.watchArmed=false;
        CHECK(!missing.step(true).reserve);
        auto x=t.step(true);
        CHECK(x.nativeHandoff&&x.reserve&&!x.dispatch&&!x.authorized);
        auto stale=t;
        for(int i=0;i<25;++i){
            x=stale.step();
            CHECK(!x.dispatch&&!x.authorized);
        }
        CHECK(!stale.c.owned()&&!stale.settlements);
        auto changed=t;changed.s.e4.token.id++;
        CHECK(!changed.step().authorized&&!changed.c.owned());
        ticket.pending=true;ticket.firstStop=s.time*1000;
        for(int i=0;i<10;++i){
            x=t.step();CHECK(x.nativeHandoff&&x.reserve&&!x.dispatch&&!x.authorized);
        }
        s.vanilla=false;s.e4.sprinting=0;
        ticket.actorOff=ticket.graphOff=s.time*1000;
        x=t.step();
        CHECK(x.dispatch&&x.watchOverlap==ticket.id&&!x.authorized);
        s.e4.token={};s.e4.token.generation=3;s.speed.native=false;
        CHECK(!t.step().authorized);
        CHECK(t.step(false,1).authorized&&!t.settlements);
        t.write65();CHECK(t.step(false,1).authorized&&t.settlements==1);
    }
    for(double fps:{30.,60.,90.,120.,144.,165.})for(double scale:{.85,1.}){
        auto t=routeFixture66();
        UnifiedSprintRoute route;
        auto& s=t.s;s.gameDt=float(scale/fps);s.dt=float(1/fps);
        auto move=[&](float speed){
            auto old=s;++s.frame;s.time+=s.dt;
            const auto a=axis(s.move.angle);
            s.pos.x+=a.x*speed*s.gameDt;s.pos.y+=a.y*speed*s.gameDt;
            s.speed.permitted=true;route.select(s,old,t.cfg,true,true);
            route.guardSpeed(s);
        };
        move(240);move(-160);
        CHECK(!s.speed.permitted&&route.blockBoost&&s.unifiedGraph);
        for(int i=0;i<12;++i)move(0);
        CHECK(!s.speed.permitted&&!route.samples);
        s.pose.held=false;s.pose.graph=0;
        const double first=s.time;
        while(route.blockBoost&&s.time-first<.35)move(210);
        CHECK(s.speed.permitted&&s.time-first>=.119&&s.time-first<=.20&&s.unifiedGraph);
        for(int trial=0;trial<2;++trial){
            s.pose.held=true;s.pose.graph=48;move(240);move(-140);
            CHECK(!s.speed.permitted&&s.unifiedGraph);
            s.pose.held=false;s.pose.graph=0;
            for(unsigned n=0;n<.18*fps;++n)move(240);
        }
        CHECK(route.fault&&route.blockBoost&&s.unifiedGraph);
        s.sprint=false;s.buttons=1;move(220);move(220);
        CHECK(route.fallback&&!s.unifiedGraph);
        if(scale<1.){s.sprint=true;s.buttons=17;}
        for(unsigned n=0;n<.4*fps;++n)move(220);
        CHECK(!route.fallback&&s.unifiedGraph&&s.speed.permitted);
    }
}

// Raw coordinate intervals with logged graph and input state. The importer
// checks constant binding IDs; pointer values are non-zero fixtures only.
static int replay66(){
    auto t=routeFixture66();
    UnifiedSprintRoute route;
    auto& s=t.s;
    unsigned count=0;
    while(std::cin){
        auto old=s;
        if(!(std::cin>>s.frame))break;
        std::cin>>s.time>>s.gameDt>>s.pos.x>>s.pos.y>>s.pos.z>>s.yaw>>s.forward>>s.right
            >>s.sprint>>s.run>>s.pose.graph>>s.pose.held>>s.pose.pending>>s.slide.mask;
        CHECK(std::cin);
        s.move=resolve(s.right,s.forward,s.yaw);s.speed.permitted=true;
        route.select(s,old,t.cfg,true,true);route.guardSpeed(s);
        std::cout<<s.frame<<" "<<route.state<<" "<<route.error<<" "<<route.aligned<<" "
                 <<s.speed.permitted<<" "<<s.unifiedGraph<<"\n";++count;
    }
    return count&&std::cin.eof()?0:2;
}

// The trace supplies the actual velocity vectors. The caller separately
// validates ownership and marks dispatch as counterfactual, never a write.
static int vectors66(){
    Rig65 t;t.launch();
    auto s=t.s;auto& x=s.slide;
    auto& clock=s.clock;
    unsigned n=0;
    while(std::cin>>s.frame){
        Result r{};auto& e=r.evidence;
        float incoming{},angle{},movementMs{};
        std::cin>>e.index>>e.update>>movementMs>>s.gameDt>>r.controllerSpeed>>e.rawLocal
            >>r.previousSpeed>>e.previousAngle>>incoming>>angle>>clock.damperReference
            >>clock.dampen>>clock.damperForm>>x.priorCommand>>x.priorLocal
            >>x.expectedIndex>>x.expectedUpdate;
        CHECK(std::cin);
        e.calls=e.earlyCalls=1;e.movementDt=movementMs*.001f;
        std::cout<<s.frame<<" "<<slideFilterOwned(s,r,incoming,angle)<<" "<<e.confidence<<"\n";++n;
    }
    return n&&std::cin.eof()?0:2;
}
