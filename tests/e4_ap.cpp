#include "ActionPoints.h"
#include <cstdio>
#include <string_view>
using namespace wof;
#define CHECK(x) do{if(!(x)){std::printf("E4 AP failure L%d: %s\n",__LINE__,#x);return 1;}}while(0)

namespace {
Snapshot moving(uint64_t frame,Dir dir=F){
    Snapshot s;
    s.player=101;s.cell=202;s.form=303;s.weapon=3;s.gun=5;
    s.frame=frame;s.time=double(frame)/60;s.gameDt=s.dt=1.f/60;
    s.camera=8;s.ground=1;s.ap=100;s.run=s.sprint=true;s.stop=Stop::ok;
    s.pos={float(frame),1,1};s.forwardMode=ForwardMode::FullWOFForward;
    s.forward=dir==F?1.f:dir==B?-1.f:0.f;
    s.move={dir,1};s.buttons=dir==F?17u:16u;
    return s;
}
struct Trial {
    Settings cfg;
    ActionPoints points;
    Snapshot old=moving(1),s=moving(2);
    Result r;
    int quotes=0,debits=0;
    bool enabled=true,same=true,issued=true;
    float multiplier=1,rate=12,payment=1;
    Trial(){
        cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
        r.seen=r.applied=true;r.before=300;r.after=400;
    }
    std::string_view step(){
        return points.update(s,old,r,same,cfg,enabled,multiplier,
            [&](P p,float dt){++quotes;return p==101?rate*dt:nanf32;},
            [&](P p,float v){
                if(!issued)return 0.f;
                ++debits;
                const auto actual=p==101?v*payment:nanf32;
                s.e4.debitBefore=s.ap;
                s.e4.debitAfter=s.ap-actual;
                return actual;
            });
    }
    void next(){
        old=s;s=moving(old.frame+1);
        s.ap=old.ap-old.debit;
    }
};

// Synthetic AV and filter inputs only. No calls to the game's TGM getter.
int godModeChecks(){
    constexpr U keys[]{17,25,24,26,18,22,20,21};
    auto virtualRun=[](Snapshot& s,U mask){
        s.buttons=mask;s.actor=s.yaw=0;
        auto v=mappedAxes(mask);s.right=v.x;s.forward=v.y;
        s.move=resolve(s.right,s.forward,s.yaw);
        s.motion.enabled=true;s.motion.phase=Phase::Cruise;
    };
    auto clear=[](const Trial& t){
        const auto& p=t.points;
        return !p.locked&&!p.pauses&&!p.unconfirmed&&!p.recheckAt&&!p.blockedFrom&&
            !p.yieldUntil&&std::isnan(p.remaining)&&!t.s.charge&&!t.s.debit;
    };
    for(U mask:keys){
        for(float ap:{0.f,.001f,105.f}){
            Trial t;virtualRun(t.old,mask);virtualRun(t.s,mask);
            t.old.godMode=-1;t.s.godMode=1;t.s.ap=ap;
            t.points.locked=true;t.points.remaining=0;t.points.yieldUntil=1;
            t.points.recheckAt=1;t.points.pauses=2;t.points.unconfirmed=.25;
            CHECK(!apBlocked(t.s,t.cfg.mode)&&t.s.intent());
            CHECK(t.step()=="godMode"&&clear(t)&&t.s.stop==Stop::ok);
            CHECK(t.s.ap==ap&&!t.quotes&&!t.debits&&std::string_view(t.s.e4.apResult)=="GodMode");
            Decision d;Result result;float speed=300,local=t.s.move.angle;
            observeE2Request(t.s,d,result,speed,t.cfg);
            adjust(t.s,d,result,speed,local,t.cfg.mode);
            CHECK(result.applied&&speed>300&&local==t.s.move.angle);
            t.next();virtualRun(t.s,mask);t.s.godMode=1;
            CHECK(t.step()=="godMode"&&clear(t));
            t.next();t.s.godMode=1;t.s.sprint=false;
            CHECK(t.step()=="none"&&clear(t));
            t.next();virtualRun(t.s,mask);t.s.godMode=1;
            CHECK(t.step()=="godMode"&&clear(t)&&!t.debits&&!t.quotes);
        }
        // OFF (or unverified) after ON neither bills the free interval
        // nor waives the first complete paid interval, even across turns.
        for(int off:{0,-1}){
            Trial t;t.s.godMode=1;
            CHECK(t.step()=="godMode");
            t.next();virtualRun(t.s,mask);t.s.godMode=off;
            CHECK(t.step()=="none"&&clear(t)&&!t.quotes&&!t.debits);
            t.next();virtualRun(t.s,mask);t.s.godMode=off;
            CHECK(t.step()=="WOF"&&t.quotes==1&&t.debits==1&&std::abs(t.s.debit-.2f)<.00001f);
            t.next();t.s.godMode=1;CHECK(t.step()=="godMode"&&clear(t));
            t.next();t.s.godMode=off;t.s.ap=0;
            CHECK(t.step()=="exhausted"&&t.points.locked&&t.s.stop==Stop::exhausted);
            t.next();virtualRun(t.s,mask);t.s.godMode=1;
            CHECK(t.step()=="godMode"&&clear(t)&&t.quotes==1&&t.debits==1);
        }
        for(int mode:{-1,0,1,2})for(float ap:{0.f,-1.f,nanf32,std::numeric_limits<float>::infinity()}){
            if(mode==1&&ap==0)continue;
            Trial t;virtualRun(t.s,mask);t.s.godMode=mode;t.s.ap=ap;
            CHECK(!t.s.canSprintAP()&&!t.s.intent()&&apBlocked(t.s,t.cfg.mode));
            CHECK(t.step()!="godMode"&&!t.debits&&!t.quotes);
        }
        for(int owner=0;owner<5;++owner){
            Trial t;virtualRun(t.s,mask);t.s.godMode=1;t.s.ap=0;
            t.s.e4.mode=AnimationMode::OwnedSprintDirectional;
            if(owner==0)t.s.vanilla=true;
            if(owner==1)t.s.e4.sprinting=1;
            if(owner==2)t.s.external=Yield::slide;
            if(owner==3)t.s.external=Yield::traversal;
            if(owner==4)t.s.e4.driven=1;
            CHECK(t.step()==(owner==0?"vanillaState":owner==1?"nativeGraph":"externalState"));
            CHECK(clear(t)&&!t.quotes&&!t.debits&&!ActionPoints::candidate(t.s,t.cfg));
        }
    }
    for(int mode:{-1,0,1}){
        Trial t;t.old.godMode=mode;t.s.godMode=1;t.points.locked=true;
        t.s.cell++;t.same=false;t.s.stop=Stop::cell;
        CHECK(t.step()=="none"&&clear(t)&&!t.quotes&&!t.debits);
    }
    // An engine-side ON edge discovered in settleSprint must not be
    // classified as a failed AV write or retained as a pending cost.
    for(int nextMode:{-1,0,1}){
        Trial t;t.s.godMode=0;t.issued=false;t.s.e4.apFailure="godModeEdge";
        CHECK(t.step()=="godModeEdge"&&std::string_view(t.s.e4.apResult)=="GodModeEdge");
        CHECK(clear(t)&&t.s.stop==Stop::ok&&!t.debits&&t.s.godMode==1&&t.quotes==1);
        t.next();t.s.godMode=nextMode;t.issued=true;
        CHECK(t.step()==(nextMode==1?"godMode":"none")&&clear(t)&&!t.debits&&t.quotes==1);
        if(nextMode!=1){
            t.next();t.s.godMode=nextMode;
            CHECK(t.step()=="WOF"&&t.debits==1&&t.quotes==2&&std::abs(t.s.debit-.2f)<.00001f);
        }
    }
    // Very high Endurance may produce a negative finite engine quote.
    // Never turn it into a credit. Invalid numbers still fail closed.
    for(float raw:{-std::numeric_limits<float>::max(),-1.f,-.001f,0.f}){
        Trial t;t.rate=nonnegativeSprintCost(raw);
        CHECK(t.rate==0&&t.step()=="freeCost"&&t.quotes==1&&!t.debits&&clear(t));
    }
    CHECK(nonnegativeSprintCost(12.f)==12.f);
    for(float raw:{nanf32,std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}){
        Trial t;t.rate=nonnegativeSprintCost(raw);
        CHECK(std::isnan(t.rate)&&t.step()=="costUnavailable"&&t.s.stop==Stop::limited&&!t.debits);
    }
    std::puts("E4.5 AP: eight directions, TGM ON/OFF/unknown, live edge, external ownership and free cost checked.");
    return 0;
}
}
int main(){
    CHECK(!godModeChecks());
    for(int example=0;example<5;++example){
        Trial t;t.s.clock.apTrace=true;
        t.s.cost.before=example==0?-1.f:example==1?0.f:.2f;
        t.s.cost.after=example==0?nanf32:example<3?0.f:.2f;
        t.rate=example==4?nanf32:example==3?12.f:0.f;
        const auto result=t.step();
        const char* reasons[]{"negativeEngineQuote","zeroEngineQuote","perkStage","paidQuote","invalidQuote"};
        CHECK(std::string_view(t.s.cost.reason)==reasons[example]);
        CHECK(result==(example==4?"costUnavailable":example==3?"WOF":"freeCost"));
        CHECK(t.quotes==1&&t.debits==(example==3));
    }
    // E4.3c streamed cell. Preserve the exhausted hold, not AP samples.
    {
        Trial t;t.points.locked=true;t.same=false;t.s.cell=777;t.s.stop=Stop::cell;
        CHECK(t.step()=="none"&&t.points.locked&&!t.debits);
        t.next();t.s.cell=777;t.same=true;
        CHECK(t.step()=="exhausted"&&t.s.stop==Stop::exhausted&&!t.debits);
        t.next();t.s.cell=777;t.s.sprint=false;
        CHECK(t.step()=="none"&&!t.points.locked&&!t.debits);
    }
    for(auto reason:{Stop::cell,Stop::stale,Stop::limited}){
        Trial t;t.s.stop=reason;
        CHECK(t.step()=="none"&&!t.debits);
        Decision d;Result r;observeE2Request(t.s,d,r,300,t.cfg);
        CHECK(!r.applied&&!(r.planned>0));
    }
    // E4.1c graph led the actor by one packet. Neither request slot may
    // charge or accelerate the native packet, even after a paid virtual run.
    for(auto mode:{AnimationMode::OwnedSprintForward,AnimationMode::OwnedSprintDirectional}){
        Trial t;
        CHECK(t.step()=="WOF"&&t.debits==1);
        t.next();t.s.e4.mode=mode;t.s.e4.sprinting=1;
        CHECK(t.step()=="nativeGraph"&&t.debits==1&&t.s.debit==0);
        Decision d;Result seen;
        observeE2Request(t.s,d,seen,300.f,t.cfg);CHECK(!d.extend);
        t.next();t.s.e4.mode=mode;t.s.vanilla=true;
        CHECK(t.step()=="vanillaState"&&t.debits==1&&t.s.debit==0);
        observeE2Request(t.s,d,seen,300.f,t.cfg);CHECK(!d.extend);
    }
    // The same total game time and test rate, including irregular intervals.
    for(int hz:{30,60,90,120,144,165,0}){
        Trial t;double elapsed=0,paid=0;
        t.multiplier=.75f;
        for(int i=0;elapsed<1.9999999;++i){
            const double dt=std::min(2.-elapsed,hz?1./hz:i%2?.014:.006);
            elapsed+=dt;
            t.s.time=t.old.time+dt;t.s.gameDt=float(dt);
            CHECK(t.step()=="WOF"&&t.s.charge==t.s.debit);
            paid+=t.s.debit;t.next();
        }
        CHECK(std::abs(paid-18)<.0001&&t.debits==t.quotes);
    }
    for(int i=0;i<8;++i){
        Trial t;t.s=moving(2,Dir(i));t.old=moving(1,Dir((i+7)%8));
        CHECK(t.step()=="WOF"&&std::abs(t.s.debit-.2f)<.00001f);
        CHECK(t.step()=="duplicate"&&t.debits==1&&t.s.e4.apDuplicatePrevented);
    }
    // No charge under a current or previous owner change. Do not debit a
    // release tail, a cancelled filter, an unconfirmed success or a clock gap.
    for(bool prior:{false,true})for(int test=0;test<38;++test){
        Trial t;
        auto& a=prior?t.old:t.s;
        switch(test){
            case 0:a.vanilla=true;break;
            case 1:a.toggled=true;break;
            case 2:a.stop=Stop::combat;break;
            case 3:a.stop=Stop::loading;break;
            case 4:a.stop=Stop::menu;break;
            case 5:a.stop=Stop::stance;break;
            case 6:a.sneakEdge=true;break;
            case 7:a.jumpEdge=true;break;
            case 8:a.external=Yield::slide;break;
            case 9:a.external=Yield::traversal;break;
            case 10:a.graphDriven=1;break;
            case 11:a.otherCombatHeld=true;break;
            case 12:a.secondaryHeld=true;break;
            case 13:a.ground=0;break;
            case 14:a.camera=0;break;
            case 15:a.move.dir=None;break;
            case 16:a.sprint=false;break;
            case 17:a.motion.enabled=true;a.motion.phase=Phase::Release;break;
            case 18:a.player=1234;break;
            case 19:a.form=1;break;
            case 20:a.ap=0;break;
            case 21:a.ap=nanf32;break;
            case 22:t.s.gameDt=0;break;
            case 23:t.s.gameDt=nanf32;break;
            case 24:t.same=false;break;
            case 25:t.r.applied=false;break;
            case 26:t.r.seen=false;break;
            case 27:t.r.after=t.r.before;break;
            case 28:t.s.pos=t.old.pos;break;
            case 29:t.enabled=false;break;
            case 30:t.cfg.mode=Backend::Hybrid;break;
            case 31:t.cfg.forwardMode=ForwardMode::Observation;break;
            case 32:t.s.time+=1;break;
            case 33:a.frame+=2;break;
            case 34:a.actions=4u<<14;break;
            case 35:t.r.virt=true;break;
            case 36:a.e4.driven=1;break;
            case 37:a.e4.primary=true;break;
        }
        t.step();
        CHECK(!t.quotes&&!t.debits&&!t.s.debit);
    }
    Trial unknown;
    CHECK(unknown.step()=="WOF");unknown.next();
    unknown.s.ap-=4;
    CHECK(unknown.step()=="unknownDrop");
    for(int n=0;n<10;++n){unknown.next();CHECK(unknown.step()=="unknownDrop");}
    for(int n=0;n<4;++n){unknown.next();unknown.step();}
    CHECK(unknown.s.debit>0&&unknown.s.debit<.201f);
    Trial low;low.s.ap=low.old.ap=.125f;
    CHECK(low.step()=="WOF"&&low.s.debit==.125f&&low.s.stop==Stop::exhausted);
    low.next();low.s.ap=.02f;
    CHECK(low.step()=="exhausted"&&low.s.stop==Stop::exhausted&&!low.s.debit);
    low.next();low.s.sprint=false;low.s.ap=10;
    CHECK(low.step()=="none");low.next();
    CHECK(low.step()=="none");low.next();
    CHECK(low.step()=="WOF");
    Trial regen;regen.s.ap=regen.old.ap=.3f;
    CHECK(regen.step()=="WOF");regen.next();regen.s.ap=5;
    CHECK(regen.step()=="WOF"&&regen.s.stop==Stop::exhausted&&regen.s.debit<.101f);
    Trial freePerk;freePerk.rate=0;
    CHECK(freePerk.step()=="freeCost"&&!freePerk.debits&&freePerk.s.stop==Stop::ok);
    Trial bad;bad.rate=nanf32;
    CHECK(bad.step()=="costUnavailable"&&!bad.debits&&bad.s.stop==Stop::limited);
    CHECK(std::string_view(bad.s.e4.apResult)=="ActualFailure"&&!bad.points.locked);
    // Reproduce the measured AP inputs from the eight 0.3.2 unconfirmed
    // frames. Receipt and follow-up inputs are observations. A successful
    // debit on the *new* interval is a synthetic recovery test.
    struct Observation {uint64_t frame;float ap,next,dt;};
    for(auto obs:{
        Observation{841,19.760025f,19.893898f,.0144500015f},
        Observation{981,34.256035f,34.368492f,.017f},
        Observation{1126,49.367897f,49.45893f,.017f},
        Observation{1225,59.981544f,60.077938f,.017f},
        Observation{1306,68.59778f,68.68346f,.016150001f},
        Observation{1440,82.478004f,82.569046f,.0144500015f},
        Observation{1451,83.62401f,83.73111f,.017850002f},
        Observation{1732,105,105,.016150001f}}){
        Trial t;t.old=moving(obs.frame-1);t.s=moving(obs.frame);
        t.old.ap=t.s.ap=obs.ap;t.s.gameDt=obs.dt;t.payment=0;
        CHECK(t.step()=="debitUnconfirmed"&&!t.s.debit&&t.s.stop==Stop::ok&&!t.points.locked);
        CHECK(std::string_view(t.s.e4.apResult)=="Pending"&&t.s.charge>0);
        CHECK(t.step()=="duplicate"&&t.debits==1&&t.s.e4.apDuplicatePrevented);
        t.next();t.s.ap=obs.next;t.payment=1;
        CHECK(t.step()=="WOF"&&t.s.e4.apAutomatic&&t.s.stop==Stop::ok&&t.debits==2);
        CHECK(t.s.e4.apVerifiedFrame==obs.frame&&t.s.e4.apNext==obs.next);
        CHECK(std::string_view(t.s.e4.apVerification)=="Unconfirmed");
        CHECK(t.s.e4.apDelta==obs.next-obs.ap&&t.s.e4.apRecovery==t.s.e4.apDelta);
        CHECK(std::abs(t.s.debit-.2f)<.00001f);
        t.next();CHECK(t.step()=="WOF"&&!t.s.e4.apAutomatic);
        CHECK(std::string_view(t.s.e4.apVerification)=="Confirmed"&&t.s.e4.apRecovery==0);
    }
    Trial delayed;delayed.payment=0;
    CHECK(delayed.step()=="debitUnconfirmed");delayed.next();delayed.s.ap-=.2f;
    CHECK(delayed.step()=="unknownDrop"&&delayed.debits==1);
    CHECK(delayed.s.e4.apDelta<0&&std::string_view(delayed.s.e4.apVerification)=="Unconfirmed");
    Trial rising;rising.old.ap=rising.s.ap=.1f;rising.payment=0;
    CHECK(rising.step()=="debitUnconfirmed"&&std::isnan(rising.points.remaining));
    rising.next();rising.s.ap=.25f;rising.payment=1;
    CHECK(rising.step()=="WOF"&&rising.s.stop==Stop::ok&&!rising.points.locked);
    // Persistent failures must constrain movement, then re-evaluate the
    // next real interval. Do not rely on any specific monitor refresh rate.
    for(int hz:{30,60,90,120,144,165,0}){
        Trial t;t.payment=0;
        double elapsed=0;
        int pauses=0;
        for(int i=0;i<400&&pauses<2;++i){
            const double dt=hz?1./hz:i%2?.014:.006;
            t.s.time=t.old.time+dt;t.s.gameDt=float(dt);
            auto result=t.step();
            if(result=="debitUnconfirmed"){
                elapsed+=dt;
                if(t.s.stop==Stop::limited){
                    ++pauses;
                    CHECK(elapsed>=.24999&&elapsed<.32&&!t.points.locked);
                }
            }
            if(result=="cooldown"){
                CHECK(t.s.stop==Stop::limited&&t.s.e4.apBlockMs>0&&t.s.charge==0);
            }
            t.next();
        }
        CHECK(pauses==2);
        int before=t.debits;t.payment=1;
        for(int i=0;i<200;++i){
            const double dt=hz?1./hz:i%2?.014:.006;
            t.s.time=t.old.time+dt;t.s.gameDt=float(dt);
            if(t.step()=="WOF")break;
            t.next();
        }
        CHECK(t.s.e4.apAutomatic&&t.s.stop==Stop::ok&&t.debits==before+1);
        CHECK(std::abs(t.s.debit-12*t.s.gameDt)<.0001f);
    }
    Trial diverted;diverted.issued=false;diverted.s.e4.apFailure="interveningDrop";
    CHECK(diverted.step()=="unknownDrop"&&!diverted.debits&&!diverted.points.locked);
    CHECK(std::string_view(diverted.s.e4.apResult)=="BlockedByExternalSystem");
    diverted.next();diverted.issued=true;
    CHECK(diverted.step()=="unknownDrop"&&!diverted.debits);
    Trial missing;missing.issued=false;
    CHECK(missing.step()=="debitFailure"&&!missing.debits&&!missing.points.locked);
    CHECK(std::string_view(missing.s.e4.apResult)=="ActualFailure"&&missing.s.stop==Stop::limited);
    for(auto stop:{Stop::external,Stop::combat,Stop::loading,Stop::menu,Stop::controls}){
        Trial t;t.payment=0;CHECK(t.step()=="debitUnconfirmed");
        t.next();t.s.stop=stop;t.step();CHECK(!t.points.unconfirmed&&!t.points.locked&&t.debits==1);
        t.next();t.payment=1;CHECK(t.step()=="none");t.next();
        CHECK(t.step()=="WOF"&&!t.s.e4.apAutomatic&&t.debits==2);
    }
    std::puts("E4.1d AP policy: verified eight no-op histories, no replay, bounded backoff and fresh-output recovery.");
}
