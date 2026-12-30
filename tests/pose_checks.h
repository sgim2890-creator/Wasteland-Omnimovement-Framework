#pragma once
// State-machine tests only. No engine calls or claimed animation results.
int poseChecks(){
    auto diagonal=[](bool left){
        Snapshot s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.sector.session=50;s.sector.virtualDiagonal=s.sector.fallback=true;
        s.right=left?-1.f:1.f;s.buttons=left?21:25;
        s.move=resolve(s.right,1,0);s.pose.names=true;s.pose.graph=0;
        s.yaw=0;s.pos={0,0,0};return s;
    };
    for(int fps:{30,60,120,165}){
        PoseBridge bridge;
        auto s=diagonal(false);
        CHECK(wantArms(s)&&!startEligible(s));
        CHECK(!bridge.queue(s,9,7,true,false,false));
        CHECK(!bridge.queue(s,9,7,true,true,true));
        CHECK(bridge.queue(s,9,7,true,true,false));
        CHECK(!bridge.claim(s,9,8,s.time,false));
        CHECK(!bridge.claim(s,9,7,s.time+.13,false));
        CHECK(!bridge.claim(s,9,7,s.time,true));
        CHECK(bridge.claim(s,9,7,s.time,false));
        CHECK(!bridge.claim(s,9,7,s.time,false));
        bridge.receipt(s,9,true,1,"accepted",s.pose);
        CHECK(bridge.grant==99&&s.pose.held);
        auto advance=[&](int n,bool left){
            s=diagonal(left);s.time+=n/double(fps);s.frame+=n;s.pose.graph=48;
            s.pos.x=float((left?-1:1)*n*200./fps);s.pos.y=float(n*200./fps);
        };
        for(int i=1;i<fps;i++){
            advance(i,i>fps/2);
            CHECK(!bridge.queue(s,9,7,true,true,false)&&!bridge.locked&&s.pose.held);
        }
        for(int reason=0;reason<11;++reason){
            auto b=bridge;advance(fps,false);
            switch(reason){
            case 0:s.sprint=false;break;
            case 1:s.buttons=16;break;
            case 2:s.ap=0;s.stop=Stop::exhausted;break;
            case 3:s.stop=Stop::external;break;
            case 4:s.e4.primary=true;break;
            case 5:s.secondaryHeld=true;break;
            case 6:s.camera=0;break;
            case 7:s.stop=Stop::air;break;
            case 8:s.vanilla=true;break;
            case 9:s.form=4;break;
            case 10:s.stop=Stop::menu;break;
            }
            const bool ready=b.queue(s,9,7,true,true,false);
            CHECK(!ready||(!b.start&&reason<=2));
            if(reason<=2){
                CHECK(ready&&b.claim(s,9,7,s.time,false));
                b.receipt(s,9,true,1,"accepted",s.pose);
                CHECK(b.grant&&b.stopping);
                advance(fps+1,false);s.pose.graph=0;s.sprint=false;
                CHECK(!b.queue(s,9,7,true,true,false)&&!b.grant);
            }
        }
        auto stuck=bridge;
        for(int i=fps;i<2*fps;++i){
            advance(i,false);s.pos.x=0;
            if(stuck.queue(s,9,7,true,true,false))break;
        }
        CHECK(stuck.locked&&stuck.stopping&&!stuck.start);
        CHECK(!bridge.queue(s,9,8,true,true,false)&&!bridge.grant);
    }
    for(int risk=0;risk<12;++risk){
        PoseBridge b;auto s=diagonal(true);
        switch(risk){
        case 0:s.e4.sprinting=1;break;
        case 1:s.vanilla=true;break;
        case 2:s.pose.graph=4;break;
        case 3:s.pose.names=false;break;
        case 4:s.e4.camera=1;break;
        case 5:s.weapon=1;break;
        case 6:s.camera=0;break;
        case 7:s.jumpEdge=true;break;
        case 8:s.sneakEdge=true;break;
        case 9:s.e4.driven=1;break;
        case 10:s.e4.mode=AnimationMode::ObserveOnly;break;
        case 11:s.right=nanf32;break;
        }
        CHECK(!b.queue(s,9,7,true,true,false));
    }
    return 0;
}

// Re-evaluate only entry eligibility against E4.3a input, never fabricate
// graph availability or receipts. Run() supplies fixture identities.
int replay43b(){
    unsigned possible[2]{},prior[2]{};
    Snapshot s;
    int left,applied,prev,observed;
    while(std::cin>>left>>applied>>prev>>observed){
        s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        std::cin>>s.frame>>s.sector.session>>s.time>>s.buttons>>s.sprint>>s.forward>>s.right>>
            s.camera>>s.weapon>>s.ground>>s.gun>>s.run>>s.ap>>s.e4.sprinting>>
            s.e4.camera>>s.e4.sync>>s.vanilla;
        CHECK(std::cin.good());
        s.move=resolve(s.right,s.forward,0);
        s.sector.virtualDiagonal=s.sector.fallback=true;
        CHECK(!startEligible(s));
        if(applied)++prior[left];
        if(prev&&observed&&wantArms(s))++possible[left];
    }
    std::printf("092223 FR/FL virtual %u/%u, rechecked eligible samples with previous write %u/%u. No engine receipt simulated.\n",
        prior[0],prior[1],possible[0],possible[1]);
    CHECK(prior[0]==287&&prior[1]==307&&possible[0]&&possible[1]);
    return 0;
}
