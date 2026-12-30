#include "Ownership/SprintReentry.h"
#include "ActionPoints.h"
#include "Runtime.h"
#include <chrono>
#include <iostream>
#include <random>
#include <cstdlib>
#include <cstdio>
using namespace wof;
namespace ib=wof::intentbuf;
namespace ow=wof::ownership;
using A=ow::Action;
using S=ib::State;
static unsigned trial=0,step=0,history[32]{};
static constexpr unsigned seed=0x67b430;
static void fail(const char* e,int line){
    std::fprintf(stderr,"seed=%u trial=%u step=%u L%d %s input",seed,trial,step,line,e);
    for(unsigned i=0;i<=step&&i<32;++i)std::fprintf(stderr," %u",history[i]);
    std::fprintf(stderr,"\n");std::abort();
}
#define CHECK(e) do{if(!(e))fail(#e,__LINE__);}while(false)
static constexpr ow::Binding rig{1,2,3,4,1,1};
static constexpr int gaps[]{0,5,10,15,16,20,25,33,40,50,75,100,125,150,175,199,200,201,250,300,500};
static constexpr int rates[]{30,45,60,75,90,120,144,165};
static void generic(){
    ib::Gesture g;
    using T=ib::Trigger;
    CHECK(g.observe(T::Press,{true},0,0));
    CHECK(g.observe(T::Hold,{false,false,true},5,0));
    CHECK(g.observe(T::Release,{false,true},10,0));
    CHECK(!g.observe(T::LongPress,{true,false,true},15,100));
    CHECK(!g.observe(T::LongPress,{false,false,true},100014,100));
    CHECK(g.observe(T::LongPress,{false,false,true},100015,100));
    CHECK(!g.observe(T::LongPress,{false,false,true},100016,100));
    CHECK(g.observe(T::Chord,{true,false,true,true},100017,100));
    Buttons b;
    b.sprintSample(false,false);b.sprintSample(true,true);
    CHECK(b.renewal&&!b.doublePress()&&b.press&&b.held);
    b.sprintSample(false,false);CHECK(!b.press&&!b.held);
    b.sprintSample(true,true);CHECK(b.doublePress()&&b.pressBits==10);
    for(int i=0;i<40;i++)b.sprintSample(i%2!=0,i%2!=0);
    CHECK(b.overflow&&!b.doublePress());
    for(int gap:gaps)for(int window:{0,100,150,200,300,500}){
        ib::InputBufferManager q;
        ib::Sample s{rig,1,1,ib::micros(111.11),1,true,true};
        auto k=q.submit(A::Sprint,{window,1,1},s);
        CHECK(k&&q.submit(A::Sprint,{window,1,1},s)==k);
        if(!window){CHECK(q.offer(k,s,true));CHECK(q.consume(k,s.frame,rig));continue;}
        CHECK(q.defer(k,s,"previousGeneration"));
        s.time+=gap*1000;s.sim+=gap*.00085;s.frame++;
        CHECK(q.offer(k,s,true)==(gap<window));
        if(gap<window){
            auto stale=rig;++stale.generation;
            CHECK(!q.consume(k,s.frame,stale)&&q.consume(k,s.frame,rig));
            CHECK(!q.consume(k,s.frame,rig)&&q.duplicates==1);
        }else CHECK(q.get(k).state==S::Expired);
        CHECK(!q.submit(A::Sprint,{window},s));
    }
    ib::InputBufferManager q;
    ib::Sample s{rig,1,5,1,1,true,true};
    auto run=q.submit(A::Sprint,{200,1,1},s);
    auto slide=q.submit(A::Slide,{80,1,4,2,false},s);
    CHECK(slide&&!q.check(run,s)&&!q.cancel(run,"late"));
    CHECK(!q.submit(A::Dive,{100,1,2},s));
    s.held=false;CHECK(q.offer(slide,s,true));
    CHECK(q.consume(slide,1,rig));
    for(auto a:{A::Dive,A::Roll,A::Prone,A::Parkour}){
        auto k=q.submit(a,{20,1,3,1,false,false},s);
        CHECK(k&&q.defer(k,s,"mock"));
        s.time+=10000;s.frame++;
        CHECK(q.offer(k,s,true)&&!q.offer(k,s,true)&&!q.defer(k,s,"again"));
        q.reset();CHECK(!q.cancel(k,"late"));
    }
}
struct Log {
    int events=0;
    template<class... Args> void log(const char*,Args...){++events;}
};
static Snapshot sample(){
    Snapshot s;
    s.frame=1;s.time=10;s.gameDt=.014f;s.dt=.016f;s.ap=80;
    s.player=1;s.clock.root=2;s.clock.manager=3;s.clock.loaded=4;s.cell=5;s.form=6;
    s.e4.token.generation=1;s.e4.graphAvailable=1;s.e4.weaponType=9;
    s.e4.driven=s.e4.sprinting=s.e4.sync=s.e4.camera=s.pose.graph=s.graphDriven=0;
    s.camera=8;s.ground=1;s.stop=Stop::ok;s.weapon=3;s.gun=5;s.actions=6u|(5u<<14);
    s.run=s.settingsEnabled=s.unifiedGraph=true;s.forwardMode=ForwardMode::FullWOFForward;
    s.buttons=1;s.forward=1;s.right=0;s.yaw=s.actor=0;s.move=resolve(0,1,0);
    s.slide.mask=0;s.speed.ready=true;s.speed.gameplay="ok";s.speed.modifier=1;
    s.speed.encumbered=s.speed.injured=0;
    return s;
}
struct Test {
    Settings cfg{};
    ib::SprintReentry entry{};
    TacticalSprint tactical{};
    ow::Driver d{};
    Snapshot old=sample();
    Result r{};
    Log trace{};
    Test(){
        cfg.mode=Backend::E2;cfg.forwardMode=old.forwardMode;cfg.ownershipMode=3;
        cfg.enabled=cfg.speed.enabled=cfg.unifiedGraph=cfg.slide.resume=cfg.autoResume=true;
        cfg.log=true;cfg.tactical.enabled=false;
    }
    Snapshot next(bool held=true,double dt=.016){
        auto s=sample();s.frame=old.frame+1;s.time=old.time+dt;s.gameDt=float(dt*.85);
        s.sprint=held;if(held)s.buttons|=16;
        return s;
    }
    void process(Snapshot s,bool press=false,bool miss=false,bool renewal=false){
        entry.settle(trace,cfg,old,r,d,tactical);
        if(press)s.buttons|=32;
        d.begin(s,old,r,cfg,true);
        entry.update(trace,cfg,s,old,r,d,press,renewal,false,false);
        if(s.slide.reserve)s.stop=Stop::limited;
        s.sector.session=old.sprint&&old.sector.session?old.sector.session:s.frame;
        tactical.update(s,old,true,cfg,press,false,entry.queue,d.bound,renewal);
        entry.tacticalKey=tactical.intentKey();
        MovementSpeedController gait;
        gait.update(s,old,r,true,cfg);
        entry.seal(s);
        d.plan(s);
        r={};r.seen=true;r.evidence.calls=r.evidence.earlyCalls=1;
        r.evidence.index=r.evidence.update=s.frame;r.evidence.movementDt=s.gameDt;
        if(s.speed.permitted&&!s.slide.reserve&&!miss){
            r.applied=r.unifiedWrite=d.decide(s,r,false,true,true,320,0,500,0,nullptr);
            CHECK(!d.decide(s,r,false,true,true,320,0,500,0,nullptr));
            // A rejected second callback must not erase the first receipt.
        }else if(miss)r.speedSkip="directionPending";
        old=s;
    }
    S state()const{return entry.queue.get(entry.key).state;}
};
static void paths(){
    for(int hz:rates)for(int gap:gaps)for(double scale:{1.,.85}){
        Test x;
        auto send=[&](bool held,bool press,double dt,bool busy=false){
            auto s=x.next(held,dt);s.gameDt=float(dt*scale);s.toggled=busy;
            x.process(s,press,false,!gap&&press&&x.old.sprint);
        };
        const double frame=1./hz;
        send(true,true,frame);
        CHECK(x.state()==S::Ready&&x.r.unifiedWrite);
        if(gap)send(false,false,frame);
        const double sep=gap?gap*.001:frame;
        if(sep>=.12)for(int i=1;i<int(std::ceil(sep/frame));i++)send(false,false,frame);
        send(true,true,sep>=.12?frame:sep,true);
        CHECK(x.state()==S::Pending&&!x.r.unifiedWrite);
        send(true,false,frame);
        CHECK(x.state()==S::Ready&&x.r.unifiedWrite);
        send(true,false,frame);
        CHECK(x.state()==S::Consumed&&!x.entry.queue.duplicates);
    }
    for(unsigned guard=0;guard<14;++guard){
        Test x;auto s=x.next();s.toggled=true;x.process(s,true);
        const auto pending=x.entry.key;
        s=x.next();
        switch(guard){
        case 0:s.sprint=false;s.buttons=1;break;
        case 1:s.buttons=16;s.move.dir=None;break;
        case 2:s.secondaryHeld=true;break;
        case 3:s.e4.primary=true;break;
        case 4:s.gun=4;break;
        case 5:s.stop=Stop::menu;break;
        case 6:s.external=Yield::traversal;break;
        case 7:s.ap=0;break;
        case 8:s.clock.root=17;break;
        case 9:s.camera=0;break;
        case 10:s.form++;break;
        case 11:s.e4.driven=1;break;
        case 12:s.time+=1;break;
        case 13:s.guard="inWater";s.stop=Stop::air;break;
        }
        x.process(s);CHECK(x.entry.queue.get(pending).state==S::Cancelled);
        x.process(x.next(false));x.process(x.next(),true);
        CHECK(x.r.unifiedWrite&&x.state()==S::Ready);
    }
    for(bool retry:{false,true}){
        Test x;x.cfg.reentry.hold=retry;
        auto s=x.next();s.toggled=true;x.process(s,true);
        auto initial=x.entry.key;
        for(int i=0;i<15;++i){s=x.next();s.toggled=true;x.process(s);}
        CHECK(x.entry.queue.get(initial).state==S::Expired);
        x.process(x.next());
        CHECK((x.old.speed.state==Pace::Sprint)==retry);
        CHECK(!retry?x.old.speed.state==Pace::Run:initial.id!=x.entry.key.id);
    }
    {
        Test x;x.cfg.reentry.bufferMs=0;
        auto s=x.next();s.toggled=true;x.process(s,true);x.process(x.next());
        CHECK(!x.entry.key&&!x.entry.blocked&&x.old.speed.state==Pace::Sprint);
    }
    {
        Test x;x.process(x.next(),true,true);x.process(x.next());
        CHECK(x.r.unifiedWrite&&x.entry.queue.get(x.entry.key).retries==1);
        CHECK(x.old.sprintDeadlineUs==ib::micros(10.216));
        CHECK(!ib::SprintReentry::expired(x.old,10.215999));
        CHECK(ib::SprintReentry::expired(x.old,10.216));
    }
    {
        Test x;x.cfg.tactical.enabled=true;
        x.process(x.next(),true);x.process(x.next(false));
        auto s=x.next();s.toggled=true;x.process(s,true);
        CHECK(x.entry.queue.get(x.entry.tacticalKey).state==S::Pending);
        x.process(x.next());CHECK(x.old.tactical.active&&x.r.unifiedWrite);
        x.process(x.next());CHECK(x.entry.queue.get(x.entry.tacticalKey).state==S::Consumed);
    }
    for(bool keep:{false,true}){
        Test x;
        for(int n=0;n<70;n++){
            auto s=x.next(n<69||keep);
            auto& a=s.slide;a.id=1;a.mask=n<69;a.reserve=a.lower=a.proof=a.foreground=true;
            if(n==69){a.exit="duration";a.recovery="released";}
            x.process(s,!n);CHECK(!x.r.unifiedWrite);
        }
        x.process(x.next(keep));CHECK((x.state()==S::Ready)==keep);
        CHECK(!keep||x.r.unifiedWrite);
    }
}
static void protections(){
    {
        Test t;
        ActionPoints ap;
        ap.locked=true;
        auto s=t.next();s.sprintRenewed=true;s.ap=0;
        auto bill=[&](Snapshot& v){
            return ap.update(v,t.old,t.r,true,t.cfg,true,1,[](P,float){return 1.f;},
                [](P,float){CHECK(false);return 0.f;});
        };
        bill(s);CHECK(ap.locked);
        s=t.next();bill(s);CHECK(ap.locked);
        s.sprintRenewed=true;bill(s);CHECK(!ap.locked);
    }
    {
        Test t;
        t.process(t.next(),true);
        auto s=t.next();s.pose.graph=48;s.pose.held=true;
        t.process(s,false,true);
        auto next=t.next();next.pose.graph=48;
        auto& e=t.r.evidence;
        e.previous=e.detected=true;e.reason="rawAngle";e.rawLocal=0;e.priorFrame=s.frame-1;
        t.d.begin(next,t.old,t.r,t.cfg,true);
        CHECK(t.d.pauseSprintAge(next,t.old,t.r));
        next.sprintRenewed=true;CHECK(!t.d.pauseSprintAge(next,t.old,t.r));
        next.sprintRenewed=false;
        e.reason="enginePrevious";CHECK(!t.d.pauseSprintAge(next,t.old,t.r));
        e.reason="rawAngle";e.priorFrame--;CHECK(!t.d.pauseSprintAge(next,t.old,t.r));
    }
    // A held request cannot be charged in a waiting update and an old lease
    // cannot debit or release the successful next session.
    {
        Test x;
        x.process(x.next(),true);
        const auto previous=x.d.ticket;
        x.process(x.next(false));
        auto s=x.next();s.toggled=true;x.process(s,true);
        CHECK(!x.d.manager.charge(previous,x.d.context,s.frame-1));
        s=x.next();x.process(s);
        CHECK(x.d.ticket.id!=previous.id&&!x.d.manager.Release(previous,"stale"));
        CHECK(x.d.receipt.write&&x.old.speed.state==Pace::Sprint);
        auto current=x.d.ticket;
        auto n=x.next();x.d.begin(n,x.old,x.r,x.cfg,true);
        CHECK(x.d.manager.charge(current,x.d.context,s.frame));
        CHECK(!x.d.manager.charge(current,x.d.context,s.frame));
    }
}
// Replay observed timing and input axes with symbolic identities. Old logs
// did not probe both sides of the new dispatcher pair, so exercise the
// positive and negative live outcomes separately.
static void afterGap(bool replay=false){
    auto old=sample(),s=sample();
    old.stop=Stop::cell;old.dt=0;old.gameDt=.1411f;
    s.sprint=s.toggled=true;s.frame=2;s.time=old.time+.021819;s.buttons=49;
    if(replay){
        CHECK(std::cin>>old.frame>>old.time>>old.gameDt>>old.buttons>>old.forward>>old.right>>old.ap
            >>s.frame>>s.time>>s.gameDt>>s.buttons>>s.forward>>s.right>>s.ap);
    }
    old.move=resolve(old.right,old.forward,0);s.move=resolve(s.right,s.forward,0);
    PressCheck p{};p.wrapped=true;p.pending=0;p.player=s.player;
    CHECK(!std::strcmp(pressBlock(s,old,p,true,true),"noCleanEdge"));
    CHECK(postGapRun(old,s.buttons));
    p.postGap=p.adjacentExpired=true;p.freshWindow=1;p.freshCell=s.cell;
    p.freshForm=s.form;p.captured=s.time;p.freshManager=s.clock.manager;
    CHECK(!pressBlock(s,old,p,true,true)&&!s.suppressed);
    CHECK(pressBlock(s,old,p,true,false)&&pressBlock(s,old,p,false,true));
    for(int n=0;n<21;++n){
        auto a=old,b=s;auto q=p;
        switch(n){
        case 0:a.dt=.016f;break;
        case 1:a.stop=Stop::menu;break;
        case 2:b.cell++;break;
        case 3:b.e4.token.generation++;break;
        case 4:a.clock.loaded++;break;
        case 5:a.sprint=true;break;
        case 6:b.slide.mask=1;break;
        case 7:a.e4.driven=1;break;
        case 8:b.vanilla=true;break;
        case 9:b.gun=4;break;
        case 10:b.ap=0;break;
        case 11:a.slide.reserve=true;break;
        case 12:b.clock.manager++;break;
        case 13:b.camera=0;break;
        case 14:b.secondaryHeld=true;break;
        case 15:b.external=Yield::slide;break;
        case 16:q.freshManager=0;break;
        case 17:q.pending=1;break;
        case 18:a.clock.root++;break;
        case 19:a.e4.token.pending=true;break;
        case 20:b.toggled=false;break;
        }
        CHECK(pressBlock(b,a,q,true,true));
    }
    std::printf("F%llu post-gap conditional proposal, 23 negative controls passed\n",s.frame);
}
static void afterBrake(U mask,bool normalized,bool replay=false){
    Test t;
    auto a=sample();
    a.frame=20;a.gun=1;a.buttons=mask;
    float factor=normalized?.70710678f:1.f;
    a.forward=mappedAxes(mask).y*factor;a.right=mappedAxes(mask).x*factor;
    int frames=3;
    double cancelStep=.016,pressStep=.016;
    if(replay){
        CHECK(std::cin>>a.frame>>a.buttons>>a.forward>>a.right>>a.gun>>a.ap>>frames>>cancelStep>>pressStep);
    }
    a.e4.mode=AnimationMode::OwnedSprintDirectional;a.zk=true;
    a.actions=6u|(unsigned(a.gun)<<14);a.move=resolve(a.right,a.forward,0);
    a.slide.idle=0;a.slide.safeGround=a.slide.legacyUnavailable=a.slide.providerVerified=true;
    a.slide.foreground=a.slide.proof=true;a.graphDriven=-1;
    a.slide.id=a.frame;a.slide.reserve=a.slide.lower=a.slide.authorized=true;
    a.slide.mask=1;a.slide.state="Braking";a.slide.animation="WOFLower";a.slide.mode="WOFControlled";
    auto advance=[&](Snapshot& v,double dt){++v.frame;v.time+=dt;};
    auto filter=[&](const Snapshot& v){
        Result r{};r.seen=true;r.evidence.earlyCalls=r.evidence.calls=1;
        r.evidence.index=r.evidence.update=v.frame;r.evidence.movementDt=v.gameDt;
        return r;
    };
    auto prev=a;--prev.frame;prev.time-=.016;
    t.d.begin(a,prev,filter(prev),t.cfg,true);t.d.plan(a);
    CHECK(t.d.decide(a,filter(a),true,true,true,100,0,100,0,nullptr));
    const auto prior=t.d.ticket;
    for(int j=0;j<frames;++j){
        prev=a;advance(a,cancelStep);
        a.slide.authorized=false;a.slide.state="Cancelling";a.slide.cancel="obstructionSuspected";
        a.slide.recovery="awaitExit";a.stop=Stop::limited;a.guard="slideExclusive";
        t.d.begin(a,prev,filter(prev),t.cfg,true);t.d.plan(a);
    }
    auto s=a;advance(s,pressStep);
    s.buttons|=48;s.sprint=s.toggled=true;s.stop=Stop::ok;s.guard="none";
    s.slide.reserve=false;
    t.d.begin(s,a,filter(a),t.cfg,true);
    PressCheck p{};p.wrapped=true;p.pending=0;p.player=s.player;
    CHECK(pressBlock(s,a,p,true,true));
    p.releasedSession=t.d.completedMask(s,a,filter(a));
    CHECK(p.releasedSession&&slideResumePress(s,a,p,true,true));
    auto bad=a;bad.slide.cancel="external";
    CHECK(!t.d.completedMask(s,bad,filter(a))&&!slideResumePress(s,bad,p,true,true));
    bad=a;bad.slide.proof=false;CHECK(!slideResumePress(s,bad,p,true,true));
    bad=a;bad.right=-bad.right;bad.forward=-bad.forward;CHECK(!slideResumePress(s,bad,p,true,true));
    // Conditional post-dispatch state. Only a confirmed release permits
    // a new lease. There is no re-use of retiring velocity or AP.
    s.toggled=false;s.slide.reserve=true;
    t.entry.update(t.trace,t.cfg,s,a,filter(a),t.d,true,false,false,false);
    t.d.plan(s);
    CHECK(!t.d.receipt.write&&!t.d.receipt.ap&&t.entry.slide==s.slide.id);
    prev=s;advance(s,.016);s.buttons&=~32u;
    s.slide.mask=0;s.slide.state="Recovering";s.slide.recovery="released";
    s.slide.exit="obstructionSuspected";
    t.d.begin(s,prev,filter(prev),t.cfg,true);
    t.entry.update(t.trace,t.cfg,s,prev,filter(prev),t.d,false,false,false,false);
    t.d.plan(s);
    CHECK(!t.d.receipt.write&&!t.d.receipt.ap);
    t.old=s;t.r=filter(s);advance(s,.016);
    s.slide={};s.slide.providerVerified=s.slide.safeGround=true;s.slide.mask=0;
    t.process(s);
    CHECK(t.state()==S::Ready&&t.old.speed.state==Pace::Sprint&&t.r.unifiedWrite);
    CHECK(t.d.ticket.id!=prior.id&&!t.d.manager.Release(prior,"stale"));
    if(replay)std::printf("F%llu braked-exit handoff with conditional release passed\n",a.frame+1);
}
static void delayedNative(){
    for(bool hold:{false,true}){
        Test t;t.cfg.reentry.bufferMs=100;
        auto s=t.next();s.toggled=true;t.process(s,true);
        auto k=t.entry.key;
        for(int i=0;i<48;i++){
            s=t.next();s.e4.sprinting=1;
            t.process(s);CHECK(!t.r.unifiedWrite);
        }
        CHECK(t.entry.queue.get(k).state==S::Expired);
        t.process(t.next(hold));
        CHECK((t.old.speed.state==Pace::Sprint)==hold);
        if(hold)CHECK(t.entry.key!=k&&t.r.unifiedWrite);
    }
}
static void stress(){
    std::mt19937 rng(seed);
    for(trial=0;trial<100000;++trial){
        Test t;bool held=false;
        for(step=0;step<24;++step){
            const unsigned u=history[step]=unsigned(rng());
            const bool previous=held;
            if(u&1)held=!held;
            const bool pair=held&&previous&&(u&4);
            auto s=t.next(held,1./rates[(u>>4)&7]);
            s.gameDt=float(s.dt*((u&8)?.85:1.));
            constexpr U masks[]{1,9,8,10,2,6,4,5};
            s.buttons=masks[(u>>8)&7]|(held?16u:0u);
            auto axes=mappedAxes(s.buttons);
            s.right=axes.x;s.forward=axes.y;s.move=resolve(s.right,s.forward,s.yaw);
            switch((u>>11)&15){
            case 1:s.toggled=true;break;
            case 2:s.secondaryHeld=true;break;
            case 3:s.gun=4;break;
            case 4:s.e4.primary=true;break;
            case 5:s.external=Yield::traversal;break;
            case 6:s.stop=Stop::menu;break;
            case 7:s.ground=0;break;
            case 8:s.e4.sprinting=1;break;
            case 9:s.ap=0;break;
            case 10:s.move.dir=None;break;
            case 11:s.clock.manager=7;break;
            }
            const auto prev=t.entry.key;
            t.process(s,(!previous&&held)||pair,(u&128)!=0,pair);
            auto& q=t.entry.queue;
            CHECK(!q.duplicates);
            if(!held||!s.canSprintAP()||s.external!=Yield::none||s.ground!=1||s.move.dir==None)
                CHECK(!q.get(t.entry.key).live());
            if(prev!=t.entry.key)CHECK(!q.cancel(prev,"stale"));
            if(t.state()==S::Pending)CHECK(!t.d.receipt.ap&&!t.d.receipt.write);
            if(t.r.unifiedWrite&&t.old.speed.state==Pace::Sprint)
                CHECK(held&&t.old.intent()&&t.d.receipt.action==A::Sprint);
        }
        t.process(t.next(false));t.process(t.next(),true);
        CHECK(!t.entry.blocked&&t.r.unifiedWrite&&t.old.speed.state==Pace::Sprint);
    }
    std::printf("100000 x 24 rapid sequences seed=%u passed\n",seed);
}
static void cost(){
    using namespace std::chrono;
    for(int phase=0;phase<4;phase++){
        Test t;
        t.cfg.log=phase==3;
        auto s=t.next();
        t.d.begin(s,t.old,t.r,t.cfg,true);
        const auto start=steady_clock::now();
        for(int i=0;i<200000;i++){
            const bool press=phase&&i%4==0;
            s.sprint=phase==0||i%4!=3;
            s.toggled=phase==2;
            t.entry.update(t.trace,t.cfg,s,t.old,t.r,t.d,press,false,false,false);
            t.old.time=s.time;t.old.frame=s.frame;
            s.frame++;s.time+=.01;
        }
        const double us=duration<double,std::micro>(steady_clock::now()-start).count()/200000;
        std::printf("adapter synthetic phase%d %.5f us/sample n=%llu logEvents=%d (no IO)\n",
            phase,us,t.entry.sequence,t.trace.events);
    }
}
int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--post-gap")){afterGap(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--braked")){afterBrake(0,false,true);return 0;}
    generic();paths();protections();afterGap();delayedNative();
    for(U mask:{1u,9u,8u,10u,2u,6u,4u,5u}){
        afterBrake(mask,false);
        if((mask&3)&&(mask&12))afterBrake(mask,true);
    }
    stress();cost();
}
