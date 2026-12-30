#pragma once
#include "DirectionalSpeed.h"
struct Trial {
    DirectionalSpeed cal;
    Settings cfg;
    Snapshot old;
    Result last;
    Trial(){
        cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
        cfg.measuredCorrection=cfg.diagonalPose=true;
        cfg.animation=AnimationMode::OwnedSprintDirectional;
        old.pos={0,0,0};
    }
    Snapshot input(Dir d,double dt){
        auto s=frame(d,old.time+dt);
        s.frame=old.frame+1;s.gameDt=float(dt*.85);s.dt=float(dt);
        s.gun=0;s.forwardMode=cfg.forwardMode;s.e4.mode=cfg.animation;
        s.e4.camera=s.e4.sync=s.e4.driven=0;s.e4.weaponType=9;
        s.sector.session=1;s.pose.graphKey=1;s.pose.names=true;
        s.sector.virtualDiagonal=s.pose.held=frontDiagonal(d);
        s.pose.graph=s.pose.held?48:0;s.e4.sprinting=s.vanilla=d==F;
        s.buttons=d==FL?21:d==FR?25:17;s.referenceCap=433;
        s.pos=old.pos;
        return s;
    }
    void run(Dir d,double seconds,int fps,float xy,float grade=0,float base=327,float damping=1,float cap=433){
        double end=old.time+seconds;
        while(old.time<end-1.e-7){
            double dt=fps==0?(old.frame%2?.008:.014):1./fps;
            auto s=input(d,dt);s.referenceCap=cap;
            s.motion.enabled=true;s.motion.phase=s.vanilla?Phase::Vanilla:Phase::Cruise;
            s.motion.entry=s.motion.amount=s.motion.recovery=s.motion.limit=1;
            float step=float(dt)*xy;
            if(fps==165)step*=s.frame%2?0.f:2.f;
            s.pos.x+=s.move.unit.x*step;s.pos.y+=s.move.unit.y*step;s.pos.z+=grade*step;
            cal.update(s,old,last,true,cfg);
            Result r;Decision command;
            float speed=d==F?433.f:base,angle=s.move.angle;
            observeE2Request(s,command,r,speed,cfg);
            speed*=damping;
            adjust(s,command,r,speed,angle,cfg.mode);
            old=s;last=r;
        }
    }
};
int directionalChecks(){
    for(int fps:{30,60,120,165,0}){
        Trial t;
        t.run(F,.85,fps,420);CHECK(!t.cal.samples[F].xy);
        t.run(F,1,fps,420);CHECK(t.cal.samples[F].xy>418&&!t.last.applied);
        t.run(FL,3,fps,340);CHECK(t.cal.samples[FL].xy>338&&nearValue(t.last.after,433));
        t.run(FR,3.2,fps,340);CHECK(t.last.applied&&std::abs(t.last.after-534.88f)<.3f);
        t.run(FL,.6,fps,420);CHECK(std::abs(t.last.after-534.88f)<.3f);
        auto copy=t;
        for(float part:{1.f,.5f,.1f}){
            auto release=copy.input(FL,.01);
            release.sprint=false;release.buttons=5;
            release.pose.pending=true;release.pose.graph=part==1?48:0;
            release.pose.held=part==1;
            release.motion.enabled=true;release.motion.phase=Phase::Release;
            release.motion.priorFull=copy.last.fullTarget;
            release.motion.priorBase=copy.last.controllerSpeed;
            release.motion.priorOutput=copy.last.after;
            release.motion.amount=part;release.motion.release=1-part;
            copy.cal.update(release,copy.old,copy.last,true,copy.cfg);
            float speed=327,local=release.move.angle;
            Result res;Decision command;
            observeE2Request(release,command,res,speed,copy.cfg);
            adjust(release,command,res,speed,local,copy.cfg.mode);
            CHECK(res.applied&&speed<=copy.last.after&&speed>327&&speed<=327+208*part);
            copy.old=release;copy.last=res;
        }
        copy=t;
        copy.run(FL,.1,fps,340,0,327,.55f);CHECK(!copy.last.applied);
        copy=t;copy.run(FR,.9,fps,490);CHECK(copy.cal.samples[FR].suspended);
        copy.run(FL,.15,fps,339);CHECK(nearValue(copy.last.after,433));
        copy=t;copy.run(FL,.7,fps,340,0,339.62f);
        CHECK(!copy.cal.samples[FL].xy&&nearValue(copy.last.after,433));
        copy=t;copy.old.pose.graphKey=7;copy.run(FL,.03,fps,340);
        CHECK(!copy.cal.samples[F].xy&&nearValue(copy.last.after,433));
        copy=t;copy.old.form=23;copy.run(FR,.03,fps,340);
        CHECK(!copy.cal.samples[FR].xy&&nearValue(copy.last.after,433));
        t.cal.samples[FL].xy=t.cal.samples[FR].xy=415;
        t.run(FL,.1,fps,415);CHECK(nearValue(t.last.after,433));
        // E4.3d observed FL without a retained engine cap, then FR with
        // variable upstream speeds. Independent clean blocks across turns.
        Trial paired;
        paired.run(F,.79,fps,424);CHECK(!paired.cal.samples[F].xy);
        paired.run(FL,1.6,fps,331,0,324.77f,1,nanf32);
        paired.run(F,.99,fps,424);
        CHECK(paired.cal.samples[F].xy>422&&paired.cal.samples[FL].xy>329);
        paired.run(FR,1.7,fps,354,0,324.77f,1.084f);
        CHECK(paired.cal.samples[FR].xy>352&&paired.last.after>510&&paired.last.after<525);
        paired.run(FL,.25,fps,420,0,324.77f,1,nanf32);
        CHECK(paired.last.after>510&&paired.last.after<525);
        Trial bad;
        bad.run(FL,1.6,fps,331,0,324.77f,.95f,nanf32);
        CHECK(!bad.cal.samples[FL].xy);
        bad.run(FL,1.6,fps,331,0,324.77f,1.20f,nanf32);
        CHECK(!bad.cal.samples[FL].xy);
        Trial slope;
        slope.run(F,3,fps,419,.06f);CHECK(!slope.cal.samples[F].xy);
        slope.run(FL,3,fps,0);CHECK(!slope.cal.samples[FL].xy);
    }
    // E4.3c #346 and four later boundaries. Inhibit the crossing
    // frame itself. A new graph or new input gets no transferred boost.
    Trial t;Inertia inertia;
    t.run(FL,.1,60,340);t.old.frame=333;
    for(int i=0;i<12;i++){
        auto s=t.input(FL,.018);
        inertia.update(s,t.old,t.last,true,t.cfg);
        t.old=s;
    }
    CHECK(t.old.motion.phase==Phase::Cruise);
    auto crossing=t.input(FL,.018);crossing.cell++;crossing.stop=Stop::cell;
    inertia.update(crossing,t.old,t.last,false,t.cfg);
    CHECK(crossing.alignment.carried&&crossing.motion.phase==Phase::Cancelled);
    t.old=crossing;
    auto next=t.input(FL,.018);next.cell=crossing.cell;
    auto changed=next;changed.pose.graphKey++;auto other=inertia;
    other.update(changed,t.old,{},true,t.cfg);CHECK(changed.motion.phase==Phase::Cancelled);
    inertia.update(next,t.old,{},true,t.cfg);
    CHECK(next.motion.phase==Phase::Cruise&&next.motion.entry==1);
    return 0;
}
