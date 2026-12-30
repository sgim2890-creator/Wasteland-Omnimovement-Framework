// Offline transport and motion attribution tests. No Havok or game calls.
#include "MultiBone.h"
#include "BodyRoute.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <vector>

namespace {
using namespace wof;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"MultiBone line %d: %s\n",__LINE__,#x);return 1;}}while(0)
bool current(U,uint64_t){return true;}
bool stale(U,uint64_t){return false;}
struct Rig {
    Snapshot s;
    PoseProbeSample pose;
    MultiBone batch;
    MultiBone::Mail m{};
    MultiBone::Targets targets{};
    U epoch=1;
    int writes=0,stage=5;
    bool live=true,fault=false;
    Rig(){
        s.player=1;s.cell=2;s.form=3;s.revision=4;s.clock.loaded=5;s.clock.root=6;s.clock.manager=7;
        s.settingsEnabled=true;s.frame=10;s.time=1;s.stop=Stop::ok;s.camera=8;s.ground=1;
        s.weapon=3;s.gun=0;s.actions=6;s.flags=0;
        s.e4.weaponType=9;s.e4.graphAvailable=1;s.e4.driven=s.e4.sprinting=s.e4.sync=s.e4.camera=0;
        s.pose.graph=0;s.slide.mask=0;
        pose.rigSerial=1;pose.bones=(1u<<PoseProbe::count)-1;pose.poseLevel=3;
        for(int j=0;j<PoseProbe::count;++j)pose.world[j]={true,float(j),float(j*2),float(j*3),0,0,0,1};
        m.slot=m.single=0;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)
            targets.degrees[j][k]=float(BoneAccess::channel(j,k))*(k==1?-.01f:.01f);
    }
    void consume(){
        m.gates=MultiBone::stageMask(int(m.slot)-100);
        m.latch=m.input;m.input={};m.slot=m.single=0;
    }
    MultiBone::Batch run(bool enabled=true,bool owned=true,double dt=.016){
        if(dt>0){++s.frame;s.time+=dt;}
        return batch.cycle(s,s.clock.manager,epoch,s.time,live?current:stale,pose,enabled,owned,stage,targets,
           [&](U,MultiBone::Mail& out)->const char*{out=m;return nullptr;},
           [&](int slot,U mask,const MultiBone::Targets& values,MultiBone::Batch& out)->const char*{
               ++writes;
               if(fault)return "slotRejected";
               m.slot=float(slot);
               if(slot){
                   m.input=values;
                   for(int j:MultiBone::joints)if(mask&(1u<<j))for(int k=0;k<3;++k)
                       out.samples[j][k].readback=values.degrees[j][k];
                   out.sent=out.accepted=true;
               }
               return nullptr;
           });
    }
};
}

int main(){
    using namespace wof;
    {
        Rig r;
        r.s.gun=5;r.targets={};
        r.targets.fullBody=r.targets.proofOnly=true;
        CHECK(r.run().accepted);
        for(int n=0;n<12;++n){
            r.consume();const auto q=r.run();
            CHECK(q.accepted&&q.consumed&&q.stage==5);
            for(int j:MultiBone::joints)for(int k=0;k<3;++k)
                CHECK(q.samples[j][k].priorCommand==0&&q.samples[j][k].command==0);
        }
        r.consume();r.targets.proofOnly=false;
        CHECK(!r.run().sent&&!r.run().sent);
    }
    // A manual proof can only expand the explicit pelvis/collar limits
    // while stationary. Real command latching is simulated by Rig::consume.
    for(int mutation=0;mutation<=14;++mutation){
        Rig r;
        r.s.gun=5;r.targets.fullBody=r.targets.proofOnly=true;
        r.targets.degrees[2][0]=2.f;r.targets.degrees[6][0]=1.35f;
        switch(mutation){
        case 1:r.s.move.dir=F;break;
        case 2:r.s.gun=4;break;
        case 3:r.s.secondaryHeld=true;break;
        case 4:r.s.e4.primary=true;break;
        case 5:r.s.jumpEdge=true;break;
        case 6:r.s.slide.reserve=true;break;
        case 7:r.s.otherCombatHeld=true;break;
        case 8:r.s.camera=0;break;
        case 9:r.s.stop=Stop::menu;break;
        case 10:r.s.ground=0;break;
        case 11:r.s.vanilla=true;break;
        case 12:r.targets.beforeMask=true;break;
        case 13:r.targets.fullBody=false;break;
        case 14:r.s.slide.mask=1;break;
        }
        const auto first=r.run();
        if(mutation){CHECK(!first.accepted&&!r.writes);continue;}
        CHECK(first.accepted&&r.writes==1&&!std::strcmp(first.status,"probeZero"));
        r.consume();
        const auto second=r.run();
        CHECK(second.accepted&&second.consumed&&r.m.slot==105);
        CHECK(r.m.input.degrees[2][0]>1.98f&&r.m.input.degrees[6][0]>1.33f);
        r.consume();
        r.targets.degrees[2][0]=-2.f;r.targets.degrees[6][0]=-1.35f;
        CHECK(r.run().consumed&&r.m.input.degrees[2][0]<-1.98f&&r.m.input.degrees[6][0]<-1.33f);
        r.consume();r.targets={};
        CHECK(r.run().consumed&&!r.batch.outstanding());
        for(int j:MultiBone::joints)for(float a:r.m.input.degrees[j])CHECK(!a);
        CHECK(!r.run().sent);
    }
    // During launch only the private, pending visual preparation may cross
    // the slide reservation. A movement write or mask receipt closes it.
    for(int mutation=0;mutation<=37;++mutation){
        Rig r;
        auto& l=r.s.slide;
        r.s.stop=Stop::limited;r.s.guard="slideExclusive";
        l.reserve=l.lower=true;l.state="Requested";l.id=1392;l.eligible=1;
        auto& ack=r.s.e4.token;
        ack.id=l.prepTicket=1343;ack.generation=r.epoch;ack.firstStop=990.;
        ack.proof=ack.pending=ack.watchArmed=true;ack.owner="WOF";
        r.s.e4.mode=AnimationMode::OwnedSprintDirectional;
        r.s.vanilla=true;r.s.e4.sprinting=1;
        auto& t=r.targets;
        t={};t.fullBody=t.beforeMask=true;
        t.degrees[3][0]=-.5f;t.degrees[4][0]=-.4f;
        switch(mutation){
        case 1:t.beforeMask=false;break;
        case 2:l.id=0;break;
        case 3:l.eligible=0;break;
        case 4:l.lower=false;break;
        case 5:l.authorized=true;break;
        case 6:l.sent=true;break;
        case 7:l.off=true;break;
        case 8:l.write=true;break;
        case 9:l.mask=1;break;
        case 10:l.state="Sliding";break;
        case 11:r.s.guard="other";break;
        case 12:r.s.stop=Stop::ok;break;
        case 13:r.s.e4.primary=true;break;
        case 14:r.s.secondaryHeld=true;break;
        case 15:r.s.e4.driven=1;break;
        case 16:ack.pending=false;break;
        case 17:r.s.camera=0;break;
        case 18:t.degrees[3][0]=-1.f;break;
        case 19:t.degrees[7][1]=.01f;break;
        case 20:t.fullBody=false;break;
        case 21:r.stage=2;break;
        case 22:r.s.jumpEdge=true;break;
        case 23:r.s.actions=6|(4<<14);break;
        case 24:ack.id++;break;
        case 25:ack.generation++;break;
        case 26:ack.proof=false;break;
        case 27:ack.watchArmed=false;break;
        case 28:ack.owner="External";break;
        case 29:ack.firstStop=nanf32;break;
        case 30:ack.extraStops++;break;
        case 31:ack.stopCancelled=true;break;
        case 32:r.s.e4.queued=true;break;
        case 33:l.dispatch=true;break;
        case 34:r.s.vanilla=false;break;
        case 35:r.s.e4.sprinting=0;break;
        case 36:r.s.e4.mode=AnimationMode::ObserveOnly;break;
        case 37:l.reserve=false;break;
        }
        const auto probe=r.run();
        if(mutation){
            CHECK(!probe.accepted&&!r.batch.outstanding()&&!r.writes);
        }else{
            CHECK(probe.accepted);
            r.consume();
            const auto ready=r.run();
            CHECK(ready.consumed&&ready.accepted&&r.m.input.degrees[3][0]==-.5f);
            l.mask=1;
            CHECK(!r.run().accepted&&!r.batch.outstanding()&&r.writes==2);
        }
    }
    // Exercise every C/D/E selector with an 18-slot mailbox. Check that
    // absent channels expire when stepping back to the original B route.
    for(int phase=3;phase<=5;++phase){
        Rig r;r.stage=phase;r.targets.fullBody=true;
        CHECK(r.run().accepted);r.consume();
        auto b=r.run();
        CHECK(b.accepted&&b.consumed&&b.active==(phase==5?6:phase));
        for(int j:MultiBone::joints)for(int k=0;k<3;++k){
            const auto expected=MultiBone::threshold(j)<=phase?r.targets.degrees[j][k]:0.f;
            CHECK(std::abs(r.m.input.degrees[j][k]-expected)<1.e-6f);
        }
        r.consume();r.stage=2;b=r.run();
        CHECK(b.accepted&&!b.consumed&&b.active==2);
        for(int j:MultiBone::joints)for(float a:r.m.input.degrees[j])CHECK(!a);
    }
    for(int k=0;k<6;++k){
        Rig r;
        BodyRoute route;
        MotionOptions b;b.stage=4;b.directBoneWrite=true;
        const int j=MultiBone::joints[k];
        r.pose.world[BoneAccess::childOf(j)].valid=false;
        const auto result=route.select(b,1,1,r.pose,true,true);
        CHECK(!std::strcmp(result,"missingGeometry"));
        CHECK(b.stage<MultiBone::threshold(j)-1);
        b.stage=4;r.pose.rigSerial++;r.pose.world[BoneAccess::childOf(j)].valid=true;
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,true),"none")&&b.stage==4);
        route.observe("unconfirmed");
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,true),"unconfirmed")&&b.stage==1);
        for(int choice=0;choice<=6;choice++)
            CHECK(BodyRoute::selected(choice,j)==motion::isolatedJoint(choice,j));
    }
    for(int seed=0;seed<2000;++seed){
        MultiBone::Targets raw{},bounded{};
        raw.fullBody=true;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)
            raw.degrees[j][k]=float(6.*std::sin(1.3*seed+j+.77*k));
        CHECK(MultiBone::constrain(raw,MultiBone::stageMask(5),bounded));
        double chain=0;
        for(int j:MultiBone::joints){
            const auto& a=bounded.degrees[j];
            for(float value:a)CHECK(std::abs(value)<=MultiBone::limit(j));
            auto arc=motion::JointAxes::compose(motion::V{a[0],a[1],a[2]}*motion::radian).log().length();
            CHECK(arc<=motion::fullBodyLimit(j)+3.e-6);
            if(j==3||j==4)chain+=arc;
        }
        CHECK(chain<=motion::torsoLimit+3.e-6);
    }
    {
        MultiBone::Targets raw{},bounded{};
        raw.fullBody=true;
        raw.torsoDegrees=2.f;
        raw.degrees[3][0]=2.9f;raw.degrees[4][0]=2.4f;
        CHECK(MultiBone::constrain(raw,MultiBone::stageMask(5),bounded));
        CHECK(std::abs(bounded.degrees[3][0]+bounded.degrees[4][0]-2.f)<1.e-5f);
        raw.torsoDegrees=nanf32;
        CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(5),bounded));
    }
    {
        Rig r;
        MotionOptions b;
        b.stage=1;b.directBoneWrite=true;
        BodyRoute route;
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,true),"none")&&b.stage==1);
        route.observe("unconfirmed");
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,true),"unconfirmed")&&!b.stage);
        b.stage=1;r.pose.rigSerial=2;
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,true),"none")&&b.stage==1);
        b.jointSet=1;
        CHECK(!std::strcmp(route.select(b,1,1,r.pose,true,false),"batchUnavailable")&&!b.stage&&!b.directBoneWrite);
        b.stage=2;r.pose.world[16].valid=false;
        CHECK(!std::strcmp(route.select(b,2,1,r.pose,true,true),"missingGeometry")&&!b.stage);
        CHECK(BodyRoute::selected(0,3)&&BodyRoute::selected(1,2)&&BodyRoute::selected(2,3));
        CHECK(!BodyRoute::selected(1,3)&&!BodyRoute::selected(2,2));
        CHECK(BodyRoute::track(2)==2&&BodyRoute::track(3)==9&&BodyRoute::track(6)==14&&BodyRoute::track(8)==12);
    }
    for(int gun:{6,7,8}){
        Rig r;
        r.s.gun=gun;r.s.actions=6|(gun<<14);r.s.stop=Stop::combat;
        r.s.e4.primary=gun!=6;r.s.secondaryHeld=gun!=7;
        CHECK(!r.run().sent);
        r.s.isolatedPelvis=true;
        CHECK(r.run().accepted);r.consume();
        auto b=r.run();CHECK(b.accepted&&b.stage==2);
        for(int j:MultiBone::joints)for(float a:r.m.input.degrees[j])
            CHECK(j==2?std::abs(a)<=.15f:a==0);
        r.consume();r.s.otherCombatHeld=true;CHECK(!r.run().sent);
        r.s.otherCombatHeld=false;r.s.camera=0;CHECK(!r.run().sent);
        r.s.camera=8;r.s.gun=4;r.s.actions=6|(4<<14);CHECK(!r.run().sent);
    }
    constexpr U masks[]={0,0,12,28,284,476};
    static_assert(PoseProbe::parents[2]==1&&PoseProbe::parents[3]==1);
    for(int stage=2;stage<=5;++stage){
        Rig r;r.stage=stage;
        CHECK(!r.run(false).sent&&!r.run(true,false).sent&&!r.writes);
        auto b=r.run();
        CHECK(b.accepted&&!b.consumed&&b.level==1&&b.mask==masks[stage]&&b.active==stage+(stage==5));
        CHECK(!r.run(true,true,0).sent&&!r.run().sent&&r.writes==1);
        r.consume();b=r.run();
        CHECK(b.accepted&&b.consumed&&b.level==3&&r.m.slot==100+stage);
        r.consume();b=r.run();
        CHECK(b.consumed&&b.level==4);
        for(int j:MultiBone::joints)for(int k=0;k<3;++k){
            const auto& x=b.samples[j][k];
            if(masks[stage]&(1u<<j)){
                CHECK(x.consumed&&x.gate&&x.accepted&&x.slot==BoneAccess::channel(j,k));
                CHECK(x.priorCommand==r.targets.degrees[j][k]&&x.latch==x.priorCommand);
                CHECK(x.readback==x.command&&x.command==x.latch);
                CHECK(x.level==4&&x.localDeltaDeg==0.f);
            }else CHECK(!x.accepted&&r.m.input.degrees[j][k]==0);
        }
        b=r.run(false);CHECK(!b.accepted&&!r.batch.outstanding()&&!r.m.slot);
        r.consume();CHECK(!r.m.gates);
    }
    // A single swapped, missing or stale channel invalidates the whole receipt.
    for(int j:MultiBone::joints)for(int k=0;k<3;++k){
        Rig r;r.run();r.consume();r.run();r.consume();
        r.m.latch.degrees[j][k]=0;
        auto b=r.run();CHECK(b.accepted&&!b.consumed&&b.samples[j][k].command==0);
    }
    for(int j:MultiBone::joints){
        Rig r;r.run();r.consume();
        r.m.gates^=1u<<j;
        CHECK(!r.run().consumed);
    }
    for(int i=1;i<=18;++i){
        Rig r;r.m.slot=float(i);
        CHECK(!r.run().sent&&!r.writes&&r.m.slot==float(i));
    }
    for(int i=0;i<16;++i){
        Rig r;r.run();r.consume();r.run();r.consume();
        switch(i){
        case 0:r.s.ground=0;break;
        case 1:r.s.camera=0;break;
        case 2:r.s.e4.driven=1;break;
        case 3:r.s.external=Yield::traversal;break;
        case 4:r.s.slide.reserve=true;break;
        case 5:r.s.slide.mask=1;break;
        case 6:r.s.e4.primary=true;break;
        case 7:r.s.secondaryHeld=true;break;
        case 8:r.pose.bones&=~(1u<<2);break;
        case 9:r.pose.world[3].qw=nanf32;break;
        case 10:r.targets.degrees[2][0]=nanf32;break;
        case 11:r.targets.degrees[3][0]=181;break;
        case 12:r.live=false;break;
        case 13:r.stage=1;break;
        case 14:r.stage=6;break;
        case 15:r.pose.rigSerial=0;break;
        }
        CHECK(!r.run().accepted&&!r.batch.outstanding()&&r.writes==2);
    }
    for(int i=0;i<9;++i){
        Rig r;r.run();r.consume();r.run();r.consume();
        switch(i){
        case 0:r.s.form++;break;
        case 1:r.s.clock.manager++;break;
        case 2:r.s.cell++;break;
        case 3:r.s.clock.root++;break;
        case 4:r.pose.rigSerial++;break;
        case 5:r.epoch++;break;
        case 6:r.s.time+=.5;break;
        case 7:r.stage=2;break;
        case 8:r.s.revision++;break;
        }
        auto b=r.run();
        CHECK(!b.consumed&&b.accepted&&!b.samples[3][0].command);
    }
    Rig timeout;timeout.run();timeout.run();timeout.run(true,true,.115);
    CHECK(!timeout.batch.outstanding()&&!timeout.m.slot);
    Rig staleWrite;staleWrite.run();staleWrite.m.input.degrees[4][2]=.5f;
    CHECK(!staleWrite.run(false).accepted&&staleWrite.writes==1&&staleWrite.m.slot==105);
    Rig dropped;dropped.run();
    for(int i=0;i<4;++i){dropped.consume();dropped.m.gates=0;CHECK(!dropped.run().consumed);}
    CHECK(dropped.writes==3&&!std::strcmp(dropped.run().status,"suspended"));
    Rig failed;failed.fault=true;
    CHECK(!failed.run().accepted&&!failed.run().accepted&&failed.writes==1);
    Rig partial;partial.pose.bones&=~(1u<<6);CHECK(partial.run().stage==4);
    partial.consume();partial.pose.bones&=~(1u<<8);CHECK(partial.run().stage==3);
    Rig cap;
    for(int j:MultiBone::joints)for(float& a:cap.targets.degrees[j])a=10;
    cap.run();cap.consume();auto limited=cap.run();
    float total[9]{};
    for(int j:MultiBone::joints){
        for(auto& sample:limited.samples[j])total[j]+=std::abs(sample.command);
        CHECK(total[j]>0&&total[j]<=MultiBone::limit(j)+.0001f);
    }
    for(int m:{6,7,8})CHECK(total[3]+total[4]+total[m]<=4.0001f);
    // Child corroboration alone is invalid for a child receiving its own pulse.
    for(int stage:{2,3}){
        Rig r;r.stage=stage;r.targets={};r.targets.degrees[3][0]=1;
        r.run();r.consume();r.run();r.consume();
        const auto q=motion::Q::exp(motion::V{pi/180,0,0});
        auto& p=r.pose.world[3];auto& child=r.pose.world[4];
        auto v=q.rotate({child.x-p.x,child.y-p.y,child.z-p.z});
        child.x=p.x+float(v.x);child.y=p.y+float(v.y);child.z=p.z+float(v.z);
        p.qx=child.qx=float(q.v.x);p.qw=child.qw=float(q.w);
        auto b=r.run();
        CHECK(b.consumed&&std::abs(b.samples[3][0].localDeltaDeg-1.f)<.001f);
        CHECK(b.samples[3][0].level==(stage==2?5:4));
    }
    std::vector<double> us;
    for(int fps:{30,60,90,120,144,165})for(double scale:{.85,1.}){
        Rig r;
        for(int i=0;i<6*fps;++i){
            r.targets.degrees[3][0]=float(.25*std::sin(i*scale/fps));
            auto start=std::chrono::steady_clock::now();
            auto b=r.run(true,true,1./fps);
            us.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
            CHECK(b.accepted&&b.consumed==(i>0)&&b.active==6);
            if(i)CHECK(std::abs(b.samples[3][0].command-r.targets.degrees[3][0])<.0001f);
            r.consume();
        }
    }
    std::sort(us.begin(),us.end());double sum=0;for(auto sample:us)sum+=sample;
    std::printf("MultiBone simulated transport 18 channels n=%zu mean=%.3f p95=%.3f p99=%.3f max=%.3f us\n",
        us.size(),sum/double(us.size()),us[us.size()*95/100],us[us.size()*99/100],us.back());
}
