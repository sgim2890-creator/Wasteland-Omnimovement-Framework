#pragma once
#include <iostream>
// Replay observations only. Never feed a projected correction into later XY.
int replayDirectional(){
    Trial t;
    int d,mode,ctx,actor,pose,gun,held,pressed;
    unsigned n,cell,form,graph;
    float x,y,z,ap,right,forward,raw,original,out,local,entry,recovery,game,actorYaw,yaw;
    double time;
    unsigned long long sid;
    while(std::cin>>n>>time>>d>>mode>>ctx>>actor>>pose>>gun>>held>>pressed>>cell>>form>>graph
          >>sid>>x>>y>>z>>ap>>right>>forward>>raw>>original>>out>>local>>entry>>recovery>>game>>actorYaw>>yaw){
        const double dt=time-t.old.time;
        auto s=t.input(Dir(d),dt);
        s.time=time;s.frame=n;s.cell=cell;s.form=form;s.gun=gun;s.buttons=pressed;
        s.sprint=held!=0;s.pose.graphKey=graph;s.pose.graph=pose;s.gameDt=game;
        s.sector.session=sid;s.referenceCap=nanf32;s.vanilla=actor!=0;s.e4.sprinting=actor;
        s.stop=ctx?Stop::ok:Stop::combat;
        s.pos={x,y,z};s.ap=ap;s.forward=forward;s.right=right;s.actor=actorYaw;s.yaw=yaw;
        s.move=resolve(right,forward,yaw);
        s.motion.enabled=true;s.motion.phase=mode==1?Phase::Vanilla:mode==2?Phase::Cruise:Phase::Cancelled;
        s.motion.entry=entry;s.motion.recovery=recovery;
        t.cal.update(s,t.old,t.last,t.old.cell==cell&&n==t.old.frame+1,t.cfg);
        Result r;
        r.seen=true;r.before=original;r.after=out;r.controllerSpeed=raw;
        r.applied=mode==2;r.local=local;r.fraction=1;
        const auto& e=s.alignment;
        if(e.window>0||e.goal>0||e.baseline>0||t.cal.samples[FR].xy||t.cal.samples[FL].xy)
            std::cout<<n<<' '<<d<<' '<<e.state<<' '<<e.window<<' '<<t.cal.samples[F].xy
                     <<' '<<t.cal.samples[FL].xy<<' '<<t.cal.samples[FR].xy<<' '<<e.goal<<'\n';
        t.last=r;t.old=s;
    }
    return std::cin.eof()?0:1;
}
