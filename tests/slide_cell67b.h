// Test real Controller -> Entry -> slideFilterOwned through a changing
// exterior cell. The actor, world identity and live graph are fixtures.
static void cell67b(){
    for(bool braking:{false,true})for(int fault=0;fault<=19;++fault){
        Rig67 t;steady67a(t,3);
        auto& s=t.s;
        auto& c=t.c;
        s.slide.worldspace=9;
        CHECK(c.clip.certified&&s.slide.sameDamper);
        for(unsigned n=0;n<6;++n){
            const bool crossing=n==5;
            auto old=s;
            const float speed=braking?375.f-25.f*n:200.f+30.f*n;
            old.slide.requested=speed;
            auto r=t.input(old.gameDt);
            r.seen=true;r.after=speed;r.local=wrap(old.slide.world-old.actor);
            const auto a=axis(old.slide.world);
            const float d=old.gameDt*speed*(braking?1.4f:.7f);
            ++s.frame;s.time+=s.dt;s.clock.simTime+=s.gameDt;
            s.pos.x+=d*a.x;s.pos.y+=d*a.y;s.slide={};
            auto& x=s.slide;
            x.mask=1;x.safeGround=x.legacyUnavailable=x.providerVerified=true;
            x.worldspace=9;
            if(crossing){
                ++s.cell;s.stop=Stop::cell;
                CHECK(!SlideBoundary::direct(s,old,r));
                switch(fault){
                case 1:s.pos.x+=30;break;
                case 2:s.pos=old.pos;break;
                case 3:s.pos.x-=2*a.x*d;s.pos.y-=2*a.y*d;break;
                case 4:s.pos.z+=4;break;
                case 5:++s.e4.token.generation;break;
                case 6:++x.worldspace;break;
                case 7:++r.evidence.update;break;
                case 8:s.e4.driven=1;break;
                case 9:s.clock.scale=.99f;break;
                case 10:s.ap-=1;break;
                case 11:s.clock.binding="unverified";break;
                case 12:++c.boundary.session;break;
                case 13:c.boundary.count=2;break;
                case 14:old.slide.actorBlockFlags=1;break;
                case 15:c.blocked=.02;break;
                case 16:c.boundary.history[(c.boundary.head+15)%16].dy+=4;break;
                case 17:x.legacyUnavailable=false;break;
                case 18:old.slide.write=false;break;
                case 19:c.boundary.count=3;break; // smooth, outside the recent command range
                }
            }
            c.update(s,old,r,t.cfg,t.graph,!crossing,true,false,true,true,
                     [](float){CHECK(false);return 0.f;});
            SlideEntry::plan(s,old,!crossing||x.boundaryLinked,c.opts);
            x.proof=c.proof;x.idle=0;
            if(crossing){
                CHECK(x.boundaryLinked==!fault&&x.authorized==!fault&&!x.debit);
                if(fault)break;
                CHECK(equal(x.gateCause,"pairedRamp")&&x.world==old.slide.world);
                auto live=t.input(s.gameDt);
                CHECK(slideFilterOwned(s,live,300,0));
                live.previousSpeed+=3;
                CHECK(!slideFilterOwned(s,live,300,0));
            }else{
                CHECK(x.authorized);
                t.write65();x.actorBlockFlags=0;
            }
        }
        CHECK(t.settlements==1);
    }
    std::cout<<"E6.7b boundary ramp, mismatches, denied impulses and one AP settlement passed\n";
}
static int replayCell67b(){
    unsigned cases=0;
    CHECK(std::cin>>cases&&cases>0&&cases<100);
    for(unsigned k=0;k<cases;++k){
        Rig67 t;steady67a(t,3);
        auto& c=t.c;auto& s=t.s;
        unsigned n=0;
        CHECK(std::cin>>n&&n>=5&&n<=18);
        // Read actual timestamps, filter receipts, trajectory and transition
        // sequence. Historical evidence ends before the new cell's live
        // controller recheck. Matching loaded handles are a fixture.
        for(unsigned j=0;j<n;++j){
            const bool crossing=j+1==n;
            auto& p=s.slide;
            auto& r=t.last67;r={};
            auto& e=r.evidence;
            CHECK(std::cin>>s.frame>>s.time>>s.cell>>s.gameDt>>s.clock.realEngineDt
                  >>s.clock.scale>>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.ap
                  >>p.id>>p.world>>p.requested>>p.elapsed>>p.actorBlockFlags
                  >>p.filterActor67a>>e.index>>e.update>>e.calls>>e.earlyCalls
                  >>e.movementDt>>r.after>>r.local);
            p.expectedIndex=e.index;p.expectedUpdate=e.update;p.writtenDt67=e.movementDt;
            p.worldspace=9;
            p.write=p.authorized=p.entryArmed=p.sameDamper=p.proof=true;p.owner="WOF";
            c.id=p.id;c.last=s.frame;c.elapsed=p.elapsed;c.cell=s.cell;
            c.curve.direction=c.curve.entry=p.world;c.rolling=c.curve;
            c.phase=p.elapsed>1.4f?SlidePhase::Braking:SlidePhase::Sliding;
            r.seen=true;
            if(!j){c.boundary.index=e.index-1;c.boundary.update=e.update-1;}
            auto old=s;
            s.slide={};auto& x=s.slide;
            CHECK(std::cin>>s.frame>>s.time>>s.cell>>s.gameDt>>s.clock.realEngineDt
                  >>s.clock.scale>>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.ap);
            x.worldspace=9;x.mask=1;x.safeGround=x.legacyUnavailable=x.providerVerified=true;
            s.stop=crossing?Stop::cell:Stop::ok;
            if(crossing)CHECK(!SlideBoundary::direct(s,old,r));
            c.update(s,old,r,t.cfg,t.graph,!crossing,true,false,true,true,
                     [](float){CHECK(false);return 0.f;});
            SlideEntry::plan(s,old,!crossing||x.boundaryLinked,c.opts);
            x.proof=c.proof;x.idle=0;
            CHECK(x.authorized&&x.proof&&x.boundaryLinked==crossing);
            if(!crossing)continue;
            CHECK(equal(x.gateCause,"pairedRamp"));
            Result live{};
            auto& f=live.evidence;float speed=0,angle=0;
            CHECK(std::cin>>live.previousSpeed>>f.previousAngle>>live.controllerSpeed
                  >>f.rawLocal>>speed>>angle>>f.movementDt>>f.index>>f.update>>f.calls>>f.earlyCalls);
            CHECK(slideFilterOwned(s,live,speed,angle));
            auto foreign=live;foreign.previousSpeed+=1;
            CHECK(!slideFilterOwned(s,foreign,speed,angle));
            std::cout<<"F"<<s.frame<<" measured trajectory and next input vector passed; "
                     <<"no subsequent motion inferred.\n";
        }
    }
    return 0;
}
