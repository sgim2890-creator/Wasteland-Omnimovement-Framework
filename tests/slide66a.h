// These tests call the shipping controller. Handles, live mask observations,
// idle receipts and filter samples are fixtures, never engine confirmations.
static void ownership66a(){
    unsigned runs=0;
    for(unsigned dir=0;dir<8;++dir){
        Rig65 t{Dir(dir)};
        for(unsigned repeat=0;repeat<(dir==F?20u:10u);++repeat){
            const auto prior=t.c.id;
            t.s.ap=100;
            t.s.sprint=true;t.s.buttons=keys[dir]|16;
            t.s.move=resolve(t.s.right,t.s.forward,t.s.yaw);
            for(int n=0;n<40;++n)t.step();
            CHECK(t.step(true).dispatch&&!t.s.slide.authorized);
            CHECK(t.c.id>prior);
            t.step();
            CHECK(t.step(false,1).authorized);
            const auto locked=t.c.curve.direction;
            for(unsigned n=0;n<120&&t.s.slide.authorized;++n){
                CHECK(t.s.slide.id==t.c.id&&t.s.slide.world==locked);
                t.write65();
                if(n==4){t.s.sprint=false;t.s.buttons=0;t.s.move={};}
                if(n==12){
                    t.s.yaw=wrap(t.s.yaw+pi);
                    t.s.move=resolve(t.s.right,t.s.forward,t.s.yaw);
                    t.s.buttons=keys[dir];
                }
                if(n==80){t.s.sprint=true;t.s.buttons|=16u;}
                t.step(false,1);
            }
            if(!t.s.slide.off)std::cerr<<dir<<" "<<repeat<<" "<<t.s.slide.state<<" "<<t.s.slide.cancel<<" "<<t.s.slide.exit<<" "<<t.s.slide.elapsed<<"\n";
            CHECK(t.s.slide.off&&equal(t.s.slide.cancel,"duration"));
            CHECK(!t.step().authorized&&!t.c.owned()&&t.settlements==repeat+1);
            CHECK(!t.step().reserve&&!t.c.cleanup.id);
            ++runs;
        }
    }
    CHECK(runs==90);
    // Previously confirmed private rig with movement authorization suspended.
    for(auto d:{F,B})for(float fps:{30.f,60.f,90.f,120.f,144.f,165.f})for(float scale:{.85f,1.f}){
        Rig65 t(d);t.s.dt=1.f/fps;t.s.gameDt=scale/fps;
        t.warm();CHECK(t.c.proof&&t.c.clip.certified);
        t.s.stop=Stop::menu;
        CHECK(!t.step().authorized&&!t.c.proof);
        t.s.stop=Stop::ok;
        t.s.pose.graph=48;t.s.pose.held=true;t.s.pose.request=9;
        const float gain=d==F?1.099f:.72f;
        for(int fault=0;fault<=9;++fault){
            auto check=t;
            bool matched=false;
            const auto count=int(.32f/check.s.gameDt);
            for(int i=0;i<count;++i){
                float amount=gain;
                if(fault==1)amount=1.18f;
                if(fault==2)amount=-gain;
                if(fault==3)check.s.e4.driven=1;
                if(fault==4)check.s.graphDriven=1;
                if(fault==6)check.s.external=Yield::traversal;
                if(fault==7)check.c.clip.certified=false;
                if(fault==8)++check.s.pose.request;
                if(fault==9)check.s.e4.driven=-1;
                auto x=check.step(false,0,amount,false,fault==5?.04f:0.f);
                CHECK(!x.authorized&&!x.dispatch&&!x.write);
                if(equal(x.compatibility,"isolatedGaitPair"))matched=true;
                if(check.c.proof)break;
            }
            if(check.c.proof!=(fault==0)||matched!=(fault==0))std::cerr<<d<<" "<<fps<<" "<<scale<<" "<<fault<<" "<<check.c.proof<<" "<<matched<<"\n";
            CHECK(check.c.proof==(fault==0)&&matched==(fault==0));
            if(!fault){
                auto r=check.step(true,0,gain);
                CHECK(r.reserve&&!r.authorized&&!r.dispatch&&equal(r.waiting,"sprintGraph"));
            }
        }
    }
    // A powered contact can precede or follow the braking threshold.
    for(int i=0;i<8;++i)for(int j=0;j<8;++j){
        Rig65 t;t.launch();t.write65();
        auto old=t.s;auto& x=old.slide;
        x.actorBlockFlags=0;x.rising=false;x.state=i%2?"Sliding":"Braking";
        old.stop=Stop::limited;old.guard="slideExclusive";
        old.sprint=false;old.buttons=keys[i];
        auto a=mappedAxes(old.buttons);
        old.forward=a.y;old.right=a.x;old.move=resolve(a.x,a.y,old.yaw);
        auto s=old;++s.frame;s.time+=.02;s.stop=Stop::ok;s.guard="none";
        s.sprint=s.toggled=true;s.buttons=48u|keys[j];
        auto b=mappedAxes(s.buttons);
        s.forward=b.y;s.right=b.x;s.move=resolve(b.x,b.y,s.yaw);
        PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=s.player;
        CHECK(slideResumePress(s,old,pre,true,true));
        CHECK(!slideResumePress(s,old,pre,true,false));
        for(int fault=0;fault<16;++fault){
            auto p=old;auto q=s;
            if(fault==0)p.slide.owner="ZK";
            if(fault==1)p.slide.write=false;
            if(fault==2)p.slide.expectedUpdate=0;
            if(fault==3)q.e4.driven=-1;
            if(fault==4)q.e4.primary=true;
            if(fault==5)q.secondaryHeld=true;
            if(fault==6)q.gun=4;
            if(fault==7)q.vanilla=true;
            if(fault==8)p.slide.actorBlockFlags=4;
            if(fault==9)q.clock.root++;
            if(fault==10)q.e4.token.generation++;
            if(fault==11)q.cell++;
            if(fault==12)q.slide.mask=-1;
            if(fault==13)q.slide.providerVerified=false;
            if(fault==14)q.slide.legacyUnavailable=false;
            if(fault==15)p.slide.legacyUnavailable=false;
            CHECK(!slideResumePress(q,p,pre,true,true));
        }
    }
    // Re-enter on live keys only after our OFF. A foreign or unknown mask
    // must not suppress a native press, and cleanup can never authorize.
    {
        Rig65 t;t.launch();t.write65();t.s.gun=5;t.s.actions=6u|(5u<<14);
        t.s.buttons=1;t.s.sprint=false;t.s.time+=.18;t.same=false;
        CHECK(!t.step(false,1).authorized&&t.c.cleanup.id);
        t.same=true;CHECK(t.step(false,1).off);t.s.slide.accepted=0;
        CHECK(!t.step(false,1).dispatch&&equal(t.s.slide.cleanup,"verifyMask"));
        auto p=t.s;p.stop=Stop::limited;p.guard="slideExclusive";
        auto s=p;++s.frame;s.time+=.018;s.stop=Stop::ok;s.guard="none";
        s.sprint=s.toggled=true;s.buttons=49;
        PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=p.player;
        CHECK(slideResumePress(s,p,pre,true,true));
        for(int k=0;k<11;++k){
            auto a=p;auto b=s;
            if(k==0)a.slide.cleanup="nativeRetirement";
            if(k==1)a.slide.id++;
            if(k==2)b.e4.driven=-1;
            if(k==3)b.toggled=false;
            if(k==4)b.vanilla=true;
            if(k==5)a.slide.mask=0;
            if(k==6)a.slide.idle=1;
            if(k==7)b.cell++;
            if(k==8)b.slide.providerVerified=false;
            if(k==9)b.slide.legacyUnavailable=false;
            if(k==10)a.slide.legacyUnavailable=false;
            CHECK(!slideResumePress(b,a,pre,true,true));
        }
        CHECK(!t.step(false,0).reserve&&!t.c.cleanup.id&&!t.s.slide.authorized);
    }
    std::cout<<"E66a 90 slides, 64 mapped Shift edges, 24 recovery clocks and negative controls passed\n";
}

// Use observed gun states, axes, edge, elapsed time, session owner and filter
// indices, with stable handles, standing stance and valid routing as fixtures.
static int replayPress66a(){
    unsigned n=0;
    uint64_t frame;
    while(std::cin>>frame){
        Rig65 t;t.launch();t.write65();
        auto p=t.s;auto& x=p.slide;
        ++n;p.frame=frame-1;
        CHECK(p.slide.providerVerified&&p.slide.legacyUnavailable&&p.graphDriven==-1);
        p.stop=Stop::limited;p.guard="slideExclusive";
        x.state="Braking";
        std::cin>>p.gun>>p.buttons>>p.right>>p.forward>>p.sprint>>p.toggled>>x.id
                >>x.expectedIndex>>x.expectedUpdate>>x.requested>>x.actorBlockFlags
                >>x.elapsed>>x.rising>>x.contact>>x.authorized>>x.write>>x.proof
                >>x.mask>>x.idle>>x.entryArmed>>p.e4.token.generation;
        std::cin>>x.cleanupID;
        if(x.cleanupID){
            x.state="Cleanup";x.cleanup="verifyMask";x.animation="WOFLower";
        }
        p.move=resolve(p.right,p.forward,p.yaw);
        auto s=p;s.frame=frame;s.stop=Stop::ok;s.guard="none";
        double dt;
        PressCheck pre;pre.wrapped=true;pre.player=s.player;
        std::cin>>s.gun>>s.buttons>>s.right>>s.forward>>s.sprint>>s.toggled
                >>s.slide.mask>>s.e4.token.generation>>dt>>pre.pending;
        CHECK(std::cin);
        s.time=p.time+dt;s.move=resolve(s.right,s.forward,s.yaw);
        std::cout<<frame<<" "<<slideResumePress(s,p,pre,true,true)<<"\n";
    }
    return n&&std::cin.eof()?0:2;
}
