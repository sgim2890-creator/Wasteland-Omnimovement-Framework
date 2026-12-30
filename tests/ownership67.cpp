#include "Ownership/MovementDriver.h"
#include <random>
#include <iostream>
#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace wof;
namespace ow=wof::ownership;
using A=ow::Action;
constexpr unsigned seed=0x670430;
static unsigned trial=0,step=0,history[64]{};
[[noreturn]] static void failure(const char* e,int line){
    std::fprintf(stderr,"seed=%u trial=%u step=%u line %d: %s sequence",seed,trial,step,line,e);
    for(unsigned i=0;i<=step&&i<64;i++)std::fprintf(stderr," %u",history[i]);
    std::abort();
}
#define REQUIRE(e) do{if(!(e))failure(#e,__LINE__);}while(0)

static void ledger(){
    using namespace wof::ownership;
    Manager m;
    Context c{{1,2,3,4,5,6},1,1.,true,false,true};
    REQUIRE(!m.TryAcquire(A::Jump,1,Vertical,c)&&!m.TryAcquire(A::Dive,1,Camera,c));
    auto a=m.TryAcquire(A::Run,1,Horizontal,c);
    REQUIRE(a&&!m.TryAcquire(A::Run,1,Horizontal,c));
    REQUIRE(!m.TryAcquire(A::Slide,2,Lower|Horizontal,c)&&!m.GetOwner(Lower));
    auto b=m.TryAcquire(A::Recovery,3,Lower,c);
    REQUIRE(b&&!m.TryTransfer(a,A::Slide,4,Horizontal|Lower,c));
    REQUIRE(m.GetOwner(Horizontal)==a&&m.GetOwner(Lower)==b);
    REQUIRE(m.Release(b,"clear")&&!m.Release(b,"duplicate"));
    REQUIRE(m.commit(a,c,false));
    auto slide=m.TryTransfer(a,A::Slide,5,Lower|Direction|Horizontal|AP,c);
    REQUIRE(slide&&!m.commit(slide,c,true)&&!m.Release(a,"late"));
    ++c.frame;c.wall+=.01;
    REQUIRE(!m.CanWrite(slide,Horizontal,c)&&m.renew(slide,c));
    REQUIRE(m.commit(slide,c,true)&&!m.commit(slide,c,true));
    ++c.frame;c.wall+=.01;
    REQUIRE(m.charge(slide,c,2)&&!m.charge(slide,c,2)&&m.renew(slide,c)&&m.commit(slide,c,true));
    ++c.frame;c.wall+=.01;
    REQUIRE(!m.charge(slide,c,3));
    REQUIRE(m.ReleasePartial(slide,AP|Horizontal|Direction,true));
    REQUIRE(!m.GetOwner(Horizontal)&&m.GetOwner(Lower)==slide&&!m.CanWrite(slide,Lower,c));
    REQUIRE(!m.renew(slide,c)&&m.Release(slide,"maskOff"));
    // Future adapters exercise the ledger only. No runtime dispatch.
    auto dive=m.TryAcquire(A::Dive,6,Horizontal|Lower|Procedural|ow::Intent,c);
    auto pose=m.TryAcquire(A::Recovery,7,Procedural|ow::Intent,c);
    REQUIRE(dive&&pose&&!m.CanWrite(pose,ow::Intent,c)&&m.CanWrite(pose,Procedural,c));
    REQUIRE(m.Suspend(dive,"pause")&&!m.commit(dive,c,false)&&!m.Resume(dive,c));
    ++c.frame;c.wall+=.01;
    REQUIRE(m.Resume(dive,c));
    auto roll=m.TryTransfer(dive,A::Roll,8,Horizontal|Lower,c);
    REQUIRE(roll&&!m.Release(dive,"stale"));
    auto bad=c;
    bad.external=true;REQUIRE(!m.Validate(roll,bad));
    bad=c;bad.binding.actor++;REQUIRE(!m.Validate(roll,bad));
    bad=c;bad.binding.manager++;REQUIRE(!m.Validate(roll,bad));
    bad=c;bad.binding.generation++;REQUIRE(!m.Validate(roll,bad));
    bad=c;bad.wall+=.5;REQUIRE(!m.Validate(roll,bad));
    m.Invalidate("load");
    REQUIRE(!m.GetOwner(Horizontal)&&!m.GetOwner(Lower)&&!m.commit(roll,c,false));
    REQUIRE(m.stats().grants==m.stats().releases);
}
static Settings options(int mode){
    Settings c;
    c.enabled=c.speed.enabled=true;c.backOnly=false;
    c.mode=Backend::E2;c.forwardMode=ForwardMode::FullWOFForward;c.ownershipMode=mode;
    return c;
}
static Snapshot ground(){
    Snapshot s;
    s.player=1;s.clock.root=2;s.clock.manager=3;s.clock.loaded=4;s.cell=5;
    s.e4.token.generation=1;s.e4.graphAvailable=1;s.e4.driven=s.e4.sprinting=s.e4.sync=0;
    s.camera=8;s.ground=1;s.stop=Stop::ok;s.gun=5;s.graphDriven=-1;s.actor=s.yaw=0;
    s.speed.active=s.speed.permitted=s.speed.ready=true;s.speed.state=Pace::Run;
    s.frame=1;s.time=1.;s.gameDt=.012f;s.pos={0,0,0};
    return s;
}
static Result filter(const Snapshot& s){
    Result r{};
    r.seen=true;r.evidence.earlyCalls=r.evidence.calls=1;
    r.evidence.index=r.evidence.update=s.frame;r.evidence.movementDt=s.gameDt;
    return r;
}
static void request(Snapshot& s,ow::Id id){
    auto& x=s.slide;
    x.lower=x.reserve=x.authorized=true;x.id=id;x.world=0;
    x.mode="WOFControlled";x.state="Sliding";x.mask=1;
}
static void tick(Snapshot& s){s.frame++;s.time+=s.gameDt;}
static void flow(){
    for(int mode=0;mode<4;mode++){
        ow::Driver d;
        const auto cfg=options(mode);
        auto s=ground(),old=s;
        auto enter=[&](){d.begin(s,old,filter(old),cfg,true);d.plan(s);old=s;};
        auto attempt=[&](bool slide,bool legacy=true,bool candidate=true){
            return d.decide(s,filter(s),slide,legacy,candidate,300,0,500,0,nullptr);
        };
        s.speed.state=Pace::Sprint;s.sector.session=23;tick(s);enter();
        REQUIRE(attempt(false));
        auto prior=d.ticket;
        tick(s);request(s,s.frame);enter();
        auto token=d.ticket;
        REQUIRE(attempt(true));
        if(mode)REQUIRE(token&&prior!=token&&!d.manager.Release(prior,"lateSTOP"));
        s.slide.write=true;s.sprint=false;s.buttons=0;s.gun=4;
        for(int n=0;n<60;n++){
            tick(s);s.yaw+=pi/30;enter();REQUIRE(attempt(true));
            if(mode>=2)REQUIRE(!attempt(true));
        }
        tick(s);enter();
        REQUIRE(attempt(true,false,true)==(mode>=2));
        if(mode==1)REQUIRE(d.receipt.diff()&&!d.receipt.write);
        s.slide.authorized=false;s.slide.state="Cancelling";s.slide.off=true;tick(s);enter();
        if(mode)REQUIRE(d.ticket==token&&d.receipt.resources==ow::Lower);
        s.slide.off=false;tick(s);enter();
        REQUIRE(!d.manager.GetOwner(ow::Horizontal)&&d.lower(s));
        s.slide={};s.speed.state=Pace::Run;tick(s);enter();REQUIRE(attempt(false));
        if(mode)REQUIRE(d.ticket!=token&&!d.manager.Release(token,"late"));
        s.guard="inWater";s.stop=Stop::external;tick(s);enter();
        REQUIRE(!d.ticket&&d.surface.state==ow::Environment::Swimming);
        s.guard="none";s.stop=Stop::ok;s.vanilla=true;tick(s);enter();
        REQUIRE(d.surface.wet&&!d.ticket);
        s.vanilla=false;tick(s);enter();REQUIRE(d.surface.wet&&attempt(false));
        tick(s);enter();REQUIRE(d.surface.safe()&&attempt(false));
        tick(s);request(s,s.frame);enter();REQUIRE(attempt(true));
        tick(s);s.clock.manager++;enter();REQUIRE(!d.ticket);
        if(mode>=2)REQUIRE(!attempt(true));
    }
    auto old=ground(),s=old;old.gameDt=.027427633f;request(old,1);old.slide.write=true;tick(s);
    ow::Travel t;
    s.pos.x=21.5236f;s.pos.y=-.35718f;
    REQUIRE(!t.observe(s,old,true)&&std::abs(t.angle-90.95f)<.01f);
    s.pos.x=0;s.pos.y=-4;
    REQUIRE(!t.observe(s,old,true)&&t.observe(s,old,true));
}

static void stress(){
    std::mt19937 rng(seed);
    constexpr float rates[]={60,90,120,144,165};
    for(trial=0;trial<100000;trial++){
        ow::Driver d;
        auto old=ground();
        const auto cfg=options(3);
        auto last=filter(old);
        for(step=0;step<64;step++){
            auto s=ground();
            s.clock.manager=old.clock.manager;s.e4.token.generation=old.e4.token.generation;
            s.cell=old.cell;s.frame=old.frame;s.time=old.time;
            s.clock.scale=(rng()&1)?.85f:1.f;s.gameDt=s.clock.scale/rates[rng()%5];tick(s);
            const auto event=history[step]=unsigned(rng()%23);
            // Cycle independently of the seed so every path sees all axes.
            constexpr unsigned keys[8]={1,9,8,10,2,6,4,5};
            s.buttons=keys[(step+trial)%8];s.move.dir=mappedDirection(s.buttons);
            const bool slide=event>=4&&event<=10;
            switch(event){
            case 0:s.speed.permitted=false;break;
            case 1:s.speed.state=Pace::Walk;break;
            case 2:s.speed.state=Pace::Sprint;s.sprint=true;break;
            case 3:s.actor=pi;break;
            case 4:s.secondaryHeld=true;break;
            case 5:s.gun=4;break;
            case 6:s.e4.primary=true;break;
            case 7:s.sprint=true;break;
            case 8:s.buttons=0;s.yaw=pi;break;
            case 9:s.buttons=2;break;
            case 11:s.ground=0;s.jumpEdge=true;break;
            case 12:s.ground=0;s.pos.z=-2;break;
            case 13:s.guard="inWater";s.stop=Stop::external;break;
            case 14:s.stop=Stop::menu;break;
            case 15:s.cell++;break;
            case 16:s.e4.driven=1;break;
            case 17:s.clock.manager++;break;
            case 18:s.time+=.2;break;
            case 19:s.e4.token.generation++;break;
            case 20:s.camera=0;break;
            case 21:s.e4.driven=-1;break;
            }
            if(slide)request(s,old.slide.write?old.slide.id:s.frame);
            const auto prior=d.ticket;
            d.begin(s,old,last,cfg,true);
            if(slide&&old.slide.write){
                const bool paid=d.payment(true,s,old);
                if(paid)REQUIRE(!d.payment(true,s,old));
            }
            d.plan(s);
            auto r=filter(s);
            if(event==22)r.evidence.calls=2;
            const bool ok=d.decide(s,r,slide,true,true,350,0,400,0,nullptr);
            if(ok){
                REQUIRE(d.ticket&&d.manager.GetOwner(ow::Horizontal)==d.ticket);
                REQUIRE(!d.decide(s,r,slide,true,true,350,0,400,0,nullptr));
                REQUIRE(d.context.ok()&&(d.surface.safe()||(!slide&&d.surface.state==ow::Environment::Recovering))&&event!=22&&s.speed.permitted);
            }
            if(prior&&prior!=d.ticket)REQUIRE(!d.manager.Release(prior,"stale"));
            s.slide.write=ok&&slide;old=s;last=r;
        }
        auto s=ground();s.time=old.time;s.frame=old.frame;
        for(int i=0;i<4;i++){
            tick(s);d.begin(s,old,last,cfg,true);d.plan(s);old=s;last=filter(s);
        }
        REQUIRE(d.ticket&&d.manager.CanWrite(d.ticket,ow::Horizontal,d.context));
        d.close("end");
        REQUIRE(!d.manager.GetOwner(ow::Horizontal)&&d.manager.stats().grants==d.manager.stats().releases);
    }
}
static void bench(){
    for(int mode=0;mode<4;mode++){
        auto s=ground(),old=s;ow::Driver d;
        auto cfg=options(mode);
        unsigned writes=0;
        auto start=std::chrono::steady_clock::now();
        for(unsigned i=0;i<100000;i++){
            tick(s);s.speed.state=i%32<16?Pace::Run:Pace::Sprint;
            d.begin(s,old,filter(old),cfg,true);d.plan(s);
            writes+=d.decide(s,filter(s),false,true,true,350,0,525,0,nullptr);
            old=s;
        }
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        REQUIRE(writes==100000);
        std::printf("%s synthetic us/update %.5f grants=%llu\n",ow::modeName(mode),ms/100,d.manager.stats().grants);
    }
}
// Symbolic actor/manager addresses stand for identity equality only.
// Replay supplies the recorded masks, update numbers, buttons and clock.
static void handoff(bool replay,bool falling=false,bool masked=false){
    std::uint64_t frame=120,lastWrite=116,session=10,index=24,update=11;
    unsigned a=1,b=49;
    int wasMask=falling,mask=masked,gun=1,gen=1,pending=0;
    double delta=.013;
    float dt=.011f;
    float priorAP=70,ap=70;
    if(replay){
        REQUIRE(std::cin>>frame>>lastWrite>>session>>index>>update>>a>>b
            >>wasMask>>mask>>gun>>gen>>pending>>delta>>dt);
        if(falling)REQUIRE(std::cin>>priorAP>>ap);
    }
    auto s=ground();
    s.frame=session;s.ap=priorAP;s.form=7;s.gun=gun;s.weapon=3;s.e4.weaponType=9;
    s.actions=6u|(unsigned(gun)<<14);s.e4.token.generation=gen;
    s.pose.graph=s.e4.camera=0;s.zk=s.run=true;
    s.forwardMode=ForwardMode::FullWOFForward;
    s.move.dir=F;s.move.magnitude=s.forward=1;s.buttons=a;
    s.slide.providerVerified=s.slide.legacyUnavailable=s.slide.safeGround=true;
    s.slide.idle=0;s.slide.foreground=s.slide.proof=true;s.slide.animation="WOFLower";
    request(s,session);
    ow::Driver d;
    const auto cfg=options(3);
    auto old=s;--old.frame;old.time-=.012;
    auto prior=filter(old);
    for(;s.frame<=frame;tick(s)){
        auto current=filter(s);
        bool written=s.frame<=lastWrite;
        if(replay&&falling){
            // Feed the observed lease lifetime including the non-writing
            // prefix and partial release. Lease numbers remain symbolic.
            auto& e=current.evidence;
            REQUIRE(std::cin>>s.time>>s.gameDt>>s.cell>>e.index>>e.update>>e.earlyCalls>>e.calls
                    >>e.movementDt>>s.slide.mask>>written);
            if(s.frame==session)old.time=s.time-.012;
            s.slide.authorized=written;
        }
        if(s.frame>lastWrite){
            s.slide.write=s.slide.authorized=false;
            s.stop=Stop::limited;s.guard="slideExclusive";
            s.slide.state=falling?"Cancelling":"Recovering";s.slide.recovery="awaitExit";
            if(falling)s.slide.cancel="duration";
        }
        if(s.frame==frame){
            s.slide.mask=wasMask;
            if(!falling){s.slide.recovery="released";s.slide.exit="duration";}
        }
        d.begin(s,old,prior,cfg,true);d.plan(s);
        if(written){
            REQUIRE(d.decide(s,current,true,true,true,100,0,100,0,nullptr));
            s.slide.write=true;
        }
        old=s;prior=current;
    }
    Result first{};
    SpeedOwnership::begin(first,15,.012f);SpeedOwnership::begin(first,16,.020f);
    REQUIRE(first.evidence.earlyCalls==2&&first.evidence.update==15&&first.evidence.movementDt==.012f);
    auto r=filter(old);r.evidence.index=index;r.evidence.update=update;r.evidence.movementDt=dt;
    s.time=old.time+delta;s.buttons=b;s.sprint=s.toggled=true;s.ap=ap;
    s.stop=Stop::ok;s.guard="none";s.slide={};
    s.slide.providerVerified=s.slide.legacyUnavailable=s.slide.safeGround=true;s.slide.mask=mask;
    d.begin(s,old,r,cfg,true);
    PressCheck p;p.player=s.player;p.wrapped=true;p.pending=pending;
    REQUIRE(!slideResumePress(s,old,p,true,true));
    if(falling){
        const auto why=pressBlock(s,old,p,true,true);
        REQUIRE(why&&!std::strcmp(why,"noCleanEdge"));
    }
    p.releasedSession=d.completedMask(s,old,r);
    REQUIRE(p.releasedSession==session);
    REQUIRE(slideResumePress(s,old,p,true,true)&&!pressBlock(s,old,p,true,true));
    auto edge=[&](auto now,auto prev){
        auto check=p;check.releasedSession=d.completedMask(now,prev,r);
        return slideResumePress(now,prev,check,true,true);
    };
    for(unsigned i=0;i<33;i++){
        auto now=s,prev=old;
        switch(i){
        case 0:now.vanilla=true;break;
        case 1:now.e4.driven=1;break;
        case 2:now.e4.sprinting=1;break;
        case 3:now.slide.mask=falling?-1:1;break;
        case 4:prev.slide.mask=-1;break;
        case 5:if(falling)prev.slide.cancel="external";else prev.slide.exit="external";break;
        case 6:now.time+=.050;break;
        case 7:now.e4.token.generation++;break;
        case 8:now.slide.providerVerified=false;break;
        case 9:now.otherCombatHeld=true;break;
        case 10:prev.slide.id++;break;
        case 11:prev.toggled=true;break;
        case 12:now.external=Yield::slide;break;
        case 13:now.secondaryHeld=true;break;
        case 14:now.ap=0;break;
        case 15:prev.slide.watchdog=true;break;
        case 16:now.ground=0;break;
        case 17:prev.slide.cleanupID=session;break;
        case 18:prev.slide.state="Idle";break;
        case 19:prev.slide.recovery="awaitRevalidation";break;
        case 20:prev.slide.proof=false;break;
        case 21:now.slide.legacyUnavailable=false;break;
        case 22:now.e4.graphAvailable=-1;break;
        case 23:now.e4.driven=-1;break;
        case 24:now.gun=4;break;
        case 25:prev.slide.dispatch=true;break;
        case 26:now.sprint=false;break;
        case 27:prev.slide.authorized=true;break;
        case 28:now.e4.token.pending=true;break;
        case 29:now.e4.primary=true;break;
        case 30:prev.slide.animation="External";break;
        case 31:now.clock.root++;break;
        case 32:now.camera=0;break;
        }
        REQUIRE(!edge(now,prev));
    }
    p.pending=1;REQUIRE(!edge(s,old));p.pending=0;
    ++r.evidence.calls;REQUIRE(!edge(s,old));--r.evidence.calls;
    REQUIRE(!slideResumePress(s,old,p,true,false)&&!slideResumePress(s,old,p,false,true));
    const auto receipt=d.manager.GetSnapshot(d.ticket);
    REQUIRE(receipt.resources==ow::Lower&&receipt.cleanup&&receipt.lastWrite==lastWrite);
    std::printf("Mask %d->%d F%llu handoff proposal and 37 negative controls passed\n",
                wasMask,mask,s.frame);
    if(falling&&replay)return; // Recorded data ends before any new engine action.
    auto token=d.ticket;
    if(falling){
        // A withdrawal is not a sprint grant. While the controller still
        // reserves this tick, the old mask cannot write velocity or AP.
        s.toggled=false;s.slide=old.slide;s.slide.mask=mask;
        d.plan(s);
        REQUIRE(!d.decide(s,filter(s),true,true,true,100,0,100,0,nullptr));
        REQUIRE(!d.manager.CanWrite(token,ow::AP,d.context));
        old=s;tick(s);s.slide={};
        d.begin(s,old,filter(old),cfg,true);
    }
    s.toggled=false;s.speed.state=Pace::Sprint;s.sector.session=s.frame;
    d.plan(s);
    REQUIRE(!d.manager.Release(token,"lateOff")&&!d.completedMask(s,old,r));
    REQUIRE(d.decide(s,filter(s),false,true,true,350,0,525,0,nullptr));
    REQUIRE(!d.decide(s,filter(s),false,true,true,350,0,525,0,nullptr));
}
int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--edge")){handoff(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--falling-edge")){handoff(true,true);return 0;}
    ledger();flow();handoff(false);handoff(false,true);handoff(false,true,true);stress();bench();
    std::printf("100000 x 64 synthetic transitions seed=%u passed\n",seed);
}
