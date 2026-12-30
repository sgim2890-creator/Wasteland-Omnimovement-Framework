// Production buffer, observer and controller with controlled graph receipts.
// A historical "unknownDynamicName" alone cannot satisfy any of these gates.
static void startup75(){
    using namespace wof;
    using namespace wof::ownership;
    unsigned admitted=0;
    for(int fps:{30,45,60,90,120,144,165})for(double scale:{1.,.85})
    for(Dir dir:{F,FR,R,BR,B,BL,L,FL}){
        Rig65 t(dir);
        t.cfg.ownershipMode=3;
        auto& s=t.s;
        s.dt=1.f/fps;s.gameDt=float(scale/fps);
        SlideStepWitness w{};
        const auto slot=[&](auto& witness,Snapshot& snap,unsigned digest=99,bool empty=true){
            snap.slide.fileHash75=digest;
            return witness.observe(snap,3,4,707,SlideStepWitness::residual,empty);
        };
        for(int i=0;i<fps;++i){
            t.step();
            if(s.slide.stepSample&&i%std::max(1,fps/22)==0)CHECK(!slot(w,s));
        }
        CHECK(w.samples>=4&&t.c.proof);
        auto& p=s.pose;
        p.graph=48;p.request=314;p.held=true;p.generation=4;
        auto x=t.step(true);
        CHECK(!x.authorized&&x.stopProbe75&&x.stepSample);
        p.sent=p.pending=p.leaving=true;p.accepted=1;
        CHECK(SlideController::afterStop75(s));
        p.accepted=0;CHECK(!SlideController::afterStop75(s));p.accepted=1;
        for(int j=0;j<10;++j){
            auto a=s;auto probe=w;
            if(j==0)a.e4.driven=1;
            if(j==1)a.clock.root++;
            if(j==2)a.sneakEdge=true;
            if(j==3)a.slide.proof=false;
            if(j==4)a.slide.stepSample=false;
            if(j==5)a.slide.mask=1;
            if(j==6)a.cell++;
            if(j==7)a.slide.providerVerified=false;
            CHECK(!slot(probe,a,j==8?84:99,j!=9));
        }
        CHECK(slot(w,s));
        p.graph=0;p.pending=p.held=p.leaving=false;
        // Simulate accepted live neutral read and a false notify with
        // subsequent real mask rise, never authorize from the notify.
        s.slide.dispatch=s.slide.sent=s.slide.entryArmed=true;s.slide.accepted=0;
        t.step();CHECK(!s.slide.authorized&&slot(w,s));
        t.step(false,1);CHECK(s.slide.authorized&&slot(w,s));
        s.slide.retainedName=707;
        CHECK(SlideStepWitness::matches(s.slide,707,5,99));
        CHECK(!SlideStepWitness::matches(s.slide,707,5,98));
        CHECK(!SlideStepWitness::matches(s.slide,708,5,99));
        CHECK(!SlideStepWitness::matches(s.slide,707,2,99));
        t.write65();CHECK(!t.settlements);++admitted;
    }
    for(int test=0;test<5;++test){
        Rig65 t; t.cfg.ownershipMode=3;
        for(int n=0;n<38;++n)t.step();
        t.c.suspend(t.s,"cameraGuard");
        auto x=t.step(true);
        CHECK(x.buffered75&&t.c.retry75.pending()&&!x.reserve&&!x.authorized&&!x.dispatch&&!t.settlements);
        if(test==1)t.s.e4.primary=true;
        if(test==2)t.s.sprint=false;
        if(test==3)t.c.emergencyRelease();
        if(test==4)t.s.clock.root++;
        unsigned sent=0;
        for(int n=0;n<13;++n){
            x=t.step();
            sent+=x.sent;
            if(x.sent){CHECK(test==0&&x.buffered75&&t.c.proof&&!x.authorized&&!t.c.retry75.pending());break;}
        }
        CHECK(sent==unsigned(test==0)&&!t.c.retry75.pending()&&!t.settlements);
    }
    // Deterministic stale, duplicate, interrupted and boundary checks, seed 7501.
    unsigned seed=7501;
    for(int i=0;i<100000;++i){
        seed=seed*1664525u+1013904223u;
        Recheck75 q;
        intentbuf::Sample o{{1,2,3,4,5,6},71,71,1300000,20.,true,true,0};
        CHECK(q.begin(Action::Slide,o,7,8,9,10,250));
        auto k=q.key;
        const auto delay=seed%320000u;
        o.time+=delay;o.frame++;o.held=false;
        if(seed&16u)o.hazards=1;
        if(seed&32u)o.binding.generation++;
        bool ok=q.offer(o,7,8,9,10,true);
        CHECK(ok==(delay<250000&&!(seed&48u)));
        if(ok){q.complete(o);CHECK(!q.queue.consume(k,o.frame,o.binding));}
        CHECK(!q.pending()&&!q.offer(o,7,8,9,10,true));
    }
    std::printf("E75 slide preflight %u direction/rate/clock launches, 100000 bounded retry sequences passed\n",admitted);
}
