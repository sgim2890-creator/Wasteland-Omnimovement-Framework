    // The event sender records calls. Actor/Graph, mapped input and XY are
    // independent stimuli. No engine success is implied by this simulation.
    auto key43=[](U keys,int i,double dt=.01){
        auto s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.e4.graphAvailable=1;s.frame=100+i;s.time=1+i*dt;s.buttons=keys;s.sprint=(keys&16)!=0;
        auto v=mappedAxes(keys);s.right=v.x;s.forward=v.y;s.move=resolve(s.right,s.forward,0);
        s.yaw=0;s.pos={0,0,0};return s;
    };
    for(U keys:{21u,25u}){
        auto s=key43(keys|32,0);
        CHECK(freshRun(s,Stop::ok)&&startEligible(s));
        s.right*=.70710678f;s.forward*=.70710678f;s.move=resolve(s.right,s.forward,0);
        CHECK(freshRun(s,Stop::ok)&&startEligible(s));
        s.right=-s.right;CHECK(!startEligible(s));
        s.right=nanf32;CHECK(!continuingFront(s));
        s=key43(keys,0);s.e4.mode=AnimationMode::OwnedSprintForward;CHECK(!startEligible(s));
    }
    for(U out:{0u,1u,5u,9u,16u,18u,19u,20u,24u,22u,26u}){
        Animation a;ForwardSector series;enter=exit=0;auto old=key43(17,-1);
        constexpr U seq[]{17,21,17,25,17,21,25,21,29,25,21,17,25};
        int i=0;
        for(int j=0;j<10;j++)for(U keys:seq){
            auto s=key43(keys,i);if(i)native(s);
            series.update(s,old,true,true);a.update(s,old,last,9,true,send);
            CHECK(a.accepted&&enter==1&&exit==0&&s.e4.token.id==100&&!s.e4.token.pending);
            CHECK(s.sector.session==100);old=s;++i;
        }
        auto s=key43(out,i);native(s);series.update(s,old,true,true);a.update(s,old,last,9,true,send);
        CHECK(exit==1&&s.e4.token.pending);
        CHECK(s.sector.session==((s.sprint&&mappedDirection(out)!=None)?100:0));
    }
    for(int hz:{30,60,120,165})for(U keys:{21u,25u})for(int path=0;path<6;++path){
        Animation a;ForwardSector series;enter=exit=0;auto old=key43(keys,-1,1./hz);
        bool shouldYield=path==1||path==2;double delivered=-1;
        for(int i=0;i<=hz*1.2;i++){
            auto s=key43(keys,i,1./hz);
            // Model a 320 ms native stop blend. Persistent signals are
            // exercised separately in the watchdog test below.
            if(i&&(delivered<0||s.time-delivered<.32))native(s);
            const float u=250.f*i/hz;
            s.pos.y=u;s.pos.x=path==1?0:(path==2?-1.f:1.f)*s.right*u;
            if(path==3)s.pos.y=s.pos.x=0;
            if(path==4){s.pos.x=0;s.pos.z=u*.25f;}
            if(path==5){s.pos.x=0;s.yaw=1.f*i/hz;}
            series.update(s,old,true,true);a.update(s,old,last,9,true,send);
            if(s.e4.exit&&delivered<0)delivered=s.time;
            if(shouldYield&&s.time>=1.49)CHECK(s.sector.fallback);
            if(s.sector.fallback)CHECK(shouldYield&&!startEligible(s)&&s.time>=1.32&&i>=int(.32*hz));
            old=s;
        }
        if(enter!=1||exit!=int(shouldYield)||old.sector.fallback!=shouldYield)
            printf("Diagonal guard hz=%d keys=%u path=%d enter=%d stop=%d fallback=%d\n",hz,keys,path,enter,exit,old.sector.fallback);
        CHECK(enter==1&&exit==int(shouldYield)&&old.sector.fallback==shouldYield);
        auto next=key43(17,int(old.frame)-99,1./hz);series.update(next,old,true,true);
        CHECK(!next.sector.fallback&&next.sector.session==100);
    }
    for(U keys:{21u,25u}){
        Animation a;ForwardSector series;enter=exit=0;auto old=key43(keys,-1);
        for(int i=0;i<65;i++){
            auto s=key43(i==64?17u:keys,i);
            if(i>0&&i<5)native(s);
            series.update(s,old,true,true);a.update(s,old,last,9,true,send);
            CHECK(enter==(i==64?2:1)&&!exit);old=s;
        }
    }
    for(bool renewed:{false,true}){
        Animation a;ForwardSector series;enter=exit=0;auto old=key43(21,-1);
        for(int i=0;i<105;i++){
            auto s=key43(i<5?21u:renewed&&i==11?0u:20u,i);
            if(i)native(s);
            series.update(s,old,true,true);a.update(s,old,last,9,true,send);
            if(s.e4.token.recover){
                AnimationMail retry;retry.post(s,9,false,7,100);
                CHECK(!renewed&&!retry.check(s,9,s.time));
                auto newer=s;newer.sector.session++;
                CHECK(retry.check(newer,9,s.time));
            }
            old=s;
        }
        CHECK(enter==1&&exit==(renewed?1:3));
    }
    // Default E4.3a must keep the E2 diagonal in every tick without
    // requesting even a single native entry. Movement is tested independently.
    for(U keys:{21u,25u})for(int fps:{30,60,120,165}){
        Settings settings;settings.mode=Backend::E2;settings.forwardMode=ForwardMode::FullWOFForward;
        CHECK(!settings.nativeDiagonalProbe);
        auto old=key43(keys,-1,1./fps);
        ForwardSector sector;Animation a;enter=exit=0;
        for(int i=0;i<2*fps;i++){
            auto s=key43(keys,i,1./fps);s.actor=0;
            sector.update(s,old,true,settings.nativeDiagonalProbe);
            a.update(s,old,last,9,true,send);
            CHECK(!enter&&!exit&&!a.accepted&&s.sector.virtualDiagonal&&!startEligible(s));
            Decision decision;Result r;float speed=320,angle=s.move.angle;
            observeE2Request(s,decision,r,speed,settings);
            adjust(s,decision,r,speed,angle,settings.mode);
            CHECK(r.applied&&speed==400&&angle==s.move.angle);
            CHECK(std::abs(angle-(keys==21?-1:1)*pi/4)<1e-5f);
            old=s;
        }
    }
    for(U keys:{21u,25u}){
        Animation a;ForwardSector sector;enter=exit=0;auto old=key43(17,-1);
        for(int i=0;i<86;i++){
            auto s=key43(i<3||i>=70?17:keys,i);
            if(i>0&&i<36)native(s);
            s.actor=0;
            sector.update(s,old,true,false);a.update(s,old,last,9,true,send);
            CHECK(s.sector.session==100);
            CHECK(enter==(i<=70?1:2)&&exit==(i<3?0:1));
            if(i==3)CHECK(s.e4.token.pending&&s.e4.token.id==100&&
                !std::strcmp(s.e4.token.reason,"diagonalHandoff"));
            if(i>=3&&i<70){
                Decision decision;Result r;
                observeE2Request(s,decision,r,320,cfg);
                CHECK(decision.extend==(i>=36));
            }
            old=s;
        }
        // A queued forward entry may not reach the game on a diagonal.
        auto before=key43(17,0);Animation b;AnimationMail m;
        before.e4.token.id=100;before.e4.token.startRequest=true;
        m.post(before,9,true,7,1);
        auto next=key43(keys,1);next.e4.token=before.e4.token;
        sector.update(next,before,true,false);
        CHECK(m.check(next,9,next.time)!=nullptr);
        // No authority to stop a pre-existing or foreign actor.
        native(next);b.update(next,before,last,9,true,send);
        CHECK(!b.accepted&&!next.e4.exit&&exit==1);
    }
    puts("E43a virtual-first FL/FR, handoff, no native overlap, return, queued and foreign actions checked.");
    puts("E43 front sector: F/FL/FR continuity, real release, natural return, independent XY fallback 30-165 Hz passed.");
