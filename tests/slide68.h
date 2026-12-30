// The old IDLE telemetry collapsed unknown files and occupied forms into '2'.
// Synthetic name/slot fixtures exercise the production decision, not an
// assumption that either 11456 failure really left the slot empty.
static void step68(){
    for(float sign:{-1.f,1.f})for(int fps:{30,60,90,120,144,165})for(int k=0;k<8;++k){
        SlidePathDrift drift{};
        int lost=0;const float dt=1.f/fps;
        for(int n=1;n<=fps;++n){
            const auto turn=k==1?pi*dt:k==2?.014f:0.f;
            const float cross=sign*dt*(k==3?30.f:230.f);
            if(drift.observe(n,dt,k==4?80.f:500.f,dt*(k==5?460.f:150.f),
                k==6&&n%2?-cross:cross,turn,k!=7)) {lost=n;break;}
        }
        CHECK((k==0)==(lost>0));
        if(lost)CHECK(lost*dt>=.299f&&lost*dt<.34f);
    }
    for(auto side:{SlideStepWitness::left,SlideStepWitness::right}){
        for(auto dir:{F,FR,R,BR,B,BL,L,FL}){
            Rig65 t(dir);
            t.cfg.ownershipMode=3;
            auto& s=t.s;
            SlideStepWitness w{};
            for(int i=0;i<32;i++){
                t.step();
                CHECK(!s.slide.id);
                if(s.slide.stepSample&&i%2==0)CHECK(!w.observe(s,3,4,77,side,true));
            }
            CHECK(w.samples>=3&&s.slide.proof);
            auto start=t.step(true);
            CHECK(start.dispatch&&start.stepSample&&start.entryArmed&&!start.authorized);
            for(int f=0;f<23;f++){
                auto probe=s;auto copy=w;
                auto graph=t.graph;
                switch(f){
                case 0:probe.e4.driven=1;break;
                case 1:probe.graphDriven=1;break;
                case 2:probe.e4.driven=-1;break;
                case 3:probe.slide.legacyUnavailable=false;break;
                case 4:probe.slide.policy67=1;break;
                case 5:probe.slide.providerVerified=false;break;
                case 6:probe.slide.safeGround=false;break;
                case 7:probe.slide.mask=1;break;
                case 8:probe.stop=Stop::external;break;
                case 9:++probe.cell;break;
                case 10:++probe.e4.token.generation;break;
                case 11:++probe.clock.root;break;
                case 12:++probe.form;break;
                case 13:++graph;break;
                case 14:probe.time+=.2;break;
                case 15:probe.slide.proof=false;break;
                case 16:probe.vanilla=true;break;
                case 17:probe.slide.stepSample=false;break;
                case 18:copy={};break;
                case 19:probe.sneakEdge=true;break;
                }
                CHECK(!copy.observe(probe,3,graph,f==21?99:77,f==22?2:side,f!=20));
                CHECK(!probe.slide.retainedStep);
            }
            CHECK(w.observe(s,3,4,77,side,true));
            t.step();CHECK(w.observe(s,3,4,77,side,true));
            t.step(false,1);CHECK(s.slide.authorized&&w.observe(s,3,4,77,side,true));
            s.slide.retainedName=77;
            CHECK(SlideStepWitness::matches(s.slide,77,side));
            CHECK(!SlideStepWitness::matches(s.slide,77,7-side));
            CHECK(!SlideStepWitness::matches(s.slide,77,2));
            CHECK(!SlideStepWitness::matches(s.slide,78,side));
            auto stale=s;++stale.slide.id;
            CHECK(!w.observe(stale,3,4,77,side,true));
            t.write65();
            CHECK(!t.settlements);
            t.step(false,1);
            CHECK(t.settlements==1&&s.slide.retainedStep==side);
        }
    }
    // No active sampling in a no-IDLE baseline, never reinterpret arbitrary
    // filenames or an occupied engine selector as a retired step.
    Rig65 t(FR);t.cfg.ownershipMode=3;
    t.warm();t.step(true);
    SlideStepWitness w{};
    auto s=t.s;
    for(int i=0;i<10;i++){
        s.time+=.02;++s.frame;
        CHECK(!w.observe(s,3,4,77,3,true));
    }
    s.slide.fileMotion=true;
    CHECK(w.observe(s,3,4,77,3,true));
    s.e4.driven=1;
    CHECK(!w.observe(s,3,4,77,3,true));
}

// Caller supplies actual filter ray, next XY step, and observed guards only.
static int replayPath68(){
    uint64_t session=0,id=0,frame=0;
    float dt=0,speed=0,world=0,dx=0,dy=0,yaw=0;
    bool clear=false,stopped=false;
    SlidePathDrift drift{};
    while(std::cin>>id>>frame>>dt>>speed>>world>>dx>>dy>>yaw>>clear){
        if(id!=session){session=id;drift={};stopped=false;}
        const auto d=axis(world);
        if(!stopped&&drift.observe(frame,dt,speed,dx*d.x+dy*d.y,dx*d.y-dy*d.x,yaw,clear)){
            std::cout<<session<<" "<<frame<<"\n";stopped=true;
        }
    }
    return std::cin.eof()&&frame?0:2;
}
