// The action fixtures provide an established rig and a simulated MWB layer.
// Update, slideFilterOwned and writeSlide are the installed implementations.
struct Rig67:Rig65 {
    Result last67{};
    void start67(int policy,bool cancel=false){
        cfg.ownershipMode=policy;cfg.slide.reload=cancel;
        launch();s.gun=5;s.actions=6u|(5u<<14);write65();
    }
    SlideSample next67(unsigned buttons,int gun=5,int graphState=0,
                       float real=.02f,float sim=.017f,float priorMovement=0){
        auto old=s;
        s.time+=real;s.dt=real;s.gameDt=sim;s.clock.simTime+=sim;++s.frame;
        s.clock.realEngineDt=real;s.clock.scale=sim/real;
        s.buttons=keys[F]|(buttons?256u:0u);
        s.combatButtons=buttons;s.otherCombatHeld=(buttons&~3u)!=0;
        s.e4.primary=(buttons&1)!=0;s.secondaryHeld=(buttons&2)!=0;
        s.gun=gun;s.actions=6u|(unsigned(gun)<<14);s.pose.graph=graphState;
        s.guard=buttons?"combatInput":gun==4?"reload":"none";
        s.stop=buttons||gun==4?Stop::combat:Stop::ok;
        s.slide={};auto& x=s.slide;
        x.mask=1;x.safeGround=x.legacyUnavailable=x.providerVerified=true;
        auto& r=last67;r={};auto& e=r.evidence;
        e.movementDt=priorMovement>0?priorMovement:old.gameDt;
        e.calls=e.earlyCalls=1;e.index=e.update=old.frame;r.seen=true;
        r.after=r.filterSpeed=old.slide.requested;r.local=wrap(old.slide.world-old.actor);
        const auto ray=axis(old.slide.world);
        s.pos.x+=ray.x*r.after*e.movementDt;s.pos.y+=ray.y*r.after*e.movementDt;
        c.update(s,old,r,cfg,graph,true,true,false,true,true,[&](float amount){
            ++settlements;spent+=amount;s.ap-=amount;return amount;
        });
        SlideEntry::plan(s,old,true,c.opts);x.proof=c.proof;x.idle=0;
        return x;
    }
    Result input(float movement)const{
        Result r{};auto& e=r.evidence;
        r.controllerSpeed=300;r.previousSpeed=s.slide.priorCommand;
        e.update=e.index=s.frame;e.earlyCalls=e.calls=1;e.movementDt=movement;
        e.rawLocal=0;e.previousAngle=s.slide.priorLocal;
        return r;
    }
};

static void ramp67(float fps,float from,float to){
    Rig67 t;t.start67(3);
    auto& s=t.s;const float real=1.f/fps;
    s.clock.binding="verified";
    for(float scale:{to,from}){
        for(int n=0;n<5;++n){
            CHECK(t.next67(0,5,0,real,real*scale).authorized);
            t.write65();
        }
    }
    const auto dt=real*to;
    for(int n=1;n<5;++n){
        auto x=t.next67(0,5,0,real,real*std::lerp(from,to,.2f*n),n==1?0.f:dt);
        CHECK(x.authorized&&SlideClock67::sameReading(x.predictedFilterDt67,dt));
        auto r=t.input(dt);float speed=300,local=0;
        CHECK(slideFilterOwned(s,r,speed,local));
        if(n==1){
            Snapshot v=s;
            v.slide.policy67=1;CHECK(!slideFilterOwned(v,r,speed,local));
            v=s;v.slide.predictedFilterDt67=nanf32;CHECK(!slideFilterOwned(v,r,speed,local));
            v=s;v.slide.sameDamper=false;CHECK(!slideFilterOwned(v,r,speed,local));
            v=s;v.e4.driven=1;CHECK(!slideFilterOwned(v,r,speed,local));
            v=s;v.clock.realEngineDt*=1.01f;CHECK(!slideFilterOwned(v,r,speed,local));
            auto bad=r;bad.evidence.movementDt*=1.01f;CHECK(!slideFilterOwned(s,bad,speed,local));
            bad=r;++bad.evidence.calls;CHECK(!slideFilterOwned(s,bad,speed,local));
            bad=r;++bad.evidence.earlyCalls;CHECK(!slideFilterOwned(s,bad,speed,local));
            bad=r;bad.previousSpeed+=12;CHECK(!slideFilterOwned(s,bad,speed,local));
            CHECK(!slideFilterOwned(s,r,speed,pi));
            CHECK(!slideFilterOwned(s,r,775,.5f));
            // A large non-WOF incoming impulse cannot be hidden by the ramp.
            auto badRig=t;
            badRig.s.e4.token.generation++;
            badRig.next67(0,5,0,.11f,.11f,dt);
            CHECK(!badRig.s.slide.authorized);
        }
        CHECK(writeSlide(s,r,speed,local)&&equal(s.slide.driveTiming67,"movementPlateau"));
        CHECK(speed==x.predictedSpeed67&&s.slide.requested==speed);
        CHECK(!writeSlide(s,r,speed,local));
    }
    CHECK(t.next67(0,5,0,real,dt,dt).authorized);
    CHECK(!std::isfinite(t.s.slide.predictedFilterDt67));
    t.write65();CHECK(t.settlements==1);
}

static void ownership67(){
    for(float fps:{60.f,90.f,120.f,144.f,165.f}){
        ramp67(fps,1,.85f);ramp67(fps,.85f,1);
    }
    for(int policy=0;policy<4;++policy){
        Rig67 t;t.start67(policy);
        auto x=t.next67(8);
        CHECK(x.authorized==(policy>=2)&&x.reloadPending67==(policy>=2));
        if(policy>=2){
            t.write65();CHECK(t.next67(8).reloadPending67);t.write65();
            for(int graph:{0,4}){
                x=t.next67(0,4,graph);CHECK(x.authorized&&!x.reloadPending67);t.write65();
            }
            CHECK(t.settlements==1);
        }
        Rig67 stop;stop.start67(policy,true);
        CHECK(!stop.next67(8).authorized);
        Rig67 reload;reload.start67(policy,true);
        CHECK(equal(reload.next67(0,4).cancel,"reload"));
    }
    for(unsigned buttons:{4u,12u,16u,24u,32u,64u,72u}){
        Rig67 t;t.start67(3);CHECK(!t.next67(buttons).authorized);
    }
    {
        Rig67 t;t.start67(3);
        for(int frame=0;frame<12;++frame){
            if(!t.next67(8).authorized)break;
            t.write65();
        }
        CHECK(!t.s.slide.authorized&&t.s.time-t.s.slide.reloadSince67>.10);
    }
    for(int fault=0;fault<5;++fault){
        Rig67 t;
        t.cfg.ownershipMode=fault==1?1:3;t.warm();
        auto& p=t.s.pose;
        p.graph=48;p.held=true;p.request=10;p.generation=3;
        auto x=t.step(true);
        CHECK(!x.dispatch&&!x.authorized&&x.reserve);
        p.accepted=fault==2?0:1;p.sent=p.pending=p.leaving=true;
        if(fault==3)p.request=0;
        if(fault==4)p.pending=false;
        t.s.slide.idle=-1;
        x=t.step();
        CHECK(!x.dispatch&&!x.authorized&&x.earlyDispatch67==(fault==0));
        // If a fresh read is not available the normal later path remains.
        p.graph=0;p.held=p.pending=p.leaving=false;
        x=t.step();CHECK(x.dispatch&&!x.authorized&&x.sent);
        x=t.step();CHECK(!x.dispatch&&!x.authorized&&!x.sent);
        CHECK(t.step(false,1).authorized);
    }
    std::cout<<"E6.7 split clock, combat intent and fresh STOP candidate passed\n";
}
// The stream supplies measured ticks, prior receipts, vector samples and
// combat observations. Identity handles and post-cancel writes are fixtures.
// Replay asks only whether the original guard would still reject the sample.
static int replaySlide67(){
    Rig67 t;t.start67(3);
    auto& s=t.s;
    s.clock.binding="verified";
    Result r{};
    unsigned rows=0,checked=0;
    CHECK(std::cin>>rows&&rows>3&&rows<=1000);
    for(unsigned n=0;n<rows;++n){
        const Snapshot old=s;const Result prev=r;
        s.slide={};auto& x=s.slide;auto& e=r.evidence;
        r={};r.seen=true;x.policy67=3;
        CHECK(std::cin>>s.frame>>s.dt>>s.gameDt>>s.clock.realEngineDt>>s.clock.scale
            >>s.e4.token.generation>>e.index>>e.update>>e.calls>>e.earlyCalls>>e.movementDt
            >>s.clock.damperForm>>s.clock.dampen>>s.clock.damperReference);
        s.time+=s.dt;
        t.c.clock67.observe(s,old,prev,n>0);
        if(n+1<rows&&!SlideClock67::sameStep(s,e.movementDt)){
            CHECK(SlideClock67::transition(s,e.movementDt));++checked;
        }
    }
    auto& x=s.slide;auto& e=r.evidence;
    float incoming,angle;
    CHECK(std::cin>>x.priorCommand>>x.priorLocal>>x.expectedIndex>>x.expectedUpdate
        >>x.sameDamper>>x.id>>x.mask>>x.idle>>x.entryArmed>>x.authorized>>x.proof
        >>x.safeGround>>s.e4.driven>>r.previousSpeed>>e.previousAngle>>r.controllerSpeed
        >>e.rawLocal>>incoming>>angle);
    x.legacyUnavailable=x.providerVerified=true;
    x.policy67=1;
    CHECK(!slideFilterOwned(s,r,incoming,angle));
    x.policy67=2;
    CHECK(checked>0&&SlideClock67::transition(s,e.movementDt));
    CHECK(slideFilterOwned(s,r,incoming,angle));
    CHECK(!slideFilterOwned(s,r,incoming,angle+.01f));
    std::cout<<"F"<<s.frame<<" measured delta pair ms "<<s.gameDt*1000<<" "<<e.movementDt*1000
        <<", legacy denied, managed accepted, rotated impulse rejected. Ramp samples "<<checked+1<<"\n";
    Rig67 original,managed;
    original.start67(0);managed.start67(3);
    unsigned pending=0,reloads=0;
    CHECK(std::cin>>rows&&rows>0&&rows<20);
    for(unsigned n=0;n<rows;++n){
        unsigned frame,buttons;int gun,pose;float real,sim;
        CHECK(std::cin>>frame>>buttons>>gun>>pose>>real>>sim);
        if(!n)CHECK(!original.next67(buttons,gun,pose,real,sim).authorized);
        const auto next=managed.next67(buttons,gun,pose,real,sim);
        CHECK(next.authorized);
        pending+=next.reloadPending67;reloads+=gun==4;
        managed.write65();
        std::cout<<"F"<<frame<<" input mask="<<buttons<<" gun="<<gun<<" pending="
            <<next.reloadPending67<<" managed authorized under synthetic continued ownership\n";
    }
    CHECK(pending&&reloads&&managed.settlements==1);
    return 0;
}
