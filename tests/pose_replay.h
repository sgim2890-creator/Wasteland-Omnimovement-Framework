#pragma once
#include <string>
// E4.3b did not record player, graph manager or cell IDs. Compare explicit
// equality fixtures at the same recorded boundary. Seed only the historical
// grant and intercept dispatch at claim(). Never feed a proposed stop back.
int replay43c(){
    auto sample=[](Snapshot& s){
        s=run();s.e4.mode=AnimationMode::OwnedSprintDirectional;
        std::string reason;
        if(!(std::cin>>s.frame>>s.time>>s.e4.token.generation>>s.sector.session>>
             s.pose.request>>s.pose.graph>>s.buttons>>s.sprint>>s.forward>>s.right>>
             s.camera>>s.weapon>>s.ground>>s.gun>>s.run>>s.ap>>s.debit>>
             s.e4.sprinting>>s.e4.camera>>s.e4.sync>>s.vanilla>>
             s.pos.x>>s.pos.y>>s.pos.z>>s.yaw>>s.form>>reason))return false;
        s.time*=.001;s.move=resolve(s.right,s.forward,0);
        s.pose.names=true;
        s.sector.virtualDiagonal=s.sector.fallback=frontDiagonal(mappedDirection(s.buttons));
        if(reason=="cell")s.stop=Stop::cell;
        else if(reason=="exhausted")s.stop=Stop::exhausted;
        else if(reason!="none")return false;
        return true;
    };
    int held=0,unknown=0,invalidated=0,exits=0,late=0;
    double started;
    while(std::cin>>started){
        Snapshot old,edge,after;
        CHECK(sample(old)&&sample(edge));
        const U epoch=old.e4.token.generation;
        CHECK(edge.frame==old.frame+1&&edge.time>old.time&&edge.time-old.time<.12);
        CHECK(edge.e4.token.generation==epoch&&edge.form==old.form&&edge.pose.graph==48);
        CHECK(edge.pose.request&&old.pose.request==edge.pose.request&&started*.001<=old.time);
        PoseContext ctx;
        ctx.sample(old,{},9,false);
        PoseBridge seed;
        seed.generation=epoch;seed.grant=old.pose.request;seed.serial=old.pose.request;
        seed.manager=9;seed.player=old.player;seed.weapon=old.form;
        seed.began=started*.001;seed.entered=old.pose.graph==48;
        CHECK(!seed.queue(old,9,epoch,true,false,false)&&old.pose.held);
        if(edge.stop==Stop::exhausted){
            // 1626 was already exhausted but state 48 appeared only at 1627.
            if(!seed.entered){
                CHECK(old.frame==1626&&old.pose.graph==0&&seed.stopping);++late;
            }
            ctx.sample(edge,old,9,true);
            CHECK(!canStartPose(edge)&&seed.queue(edge,9,epoch,true,false,false));
            CHECK(!seed.start&&edge.pose.leaving&&edge.pose.exhausted&&edge.pose.stopSafe);
            CHECK(!std::strcmp(edge.pose.cause,"exhausted"));
            CHECK(seed.claim(edge,9,epoch,edge.time,false));++exits;
            continue;
        }
        CHECK(edge.stop==Stop::cell&&seed.entered&&!seed.stopping&&sample(after));
        CHECK(after.frame==edge.frame+1&&after.time>edge.time&&after.time-edge.time<.12);
        CHECK(after.e4.token.generation==epoch&&after.form==edge.form&&after.pose.graph==48);
        CHECK(old.sector.session==edge.sector.session&&after.sector.session==edge.sector.session);
        for(int variant=0;variant<3;++variant){
            auto bridge=seed;auto context=ctx;auto dip=edge;auto next=after;
            // 0: streamed cell, same player and graph. 1: unexplained
            // suspension. 2: new graph despite an identical state number.
            const P manager=variant==2?10:9;
            if(variant!=1)dip.cell=next.cell=old.cell+1;
            context.sample(dip,old,manager,true);
            CHECK(!bridge.queue(dip,manager,epoch,true,false,false));
            CHECK(!dip.pose.leaving&&!dip.pose.entering);
            context.sample(next,dip,manager,true);
            if(variant==2){
                CHECK(!bridge.grant&&!std::strcmp(dip.pose.phase,"Invalidated"));
                CHECK(!bridge.queue(next,manager,epoch,true,false,false)&&!bridge.grant);
                ++invalidated;
            }else if(variant==1){
                CHECK(bridge.stopping&&!dip.pose.transient);
                CHECK(bridge.queue(next,manager,epoch,true,false,false)&&!bridge.start);
                CHECK(bridge.claim(next,manager,epoch,next.time,false));++unknown;
            }else{
                CHECK(dip.pose.transient&&!bridge.stopping&&dip.pose.held);
                CHECK(!bridge.queue(next,manager,epoch,true,false,false));
                CHECK(!std::strcmp(next.pose.gap,"resumed")&&next.pose.held&&!bridge.stopping);
                CHECK(bridge.grant==old.pose.request&&!bridge.queued);++held;
            }
        }
    }
    CHECK(std::cin.eof()&&((held==3&&exits==6)||(held==5&&exits==8))&&unknown==held&&invalidated==held&&late==1);
    std::printf("094001 E4.3b fixture replay: streamed-cell hold %d, unexplained stop %d, "
        "changed graph invalidation %d, exhaustion would dispatch %d (late rise %d). "
        "No engine calls or results simulated.\n",held,unknown,invalidated,exits,late);
    return 0;
}
