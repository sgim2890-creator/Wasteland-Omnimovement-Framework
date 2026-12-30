#pragma once
// Counterfactual one-edge replay only. Seed the ticket already recorded as
// owned. IDs for player, cell and manager are equality fixtures. We do not
// simulate a game receipt, the pose, or anything after the decision.
int replay43(){
    int held=0,stopped=0,handoffs=0;
    auto sample=[](Snapshot& s){
        s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        auto& t=s.e4.token;
        if(!(std::cin>>s.frame>>s.time>>t.id>>t.generation>>t.start>>s.buttons>>s.sprint>>
             s.right>>s.forward>>s.run>>s.vanilla>>s.e4.sprinting>>s.e4.sync>>s.e4.camera>>
             s.e4.driven>>s.camera>>s.ground>>s.gun>>s.form>>s.ap>>s.debit>>s.toggled>>
             s.requested>>s.resumeAttempt>>s.e4.primary>>s.secondaryHeld>>s.otherCombatHeld>>
             s.pos.x>>s.pos.y>>s.pos.z>>s.yaw))return false;
        s.time*=.001;s.move=resolve(s.right,s.forward,0);
        s.sneakEdge=s.buttons&64;s.jumpEdge=s.buttons&128;
        return true;
    };
    Snapshot before,edge;
    while(sample(before)){
        CHECK(sample(edge)&&before.move.dir==F&&frontDiagonal(edge.move.dir));
        CHECK(before.e4.token.id==edge.e4.token.id&&before.e4.token.generation==edge.e4.token.generation);
        CHECK(before.frame+1==edge.frame&&edge.time>before.time&&edge.time-before.time<.12);
        for(int policy=0;policy<3;policy++){
            const auto mode=policy?AnimationMode::OwnedSprintDirectional:AnimationMode::OwnedSprintForward;
            auto s=edge,old=before;
            old.e4.mode=s.e4.mode=mode;
            Animation a;
            a.accepted=a.actorSeen=true;a.player=old.player;a.cell=old.cell;
            a.form=old.form;a.identity=9;a.token=old.e4.token;
            a.acceptedAt=a.token.start*.001;a.token.proof=true;
            a.token.actorBefore=a.token.graphBefore=0;a.token.owner="WOF";
            a.watch.arm(a.token);a.watch.linked=true;
            int calls=0;
            auto intercept=[&](const Snapshot&,P,bool start,int&){
                calls+=start?100:1;s.e4.queued=true;return false;
            };
            ForwardSector sector;
            sector.update(old,{},false,policy==1);
            sector.update(s,old,true,policy==1);
            CHECK(s.sector.session==old.sector.session);
            a.update(s,old,{},9,true,intercept);
            if(policy==2){
                CHECK(s.sector.virtualDiagonal&&calls==1&&s.e4.token.pending&&a.accepted);
                CHECK(!std::strcmp(s.e4.token.reason,"diagonalHandoff"));++handoffs;
            }else if(mode==AnimationMode::OwnedSprintForward){
                CHECK(calls==1&&s.e4.token.pending);++stopped;
            }else{
                CHECK(!calls&&!s.e4.token.pending&&s.e4.token.id==old.e4.token.id&&a.accepted);++held;
            }
        }
    }
    CHECK(held==36&&stopped==36&&handoffs==36);
    printf("084311 E4.2a recorded F->diagonal edges: forward-only STOP %d, probe KEEP %d, E4.3a virtual handoff 36. Decisions only.\n",stopped,held);
    return 0;
}

// Replay only the entry decision at an E4.3 native start. The input is
// taken from two adjacent, filtered samples, before the graph rose.
int replay43a(){
    int count=0;
    auto sample=[](Snapshot& s,float& speed,float& angle){
        s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        if(!(std::cin>>s.frame>>s.time>>s.e4.token.generation>>s.buttons>>s.sprint>>
             s.right>>s.forward>>s.run>>s.vanilla>>s.e4.sprinting>>s.e4.sync>>s.e4.camera>>
             s.e4.driven>>s.camera>>s.ground>>s.gun>>s.form>>s.ap>>s.debit>>s.toggled>>
             s.requested>>s.resumeAttempt>>s.e4.primary>>s.secondaryHeld>>s.otherCombatHeld>>
             s.yaw>>s.actor>>speed>>angle))return false;
        s.time*=.001;s.move=resolve(s.right,s.forward,s.yaw);
        return true;
    };
    Snapshot before,edge;float raw,local;
    while(sample(before,raw,local)){
        CHECK(sample(edge,raw,local)&&before.frame+1==edge.frame&&frontDiagonal(edge.move.dir));
        CHECK(before.move.dir==edge.move.dir&&before.form==edge.form&&before.e4.token.generation==edge.e4.token.generation);
        for(bool probeNative:{false,true}){
            ForwardSector sector;Animation a;auto s=edge,old=before;
            sector.update(old,{},false,probeNative);sector.update(s,old,true,probeNative);
            Result last;last.seen=last.applied=true;
            int entries=0;
            a.update(s,old,last,9,true,[&](const Snapshot&,P,bool entry,int&){
                entries+=entry?1:100;s.e4.queued=true;return false;
            });
            CHECK(entries==int(probeNative));
            if(!probeNative){
                CHECK(!s.e4.token.id&&s.sector.virtualDiagonal);
                Settings cfg;cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
                CHECK(e2Direction(s,cfg)&&!nativeGraph(s)&&!s.vanilla);
                CHECK(std::abs(wrap(s.actor+local-s.move.angle))<.04f&&raw>0);
            }
        }
        ++count;
    }
    CHECK(count==20);
    printf("090913: %d historical native entries intercepted. Probe proposed %d, E4.3a proposed zero, all E2 eligible. Decisions only.\n",count,count);
    return 0;
}
