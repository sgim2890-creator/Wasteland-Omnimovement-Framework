// Deterministic E5 controller tests. Graph observation, input, XY and AP
// settlement are fixtures. No simulated receipt proves an in-game animation.
#include "SlideController.h"
#include "SlideEntry.h"
#include "SlideFeedback.h"
#include "ForwardSector.h"
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace wof;
namespace {
#define CHECK(test) do { if(!(test)){std::cerr<<"slide failure at "<<__LINE__<<" "<<#test<<'\n';std::exit(1);} } while(false)
constexpr U keys[]{1,9,8,10,2,6,4,5,0};
bool equal(const char* s,const char* t){return s&&std::strcmp(s,t)==0;}

struct Trial {
    SlideController c{};
    Settings cfg{};
    Snapshot s{};
    Result last{};
    P graph=4;
    bool ready=true,masks=true,focus=true,same=true;
    unsigned settlements=0;
    float spent=0;
    explicit Trial(Dir dir=F,SlideMode mode=SlideMode::WOFControlled){
        cfg.mode=Backend::E2;cfg.forwardMode=ForwardMode::FullWOFForward;
        cfg.speed.enabled=true;cfg.slide.mode=int(mode);
        // Legacy replay exercises the opt-in unpowered qualification.
        // E6.5 gameplay cases exercise the provider-bound path separately.
        cfg.slide.auditOnlyPreflight=true;
        s.frame=10;s.revision=cfg.revision;s.dt=.02f/.85f;s.gameDt=.02f;
        s.player=1;s.cell=2;s.form=3;s.clock.manager=graph;s.clock.root=5;s.clock.loaded=6;
        s.e4.mode=AnimationMode::OwnedSprintDirectional;s.e4.weaponType=9;
        s.e4.sync=s.e4.driven=s.e4.camera=s.e4.sprinting=s.graphDriven=0;
        s.pose.graph=0;s.sprint=s.run=s.zk=true;s.forwardMode=cfg.forwardMode;
        s.pos={0,0,0};s.yaw=s.actor=.75f;s.ground=1;s.camera=8;s.weapon=3;s.gun=5;
        s.actions=6u|(5u<<14);s.ap=100;s.godMode=0;s.stop=Stop::ok;
        s.speed.ordinarySprint=525;s.speed.ready=true;s.speed.modifier=1;
        s.speed.gameplay="ok";s.speed.injured=s.speed.encumbered=0;
        s.buttons=keys[dir]|16u;auto xy=mappedAxes(s.buttons);s.right=xy.x;s.forward=xy.y;
        s.move=resolve(s.right,s.forward,s.yaw);
        last.applied=last.unifiedWrite=true;last.after=525;last.local=wrap(s.move.angle-s.actor);
        tick(); // one clean input publication arms the edge detector
    }
    // Some tests inject a successful, identity-matched earlier preflight to
    // isolate downstream state transitions. The real preflight is tested too.
    void certified(){
        c.player=s.player;c.cell=s.cell;c.form=s.form;c.root=s.clock.root;c.manager=graph;
        c.revision=s.revision;c.proof=true;
    }
    SlideSample tick(bool down=false,int mask=0,float distance=8,int idle=0,float apLoss=0){
        const auto prev=s;
        s.ap-=apLoss;
        s.time+=s.dt;++s.frame;
        const auto ray=axis(c.started?c.curve.direction:s.move.angle);
        s.pos.x+=ray.x*distance;s.pos.y+=ray.y*distance;
        s.slide={};s.slide.mask=mask;s.slide.safeGround=s.ground==1;
        c.update(s,prev,last,cfg,graph,same,focus,down,ready,masks,[&](float debit){
            ++settlements;spent+=debit;s.ap-=debit;return debit;
        });
        SlideEntry::plan(s,prev,same,c.opts);
        // The pump reports the idle on the publication after update.
        s.slide.idle=idle;
        return s.slide;
    }
    void request(){
        tick(true,0,480.f*s.gameDt);
        CHECK(c.phase==SlidePhase::Requested);
        for(int i=0;i<3&&!s.slide.dispatch;++i)tick(false);
        CHECK(s.slide.dispatch&&!s.slide.off&&!s.slide.authorized);
    }
    void enter(){
        request();
        s.slide.sent=true;s.slide.accepted=1;
        tick(false,0);
        CHECK(c.phase==SlidePhase::Entering&&!s.slide.authorized&&!settlements);
        tick(false,1);
        CHECK(c.phase==SlidePhase::Sliding);
    }
    void write(){
        Result receipt;
        float speed=290,local=.25f;
        CHECK(writeSlide(s,receipt,speed,local));
        CHECK(std::abs(wrap(local+s.actor-c.curve.direction))<.0001f);
        CHECK(speed==s.slide.requested&&receipt.seen&&s.slide.write);
        CHECK(!receipt.unifiedWrite&&!receipt.applied);
        CHECK(!writeSlide(s,receipt,speed,local));
        Result second;
        CHECK(!writeSlide(s,second,speed,local));
    }
};

void kinetics(){
    for(int fps:{60,120,165})for(double scale:{1.,.85})for(bool tactical:{false,true}){
        SlideOptions o;
        SlideCurve v;
        v.start(o,tactical,tactical?635.f:525.f,pi-.01f);
        CHECK(v.initial==(tactical?720.:600.));
        CHECK(std::abs(v.duration-(tactical?1.8:1.55))<.0001);
        for(bool dropped:{false,true}){
            double sum=0,previous=1000,t=0;
            for(int i=0;t<v.duration&&i<500;++i){
                const double dt=dropped&&i==4?.09:scale/fps;
                const float speed=v.step(t,dt);
                CHECK(speed>=0&&speed<=previous+.0001);
                sum+=speed*dt;previous=speed;t+=dt;
            }
            CHECK(std::abs(sum-69.9912510936*(tactical?9.:7.5))<.001);
            CHECK(v.step(t,.01)==0&&v.step(0,0)==0&&v.step(-1,.01)==0);
        }
        v.steer(o,-pi+.01f,.1f);
        CHECK(v.direction==v.entry);
        o.steer=true;
        for(int i=0;i<fps;++i)v.steer(o,-pi+.8f,1.f/fps);
        const float cap=o.steerLimit*pi/180;
        CHECK(std::abs(wrap(v.direction-v.entry)-cap*(1-std::exp(-8*o.steerStrength)))<.0001f);
        for(int i=0;i<2*fps;++i)v.steer(o,0,1.f/fps);
        CHECK(std::abs(wrap(v.direction-v.entry))<=cap+.00001f);
        v.start(o,false,470,0);
        CHECK(std::abs(v.initial-600.*470/525)<.001);
    }
}

void gates(){
    for(int i=0;i<8;++i){
        Trial t(Dir(i),SlideMode::NativeZK);
        const U edge=keys[i]|80u;
        t.s.pose.held=true;t.s.pose.graph=48;
        CHECK(!directionalTicket(t.s,t.last,edge,t.cfg));
        t.cfg.slide.ticket=true;
        CHECK(directionalTicket(t.s,t.last,edge,t.cfg)==(i!=0));
        CHECK(!directionalTicket(t.s,t.last,edge|256u,t.cfg));
        t.last.local+=pi;
        CHECK(!directionalTicket(t.s,t.last,edge,t.cfg));
        t.s.sneakEdge=true;
        auto x=t.tick(true);
        CHECK(t.c.phase==SlidePhase::ExternalOwned&&!x.authorized&&!x.dispatch&&!x.reserve);
    }
    Trial noZk;noZk.s.zk=false;
    CHECK(equal(noZk.tick(true).reject,"noZK"));
    Trial badGraph;badGraph.masks=false;
    CHECK(equal(badGraph.tick(true).reject,"noPairedLowerGraph"));
    Trial wrong;
    CHECK(equal(wrong.tick(true,0,-9).reject,"actualHeading"));
    Trial ap;ap.certified();ap.s.ap=10;
    CHECK(equal(ap.tick(true).reject,"insufficientAP")&&!ap.settlements);
    Trial shortSprint;shortSprint.cfg.slide.minimum=.4f;
    CHECK(!shortSprint.tick(true).dispatch&&!shortSprint.c.owned());
    Trial external;external.s.external=Yield::traversal;
    CHECK(!external.tick(true).reserve);
    Trial ordinary;ordinary.last.applied=false;
    CHECK(!ordinary.tick(true).reserve);
    Trial stale;stale.request();
    --stale.s.slide.id;stale.s.slide.sent=true;stale.s.slide.accepted=1;
    CHECK(!stale.tick().authorized&&stale.c.phase==SlidePhase::Requested);
    Trial refused(F,SlideMode::Diagnostic);refused.request();refused.s.slide.sent=true;refused.s.slide.accepted=0;
    CHECK(!refused.tick().authorized&&!refused.c.owned()&&!refused.settlements);
    Trial disabled;disabled.cfg.slide.enabled=false;
    CHECK(!disabled.tick(true).dispatch&&!disabled.c.owned());
}

void inputRouting(){
    // User session 193109: input TID 18812, main TID 19804, PID 28364.
    // Game focus is independent of whichever worker owns this tick.
    CHECK(inputForeground(28364,28364,19804,false));
    CHECK(!inputForeground(28364,18812,19804,false));
    CHECK(!inputForeground(28364,28364,0,false));
    CHECK(!inputForeground(28364,28364,19804,true));
    Trial key;
    key.cfg.slide.hotkey=119;
    key.focus=false;
    CHECK(!key.tick().keyEdge);
    key.focus=true;
    auto entered=key.tick(true);
    CHECK(!entered.id&&!entered.keyEdge&&equal(entered.input,"rearmKey"));
    CHECK(!key.tick(true).keyEdge);
    key.tick();
    auto pressed=key.tick(true);
    CHECK(pressed.vk==119&&pressed.keyEdge&&pressed.foreground&&pressed.eligible==1);
    CHECK(equal(pressed.input,"probe")&&equal(pressed.waiting,"idleSample"));
    CHECK(!key.tick(true).keyEdge);
    Trial native;
    native.s.sneakEdge=true;
    auto edge=native.tick(true);
    CHECK(edge.nativeEdge&&equal(edge.input,"ZKCrouch")&&!edge.reserve);
    native.s.sneakEdge=false;
    native.tick(false);
    CHECK(equal(native.tick(true).input,"nativeBusy"));
    for(int i=0;i<14;++i)native.tick(false);
    native.request();
    Trial nz;
    nz.s.sneakEdge=true;
    nz.tick(false,0,8,3);
    nz.s.sneakEdge=false;
    for(int i=0;i<14;++i)CHECK(!nz.tick(false,0,8,3).reserve);
    CHECK(equal(nz.tick(true,0,8,3).input,"nativeBusy"));
    Trial sprint;
    sprint.s.vanilla=true;sprint.s.e4.token.proof=true;sprint.s.e4.sprinting=1;
    CHECK(equal(sprint.tick(true).waiting,"sprintGraph"));
    sprint.s.vanilla=false;sprint.s.e4.sprinting=0;sprint.s.e4.token.pending=true;
    CHECK(equal(sprint.tick().waiting,"stopReceipt"));
    CHECK(!sprint.s.slide.dispatch);
    sprint.s.e4.token.pending=false;
    CHECK(sprint.tick().dispatch);
}

void delayedLower(){
    // Frames 140/337/526/784/1114/1755 in the C-key run. The private
    // generator actually rose on N+2 after a false return on N.
    Trial t;t.request();t.s.slide.sent=true;t.s.slide.accepted=0;
    const auto id=t.s.slide.id;
    const auto wait=t.tick();
    CHECK(wait.id==id&&!wait.authorized&&!wait.dispatch&&equal(wait.waiting,"awaitMaskRise"));
    auto lost=t;
    auto other=t;
    auto native=t;
    auto gap=t;
    auto expired=t;
    auto missing=t;
    ++other.graph;native.s.external=Yield::traversal;
    ++gap.s.frame;expired.s.time+=.25;missing.s.slide.id=0;
    for(auto* invalid:{&other,&native,&gap,&expired,&missing}){
        CHECK(!invalid->tick(false,1).authorized&&!invalid->c.owned()&&!invalid->settlements);
    }
    for(int i=0;i<15;++i){
        auto quiet=lost.tick();CHECK(!quiet.dispatch&&!quiet.authorized);
    }
    CHECK(!lost.c.owned()&&!lost.c.proof&&!lost.settlements);
    auto rise=t.tick(false,1);
    CHECK(rise.id==id&&equal(rise.recovery,"maskRiseAfterFalse")&&!rise.authorized&&!rise.dispatch);
    t.s.upper.comZ=14.7f;t.s.upper.comForward=44;
    t.s.sprint=false;t.s.buttons=0;t.s.move={};
    for(int i=0;i<92&&!t.s.slide.off;++i)CHECK(!t.tick(false,1,0).authorized);
    CHECK(t.s.slide.off&&!t.c.proof&&!t.settlements);
    t.s.slide.sent=true;t.s.slide.accepted=0;
    t.tick(false,0,0);
    CHECK(t.c.proof&&!t.c.owned());
    t.s.sprint=true;t.s.buttons=17;t.s.move=resolve(0,1,t.s.yaw);
    for(int i=0;i<30;++i)t.tick();
    t.request();t.s.slide.sent=true;t.s.slide.accepted=0;
    CHECK(!t.tick().authorized&&!t.settlements);
    CHECK(t.tick(false,1).authorized&&t.s.slide.id!=id);
    t.write();
    CHECK(!t.tick(false,1).dispatch&&t.settlements==1);
}

void referencePoseRecovery(){
    // E5b 122/250/373/668/926. Five live markers. COM remained at
    // ~69, forward ~0 even while the player was moving. No release needed
    // to detect and stop a failed pose. Holding C must never fire the IDLE.
    for(int hz:{60,120,165}){
        Trial t;
        t.s.dt=1.f/hz;t.s.gameDt=.85f/hz;t.s.upper.comZ=64;
        t.request();
        t.s.slide.sent=true;t.s.slide.accepted=0;
        t.tick(true);
        t.s.upper.comZ=68.91f;t.s.upper.comForward=0;
        for(int i=0;i<hz&&!t.s.slide.off;++i){
            auto marker=t.tick(true,1);
            CHECK(!marker.authorized&&!marker.write&&(!marker.dispatch||marker.off));
        }
        CHECK(t.s.slide.off&&t.c.elapsed<.51&&t.c.heightSamples>3);
        CHECK(equal(t.tick(true,0).exit,"poseNotLowered"));
        CHECK(t.c.idleComparison&&!t.c.proof&&!t.settlements);
        for(int i=0;i<hz;i++)CHECK(!t.tick(true).dispatch);
        t.tick(false);
        auto other=t;
        ++other.graph;other.tick(false);
        CHECK(!other.c.idleComparison);
        auto native=t;
        native.s.sneakEdge=true;CHECK(!native.tick(true).dispatch&&!native.c.idleComparison);
        t.request();
        CHECK(!t.s.slide.lower&&t.c.mode==SlideMode::Diagnostic&&!t.c.idleComparison);
        t.s.slide.sent=true;t.s.slide.accepted=1;
        t.s.graphDriven=t.s.e4.driven=1;t.s.external=Yield::traversal;
        CHECK(!t.tick(false,0,1,1).authorized);
        CHECK(!t.tick(false,0,1,1).authorized&&t.c.started);
        t.s.graphDriven=t.s.e4.driven=0;t.s.external=Yield::none;
        t.tick(false,0,1,-2);
        CHECK(equal(t.tick(false,0,1,-2).exit,"driveEndedIdleRetained"));
        CHECK(!t.settlements&&!t.c.owned()&&!t.c.proof);
    }
    // A missing sample or vertical bob without forward motion is not a clip.
    for(bool absent:{true,false}){
        Trial t;t.enter();
        t.s.sprint=false;t.s.buttons=0;t.s.move={};
        t.s.upper.comZ=absent?nanf32:14.f;t.s.upper.comForward=0;
        for(int i=0;i<92&&!t.s.slide.off;++i)t.tick(false,1,0);
        CHECK(equal(t.tick(false,0,0).exit,absent?"poseNotSampled":"poseNotLowered"));
        CHECK(!t.c.proof&&!t.settlements);
    }
}

// Exercise the real controller through a full, unpowered preflight. Only the
// filter receipt and upper-body observations are fixtures. No write is made
// until a separate press after the mask has visibly cleared.
void releasedWorldDirection(){
    // Independent of character rotation. Physics/collision and any engine
    // reorientation after the filter still need a live XYZ capture.
    for(const float scale:{1.f,.85f})for(int hz:{30,60,90,120,144,165})for(int i=0;i<8;++i){
        Trial t(static_cast<Dir>(i));t.certified();t.s.gameDt=scale/hz;t.s.dt=1.f/hz;
        t.enter();
        auto& s=t.s;
        s.sprint=false;s.buttons=0;s.right=s.forward=0;s.move={};
        s.upper.comZ=15;s.upper.comForward=68;
        const float world=t.c.curve.entry,initial=s.actor;
        double integrated=0;
        int count=0;
        for(int k=0;k<3*hz&&s.slide.authorized;++k){
            s.actor=s.yaw=wrap(initial+pi*std::min(1.f,k*s.gameDt));
            float speed=0,local=0;
            Result r;
            r.controllerSpeed=0;r.evidence.rawLocal=0;
            CHECK(slideFilterOwned(s,r,speed,local));
            CHECK(writeSlide(s,r,speed,local));
            CHECK(std::abs(wrap(s.actor+local-world))<1.e-5&&speed>0);
            CHECK(!writeSlide(s,r,speed,local));
            integrated+=speed*s.gameDt;
            ++count;
            t.last=r;
            t.tick(false,1,speed*s.gameDt);
        }
        CHECK(count>=hz&&std::abs(integrated-7.5*69.9912510936)<.02);
        CHECK(t.settlements==1&&s.slide.off&&!s.slide.authorized);
        CHECK(!t.tick(false,0,0).authorized);
    }
}
void movingPreflight(){
    enum Scenario { Clean, OppositeXY, MisdirectedFilter, APDrop, NoGate,
        Blocked, External, NoCOM, NoFilter, Duplicate, NoBinding, NoGround,
        ShortMask, MissingOff, ForeignWrite, NoRelease, NoUpdate, Gap };
    for(int hz:{60,120,165})for(auto fault:{Clean,OppositeXY,MisdirectedFilter,APDrop,NoGate,
        Blocked,External,NoCOM,NoFilter,Duplicate,NoBinding,NoGround,ShortMask,MissingOff,
        ForeignWrite,NoRelease,NoUpdate,Gap}){
        Trial t;
        t.s.gameDt=.85f/hz;t.s.dt=1.f/hz;
        t.s.upper.comZ=64;t.enter();
        t.s.upper.comZ=fault==NoCOM?nanf32:15;t.s.upper.comForward=68;
        t.last={};auto& r=t.last;
        r.seen=fault!=NoFilter;
        r.filterSpeed=r.after=r.controllerSpeed=337.25f;
        r.local=r.evidence.rawLocal=fault==MisdirectedFilter?pi:0;
        r.evidence.earlyCalls=1;r.evidence.calls=fault==Duplicate?2:1;
        const float speed=fault==OppositeXY?-337.25f:fault==Blocked?0.f:337.25f;
        bool injected=false;
        for(int i=0;i<3*hz&&t.c.owned()&&!t.s.slide.off;++i){
            const bool once=!injected&&t.c.elapsed>.5;
            injected|=once;
            r.evidence.index=t.s.frame;r.evidence.update=fault==NoUpdate?0:t.s.frame;
            if(once&&fault==Gap)++r.evidence.index;
            r.applied=once&&fault==ForeignWrite;
            t.s.stop=once&&fault==NoGate?Stop::combat:Stop::ok;
            t.s.external=once&&fault==External?Yield::traversal:Yield::none;
            t.s.slide.safeGround=!(once&&fault==NoGround);
            if(once&&fault==NoBinding)t.s.clock.loaded=0;
            const auto x=t.tick(false,once&&fault==ShortMask?0:1,speed*t.s.gameDt,0,
                                once&&fault==APDrop?1.f:0.f);
            CHECK(!x.authorized&&!x.write&&!t.c.proof&&!t.settlements);
        }
        CHECK(injected);
        if(fault==Clean||fault==MissingOff||fault==NoRelease){
            CHECK(t.s.slide.off&&t.c.nativePath.verified()&&t.c.poseObserved());
            CHECK(!t.c.stationary&&!t.c.proof);
        }
        if(t.s.slide.off){
            t.s.slide.sent=fault!=MissingOff;t.s.slide.accepted=0;
            if(fault==NoRelease){
                for(int i=0;i<hz&&t.c.owned();++i){
                    CHECK(!t.tick(false,1,speed*t.s.gameDt).authorized&&!t.c.proof);
                }
                CHECK(!t.c.owned()&&!t.c.proof);
            }else if(fault==MissingOff){
                // An OFF queued but never sent must not grant proof even if
                // the marker later goes low by itself.
                CHECK(!t.tick(false,1,speed*t.s.gameDt).authorized&&!t.c.proof);
                CHECK(!t.tick(false,0,speed*t.s.gameDt).authorized&&!t.c.proof);
            }else{
                if(fault==Clean){
                    // The lower marker may remain high after a false event
                    // return. Keep the delivery witness across that interval.
                    for(int i=0;i<2;++i)
                        CHECK(!t.tick(false,1,speed*t.s.gameDt).authorized&&!t.c.proof);
                }
                const auto result=t.tick(false,0,speed*t.s.gameDt);
                CHECK(!result.authorized&&!result.write&&!t.settlements);
                CHECK(t.c.proof==(fault==Clean));
                if(fault==Clean)CHECK(equal(result.gate,"nativePathConfirmed"));
            }
        }
        if(fault!=Clean){CHECK(!t.c.proof&&!t.settlements);continue;}
        CHECK(!t.c.owned()&&t.c.proof&&t.c.cooldown>0);
        r.unifiedWrite=r.applied=true;
        for(int i=0;i<hz;++i)CHECK(!t.tick(false,0,speed*t.s.gameDt).authorized);
        t.enter();CHECK(t.s.slide.authorized&&!t.settlements);
        t.write();t.tick(false,1,speed*t.s.gameDt);CHECK(t.settlements==1);
    }
}

void preflight(){
    for(bool lowered:{false,true}){
        Trial check;
        check.s.upper.comZ=68.9f;
        check.enter();
        check.s.sprint=false;check.s.buttons=0;check.s.move={};
        check.s.upper.comZ=lowered?14.7f:67.0f;
        check.s.upper.comForward=lowered?50.f:0.f;
        for(int i=0;i<92&&!check.s.slide.off;++i)CHECK(!check.tick(false,1,0).authorized);
        auto result=check.tick(false,0,0);
        CHECK(check.c.heightSamples>=3&&check.c.proof==lowered&&!check.settlements);
        CHECK(equal(result.exit,lowered?"preflightConfirmed":"poseNotLowered"));
    }
    Trial t;
    t.enter();
    CHECK(t.c.mode==SlideMode::LowerBody&&!t.s.slide.authorized&&!t.c.proof);
    t.s.upper.comZ=14;t.s.upper.comForward=53;
    t.s.sprint=false;t.s.buttons=0;t.s.move={};
    for(int i=0;i<16;++i)CHECK(!t.tick(false,1,0).authorized);
    CHECK(!t.c.proof&&t.c.stationary&&!t.settlements);
    for(int i=0;i<75&&!t.s.slide.off;++i)t.tick(false,1,0);
    CHECK(t.s.slide.off&&!t.c.proof);
    t.tick(false,0,0);
    CHECK(!t.c.owned()&&t.c.cooldown>0&&t.c.proof);
    Trial custom;
    custom.cfg.slide.minSpeed=100;custom.cfg.slide.entryMs=100;custom.cfg.slide.glideMs=300;custom.cfg.slide.exitMs=100;
    custom.enter();
    custom.s.upper.comZ=14;custom.s.upper.comForward=53;
    custom.s.sprint=false;custom.s.buttons=0;custom.s.move={};
    for(int i=0;i<92&&!custom.s.slide.off;++i)custom.tick(false,1,0);
    CHECK(custom.s.slide.off&&equal(custom.s.slide.cancel,"duration"));
    custom.tick(false,0,0);
    CHECK(custom.c.proof&&!custom.settlements);
    auto restored=t;
    restored.s.sprint=true;restored.s.buttons=17;restored.s.move=resolve(0,1,restored.s.yaw);
    for(int i=0;i<30;i++)restored.tick();
    restored.enter();
    CHECK(restored.c.mode==SlideMode::WOFControlled&&restored.s.slide.authorized);
    restored.write();
    CHECK(!restored.tick(false,1).dispatch&&restored.settlements==1);
    CHECK(!t.tick(true).authorized&&!t.settlements);
    t.graph++;
    t.tick();
    CHECK(!t.c.proof);
    Trial probe(F,SlideMode::Diagnostic);
    probe.request();probe.s.slide.sent=true;probe.s.slide.accepted=1;
    probe.s.graphDriven=1;probe.s.external=Yield::traversal;
    probe.tick(false,0,1,1);
    CHECK(probe.c.phase==SlidePhase::Entering&&!probe.c.disabled);
    CHECK(!probe.tick(false,0,1,0).authorized&&probe.c.started);
    probe.s.graphDriven=0;probe.s.external=Yield::none;
    CHECK(!probe.tick().authorized&&!probe.c.owned()&&!probe.settlements);
}

void controlled(){
    for(int i=0;i<8;++i){
        Trial t{Dir(i)};
        const bool tactical=i%2!=0;
        t.s.tactical.active=tactical;
        t.certified();t.enter();
        CHECK(slideStartGate(t.s));
        const float heading=t.s.move.angle;
        CHECK(t.s.slide.authorized&&!t.settlements);
        for(int step=0;step<15;++step){
            t.s.actor=wrap(t.s.actor+pi/4);t.s.yaw=t.s.actor;
            CHECK(std::abs(wrap(t.c.curve.direction-heading))<.0001f);
            t.write();
            t.s.e4.primary=step==2;t.s.secondaryHeld=step==3;
            t.s.pose.graph=step==2?17:step==3?1:0;
            t.s.stop=(t.s.e4.primary||t.s.secondaryHeld)?Stop::combat:Stop::ok;
            CHECK(t.tick(false,1).authorized);
            CHECK(t.settlements==1&&t.spent==(tactical?30:20));
        }
        t.write();
        CHECK(t.tick(true,1).off&&!t.s.slide.authorized);
        t.s.slide.sent=true;t.s.slide.accepted=1;
        CHECK(!t.tick(false,1).dispatch&&!t.s.slide.authorized);
        t.tick(false,0);
        CHECK(!t.c.owned()&&t.c.cooldown>0&&t.settlements==1);
    }
}

void safeguards(){
    Trial noise;noise.enter();
    noise.s.sprint=false;noise.s.buttons=0;noise.s.move={};
    for(int i=0;i<16;++i)noise.tick(false,1,0);
    CHECK(noise.c.stationary&&!noise.c.proof);
    for(int i=0;i<45;++i)noise.tick(false,1,3);
    noise.tick(false,0,0);CHECK(!noise.c.proof);
    Trial receipt;receipt.certified();receipt.cfg.slide.minCancel=0;receipt.cfg.slide.resume=false;
    receipt.enter();receipt.write();
    CHECK(receipt.tick(true,1).off&&receipt.settlements==1);
    receipt.tick(false,0);CHECK(receipt.c.waitRelease);
    receipt.s.sprint=false;receipt.tick();CHECK(!receipt.c.waitRelease);
    Trial gun;gun.certified();gun.enter();gun.write();
    gun.s.speed.ready=false;gun.s.stop=Stop::combat;gun.s.gun=7;gun.s.pose.graph=17;
    gun.s.e4.primary=true;
    // Input publishes a separately checked ground receipt for live attacks.
    CHECK(gun.tick(false,1).authorized&&gun.settlements==1);
    {Result input;
     input.controllerSpeed=0;input.evidence.rawLocal=0;
     CHECK(!slideFilterOwned(gun.s,input,600,0));
     input.previousSpeed=gun.s.slide.priorCommand=600;
     input.evidence.previousAngle=gun.s.slide.priorLocal=0;
     gun.s.slide.proof=true;
     gun.s.slide.expectedUpdate=input.evidence.update=18;
     gun.s.slide.expectedIndex=input.evidence.index=28;
     input.evidence.earlyCalls=input.evidence.calls=1;
     gun.s.clock.dampen=.05f;input.evidence.movementDt=gun.s.gameDt=.02f;
     CHECK(!slideFilterOwned(gun.s,input,360,0));
     gun.s.clock.damperReference=365;
     CHECK(slideFilterOwned(gun.s,input,360,0));
     auto neutral=gun.s;
     auto residual=input;
     neutral.gameDt=residual.evidence.movementDt=.01445f;
     neutral.slide.priorCommand=residual.previousSpeed=337.25f;
     CHECK(slideFilterOwned(neutral,residual,231.76498f,0));
     CHECK(!slideFilterOwned(neutral,residual,231.76498f,pi));
     neutral.gameDt=residual.evidence.movementDt=.0153f;
     neutral.slide.priorCommand=residual.previousSpeed=242.25f;
     CHECK(slideFilterOwned(neutral,residual,130.56f,0));
     CHECK(!slideFilterOwned(gun.s,input,360,pi));
     CHECK(!slideFilterOwned(gun.s,input,610,0));}
    gun.write();gun.s.stop=Stop::otherCamera;gun.s.guard="zoomAnimationADS";
    gun.s.gun=6;gun.s.pose.graph=1;gun.s.e4.primary=false;gun.s.secondaryHeld=true;
    CHECK(gun.tick(false,1).authorized&&gun.settlements==1);
    gun.write();gun.s.gun=8;gun.s.e4.primary=true;gun.c.opts.hip=false;
    CHECK(gun.tick(false,1).authorized&&gun.settlements==1);
    Trial t;t.certified();t.enter();
    for(int i=0;i<9;++i){
        auto s=t.s;
        switch(i){
        case 0:s.camera=0;break;
        case 1:s.ground=0;break;
        case 2:s.slide.mask=0;break;
        case 3:s.slide.idle=3;break;
        case 4:s.vanilla=true;break;
        case 5:s.graphDriven=1;break;
        case 6:s.actor=nanf32;break;
        case 7:s.external=Yield::traversal;break;
        default:s.e4.sync=1;
        }
        Result r;float v=290,angle=1;
        CHECK(!writeSlide(s,r,v,angle)&&v==290&&angle==1&&!s.slide.write);
    }
    for(int i=0;i<7;++i){
        auto a=t;
        switch(i){
        case 0:a.s.camera=0;break;
        case 1:a.s.stop=Stop::menu;break;
        case 2:a.s.player++;break;
        case 3:a.s.jumpEdge=true;break;
        case 4:a.s.external=Yield::traversal;break;
        case 5:a.s.gameDt=nanf32;break;
        default:a.graph++;
        }
        CHECK(!a.tick(false,1).authorized&&!a.settlements);
    }
    Trial wall;wall.certified();wall.enter();
    for(int i=0;i<10&&wall.s.slide.authorized;++i){
        wall.write();wall.tick(false,1,0);
    }
    CHECK(!wall.s.slide.authorized&&wall.s.slide.collision==1&&wall.settlements==1);
    for(int i=0;i<130&&wall.c.owned();++i)CHECK(!wall.tick(false,1,0).authorized);
    CHECK(wall.c.disabled&&!wall.c.owned()&&wall.c.offAttempts<=2);
    Trial missing;missing.request();missing.s.slide.sent=true;missing.s.slide.accepted=1;
    for(int i=0;i<40&&missing.c.owned();++i)CHECK(!missing.tick().authorized);
    CHECK(missing.c.disabled&&!missing.c.owned()&&!missing.settlements);
    Trial skip;skip.certified();skip.enter();
    for(int i=0;i<12&&skip.s.slide.authorized;++i)skip.tick(false,1);
    CHECK(!skip.s.slide.authorized&&!skip.settlements);
    Trial free;free.certified();free.s.godMode=1;free.s.ap=0;
    free.enter();free.write();free.tick(false,1);
    CHECK(!free.settlements);
    Trial expired;expired.certified();expired.enter();
    for(int i=0;i<92&&expired.s.slide.authorized;++i){
        expired.write();expired.tick(false,1);
    }
    CHECK(expired.c.phase==SlidePhase::Cancelling&&equal(expired.s.slide.cancel,"duration"));
    CHECK(expired.settlements==1&&expired.c.elapsed>=1.55&&expired.c.elapsed<1.571);
    expired.tick(false,0);
    CHECK(!expired.c.owned()&&expired.c.cooldown>0);
    const auto oldID=expired.c.id;
    CHECK(equal(expired.tick(true).reject,"cooldown"));
    for(int i=0;i<30;++i)CHECK(!expired.tick(true).dispatch);
    expired.tick(false);
    expired.request();
    CHECK(expired.c.id>oldID&&!expired.s.slide.off);
}
}

static void refinement(){
    for(int fps:{60,120,165})for(bool tactical:{false,true})for(bool carry:{false,true})
    for(float entry:{0.f,269.f,525.f,800.f}){
        SlideCurve curve;
        curve.start({},tactical,tactical?635.f:525.f,0);
        curve.matchEntry(entry,carry);
        CHECK(carry?(curve.coast>100&&curve.coast<=150):curve.coast==0);
        double t=0,total=0;
        for(int i=0;t<curve.duration&&i<400;++i){
            const double dt=i==18?.079:.85/fps;
            const float v=curve.step(t,dt);
            CHECK(v>=0&&v<=curve.initial+.001);
            if(i==0)CHECK(std::abs(v-std::min<double>(entry,curve.initial))<12);
            t+=dt;total+=v*dt;
        }
        CHECK(std::abs(total-69.9912510936*(tactical?9.:7.5))<.001);
    }
    Trial prior;
    prior.s.gun=4;prior.s.pose.graph=4;
    CHECK(equal(prior.tick(true).reject,"reloadInProgress")&&!prior.s.slide.sent&&!prior.settlements);
    Trial concurrent;concurrent.certified();concurrent.request();
    concurrent.s.slide.sent=true;concurrent.s.slide.accepted=0;
    concurrent.tick(false,0);
    concurrent.s.gun=4;concurrent.s.stop=Stop::combat;concurrent.s.pose.graph=4;
    CHECK(concurrent.tick(false,1).authorized&&!concurrent.s.slide.dispatch&&!concurrent.settlements);
    for(bool cancel:{false,true}){
        Trial t;t.certified();CHECK(!t.cfg.slide.reload);
        t.cfg.slide.reload=cancel;t.enter();t.write();
        t.s.gun=4;t.s.pose.graph=4;t.s.stop=Stop::combat;
        auto x=t.tick(false,1);
        CHECK(x.authorized==!cancel&&!x.off&&!x.dispatch&&t.settlements==1);
        if(cancel){CHECK(equal(x.cancel,"reload"));continue;}
        for(int i=0;i<20;++i){
            t.write();x=t.tick(false,1);
            CHECK(x.authorized&&x.id==t.c.id&&!x.dispatch);
        }
        t.write();t.s.gun=7;t.s.pose.graph=17;t.s.e4.primary=true;
        x=t.tick(false,1);CHECK(x.authorized&&!x.dispatch&&t.settlements==1);
        t.write();t.s.gun=4;t.s.pose.graph=4;t.s.e4.primary=false;
        for(int k=0;t.c.elapsed<1.65&&k<92;++k){x=t.tick(false,1);CHECK(!x.dispatch);if(x.authorized)t.write();}
        CHECK(equal(x.cancel,"duration")&&!x.authorized);
        t.tick(false,0);CHECK(!t.c.owned()&&t.s.gun==4&&t.s.pose.graph==4&&t.settlements==1);
    }
    Trial hand;
    auto& token=hand.s.e4.token;
    token.proof=token.watchArmed=token.pending=true;token.id=21;token.generation=5;
    token.firstStop=50;token.actorOff=token.graphOff=100;
    hand.s.e4.graphAvailable=1;
    hand.tick(true);
    CHECK(hand.tick().watchOverlap==21&&hand.s.slide.dispatch);
    auto live=hand.s;live.e4.sprinting=1;
    CHECK(!SlideController::passiveWatch(live,hand.s));
    live=hand.s;live.clock.root=0;
    CHECK(!SlideController::passiveWatch(live,hand.s));
    SlideFileWitness file;
    live=hand.s;
    CHECK(!file.allows(live,1,4,7,true,true));
    live.slide.mode="NativeZK";live.slide.state="ExternalOwned";live.slide.lower=false;live.e4.driven=1;
    CHECK(!file.allows(live,1,4,7,true,true));
    live=hand.s;
    CHECK(!file.allows(live,1,4,7,true,true));
    for(int i=1;i<=8;++i){
        live.time+=.021;++live.frame;
        CHECK(file.allows(live,1,4,7,true,true)==(i>=6));
    }
    CHECK(!file.allows(live,1,4,8,true,true));
    CHECK(!file.allows(live,1,4,7,true,true));
}
// 20261230-042327-301-8748. Pointers are same-identity fixtures. Numerical
// fields are the two consecutive records 4152 and 4153, including the actual
// engine input and actor-local heading on the denied frame.
static void slideResidual62(){
    Trial t;t.certified();t.enter();
    Snapshot old=t.s;
    old.frame=4152;old.slide.id=4040;old.slide.proof=true;
    old.actor=.02911853f;old.slide.world=old.actor-.14094305f;
    old.slide.requested=84.22642f;
    old.clock.damperReference=365;old.clock.dampen=.05f;old.clock.damperForm=219149;
    Result previous;
    previous.controllerSpeed=0;
    previous.evidence.update=previous.evidence.index=1749;
    previous.evidence.calls=previous.evidence.earlyCalls=1;
    float speed=12.57455f,local=-.14094305f;
    CHECK(writeSlide(old,previous,speed,local));
    Snapshot s=old;
    ++s.frame;s.slide.requested=69.91294f;s.slide.write=false;
    Result next;
    next.controllerSpeed=0;next.previousSpeed=84.22642f;
    auto& e=next.evidence;
    e.calls=e.earlyCalls=1;e.update=e.index=1750;
    e.rawLocal=e.previousAngle=-.14094305f;
    s.gameDt=e.movementDt=.011050001f;
    speed=3.5614076f;local=-.14094311f;
    for(int i=0;i<8;++i){
        auto stale=old;auto r=previous;
        switch(i){
        case 0:stale.slide.write=false;break;
        case 1:++stale.slide.id;break;
        case 2:++stale.player;break;
        case 3:++stale.clock.manager;break;
        case 4:--stale.frame;break;
        case 5:++r.evidence.calls;break;
        case 6:stale.slide.owner="ZK";break;
        case 7:stale.e4.driven=1;break;
        }
        CHECK(!linkSlideReceipt(s,stale,r)&&!slideFilterOwned(s,next,speed,local));
    }
    CHECK(linkSlideReceipt(s,old,previous));
    CHECK(slideFilterOwned(s,next,speed,local));
    CHECK(!slideFilterOwned(s,next,speed+.0002f,local));
    CHECK(!slideFilterOwned(s,next,speed,local+.0001f));
    CHECK(!slideFilterOwned(s,next,speed,local+pi));
    ++e.index;CHECK(!slideFilterOwned(s,next,speed,local));--e.index;
    ++e.update;CHECK(!slideFilterOwned(s,next,speed,local));--e.update;
    ++e.earlyCalls;CHECK(!slideFilterOwned(s,next,speed,local));--e.earlyCalls;
    s.graphDriven=1;CHECK(!slideFilterOwned(s,next,speed,local));s.graphDriven=0;
    e.movementDt+=.001f;CHECK(!slideFilterOwned(s,next,speed,local));e.movementDt=s.gameDt;
    CHECK(slideFilterOwned(s,next,speed,local)&&writeSlide(s,next,speed,local));
    CHECK(speed==s.slide.requested&&!writeSlide(s,next,speed,local));
}
static void slideFilename62(){
    // 3012: a busy sprint-sync tick on the driven -> undriven edge is
    // NOT authority to ignore a filename, and does not erase provenance.
    Trial t;t.enter();
    auto s=t.s;
    SlideFileWitness file;
    auto sample=[&](bool free=true){return file.allows(s,1,4,7,true,free);};
    s.frame=10216;s.e4.driven=s.graphDriven=1;s.slide.mask=0;
    s.slide.mode="NativeZK";s.slide.state="ExternalOwned";s.slide.lower=false;
    CHECK(!sample());++s.frame;
    s.e4.driven=s.graphDriven=0;s.e4.sync=1;
    CHECK(!sample());s.e4.sync=0;
    s.frame=10415;s.time+=7.8;
    s.slide.mode="LowerBody";s.slide.state="Requested";s.slide.lower=true;
    CHECK(!sample());
    for(int i=1;i<=7;++i){++s.frame;s.time+=.02;CHECK(sample()==(i>=7));}
    CHECK(!sample(false));CHECK(!sample());
    ++s.frame;s.time+=.01;CHECK(!sample());
    s.graphDriven=1;CHECK(!sample());s.graphDriven=0;
    for(int i=0;i<12;++i){++s.frame;s.time+=.02;CHECK(!sample());}
}
static void slideTuning62(){
    constexpr double distances[][2]={{3.5,4.5},{5,6.5},{7.5,9},{10,12},{7.5,9}};
    for(int style=0;style<5;++style)for(bool tac:{false,true})for(bool automatic:{false,true})
    for(bool moving:{false,true})for(int hz:{30,60,90,120,144,165})for(double ts:{.85,1.}){
        SlideOptions opts;opts.applyPreset(style);opts.autoTime=automatic;
        const float sprint=tac?635.f:525.f;
        SlideCurve v;v.start(opts,tac,sprint,0);v.matchEntry(sprint,moving);
        CHECK(v.initial==(tac?720.:600.)&&v.boost<=v.initial&&v.exponent>=.99999);
        CHECK(std::abs(v.targetArea-SlideOptions::unitsPerMeter*distances[style][tac])<.001);
        CHECK(v.duration==opts.spanMs(tac,sprint)/1000.);
        double total=0,last=v.initial;
        for(double time=0;time<v.duration;){
            const double dt=ts/hz;
            const double speed=v.step(time,dt);
            CHECK(speed>=0&&speed<=v.initial+.001);
            if(time>=v.ramp+dt)CHECK(speed<=last+.001);
            total+=speed*dt;last=speed;time+=dt;
        }
        CHECK(std::abs(total-v.targetArea)<.001);
    }
    for(bool tac:{false,true})for(float brake:{.5f,1.f,2.f})for(bool high:{false,true})
    for(bool fast:{false,true})for(bool automatic:{false,true})for(float measured:{0.f,525.f,900.f}){
        SlideOptions o;o.applyPreset(4);o.brake=brake;o.autoTime=automatic;
        o.distance=high?15.f:2.f;o.tacDistance=high?20.f:3.f;
        o.entryMs=o.exitMs=fast?100:500;o.glideMs=fast?200:2000;o.tacGlideMs=fast?200:2500;
        const float sprint=tac?635.f:525.f;
        SlideCurve v;v.start(o,tac,sprint,0);v.matchEntry(measured);
        CHECK(v.duration>=.5&&v.duration<=3.1&&v.boost>0&&v.boost<=v.initial);
        CHECK(std::abs(v.distance(v.duration)-o.previewMeters(tac,sprint)*SlideOptions::unitsPerMeter)<.001);
        if(!high||(automatic&&!fast))CHECK(std::abs(v.targetArea-v.wanted)<.001);
        if(v.targetArea<v.wanted-.001)CHECK(o.adjusted(tac,sprint));
        if(high&&fast&&!automatic)CHECK(o.adjusted(tac,sprint)&&v.targetArea<v.wanted);
    }
    SlideOptions o;o.independentLook=false;
    SlideCurve v;v.start(o,false,470.f,pi-.05f);
    for(int i=0;i<80;++i)v.steer(o,-pi+1.f,.02f,true);
    CHECK(wrap(v.direction-v.entry)>.2f&&wrap(v.direction-v.entry)<=o.steerLimit*pi/180+.0001f);
    o.scaleSprint=o.scaleTactical=false;
    CHECK(o.peak(false,470)==600&&o.peak(true,560)==720);
    CHECK(o.peak(false,nanf32)==600);
    for(float ap:{0.f,1.f,3.f}){
        Trial t;t.cfg.slide.apScale=ap;t.cfg.slide.autoTime=true;t.s.speed.ordinarySprint=470;
        t.certified();t.enter();t.write();
        const int time=t.s.slide.totalMs;
        CHECK(time==t.cfg.slide.spanMs(false,470));
        t.cfg.slide.applyPreset(0);t.cfg.slide.apScale=2;
        auto x=t.tick(false,1);CHECK(x.totalMs==time&&x.debit==20*ap);
        t.write();x=t.tick(false,1);
        CHECK(t.settlements==(ap>0?1u:0u)&&x.debit==0&&t.spent==20*ap);
    }
}
static void entryCurve(){
    for(int ms:{100,280,500})for(int shape:{0,1,2})for(int rate:{60,120,165}){
        Trial t;
        auto& o=t.cfg.slide;
        o.entryMs=ms;o.entryCurve=shape;
        t.s.gameDt=.85f/rate;t.s.dt=1.f/rate;
        t.request();
        auto& x=t.s.slide;
        CHECK(x.entryMs==ms&&x.anticipationMs==std::min(70,ms/2));
        CHECK(x.entryCommand>0&&x.entryCommand<1&&std::abs(x.entryFade-ms*.0007f)<.00001f);
        CHECK(SlideEntry::target(x,0)==0&&SlideEntry::target(x,float(ms))==1);
        // A successful private REAL preparation and an ON with a false
        // return followed by a verified mask rise, as observed on E5d.
        x.entryArmed=x.sent=true;x.accepted=0;
        t.tick(false,0);
        CHECK(x.entryArmed&&!x.dispatch&&!std::isfinite(x.entryCommand));
        float last=0;
        for(int i=0;i<int(ms*.001*rate/.85)+5;++i){
            t.tick(false,1,0);
            CHECK(!x.dispatch&&x.entryArmed&&x.entryTarget>=last-1e-5f&&x.entryTarget<=1);
            CHECK(std::abs(x.entryClockMs-i*850.f/rate)<.001f);
            last=x.entryTarget;
            if(x.entryDone)CHECK(!std::isfinite(x.entryCommand));
            else{
                CHECK(x.entryCommand>=.06f&&x.entryCommand<=1);
                if(x.entryCommand==1.f)x.entryDone=true;
            }
            if(i==1){
                auto changed=t.s;
                ++changed.frame;changed.slide={};auto& y=changed.slide;
                y.lower=y.reserve=true;y.mask=1;y.id=x.id+1;y.animation="WOFLower";y.state="Sliding";
                SlideEntry::plan(changed,t.s,true,o);
                CHECK(!y.entryArmed&&!std::isfinite(y.entryCommand));
                y.id=x.id;changed.clock.root++;
                SlideEntry::plan(changed,t.s,true,o);
                CHECK(!y.entryArmed&&!std::isfinite(y.entryCommand));
            }
        }
        CHECK(x.entryDone&&last==1.f&&!x.write&&t.settlements==0);
    }
    Trial original;
    original.cfg.slide.smoothEntry=false;
    original.request();
    CHECK(original.s.slide.entryCurve==-1&&original.s.slide.entryCommand==1&&
          original.s.slide.entryFade==.12f);
    Trial interrupted;
    interrupted.request();
    auto& x=interrupted.s.slide;
    x.entryArmed=x.sent=true;x.accepted=1;
    interrupted.tick(false,0);
    for(int i=0;i<17;++i)interrupted.tick(false,1,0);
    CHECK(x.entryArmed&&!x.dispatch&&x.entryCommand==1&&x.entryClockMs>=300);
}
static void gameplayRegression(){
    // 3524 was a genuine unpowered standstill, completed at 3638.
    Trial w;
    w.enter();w.s.upper.comZ=15;w.s.upper.comForward=53;
    w.s.sprint=false;w.s.buttons=0;w.s.move={};
    for(int i=0;i<105&&!w.s.slide.off;++i)w.tick(false,1,0);
    w.tick(false,0,0);
    CHECK(w.c.clip.player&&w.c.proof&&!w.settlements);
    for(int i=0;i<25;++i)w.tick(false,0,0);
    for(int k=0;k<8;++k){
        auto q=w;
        q.s.dt=.5255253f;q.s.gameDt=.14110f;q.same=false;q.s.stop=Stop::cell;
        if(k==1)++q.s.cell;
        if(k==2)++q.s.clock.root;
        if(k==3)++q.graph;
        if(k==4)++q.s.form;
        if(k==5)++q.s.revision;
        if(k==6)++q.s.clock.loaded;
        if(k==7)q.s.camera=0;
        q.tick();CHECK(!q.c.proof&&!q.s.slide.authorized);
        q.same=true;q.s.stop=Stop::ok;q.s.dt=.02f/.85f;q.s.gameDt=.02f;q.s.camera=8;
        // No held input with 8 units of displacement per step could be a
        // foreign push. Stationary recovery requires actual stillness.
        for(int i=0;i<15;++i){q.tick();CHECK(!q.c.proof&&!q.s.slide.authorized);}
        for(int i=0;i<9;++i){q.tick(false,0,0);CHECK(!q.c.proof&&!q.s.slide.authorized);}
        q.s.external=Yield::traversal;q.tick();q.s.external=Yield::none;
        for(int i=0;i<9;++i){q.tick(false,0,0);CHECK(!q.c.proof);}
        for(int i=0;i<5;++i)q.tick(false,0,0);
        CHECK(q.c.proof==(k<2)&&!q.settlements);
        if(k>=2)continue;
        q.s.sprint=true;q.s.buttons=17;q.s.move=resolve(0,1,q.s.yaw);
        q.tick();q.enter();CHECK(q.s.slide.authorized);q.write();
        q.tick(false,1);CHECK(q.settlements==1);
    }
    Trial clean;
    for(int i=0;i<60;++i){clean.s.sprint=false;clean.tick();}
    CHECK(!clean.c.proof);
    Trial resumed;
    resumed.certified();resumed.enter();
    auto old=resumed.s;
    old.e4.graphAvailable=1;old.slide.entryArmed=old.slide.rising=old.slide.foreground=true;
    old.slide.state="Braking";old.buttons=1;old.sprint=false;
    auto s=old;++s.frame;s.time+=.018;s.sprint=s.toggled=true;s.buttons=49;
    PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=s.player;
    CHECK(slideResumePress(s,old,pre,true,true));
    s.stop=Stop::combat;s.guard="combatCooldown";
    CHECK(slideResumePress(s,old,pre,true,true));
    // E5g f1658. Shift rose during the glide after contact and before exit.
    old.slide.rising=false;old.slide.state="Sliding";old.slide.elapsed=.9163f;
    old.slide.contact=false;CHECK(!slideResumePress(s,old,pre,true,true));
    old.slide.contact=true;CHECK(slideResumePress(s,old,pre,true,true));
    old.slide.elapsed=.25f;CHECK(!slideResumePress(s,old,pre,true,true));
    old.slide.elapsed=.9163f;old.slide.off=true;CHECK(!slideResumePress(s,old,pre,true,true));
    old.slide.off=false;old.slide.state="Recovering";CHECK(!slideResumePress(s,old,pre,true,true));
    old.slide.state="Braking";CHECK(slideResumePress(s,old,pre,true,true));
    CHECK(!slideResumePress(s,old,pre,true,false));
    s.e4.primary=true;CHECK(!slideResumePress(s,old,pre,true,true));s.e4.primary=false;
    s.gun=4;CHECK(!slideResumePress(s,old,pre,true,true));s.gun=5;
    s.vanilla=true;CHECK(!slideResumePress(s,old,pre,true,true));s.vanilla=false;
    pre.pending=1;CHECK(!slideResumePress(s,old,pre,true,true));
    auto before=resumed.s;
    resumed.s.cell++;resumed.s.stop=Stop::cell;resumed.s.slide={};
    resumed.s.slide.safeGround=true;resumed.s.slide.mask=1;
    ++resumed.s.frame;resumed.s.time+=.018;
    resumed.c.update(resumed.s,before,resumed.last,resumed.cfg,resumed.graph,false,true,false,true,true,
        [](float){CHECK(false);return 0.f;});
    CHECK(!resumed.s.slide.authorized&&!resumed.s.slide.dispatch&&equal(resumed.s.slide.cancel,"cellBoundary"));
    resumed.s.slide.idle=0; // main-loop observation after publication
    resumed.s.stop=Stop::ok;resumed.tick(false,1);
    CHECK(resumed.s.slide.off&&!resumed.s.slide.authorized);
    Trial jump;
    jump.certified();jump.enter();jump.s.jumpEdge=true;jump.tick(false,1);
    jump.s.jumpEdge=false;jump.s.ground=0;jump.tick(false,1);CHECK(!jump.s.slide.dispatch);
    jump.s.ground=1;jump.tick(false,1);CHECK(jump.s.slide.off&&!jump.s.slide.authorized&&!jump.settlements);
}
static void extendedTimeline(){
    gameplayRegression();
    SlideSample phase{};phase.exitMs=320;
    CHECK(!phase.inertial);
    phase.inertial=true; // E5g default after configuration of an active layer
    CHECK(SlideEntry::rise(phase,0)==0&&SlideEntry::rise(phase,1)==1);
    CHECK(SlideEntry::rise(phase,.375f)<.375f);
    for(int i=1;i<=1000;++i){
        const float d=SlideEntry::rise(phase,i*.001f)-SlideEntry::rise(phase,(i-1)*.001f);
        CHECK(d>=-1e-7f&&d<.00136f);
        SlideSample legacy=phase;legacy.inertial=false;
        const float oldStep=SlideEntry::rise(legacy,i*.001f)-SlideEntry::rise(legacy,(i-1)*.001f);
        CHECK(oldStep>=-1e-7f&&oldStep<.0021f);
    }
    for(int fps:{60,120,165})for(bool tac:{false,true})for(int range:{-1,0,1}){
        Trial t;
        auto& o=t.cfg.slide;
        if(range){
            o.entryMs=range<0?100:500;
            o.glideMs=o.tacGlideMs=range<0?300:2000;
            o.exitMs=range<0?100:600;
        }
        t.s.tactical.active=tac;t.s.dt=1.f/fps;t.s.gameDt=.85f/fps;
        t.certified();t.request();auto& x=t.s.slide;
        const int total=range==0?(tac?1800:1550):range<0?500:3100;
        CHECK(x.totalMs==total&&x.entryMs+x.glideMs+x.exitMs==total);
        CHECK(std::abs(x.clipRate*total-95000.f/60)<.001f);
        CHECK(x.timer>total*.001f&&x.timer<3.2f);
        x.entryArmed=x.sent=true;x.accepted=0;
        t.tick(false,0);
        int rising=0,glide=0;
        float prior=1;
        for(int i=0;i<650;++i){
            t.tick(false,1,400*t.s.gameDt);
            if(equal(x.state,"Cancelling"))break;
            CHECK(!x.dispatch&&x.authorized&&x.entryArmed);
            CHECK(std::abs(x.elapsed-i*.85/fps)<.00001);
            if(x.rising){
                CHECK(equal(x.poseStage,"Exit")&&x.entryCommand<=prior+.00001f&&x.entryCommand>=.0099f);
                ++rising;prior=x.entryCommand;
            }else if(equal(x.poseStage,"Glide"))++glide;
            else CHECK(equal(x.poseStage,"Entry"));
            if(!x.rising&&x.entryCommand==1)x.entryDone=true;
            t.write();
            if(x.rising){t.s.gun=4;t.s.pose.graph=4;t.s.stop=Stop::combat;}
        }
        CHECK(glide>0&&rising>0&&prior<.04f);
        CHECK(equal(x.cancel,"duration")&&!x.dispatch&&!x.authorized&&t.settlements==1);
        CHECK(x.elapsed>=total*.001-.00001&&x.elapsed<=total*.001+t.s.gameDt+.00001);
        CHECK(t.s.gun==4&&t.s.pose.graph==4);
        t.tick(false,0);
        CHECK(!t.c.owned()&&t.s.gun==4&&t.s.pose.graph==4);
    }
}
static void soundEnvelope(){
    Trial t;
    SlideFeedback feedback;
    auto& s=t.s;
    auto& x=s.slide;
    x.id=99;x.lower=x.reserve=x.foreground=true;x.mask=0;x.idle=0;
    x.actual=500;x.state="Entering";
    auto old=s;
    auto sample=[&](double dt=.02){
        ++s.frame;s.time+=dt;
        x.graphEnter=x.graphExit=false;
        const auto mix=feedback.update(s,old,true,t.cfg,15);old=s;return mix;
    };
    CHECK(!sample().session);
    x.mask=1;x.animation="WOFLower";x.state="Sliding";
    CHECK(!sample().session&&x.graphEnter);
    x.write=true;
    CHECK(!sample().session);
    x.entryArmed=true;x.entryCurve=1;
    s.upper.comZ=30;s.upper.comForward=40;
    CHECK(!sample().session);
    auto gear=sample();CHECK(gear.gear>0&&!gear.hit&&!gear.friction&&!x.contact);
    s.upper.comZ=15;s.upper.comForward=75;
    CHECK(!sample().hit);
    auto m=sample();
    CHECK(m.session==99&&m.hit>0&&m.friction>0&&m.gear>0&&!m.exitGain);
    CHECK(x.deltaMs>0&&x.physicalElapsed>0);
    for(int i=0;i<10;++i)m=sample();
    const auto v=m.friction;
    s.gun=4;s.pose.graph=4;s.stop=Stop::combat;x.actual=100;
    CHECK(sample().friction<v);
    x.state="Cancelling";x.cancel="duration";sample();
    CHECK(sample(.06).friction<v*.6f);
    x.mask=0;x.exit="duration";x.write=false;
    m=sample(.07);
    CHECK(!m.hit&&!m.friction&&m.exitGain>0&&x.graphExit&&equal(x.resume,"Reload"));
    x.id=0;
    CHECK(!sample(.7).session&&x.combatSession==99);
    s.stop=Stop::menu;
    CHECK(!sample().session&&!feedback.id);
}
// Input is a projection of real E5c rows. Omitted pointers are represented by
// stable nonzero fixture identities. This exercises decisions, never an audio device.
static int replayContact(){
    Trial fixture;
    SlideFeedback feedback;
    Snapshot old{};
    uint64_t id,frame;
    double ms,dt;
    int mask,idle,driven,sync,known,off,occupied,valid;
    float z,forward,speed;
    while(std::cin>>id>>frame>>ms>>dt>>mask>>idle>>driven>>sync>>known>>off>>occupied>>valid>>z>>forward>>speed){
        auto s=fixture.s;
        s.frame=frame;s.time=ms/1000;s.gameDt=float(dt);
        s.e4.sync=sync;s.e4.driven=driven;s.upper.comZ=z;s.upper.comForward=forward;
        auto& x=s.slide;
        x.id=id;x.mask=mask;x.idle=idle;x.actual=speed;x.foreground=valid!=0;
        x.lower=x.reserve=true;x.off=x.sent=off!=0;
        if(known)x.animation="WOFLower";
        if(occupied)x.state="Cancelling";
        const auto mix=feedback.update(s,old,id==old.slide.id&&old.frame+1==frame,fixture.cfg,3);
        if(mix.session)std::cout<<id<<' '<<frame<<' '<<mix.hit<<' '<<mix.friction<<'\n';
        old=s;
    }
    return std::cin.eof()?0:2;
}
// Redirect an E5h transitions.csv to stdin. Writable rows store the FINAL
// angle, so their incoming heading is an estimate from the engine rays. Denied
// rows (notably 4153) retain the real input angle. Identity addresses are
// fixtures. Replay individual filter decisions, never extrapolate a new run.
static int replaySlideFilter(){
    std::string line;
    std::map<std::string,size_t> columns;
    std::vector<std::string> row;
    auto number=[&](const char* name){return std::stof(row.at(columns.at(name)));};
    auto integer=[&](const char* name){return std::stoull(row.at(columns.at(name)));};
    Trial t;
    Snapshot old;
    Result last;
    unsigned total=0,actual=0,kept=0,restored=0,inferred=0;
    while(std::getline(std::cin,line)){
        row.clear();
        for(size_t start=0;;){
            const size_t comma=line.find(',',start);
            row.push_back(line.substr(start,comma-start));
            if(comma==std::string::npos)break;
            start=comma+1;
        }
        if(columns.empty()){
            for(size_t i=0;i<row.size();++i)columns[row[i]]=i;
            continue;
        }
        if(row.size()!=columns.size())return 2;
        if(row[columns.at("slideAuthorized")]!="1")continue;
        auto s=t.s;
        s.frame=integer("frame");s.actor=number("actorYaw");
        s.gameDt=number("simulationDeltaTime");s.clock.dampen=number("dampenTime");
        s.clock.damperReference=number("damperReference");s.clock.damperForm=U(integer("damperForm"));
        s.e4.driven=s.graphDriven=int(integer("slideGraphDriven"));
        if(integer("externalMovementActive"))s.stop=Stop::external;
        auto& x=s.slide;
        x.id=integer("slideSessionID");x.authorized=x.reserve=x.lower=true;
        x.mask=int(integer("slideMaskActive"));x.idle=int(integer("slideIdleObserved"));
        x.proof=integer("slideMotionProof")!=0;x.safeGround=integer("slideSafeGround")!=0;
        x.requested=number("slideRequestedSpeed");
        linkSlideReceipt(s,old,last);
        Result r;
        auto& e=r.evidence;
        e.index=integer("filterCallIndex");e.update=integer("movementUpdateID");
        e.calls=U(integer("filterCallsThisUpdate"));e.earlyCalls=U(integer("earlyCallsThisUpdate"));
        e.movementDt=number("movementDeltaMs")*.001f;e.previousAngle=number("enginePreviousLocalRad");
        e.rawLocal=number("rawLocalRad");r.previousSpeed=number("enginePreviousSpeed");
        r.controllerSpeed=number("controllerSpeed");
        const float input=number("filterInputSpeed");
        float local=number("filterLocalRad");
        const bool written=integer("slideWrite")!=0;
        if(written&&input>1.05f*r.controllerSpeed+.001f){
            ++inferred;
            const auto a=axis(e.previousAngle),b=axis(e.rawLocal);
            const float px=a.x*r.previousSpeed,py=a.y*r.previousSpeed;
            const float dx=b.x*r.controllerSpeed-px,dy=b.y*r.controllerSpeed-py;
            const float len=std::hypot(dx,dy);
            const float change=std::max(r.previousSpeed,s.clock.damperReference)/s.clock.dampen*e.movementDt;
            local=len>change?std::atan2(px+dx*change/len,py+dy*change/len):e.previousAngle;
        }
        const bool accepted=slideFilterOwned(s,r,input,local);
        ++total;
        if(written){++actual;kept+=unsigned(accepted);}
        else restored+=unsigned(accepted);
        if(accepted!=written)std::cout<<"frame="<<s.frame<<" written="<<written<<" replay="<<accepted
           <<" error="<<e.vectorError<<" confidence="<<e.confidence<<'\n';
        if(written){
            r.seen=x.write=true;x.owner="WOF";
            r.after=number("filterOutputSpeed");r.local=number("filterLocalRad");
            x.world=wrap(r.local+s.actor);
        }
        old=s;last=r;
    }
    std::cout<<"authorized="<<total<<" writesRetained="<<kept<<"/"<<actual
             <<" residualHeadingsInferred="<<inferred<<" deniedNowAccepted="<<restored<<'\n';
    return std::cin.eof()&&total&&actual==kept?0:1;
}
// This is a command trace for comparing curves, not a skeleton or Havok replay.
static int entryModel(){
    std::cout<<"curve,fps,frame,simulationMs,wallMs,target,nominalLayerGain,targetDelta\n";
    for(int curve:{-1,0,1,2})for(int hz:{60,120,165}){
        SlideSample x;x.id=1;x.lower=true;
        SlideOptions o;o.entryCurve=curve;o.smoothEntry=curve>=0;
        SlideEntry::configure(x,o);
        float last=0;
        for(int i=0;i<=1+hz*x.entryMs/850;++i){
            const float ms=i*850.f/hz, y=SlideEntry::target(x,ms);
            std::cout<<SlideEntry::label(curve)<<','<<hz<<','<<i<<','<<ms<<','<<i*1000.f/hz<<','
                     <<y<<','<<SlideEntry::gain(x,ms)<<','<<y-last<<'\n';
            last=y;
        }
    }
    return 0;
}
// Offline replay only. Engine object identities are stable non-zero fixtures
// within the captured session. Do not infer an event receipt or a mask drop.
static int replay62a(){
    Trial f;std::string kind;
    int n=0;
    while(std::cin>>kind){
        auto s=f.s;
        s.e4.graphAvailable=1;s.e4.token.generation=3;
        auto& x=s.slide;
        x.id=123;x.foreground=x.reserve=x.lower=x.safeGround=true;
        x.idle=0;x.entryArmed=true;x.mask=1;
        if(kind=="shift"){
            double dt;U prior,buttons;
            int contact,rising,armed,write,authorized,proof,pending,after;
            std::cin>>s.frame>>dt>>prior>>buttons>>contact>>rising>>armed>>write>>
                authorized>>proof>>pending>>after>>x.elapsed;
            auto map=[](Snapshot& v,U b){
                v.buttons=b;v.sprint=(b&16)!=0;
                const auto a=mappedAxes(b);
                v.forward=a.y;v.right=a.x;v.move=resolve(a.x,a.y,v.yaw);
            };
            map(s,prior);x.state="Braking";x.contact=contact;x.rising=rising;
            x.entryArmed=armed;x.authorized=authorized;x.write=write;x.proof=proof;
            auto next=s;map(next,buttons);++next.frame;next.time+=dt;next.toggled=after;
            PressCheck pre;pre.wrapped=true;pre.player=s.player;pre.pending=pending;
            const bool result=slideResumePress(next,s,pre,true,true);
            std::cout<<kind<<' '<<next.frame<<" withdraw="<<result<<'\n';
            CHECK(result);
        }else if(kind=="handoff"){
            int actor,graph;
            std::cin>>s.frame>>actor>>graph>>s.e4.token.firstStop;
            s.vanilla=actor;s.e4.sprinting=graph;x.mask=0;
            auto& t=s.e4.token;t.id=11;t.pending=t.proof=t.watchArmed=true;
            auto next=s;++next.frame;next.vanilla=false;next.e4.sprinting=0;
            bool result=SlideController::fallingWatch(next,s);
            std::cout<<kind<<' '<<next.frame<<" earlyCandidate="<<result<<'\n';
            CHECK(result);
        }else if(kind=="cleanup"){
            uint64_t reappear;double gap,delay;
            std::cin>>s.frame>>x.id>>gap>>reappear>>delay;
            auto& controller=f.c;
            controller={};controller.id=x.id;controller.started=controller.observed=true;
            controller.player=s.player;controller.cell=s.cell;controller.root=s.clock.root;
            controller.form=s.form;controller.revision=s.revision;
            controller.manager=s.clock.manager;controller.mode=SlideMode::LowerBody;
            auto gapRow=s;++gapRow.frame;gapRow.time+=gap;gapRow.slide={};
            controller.retireMask(s,gapRow);CHECK(controller.cleanup.id==x.id);
            auto restored=s;restored.time=gapRow.time+delay;restored.frame=reappear;
            restored.slide={};restored.slide.mask=1;restored.slide.safeGround=true;
            CHECK(controller.cleanupTick(restored,gapRow,f.graph,false,true,true,true));
            CHECK(!restored.slide.dispatch);restored.slide.idle=0;
            auto second=restored;second.time+=.018;++second.frame;second.slide={};
            second.slide.mask=1;second.slide.safeGround=true;
            CHECK(controller.cleanupTick(second,restored,f.graph,true,true,true,true));
            CHECK(second.slide.off&&second.slide.dispatch&&!second.slide.authorized);
            std::cout<<kind<<' '<<reappear<<" conditionalOff="<<second.frame<<'\n';
        }else return 2;
        ++n;
    }
    return n>0&&std::cin.eof()?0:2;
}
static void transfer62a(){
    // 29924 F4310 FR->FR and F5372 FL->F failed the old strict F->F check.
    // Reconstruct each mapped edge using a previously verified WOF write.
    for(int i=0;i<8;++i)for(int j=0;j<8;++j){
        Trial t;t.certified();t.enter();t.write();
        auto old=t.s;
        old.e4.graphAvailable=1;old.slide.foreground=old.slide.entryArmed=old.slide.proof=true;
        old.slide.state="Braking";old.slide.rising=false;old.slide.elapsed=1.55f;
        old.sprint=false;old.buttons=keys[i];
        auto a=mappedAxes(old.buttons);old.forward=a.y;old.right=a.x;old.move=resolve(a.x,a.y,old.yaw);
        auto s=old;++s.frame;s.time+=.016;s.buttons=48|keys[j];s.sprint=s.toggled=true;
        auto b=mappedAxes(s.buttons);s.forward=b.y;s.right=b.x;s.move=resolve(b.x,b.y,s.yaw);
        PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=s.player;
        CHECK(slideResumePress(s,old,pre,true,true));
        auto other=s;other.external=Yield::traversal;
        CHECK(!slideResumePress(other,old,pre,true,true));
        other=s;other.e4.primary=true;CHECK(!slideResumePress(other,old,pre,true,true));
        other=s;other.gun=4;CHECK(!slideResumePress(other,old,pre,true,true));
        other=s;other.e4.sprinting=1;CHECK(!slideResumePress(other,old,pre,true,true));
        other=s;other.buttons=48;CHECK(!slideResumePress(other,old,pre,true,true));
        old.slide.write=false;CHECK(!slideResumePress(s,old,pre,true,true));
    }
    Trial hand;hand.s.vanilla=true;hand.s.e4.sprinting=1;hand.s.e4.graphAvailable=1;
    auto& token=hand.s.e4.token;
    token.proof=token.watchArmed=token.pending=true;token.id=21;token.generation=5;token.firstStop=50;
    CHECK(!hand.tick(true).dispatch);
    auto delayed=hand;
    for(int i=0;i<23;++i)CHECK(!delayed.tick().dispatch);
    CHECK(!delayed.c.owned());
    auto cancel=hand;cancel.tick();CHECK(!cancel.tick(true).dispatch&&!cancel.c.owned());
    auto actor=hand;actor.s.e4.sprinting=0;CHECK(!actor.tick().dispatch);
    auto changed=hand;++changed.s.e4.token.id;CHECK(!changed.tick().dispatch&&!changed.c.owned());
    const auto previous=hand.s;auto& now=hand.s;
    now.vanilla=false;now.e4.sprinting=0;++now.frame;now.time+=.017;
    now.slide={};now.slide.mask=0;now.slide.safeGround=true;
    hand.c.update(now,previous,hand.last,hand.cfg,hand.graph,true,true,false,true,true,[](float){return 0.f;});
    CHECK(now.slide.watchOverlap==21&&now.slide.dispatch&&!now.slide.authorized);
    Trial immediate;immediate.s.e4.graphAvailable=1;
    auto en=immediate.tick(true);CHECK(en.dispatch&&!en.authorized);
    for(double gap:{5.228,4.370}){
        Trial t;t.s.e4.token.generation=3;t.s.e4.graphAvailable=1;t.enter();
        t.s.slide.entryArmed=true;
        const auto id=t.c.id;
        t.same=false;t.s.dt=float(gap);t.s.gameDt=.01f;t.s.stop=Stop::otherCamera;
        auto interrupted=t.tick(false,-1);
        CHECK(interrupted.cleanupID==id&&!interrupted.dispatch&&!interrupted.authorized);
        t.s.dt=.02f;t.s.gameDt=.017f;
        for(int i=0;i<4;++i){
            auto gone=t;gone.focus=false;
            if(i==1)++gone.s.clock.root;
            if(i==2)gone.s.e4.driven=1;
            if(i==3)gone.s.dt=9.f;
            auto x=gone.tick(false,i==0?0:-1);
            CHECK(!x.authorized&&!x.dispatch&&!gone.c.cleanup.id);
            gone.s=t.s;gone.focus=true;gone.same=true;gone.s.stop=Stop::ok;
            CHECK(!gone.tick(false,1).off&&!gone.tick(false,1).off);
        }
        for(int k=0;k<80;++k){
            auto hidden=t.tick(false,-1);
            CHECK(!hidden.authorized&&!hidden.dispatch&&!hidden.debit&&hidden.cleanupID==id);
        }
        t.s.stop=Stop::cell;
        CHECK(!t.tick(false,1).dispatch&&equal(t.s.slide.state,"Cleanup"));
        t.same=true;t.s.stop=Stop::ok;
        for(int k=0;k<9;++k){
            auto q=t;
            switch(k){
                case 0:++q.s.clock.loaded;break;case 1:++q.graph;break;case 2:++q.s.form;break;
                case 3:++q.s.e4.token.generation;break;case 4:++q.c.id;break;
                case 5:++q.s.clock.root;break;case 6:q.s.external=Yield::traversal;break;
                case 7:q.s.e4.primary=true;break;case 8:q.s.gun=4;break;
            }
            auto r=q.tick(false,1);CHECK(!r.dispatch&&!r.authorized&&!r.debit);
        }
        auto off=t.tick(false,1);
        CHECK(off.id==id&&off.cleanupID==id&&off.dispatch&&off.off&&!off.authorized&&!off.debit);
        auto fail=t;fail.s.slide.sent=true;fail.s.slide.accepted=0;
        int retries=0;
        for(int k=0;k<42;++k)retries+=fail.tick(false,1).off;
        CHECK(retries==1);
        t.s.slide.sent=true;t.s.slide.accepted=1;
        for(int k=0;k<18;++k)CHECK(!t.tick(false,1).dispatch);
        CHECK(!t.tick(false,0).reserve&&!t.c.cleanup.id&&!t.settlements);
    }
}
// Native evidence replay. Addresses and the controller fixture are NOT
// reconstructed engine objects. The input rows contain only observed values.
static int replay63(){
    Trial fixture;
    SlideWitness path;
    uint64_t id=0,next=0;
    unsigned count=0;
    auto report=[&]{
        if(!id)return;
        std::cout<<id<<" "<<path.reason<<" "<<path.verified()<<" "
                 <<path.credit.seconds+path.total.time<<" "
                 <<path.credit.windows+path.blocks<<" "<<count<<"\n";
    };
    while(std::cin>>next){
        if(next!=id){report();path={};count=0;id=next;}
        auto s=fixture.s,old=s;
        int dir=0,priorDir=0;
        std::string guard;
        Result r{};
        auto& e=r.evidence;
        if(!(std::cin>>old.time>>s.time>>old.gameDt>>s.gameDt>>old.actor>>old.yaw>>priorDir>>dir
             >>old.pos.x>>old.pos.y>>old.pos.z>>s.pos.x>>s.pos.y>>s.pos.z>>s.gun>>s.pose.graph
             >>s.secondaryHeld>>s.otherCombatHeld>>s.e4.primary>>s.requested>>s.toggled>>s.vanilla
             >>s.e4.driven>>s.e4.sprinting>>s.e4.sync>>old.ap>>s.ap>>old.slide.safeGround>>s.slide.safeGround
             >>old.slide.write>>old.slide.authorized>>old.slide.debit>>r.applied>>r.unifiedWrite
             >>e.update>>e.index>>e.earlyCalls>>e.calls>>r.after>>r.filterSpeed>>r.local>>r.controllerSpeed
             >>e.rawLocal>>e.movementDt>>e.previousAngle>>r.previousSpeed>>old.clock.damperReference
             >>old.clock.dampen>>old.clock.damperForm>>guard))return 2;
        r.seen=e.calls!=0;
        s.move.dir=Dir(dir);old.move.dir=Dir(priorDir);
        old.move.angle=wrap(old.yaw+priorDir*pi/4);
        s.guard=guard.c_str();
        if(guard=="aim"||guard=="combatCooldown")s.stop=Stop::combat;
        if(guard=="zoomAnimationADS")s.stop=Stop::otherCamera;
        path.sample(s,old,r,guard=="slideExclusive");
        ++count;
    }
    report();return id&&std::cin.eof()?0:1;
}

static void segmented63(){
    // Staggered actor/graph release still requires a same-owner late receipt.
    for(bool actorFirst:{false,true}){
        Trial t;t.s.e4.graphAvailable=1;
        auto& a=t.s.e4.token;
        a.watchArmed=a.proof=a.pending=true;a.generation=3;a.id=42;
        t.s.time=1.;a.firstStop=900;
        if(actorFirst){a.actorOff=950;t.s.e4.sprinting=1;}
        else{a.graphOff=950;t.s.vanilla=true;}
        t.s.slide.lower=t.s.slide.reserve=true;t.s.slide.id=7;
        auto current=t.s;current.vanilla=false;current.e4.sprinting=0;
        CHECK(SlideController::fallingWatch(current,t.s));
        current.vanilla=true;CHECK(!SlideController::fallingWatch(current,t.s));
        current.vanilla=false;current.e4.sprinting=1;CHECK(!SlideController::fallingWatch(current,t.s));
        current.e4.sprinting=0;
        for(int i=0;i<6;++i){
            auto bad=t.s;
            if(i==0)bad.e4.token.extraStops=1;
            if(i==1)bad.e4.token.actorOff=bad.e4.token.graphOff=800;
            if(i==2)bad.e4.token.actorOff=bad.e4.token.graphOff=1100;
            if(i==3)bad.e4.token.stopCancelled=true;
            if(i==4)bad.e4.token.generation++;
            if(i==5)bad.slide.id++;
            CHECK(!SlideController::fallingWatch(current,bad));
        }
    }
    // Early turns discard only their short, incomplete block. ADS earns no
    // samples. A complete recovery window is mandatory after zoom clears.
    for(int turn:{4,36}){
        Trial t;t.s.yaw=t.s.actor=0;t.s.move.angle=0;
        SlideWitness w{};
        auto& r=t.last;r={};r.seen=true;r.after=r.filterSpeed=r.controllerSpeed=337.25f;
        r.evidence.calls=r.evidence.earlyCalls=1;
        for(int frame=1;frame<=100;++frame){
            auto& s=t.s;
            const auto old=t.s;
            s.time+=.02;
            r.evidence.index=r.evidence.update=frame;
            r.local=r.evidence.rawLocal=old.move.angle;
            s.pos.x+=axis(old.move.angle).x*.02f*r.after;s.pos.y+=axis(old.move.angle).y*.02f*r.after;
            if(frame==turn){s.move.dir=FR;s.move.angle=pi/4;}
            if(frame==64){s.secondaryHeld=true;s.stop=Stop::combat;s.guard="aim";s.gun=6;}
            if(frame==68){s.secondaryHeld=false;s.stop=Stop::ok;s.guard="none";s.gun=5;}
            w.sample(s,old,r,s.stop==Stop::ok);
            CHECK(!w.failed);
            if(frame>=64&&frame<80)CHECK(!w.verified());
            if(frame==turn&&turn==4)CHECK(w.credit.windows==0&&!w.verified());
            if(frame==turn&&turn==36)CHECK(w.verified());
        }
        CHECK(w.verified());
    }
    SlideOptions limited;limited.steeringMode=1;
    SlideCurve turn;turn.start(limited,false,525,0);
    for(float k:{0.f,.25f,1.f}){
        turn.direction=0;limited.steerStrength=k;turn.steer(limited,pi/2,.02f);
        CHECK(std::abs(turn.direction-std::sqrt(k)*.02f*2*pi/3)<.00001f);
    }
    // One complete native window on both sides of an exact, delayed XY
    // response. A second gap, a missing receipt or extra propulsion vetoes it.
    for(int fault=0;fault<=8;++fault){
        Trial t;t.s.yaw=t.s.actor=0;t.s.move.angle=0;t.s.gameDt=.02f;
        SlideWitness w{};
        auto& r=t.last;r={};r.seen=true;r.after=r.filterSpeed=r.controllerSpeed=r.previousSpeed=300;
        r.local=r.evidence.previousAngle=r.evidence.rawLocal=0;
        r.evidence.calls=r.evidence.earlyCalls=1;
        for(int i=1;i<=68;++i){
            auto& s=t.s;const auto old=s;
            const bool gap=i==40||(fault==6&&i==56);
            s.time+=gap?.11:.02;
            s.gameDt=gap?.0935f:.02f;
            s.pos.y+=old.gameDt*r.after;
            auto& e=r.evidence;e.index=e.update=i;e.movementDt=old.gameDt;
            if(i==40&&fault==1)e.calls=0;
            if(i==40&&fault==2)e.movementDt+=.01f;
            if(i==41&&fault==3)s.pos.y+=6;
            if(i==41&&fault==4)++e.index;
            if(i==40&&fault==5)s.time+=.1;
            if(i==41&&fault==7)s.pos.x+=4;
            if(i==41&&fault==8)s.ap=old.ap-1;
            w.sample(s,old,r,true);
            if(i==39)CHECK(w.verified());
            if(i>=40&&i<=48)CHECK(!w.verified());
        }
        CHECK(w.verified()==(fault==0));
    }
    // A prior good segment must not hide a later 7% shortfall when
    // another direction change closes the second complete native block.
    {
        SlideWitness path;
        for(int i=0;i<38;++i)path.step(.02f,300,0,0,6,0);
        path.close();CHECK(path.verified());
        for(int i=0;i<10;++i)path.step(.02f,300,pi/2,5.58f,0,0);
        CHECK(path.blocks&&!path.failed&&!path.sound());
        path.close();CHECK(path.failed&&!path.verified()&&equal(path.reason,"segmentMismatch"));
        path.close();CHECK(!path.verified());
    }
    // Explicit lock wins over stale steering and camera-follow options.
    Trial locked;locked.cfg.slide.steeringMode=0;locked.cfg.slide.steer=true;
    locked.cfg.slide.independentLook=false;locked.certified();locked.enter();
    const float entry=locked.c.curve.entry;
    for(int i=0;i<12;++i){
        locked.write();
        locked.s.yaw=wrap(locked.s.yaw+.3f);
        locked.s.move.dir=Dir((i+1)%8);locked.s.move.angle=wrap(locked.s.yaw+float(locked.s.move.dir)*pi/4);
        const auto step=locked.tick(false,1);
        CHECK(step.authorized&&step.world==entry&&locked.settlements==1);
    }

    for(float scale:{.85f,1.f})for(int fps:{30,60,90,120,144,165}){
        const float dt=scale/fps;
        for(int mode:{0,1,2}){
            SlideOptions o;o.steeringMode=mode;o.independentLook=false;o.steer=true;o.steerLimit=72;
            SlideCurve c;c.start(o,false,525,pi-.01f);
            for(int k=0;k<fps;++k){
                auto before=c.direction;
                c.steer(o,0,dt,true);
                CHECK(before==c.direction);
                c.steer(o,wrap(c.entry+pi/2),dt);
                if(mode==0)CHECK(c.direction==c.entry);
                if(mode==1)CHECK(std::abs(wrap(c.direction-before))<=dt*pi/3+.00001f);
            }
            CHECK(std::abs(wrap(c.direction-c.entry)-(mode==0?0:mode==1?pi/12:pi/2))<.00001f);
        }
        for(int fault=0;fault<7;++fault){
            Trial t;
            t.cfg.slide.applyPreset(3);t.s.gameDt=dt;t.s.dt=1.f/fps;
            t.enter();t.s.upper.comZ=15;t.s.upper.comForward=68;
            auto& r=t.last;r={};r.seen=true;r.filterSpeed=r.after=r.controllerSpeed=337.25f;
            r.evidence.calls=r.evidence.earlyCalls=1;
            bool turned=false,perturbed=false;
            while(t.c.owned()&&!t.s.slide.off){
                auto& s=t.s;
                const auto old=s;
                const bool turning=!turned&&t.c.elapsed>1.20;
                r.local=r.evidence.rawLocal=turned?pi/4:0;
                r.evidence.index=r.evidence.update=s.frame;
                if(turning){s.buttons=keys[FR];s.move.dir=FR;s.move.angle=s.yaw+pi/4;turned=true;}
                const auto a=axis(old.move.angle);
                s.time+=s.dt;++s.frame;s.pos.x+=a.x*dt*r.after;s.pos.y+=a.y*dt*r.after;
                s.slide={};s.slide.mask=1;s.slide.safeGround=true;
                if(!perturbed&&turned&&!turning){
                    perturbed=true;
                    if(fault==1)++r.evidence.index;
                    if(fault==2)r.evidence.calls=2;
                    if(fault==3)r.applied=true;
                    if(fault==4)s.ap-=.1f;
                    if(fault==5)r.local+=.2f;
                    if(fault==6)s.pos.z+=5;
                }
                t.c.update(s,old,r,t.cfg,t.graph,true,true,false,true,true,[](float){return 0.f;});
                s.slide.idle=0;
                CHECK(!s.slide.authorized&&!s.slide.write);
            }
            CHECK(turned&&perturbed&&t.s.slide.off);
            t.s.slide.sent=true;t.tick(false,0,0);
            CHECK(t.c.proof==(fault==0));
        }
    }
    Trial t;
    t.s.e4.token.generation=3;t.s.clock.damperForm=1;t.s.clock.dampen=.05f;
    t.s.clock.damperReference=365;
    t.last.seen=true;t.last.evidence.calls=t.last.evidence.earlyCalls=1;
    t.last.evidence.movementDt=t.s.gameDt;
    for(int i=0;i<18;++i){
        t.last.evidence.index=t.last.evidence.update=t.s.frame;
        t.tick(false,0,t.last.after*t.s.gameDt);
        CHECK(!t.c.proof&&!t.s.slide.authorized);
    }
    CHECK(equal(t.s.slide.gate,"approachOnly"));
    auto warm=t;
    warm.c.clip={warm.s.player,warm.s.clock.loaded,warm.s.clock.root,warm.graph,warm.s.form,warm.s.revision};
    warm.certified();
    warm.c.proof=false;warm.c.approach={};
    for(int i=0;i<16;++i){
        warm.last.evidence.index=warm.last.evidence.update=warm.s.frame;
        CHECK(!warm.tick(false,0,warm.last.after*warm.s.gameDt).authorized);
    }
    CHECK(warm.c.proof&&!warm.settlements);
    warm.enter();CHECK(warm.s.slide.authorized);
    t.enter();CHECK(!t.s.slide.authorized);
    auto old=t.s;auto& x=old.slide;
    old.e4.graphAvailable=1;old.sprint=false;old.buttons=1;
    old.stop=Stop::combat;old.guard="combatCooldown";
    x.contact=x.entryArmed=x.foreground=true;x.elapsed=1.119f;
    auto& a=old.e4.token;a.pending=a.proof=a.watchArmed=true;
    a.id=x.retiredStop=7211;a.firstStop=x.stamp+5;
    a.actorOff=a.graphOff=a.firstStop+345;old.time+=1.5;
    auto s=old;s.e4.token.pending=false;s.time+=.027;s.frame++;
    s.buttons=49;s.toggled=s.sprint=true;
    PressCheck pre;pre.wrapped=true;pre.pending=0;pre.player=s.player;
    CHECK(slideResumePress(s,old,pre,true,true));
    for(int k=0;k<9;++k){
        auto bad=old;
        if(k==0)++bad.e4.token.id;
        if(k==1)bad.slide.retiredStop=0;
        if(k==2)bad.e4.token.graphOff=nanf32;
        if(k==3)bad.e4.token.extraStops=1;
        if(k==4)bad.vanilla=true;
        if(k==5)bad.e4.queued=true;
        if(k==6)bad.e4.token.stopCancelled=true;
        if(k==7)++bad.e4.token.generation;
        if(k==8)bad.e4.token.actorOff=1000*old.time;
        CHECK(!slideResumePress(s,bad,pre,true,true));
    }
    t.s.vanilla=true;t.s.e4.sprinting=1;
    t.tick(false,1);CHECK(t.c.phase==SlidePhase::Recovering);
    const auto before=t.s;
    ++t.s.cell;++t.s.frame;t.s.time+=t.s.dt;t.s.stop=Stop::cell;
    t.s.slide={};t.s.slide.mask=1;t.s.slide.safeGround=true;
    t.c.update(t.s,before,t.last,t.cfg,t.graph,false,true,false,true,true,[](float){return 0.f;});
    CHECK(t.s.slide.cleanupID==t.c.id&&t.c.cleanup.observeOnly);
    t.same=true;t.s.stop=Stop::ok;
    for(int k=0;k<17;++k){
        auto mark=t.tick(false,1);
        CHECK(mark.id&&equal(mark.state,"Cleanup")&&!mark.dispatch&&!mark.authorized&&!mark.debit);
    }
    CHECK(!t.tick(false,0).reserve&&!t.c.cleanup.id);
}
// 3956: continue the same actor only across a confirmed exterior stream.
// A cell pointer alone says nothing about world, rig, motion or mask owner.
static Trial exterior64(){
    Trial t;
    t.cfg.slide.applyPreset(3);t.cfg.slide.steeringMode=0;
    t.s.e4.graphAvailable=1;t.s.e4.token.generation=3;
    t.s.clock.damperForm=1;t.s.clock.damperReference=365;t.s.clock.dampen=.05f;
    t.certified();t.c.clip={t.s.player,t.s.clock.loaded,t.s.clock.root,t.graph,t.s.form,t.s.revision,0,0,3};
    t.enter();t.write();t.tick(false,1);t.write();
    auto& s=t.s;s.slide.worldspace=9;s.slide.actorBlockFlags=0;
    s.slide.proof=s.slide.entryArmed=true;
    auto& r=t.last;
    r={};r.seen=true;r.after=s.slide.requested;r.local=wrap(s.slide.world-s.actor);
    r.evidence.calls=r.evidence.earlyCalls=1;r.evidence.movementDt=s.gameDt;
    r.evidence.index=r.evidence.update=s.frame;
    t.c.boundary={s.frame-1,s.frame-1};
    CHECK(t.c.charged&&t.settlements==1);
    return t;
}
static void boundary64(){
    for(int fault=0;fault<=18;++fault){
        auto t=exterior64();
        auto& s=t.s;auto& r=t.last;
        auto old=s;
        ++s.cell;++s.frame;s.time+=s.dt;s.stop=Stop::cell;
        s.slide={};s.slide.mask=1;s.slide.safeGround=true;s.slide.worldspace=9;
        const auto a=axis(old.slide.world);
        s.pos.x+=a.x*r.after*s.gameDt;s.pos.y+=a.y*r.after*s.gameDt;
        switch(fault){
        case 1:s.slide.worldspace=0;break;
        case 2:++s.slide.worldspace;break;
        case 3:++s.player;break;
        case 4:++s.e4.token.generation;break;
        case 5:++s.clock.root;break;
        case 6:++s.clock.manager;break;
        case 7:++s.clock.loaded;break;
        case 8:s.time+=1;break;
        case 9:++r.evidence.index;break;
        case 10:++r.evidence.calls;break;
        case 11:s.pos.x+=100;break;
        case 12:s.e4.driven=1;break;
        case 13:s.vanilla=true;break;
        case 14:s.ap-=1;break;
        case 15:old.slide.write=false;break;
        case 16:old.slide.entryArmed=false;break;
        case 17:++s.clock.damperForm;break;
        case 18:s.camera=0;break;
        }
        t.c.update(s,old,r,t.cfg,t.graph,false,true,false,true,true,[](float){CHECK(false);return 0.f;});
        CHECK(!s.slide.debit&&!s.slide.dispatch);
        CHECK(s.slide.boundaryLinked==!fault&&s.slide.authorized==!fault);
        if(fault)continue;
        s.slide.idle=0;
        SlideEntry::plan(s,old,true,t.c.opts);
        CHECK(s.slide.entryArmed&&s.slide.world==old.slide.world);
        Result check{};
        check.controllerSpeed=240;check.previousSpeed=r.after;
        auto& e=check.evidence;
        e.index=r.evidence.index+1;e.update=r.evidence.update+1;e.calls=e.earlyCalls=1;
        e.rawLocal=0;e.previousAngle=r.local;
        CHECK(slideFilterOwned(s,check,240,0));
        ++e.update;CHECK(!slideFilterOwned(s,check,240,0));
    }
    auto emergency=exterior64();
    emergency.c.emergencyRelease();
    CHECK(!emergency.tick(false,1).authorized&&emergency.c.cleanup.id);
    CHECK(emergency.tick(false,1).off);
    emergency.s.slide.accepted=1;emergency.s.slide.sent=true;
    auto menu=emergency;
    menu.focus=false;
    CHECK(!menu.tick(false,-1).dispatch&&menu.c.cleanup.delivered);
    menu.focus=true;
    for(int i=0;i<20;++i)CHECK(!menu.tick(false,1).dispatch);
    CHECK(!menu.tick(false,0).reserve&&!menu.c.cleanup.id);
    CHECK(!emergency.tick(false,1).dispatch&&!emergency.tick(false,0).reserve);
    CHECK(emergency.settlements==1&&!emergency.c.cleanup.id);

    auto displaced=exterior64();
    displaced.s.e4.primary=true;displaced.s.stop=Stop::combat;displaced.s.gun=7;
    displaced.same=false;
    displaced.tick(false,1);CHECK(displaced.c.cleanup.id);
    displaced.same=true;++displaced.s.cell;
    CHECK(!displaced.tick(false,1).dispatch&&equal(displaced.s.slide.cleanup,"rebindRelease"));
    for(int i=0;i<20;++i)CHECK(!displaced.tick(false,1).dispatch);
    displaced.s.e4.primary=false;displaced.s.stop=Stop::ok;displaced.s.gun=5;
    auto changed=displaced;
    ++changed.s.clock.root;
    CHECK(equal(changed.tick(false,1).state,"BindingLost")&&!changed.c.cleanup.id&&!changed.s.slide.dispatch);
    CHECK(displaced.tick(false,1).off&&!displaced.s.slide.authorized);
    CHECK(!displaced.tick(false,0).reserve&&!displaced.c.cleanup.id);
    CHECK(equal(displaced.tick(true).reject,"awaitRevalidation"));
    CHECK(!displaced.c.owned());
}
// Streamed components are logged observations. Worldspace, engine handles,
// and a post-retirement idle read are *explicitly* counterfactual branches.
static int replay64(){
    std::map<uint64_t,std::pair<Snapshot,Result>> rows;
    Trial defaults;
    uint64_t frame=0;
    while(std::cin>>frame){
        auto& [s,r]=rows[frame];s=defaults.s;s.frame=frame;s.slide={};
        auto& e=r.evidence;auto& x=s.slide;
        std::string reason,guard;
        int dir=0;
        if(!(std::cin>>s.time>>s.gameDt>>s.cell>>s.e4.token.generation>>s.pos.x>>s.pos.y>>s.pos.z
            >>s.actor>>s.yaw>>dir>>s.gun>>s.weapon>>s.camera>>s.ground>>s.ap>>s.pose.graph
            >>s.e4.primary>>s.secondaryHeld>>s.otherCombatHeld>>s.vanilla>>s.toggled>>s.requested
            >>s.e4.sprinting>>s.e4.sync>>s.e4.camera>>s.e4.graphAvailable>>x.safeGround>>x.mask
            >>s.clock.damperForm>>s.clock.dampen>>s.clock.damperReference
            >>r.unifiedWrite>>r.after>>r.local>>e.update>>e.index>>e.earlyCalls>>e.calls
            >>e.movementDt>>r.controllerSpeed>>r.previousSpeed>>e.previousAngle>>e.rawLocal>>reason>>guard
            >>s.pose.request>>s.pose.held>>s.pose.pending>>s.sprint>>s.run))return 2;
        s.move=resolve(std::sin(dir*pi/4),std::cos(dir*pi/4),s.yaw);
        if(dir==None)s.move={};
        s.pose.names=s.pose.graph>=0;
        r.seen=e.calls!=0;
        if(reason=="cell")s.stop=Stop::cell;
        if(reason=="combat")s.stop=Stop::combat;
        if(guard=="zoomAnimationADS"){s.stop=Stop::otherCamera;s.guard="zoomAnimationADS";}
        // slideExclusive is applied by Main AFTER the controller runs.
        if(frame==460||frame==909){
            if(!(std::cin>>x.proof>>x.id))return 2;
            if(frame==909){
                float world=0;
                if(!(std::cin>>x.entryArmed>>x.authorized>>x.write>>x.idle>>x.actorBlockFlags
                    >>x.requested>>world>>x.elapsed))return 2;
                x.world=world*pi/180;x.owner="WOF";x.reserve=x.lower=true;
            }
        }
    }
    if(!std::cin.eof())return 2;
    for(bool streamed:{false,true})for(int target:{461,910}){
        auto t=exterior64();
        auto& c=t.c;
        auto old=rows.at(target-1).first;
        c.cell=old.cell;c.last=old.frame;c.id=old.slide.id;
        c.since=old.time-1;c.elapsed=old.slide.elapsed;c.curve.direction=c.curve.entry=old.slide.world;
        if(target==461){c.phase=SlidePhase::Idle;c.started=c.charged=c.observed=false;}
        old.slide.worldspace=streamed?9:0;
        const auto& r0=rows.at(target-2).second;
        c.boundary={r0.evidence.index,r0.evidence.update};
        auto s=rows.at(target).first;s.slide.worldspace=old.slide.worldspace;
        c.update(s,old,rows.at(target-1).second,t.cfg,t.graph,false,true,false,true,true,[](float){CHECK(false);return 0.f;});
        const auto& x=s.slide;
        CHECK(c.proof==streamed&&x.boundaryLinked==streamed);
        CHECK(x.authorized==(target==910&&streamed)&&!x.debit&&!x.dispatch);
        if(streamed&&target==910){
            auto check=rows.at(target).second;
            CHECK(slideFilterOwned(s,check,check.controllerSpeed,check.evidence.rawLocal));
        }
        std::cout<<"F"<<target<<" matchedExterior="<<streamed<<" grant="<<c.proof
                 <<" authorization="<<x.authorized<<" cleanup="<<x.cleanup<<"\n";
        if(target==461&&!streamed){
            int recovered=0;
            for(int i=462;i<=500;++i){
                const auto& before=rows.at(i-1).first;
                auto current=rows.at(i).first;
                // Held flags are not published until after controller.update.
                current.pose.held=current.pose.pending=false;
                c.update(current,before,rows.at(i-1).second,t.cfg,t.graph,true,true,false,true,true,
                         [](float){CHECK(false);return 0.f;});
                CHECK(!current.slide.authorized&&!current.slide.dispatch&&!current.slide.debit);
                if(c.proof){recovered=i;break;}
            }
            CHECK(recovered>461&&recovered<=500);
            std::cout<<"same binding, fresh rolling proof F"<<recovered<<" before next press F501\n";
        }
        if(target==461||streamed)continue;
        CHECK(c.cleanup.id==844);
        for(int slot:{-1,0}){
            auto debt=c;
            auto before=s;
            int retained=0,dispatch=0;
            for(int i=911;i<=998;++i){
                auto current=rows.at(i).first;
                auto& y=current.slide;
                debt.update(current,before,rows.at(i-1).second,t.cfg,t.graph,current.cell==before.cell,
                    true,false,true,true,[](float){CHECK(false);return 0.f;});
                CHECK(!y.authorized&&!y.debit&&!y.write);
                if(i<998){
                    CHECK(y.id==844&&y.cleanupID==844&&equal(y.state,"Cleanup"));
                    if(i>=912)++retained;
                }else CHECK(!debt.cleanup.id&&!y.reserve);
                if(y.dispatch){CHECK(y.off&&slot==0&&i==952&&current.gun==5&&!current.vanilla);++dispatch;}
                y.idle=slot;before=current; // no generated dispatch/acceptance receipt
            }
            CHECK(retained==86&&dispatch==(slot==0?1:0));
            std::cout<<"idleFixture="<<slot<<" retained="<<retained<<" offEligible="<<dispatch<<"\n";
        }
    }
    return 0;
}
#include "slide64a.h"
#include "slide65.h"
#include "slide66.h"
#include "slide66a.h"
#include "slide67.h"
#include "slide67a.h"
#include "slide_cell67b.h"
#include "slide68.h"
#include "slide_resume75.h"
#include "slide_start75.h"
int main(int argc,char** argv){
    if(argc==2&&equal(argv[1],"--replay-path68"))return replayPath68();
    if(argc==1)step68();
    if(argc==1)resume75();
    if(argc==1)startup75();
    if(argc==2&&equal(argv[1],"--replay-cell67b"))return replayCell67b();
    if(argc==1)cell67b();
    if(argc==2&&equal(argv[1],"--replay-slide67a"))return replaySlide67a();
    if(argc==1)ownership67a();
    if(argc==2&&equal(argv[1],"--replay-slide67"))return replaySlide67();
    if(argc==1)ownership67();
    if(argc==2&&equal(argv[1],"--replay-vectors-e66"))return vectors66();
    if(argc==2&&equal(argv[1],"--replay-e66"))return replay66();
    if(argc==1){ownership66();ownership66a();}
    if(argc==2&&equal(argv[1],"--replay-gait-e66a"))return replay65(true);
    if(argc==2&&equal(argv[1],"--replay-press-e66a"))return replayPress66a();
    if(argc==2&&equal(argv[1],"--replay-input-e65"))return replayInputs65();
    if(argc==2&&equal(argv[1],"--replay-e65"))return replay65();
    if(argc==1)ownership65();
    if(argc==2&&equal(argv[1],"--replay-e64a"))return replay64a();
    if(argc==1)recovery64a();
    if(argc==2&&equal(argv[1],"--replay-e64"))return replay64();
    boundary64();
    segmented63();
    if(argc==2&&equal(argv[1],"--replay-e63"))return replay63();
    transfer62a();
    if(argc==2&&equal(argv[1],"--entry-model"))return entryModel();
    if(argc==2&&equal(argv[1],"--replay-e62a"))return replay62a();
    if(argc==2&&equal(argv[1],"--replay-e5h"))return replaySlideFilter();
    if(argc==2&&equal(argv[1],"--feedback"))return replayContact();
    refinement();slideResidual62();slideFilename62();slideTuning62();entryCurve();extendedTimeline();soundEnvelope();
    kinetics();gates();inputRouting();delayedLower();referencePoseRecovery();preflight();movingPreflight();releasedWorldDirection();controlled();safeguards();
    std::cout<<"E5 offline slide checks passed\n";
}
