#include "Runtime.h"
#include "CameraRuntime.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <chrono>
#include <algorithm>
#include <cstring>

namespace wof::camera7 {
    static Command pending;
    static Receipt receipt;
    void submit(const Command& cmd) noexcept {pending=cmd;}
    Receipt latest() noexcept {return receipt;}
}
namespace {
using namespace wof;
using namespace wof::camera7;
#define VERIFY(x) do{ if(!(x)){std::fprintf(stderr,"camera proof check %d %s\n",__LINE__,#x);std::exit(1);} }while(false)
struct Record{
    int starts=0,finishes=0,cancels=0,reads=0;
    int pendingRuns=0,completeRuns=0,cancelRuns=0,stageStarts[6]{},stageEnds[6]{};
    unsigned stagePct[6]{},lastRun=0;
    void log(const char* fmt,...){
        char b[2048];
        va_list args;va_start(args,fmt);
        int n=std::vsnprintf(b,sizeof(b),fmt,args);
        va_end(args);
        VERIFY(n>0&&n<2000);
        if(std::strstr(b,"E72Compare ")){
            auto field=[&](const char* key){
                const auto* p=std::strstr(b,key);
                VERIFY(p);
                return unsigned(std::strtoul(p+std::strlen(key),nullptr,10));
            };
            const unsigned id=field(" id="),stage=field(" stage="),pct=field(" percent=");
            if(std::strstr(b," event=pending ")){
                VERIFY(stage==0&&id>lastRun);
                ++pendingRuns;lastRun=id;
            }else{
                VERIFY(id==lastRun&&id);
                if(std::strstr(b," event=complete ")){VERIFY(stage==6);++completeRuns;}
                else if(std::strstr(b," event=cancel "))++cancelRuns;
                else if(std::strstr(b," event=start ")){
                    VERIFY(stage<6);++stageStarts[stage];stagePct[stage]=pct;
                }else{
                    VERIFY(std::strstr(b," event=end ")&&stage<6&&stagePct[stage]==pct);
                    ++stageEnds[stage];
                }
            }
            return;
        }
        starts+=std::strstr(b,"event=axisStart")!=nullptr;
        finishes+=std::strstr(b,"event=complete")!=nullptr;
        cancels+=std::strstr(b,"event=cancel")!=nullptr;
        reads+=std::strstr(b,"E71Probe ")!=nullptr;
    }
};
struct Trial {
    int fps;
    unsigned epoch=4;
    Runtime runtime{};
    Options opt{};
    Snapshot s{},old{};
    Result last{};
    MotionFrame66a e6{};
    Record log{};
    explicit Trial(int rate):fps(rate){
        receipt={};pending={};
        s.frame=1;s.time=1;s.ground=1;s.camera=8;s.player=100;s.cell=22;
        s.pos={0,0,0};s.clock.root=20;s.clock.manager=14;s.clock.loaded=54;
        s.cameraPitch=s.actor=s.yaw=0;s.stop=Stop::ok;s.gun=5;s.weapon=3;
        s.graphDriven=-1;s.e4.driven=0;s.external=Yield::none;
        s.camSample.x=30;s.camSample.y=-204;s.camSample.z=55;s.camSample.worldFOV=100;
    }
    Command tick(int key=0,bool focused=true){
        s.time+=1./fps;s.gameDt=(s.time<8?1.f:.85f)/fps;++s.frame;
        runtime.command=key;
        runtime.update(s,old,last,e6,opt,epoch,focused,2560./1080,log,[&](){return s.time;},[](auto...){});
        old=s;
        return pending;
    }
};
void exercise(int fps){
    Trial t(fps);
    // The E7.1.1 dynamic rig returns to zero while standing. Studio instead
    // resumes its over-the-shoulder composition, checked separately below.
    t.opt.legacy=true;
    t.s.stop=Stop::menu;
    VERIFY(!t.tick(4).enabled);
    t.s.time+=247;
    VERIFY(!t.tick().enabled&&t.runtime.proof.waiting);
    t.s.stop=Stop::ok;
    float left=0,right=0,down=0,up=0,farY=0,nearY=0;
    bool phases[16]{};
    for(int i=0;i<20*fps;++i){
        if(i==5*fps||i==11*fps)t.s.gameDt=1.f/fps;
        auto c=t.tick();
        if(!c.proof)continue;
        VERIFY(c.enabled&&c.generation&&c.proof==1&&c.phase<=15);
        phases[c.phase]=true;
        if(c.phase<=5)VERIFY(!c.z&&!c.y);
        else if(c.phase<=10)VERIFY(!c.x&&!c.y);
        else VERIFY(!c.x&&!c.z);
        left=std::min(left,c.x);right=std::max(right,c.x);up=std::max(up,c.z);
        down=std::min(down,c.z);farY=std::min(farY,c.y);nearY=std::max(nearY,c.y);
        // A delayed synthetic read, strictly for trace matching and formatting.
        if(i%3==0){receipt.frame=c.frame;receipt.generation=c.generation;
            receipt.update++;receipt.proof=c.proof;receipt.phase=c.phase;}
    }
    for(int k=1;k<=15;++k)VERIFY(phases[k]);
    VERIFY(left==-24&&right==24&&up==18&&down==-18&&farY==-32&&nearY==24);
    VERIFY(!t.runtime.proof.busy()&&t.log.starts==3&&t.log.finishes==1&&t.log.reads>100);
    VERIFY(!pending.x&&!pending.y&&!pending.z);
    t.s.camSample.loaded=t.s.clock.loaded;t.s.camSample.root=t.s.clock.root;
    t.s.clock.loaded=t.s.clock.root=0;
    auto start=[&](){t.tick(2);for(int i=0;i<fps;++i)t.tick();VERIFY(t.runtime.proof.active);};
    start();VERIFY(!t.tick(5).enabled&&!t.runtime.proof.busy());
    start();t.s.secondaryHeld=true;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());t.s.secondaryHeld=false;
    start();++t.epoch;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());
    start();++t.s.cell;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());
    start();t.s.camera=7;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());t.s.camera=8;
    start();t.s.time+=.24;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());
    start();t.s.right=1;VERIFY(!t.tick().enabled&&!t.runtime.proof.busy());t.s.right=0;
    start();t.s.external=Yield::traversal;VERIFY(!t.tick().enabled);t.s.external=Yield::none;
    start();VERIFY(!t.tick(0,false).enabled);
    t.opt.enabled=false;VERIFY(!t.tick(4).enabled&&!t.runtime.proof.busy());
    t.opt.enabled=true;t.opt.limitZ=4;start();
    for(int j=0;j<6*fps;++j){auto c=t.tick();VERIFY(std::abs(c.z)<=4);}
    VERIFY(!t.runtime.proof.busy());
    std::printf("Proof at %d Hz: 15 phases, return, clock and interruption gates OK\n",fps);
}
void compareStudio(int fps){
    Trial t(fps);
    t.opt.preset=7;t.opt.custom=725;
    const auto settings=t.opt;
    auto& run=t.runtime.comparison;
    constexpr int expected[]{0,100,200,300,500,725};
    // Keep MCM open much longer than the full experiment, including a long
    // interval without any producer update.
    t.s.stop=Stop::menu;
    VERIFY(!t.tick(6).enabled&&run.active&&run.id==1);
    t.s.time+=900;
    for(int i=0;i<fps;++i)VERIFY(!t.tick().enabled);
    VERIFY(!run.elapsed&&!run.phase&&t.log.pendingRuns==1&&!t.log.stageStarts[0]);
    t.s.stop=Stop::ok;
    int receipts[6]{},steps=0;
    bool paused=false;
    while(run.active&&steps<32*fps){
        const auto c=t.tick();++steps;
        VERIFY(t.opt==settings&&!c.proof);
        if(!run.active)break;
        const auto phase=run.phase;
        VERIFY(phase<6);
        if(!phase)VERIFY(!c.enabled&&!t.runtime.owner.held);
        if(c.enabled){
            const auto& h=t.runtime.trace.history;
            const auto& sample=h[c.frame%h.size()];
            VERIFY(c.studio&&sample.frame==t.s.frame&&sample.generation==c.generation);
            VERIFY(sample.strength==expected[phase]&&!c.fovDelta);
            ++receipts[phase];
        }
        if(!paused&&phase==2&&run.elapsed>1.){
            const auto before=run.elapsed;
            t.s.external=Yield::traversal;
            for(int i=0;i<fps;++i)VERIFY(!t.tick().enabled);
            t.s.external=Yield::none;
            t.s.time+=27.;
            VERIFY(!t.tick().enabled&&run.active&&run.phase==phase&&run.elapsed==before);
            paused=true;
        }
    }
    VERIFY(paused&&!run.active&&std::abs(steps-30*fps)<=1);
    VERIFY(t.log.completeRuns==1&&!t.log.cancelRuns&&!receipts[0]);
    for(unsigned phase=0;phase<6;++phase){
        VERIFY(t.log.stageStarts[phase]==1&&t.log.stageEnds[phase]==1);
        VERIFY(t.log.stagePct[phase]==unsigned(expected[phase]));
        if(phase)VERIFY(receipts[phase]>=5*fps-4);
    }
    auto c=t.tick();
    const auto& h=t.runtime.trace.history;
    VERIFY(c.enabled&&c.studio&&c.x>0&&h[c.frame%h.size()].strength==500&&t.opt==settings);
    std::printf("Studio at %d Hz: six steps, menu wait, external pause and preset restore OK\n",fps);
}
void studioGates(){
    {
        Trial compare(60);
        compare.opt.composition=7;
        compare.tick();
        compare.tick(7);
        bool phases[4]{};
        for(int i=0;i<60*21;i++){
            const auto c=compare.tick();
            const auto& lab=compare.runtime.comparison;
            if(lab.active){
                VERIFY(lab.framing&&lab.phase<4);
                if(!lab.phase)VERIFY(!c.enabled);
                if(!lab.phase||c.enabled)phases[lab.phase]=true;
            }
        }
        for(bool seen:phases)VERIFY(seen);
        VERIFY(!compare.runtime.comparison.active&&pending.enabled&&compare.opt.composition==7);
    }
    Trial t(90);
    auto& rt=t.runtime;
    auto settle=[&](){
        for(int i=0;i<t.fps;++i)t.tick();
        VERIFY(pending.enabled&&pending.studio&&rt.owner.held);
        return pending;
    };
    auto right=settle();VERIFY(right.x>0);
    rt.key(1,true,true);
    for(int i=0;i<t.fps;++i){rt.key(1,true,true);t.tick();}
    VERIFY(pending.x<0&&pending.generation==right.generation);
    rt.key(1,false,true);rt.key(1,true,true);
    for(int i=0;i<3;++i)t.tick();
    rt.key(1,false,true);rt.key(1,true,true); // reverse during transition
    VERIFY(settle().x<0);
    rt.key(1,false,true);rt.key(1,true,false);rt.key(1,true,true);
    VERIFY(settle().x<0); // an ineligible key edge cannot replay on release of the gate
    t.opt.shoulder=0;rt.key(0,false,true);
    VERIFY(std::abs(settle().x)<.01f);
    t.opt.shoulder=1;rt.key(1,false,true);
    right=settle();VERIFY(right.x>0);

    // Only a fresh observation matching the current owner can supply the arm.
    receipt.frame=right.frame;receipt.generation=right.generation;
    receipt.distance=163;receipt.pitchZoom=13;
    VERIFY(t.tick().enabled&&rt.sent.boom==150);
    ++t.s.cell;
    VERIFY(!t.tick().enabled&&!rt.owner.held);
    VERIFY(settle().generation>right.generation);
    receipt.frame=pending.frame;
    VERIFY(t.tick().enabled&&!rt.sent.boom);
    receipt.generation=pending.generation;receipt.external=true;
    VERIFY(t.tick().enabled&&!rt.sent.boom);
    receipt={};
    t.s.camera=0;VERIFY(!t.tick().enabled&&!rt.owner.held);
    t.s.camera=8;settle();
    t.s.graphDriven=1;VERIFY(!t.tick().enabled);
    t.s.graphDriven=-1;settle();
    receipt.fault=true;VERIFY(!t.tick().enabled);receipt={};settle();
    t.s.stop=Stop::air;t.s.ground=0;t.s.guard="offGround";
    VERIFY(t.tick().enabled&&rt.sent.air);
    t.s.stop=Stop::menu;VERIFY(!t.tick().enabled);
    t.s.stop=Stop::ok;t.s.ground=1;t.s.guard="ok";settle();

    t.s.stop=Stop::combat;t.s.gun=4;t.s.camSample.safeWeapon=false;
    VERIFY(!t.tick().enabled);
    t.s.camSample.safeWeapon=true;
    VERIFY(!settle().ads&&rt.sent.reload);
    t.s.gun=6;t.s.secondaryHeld=true;
    VERIFY(!t.tick().enabled);
    t.s.camSample.adjustEnabled=0;t.s.camSample.animator=0;t.s.camSample.adjust=0;
    t.opt.adsProfile=true;t.opt.fov=true;
    auto aim=settle();VERIFY(aim.ads&&aim.allowAim&&!aim.fovDelta);
    t.s.stop=Stop::otherCamera;t.s.guard="zoomAnimationADS";
    t.s.camSample.zoom=0;t.s.camSample.x=1;t.s.camSample.y=2;t.s.camSample.z=121;
    t.opt.adsProfile=false; // Old opt-in is not the E7.3 selector.
    for(int i=0;i<3*t.fps;++i){
        t.s.gun=i%7==1?8:6;
        t.s.camSample.adjustEnabled=1;t.s.camSample.adjust=-50;
        auto a=t.tick();
        VERIFY(a.enabled&&a.goal.valid&&a.allowAim&&a.goal.aim&&a.goal.depth>=100);
    }
    t.s.gun=4;t.s.camSample.detached=true;
    t.s.camSample.manager=t.s.clock.manager;t.s.clock.manager=0;t.s.ground=-1;
    VERIFY(t.tick().goal.retiring);
    t.s.gun=8;VERIFY(t.tick().goal.aim);
    t.s.gun=5;VERIFY(t.tick().goal.retiring);
    t.s.clock.manager=t.s.camSample.manager;t.s.ground=1;t.s.camSample.detached=false;
    t.s.gun=6;VERIFY(t.tick().goal.aim);
    t.s.gun=5;t.s.stop=Stop::combat;t.s.guard="combatCooldown";t.s.secondaryHeld=false;
    VERIFY(t.tick().goal.retiring);
    for(int i=0;i<25;++i){
        t.s.gun=6;t.s.secondaryHeld=true;
        VERIFY(t.tick().goal.aim);
        t.s.gun=5;t.s.secondaryHeld=false;
        VERIFY(t.tick().goal.retiring);
    }
    t.s.gun=6;t.s.secondaryHeld=true;t.opt.adsComposition=0;
    VERIFY(!t.tick().enabled);
    t.opt.adsComposition=2;VERIFY(settle().allowAim);
    rt.externalAim=true;VERIFY(!t.tick().enabled);
    rt.externalAim=false;t.s.camSample.adjust=.2f;VERIFY(!t.tick().enabled);
    t.s.stop=Stop::ok;t.s.gun=5;t.s.secondaryHeld=false;
    settle();

    // Replacing a proof with a comparison and vice versa never leaves two
    // experiments active. Both release to the regular rig after interruption.
    t.tick(1);for(int i=0;i<t.fps;++i)t.tick();
    VERIFY(rt.proof.active&&pending.proof&&!pending.studio&&!pending.fovDelta);
    VERIFY(!t.tick(6).enabled&&!rt.proof.busy()&&rt.comparison.active);
    t.tick(2);
    VERIFY(rt.proof.busy()&&!rt.comparison.active&&t.log.cancelRuns==1);
    t.tick(6);VERIFY(!t.tick(5).enabled&&!rt.comparison.active&&t.log.cancelRuns==2);
    t.tick(6);++t.epoch;
    VERIFY(!t.tick().enabled&&!rt.comparison.active&&t.log.cancelRuns==3);
    const auto resumed=settle();
    VERIFY(resumed.generation>aim.generation&&resumed.x>0);
    t.tick(6);t.opt.enabled=false;
    VERIFY(!t.tick().enabled&&!rt.comparison.active&&t.log.cancelRuns==4);
    VERIFY(!t.tick(6).enabled&&!rt.comparison.active&&!rt.owner.held);
    t.opt.enabled=true;settle();
    VERIFY(!rt.comparison.active&&t.log.pendingRuns==4&&!t.log.completeRuns);
}
}
int main(){
    for(auto fps:{30,45,60,90,120,144,165}){exercise(fps);compareStudio(fps);}
    studioGates();
    Trial t(165);double digest=0;
    for(int kind=0;kind<2;++kind){
        t.opt.enabled=kind!=0;
        auto begin=std::chrono::steady_clock::now();
        for(int i=0;i<200000;++i){
            t.s.pos.x=std::sin(i*.009f)*100;
            auto c=t.tick();digest+=c.x;
            if(!kind)VERIFY(!c.enabled);
        }
        std::printf("Camera producer synthetic %s %.5f us/tick digest %.3f. No host or disk.\n",
            kind?"ON":"OFF",std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()*5,digest);
    }
    VERIFY(std::isfinite(digest));
}
