#pragma once
// Included by e4.cpp. This tests Animation::update with recorded receipts,
// not the dispatch hook. Player and manager are fixed *equality fixtures*.
// Recorded coordinates and epochs determine only the simulated cell identity.
int replay42(){
    Animation bridge;
    Snapshot old;
    Result last;
    unsigned starts=0, sent=0, ended=0, proposed=0, passive=0, crossings=0;
    bool done=true, delivered=false, crossed=false;
    unsigned long long id,frame;
    unsigned cell,generation,buttons,form;
    double ms,start,stop;
    int first,final,confirmed,shift,dir,actor,graph,sync,toggle,gun,running,reason,ground,written;
    int driven,camera,primary,secondary,other,external;
    float right,forward,ap,x,y,z,debit;
    while(std::cin>>id>>frame>>ms>>cell>>generation>>first>>final>>start>>stop>>confirmed
          >>shift>>buttons>>dir>>actor>>graph>>sync>>toggle>>gun>>running>>reason>>ground
          >>written>>form>>right>>forward>>ap>>driven>>camera>>x>>y>>z>>primary>>secondary
          >>other>>external>>debit){
        if(first){
            CHECK(done&&frame+1==id);
            old={};last={};bridge={};done=delivered=crossed=false;
        }
        if(done)continue;
        auto s=run();
        s.frame=frame;s.time=ms*.001;s.cell=cell;s.e4.token.generation=generation;
        s.pos={x,y,z};s.buttons=buttons;s.sprint=shift!=0;s.run=running!=0;
        s.form=form;s.gun=gun;s.vanilla=actor!=0;s.flags=actor?0x100u:0u;
        s.actions=(unsigned(gun)<<14)|6u;
        s.e4.sprinting=graph;s.e4.sync=sync;s.toggled=toggle!=0;s.ground=ground;
        s.stop=Stop(reason);s.right=right;s.forward=forward;
        s.move=resolve(right,forward,0);s.move.dir=Dir(dir);
        s.ap=ap;s.debit=debit;s.e4.driven=driven;s.e4.camera=camera;
        s.e4.primary=primary!=0;s.secondaryHeld=secondary!=0;s.otherCombatHeld=other!=0;
        s.zk=true;s.sneakEdge=(buttons&64)!=0;s.jumpEdge=(buttons&128)!=0;
        if(external)s.external=Yield::slide;
        if(!first){
            const bool same=s.cell==old.cell&&s.time>old.time&&s.time-old.time<.12;
            bool entry=false,exit=false;
            auto queue=[&](const Snapshot&,P,bool enter,int&){
                s.e4.queued=true;
                (enter?entry:exit)=true;
                return false;
            };
            bridge.update(s,old,last,9,same,queue);
            auto& a=s.e4;
            CHECK(!bridge.disabled&&a.token.id==id&&entry==(start>=0));
            if(a.token.cellHandoff){++crossings;crossed=true;}
            if(entry){
                CHECK(id==frame&&start>=ms);
                a.enter=true;a.entered=1;a.token.start=start;
                bridge.receipt(a,true,start*.001,false);
                CHECK(bridge.accepted);
                ++starts;
            }
            if(stop>=0){
                CHECK(exit&&!delivered&&stop>=ms);
                a.exit=true;a.exited=1;a.token.stop=stop;
                bridge.receipt(a,false,stop*.001,false);
                delivered=true;++sent;
            }else if(exit){
                // There is no recorded engine response to this proposed STOP.
                // Never feed the old post-event trajectory into the new policy.
                CHECK(crossed&&!delivered&&a.token.proof&&a.token.pending&&final);
                std::printf("E42 id=%llu frame=%llu would request STOP (no receipt)\n",id,frame);
                done=true;++proposed;
            }
            if(confirmed)CHECK(a.token.stopped);
            if(a.token.stopped){
                CHECK(!actor&&!graph&&!exit);
                if(delivered){
                    CHECK(confirmed||(id==9870&&crossed&&frame>9887));
                    ++ended;
                }else{
                    CHECK(id==1978&&crossed);
                    ++passive;
                }
                std::printf("E42 id=%llu frame=%llu %s\n",id,frame,
                            delivered?"observed clear after STOP":"observed engine end");
                done=true;
            }
            CHECK(!final||done);
        }
        old=s;last.seen=true;last.applied=written!=0;
    }
    CHECK(std::cin.eof()&&done&&starts==42&&sent==33&&ended==33);
    CHECK(proposed==8&&passive==1&&crossings==10);
    std::puts("E42 historical policy replay: 42 starts, 33 recorded exits cleared, "
              "8 proposed stops (unverified), 1 native end, 10 cell handoffs.");
    return 0;
}
