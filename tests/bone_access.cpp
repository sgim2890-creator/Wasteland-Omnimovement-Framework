// Exercise the production protocol without authorizing any real engine writes.
#include "BoneAccess.h"
#include <cstdio>
#include <cstring>

namespace {
using namespace wof;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"BoneAccess line %d: %s\n",__LINE__,#x);return 1;}}while(0)
bool current(U,uint64_t){return true;}
bool stale(U,uint64_t){return false;}
struct Rig {
    Snapshot s;
    PoseProbeSample p;
    BoneAccess a;
    BoneAccess::Mail m{0,0,0,false};
    U epoch=1;
    int joint=3,axis=2;
    int writes=0;
    bool live=true,fault=false;
    Rig(){
        s.player=1;s.cell=2;s.form=3;s.revision=4;s.clock.loaded=5;s.clock.root=6;s.clock.manager=7;
        s.settingsEnabled=true;s.frame=10;s.time=1;s.stop=Stop::ok;s.camera=8;s.ground=1;
        s.weapon=3;s.gun=0;s.actions=6;s.flags=0;
        s.e4.weaponType=9;s.e4.graphAvailable=1;s.e4.driven=s.e4.sprinting=s.e4.sync=s.e4.camera=0;
        s.pose.graph=0;s.slide.mask=0;
        p.rigSerial=1;p.bones=(1u<<PoseProbe::count)-1;p.poseLevel=3;
        for(int j=0;j<PoseProbe::count;++j)p.world[j]={true,float(j),float(j*2),float(j*3),0,0,0,1};
    }
    void consume(){
        m.gate=m.slot>0&&m.slot==float(BoneAccess::channel(joint,axis));
        m.latch=m.input;m.slot=m.input=0;
    }
    BoneSample run(float angle=2,bool enabled=true,bool owned=true,double dt=.016){
        if(dt>0){++s.frame;s.time+=dt;}
        return a.cycle(s,s.clock.manager,epoch,s.time,live?current:stale,p,enabled,owned,joint,axis,angle,
           [&](int,BoneAccess::Mail& out)->const char*{out=m;return nullptr;},
           [&](int slot,float value,BoneSample& out)->const char*{
               ++writes;
               if(fault)return "slotRejected";
               m.slot=float(slot);m.input=value;out.readback=value;out.accepted=out.sent=slot!=0;
               return nullptr;
           });
    }
};
}
int main(){
    using namespace wof;
    int i=0;
    for(int joint:{2,3,4,6,7,8})for(int axis:{0,1,2}){
        Rig f;f.joint=joint;f.axis=axis;
        CHECK(BoneAccess::channel(joint,axis)==++i);
        CHECK(PoseProbe::parents[BoneAccess::childOf(joint)]==joint);
        CHECK(!f.run(10,false).sent&&!f.writes);
        CHECK(!f.run(10,true,false).sent&&!f.writes);
        CHECK(f.run().level==1&&f.writes==1&&f.m.input==0&&f.m.slot==float(i));
        CHECK(!f.run(2,true,true,0).sent&&!f.run().sent&&f.writes==1);
        f.consume();auto out=f.run(0);
        CHECK(out.level==2&&out.consumed&&out.gate&&out.accepted);
        f.consume();out=f.run(2);CHECK(out.level==3&&out.command==2&&f.m.input==2);
        const auto r=motion::Q::exp(motion::V{double(axis==0),double(axis==1),double(axis==2)}*(2*pi/180));
        const auto child=BoneAccess::childOf(joint);
        auto& b=f.p.world[joint];auto& c=f.p.world[child];
        const auto v=r.rotate({c.x-b.x,c.y-b.y,c.z-b.z});
        c.x=b.x+float(v.x);c.y=b.y+float(v.y);c.z=b.z+float(v.z);
        b.qx=c.qx=float(r.v.x);b.qy=c.qy=float(r.v.y);b.qz=c.qz=float(r.v.z);b.qw=c.qw=float(r.w);
        f.consume();out=f.run();
        CHECK(out.level==5&&out.gate&&out.consumed&&std::abs(out.localDeltaDeg-2)<.001);
        CHECK(std::abs(out.childDeltaDeg-2)<.001&&out.childShift>.001);
        for(int t=0;t<40;++t){f.consume();out=f.run();CHECK(out.level==4&&f.m.input==2);}
        out=f.run(0,false);CHECK(!f.a.outstanding()&&!f.m.slot&&!f.m.input);
        f.consume();CHECK(!f.m.gate&&!f.m.latch);
    }
    for(int test=0;test<25;++test){
        Rig f;
        f.run();f.consume();f.run();f.consume();
        float target=-5;
        switch(test){
        case 0:f.s.ground=0;break;
        case 1:f.s.camera=0;break;
        case 2:f.s.settingsEnabled=false;break;
        case 3:f.s.stop=Stop::combat;break;
        case 4:f.s.external=Yield::traversal;break;
        case 5:f.s.actions|=4u<<14;break;
        case 6:f.s.slide.mask=1;break;
        case 7:f.s.slide.reserve=true;break;
        case 8:f.s.e4.driven=1;break;
        case 9:f.s.pose.pending=true;break;
        case 10:f.s.e4.token.pending=true;break;
        case 11:f.p.rigSerial=0;break;
        case 12:f.live=false;break;
        case 13:target=nanf32;break;
        case 14:target=-10.001f;break;
        case 15:f.joint=5;break;
        case 16:f.axis=3;break;
        case 17:f.s.pose.graph=48;break;
        case 18:f.s.e4.primary=true;break;
        case 19:f.s.secondaryHeld=true;break;
        case 20:f.p.bones&=~(1u<<4);break;
        case 21:f.p.world[4].qw=nanf32;break;
        case 22:f.p.world[4]=f.p.world[3];break;
        case 23:f.s.actions|=6u<<14;break;
        case 24:f.s.actions|=7u<<14;break;
        }
        CHECK(!f.run(target).sent&&f.writes==2&&!f.a.outstanding());
        f.consume();CHECK(!f.m.gate&&!f.m.latch);
    }
    for(int test=0;test<10;++test){
        Rig f;
        f.run();f.consume();f.run();f.consume();
        switch(test){
        case 0:f.s.cell++;break;
        case 1:f.s.form++;break;
        case 2:f.s.clock.manager++;break;
        case 3:f.s.clock.root++;break;
        case 4:f.s.revision++;break;
        case 5:f.epoch++;break;
        case 6:f.p.rigSerial++;break;
        case 7:f.s.time+=.5;break;
        case 8:f.axis=0;break;
        case 9:f.s.player++;break;
        }
        auto b=f.run(-10);CHECK(!b.consumed&&b.accepted&&!b.command);
    }
    for(int hz:{60,120,165}){
        Rig f;
        for(int tick=0;tick<6*hz;++tick){
            double t=double(tick)/hz;
            float value=-10.f*float(std::clamp(std::min(t-2,6-t),0.,1.));
            auto b=f.run(value,true,true,1./hz);CHECK(b.accepted&&b.command==value);
            f.consume();
        }
        CHECK(f.run(0,true,false).consumed&&!f.a.outstanding());f.consume();
        CHECK(f.m.latch==0&&!f.m.gate&&f.writes==6*hz);
    }
    Rig staleWrite;staleWrite.run();staleWrite.consume();staleWrite.run();
    staleWrite.m.input=8;CHECK(!staleWrite.run(0,false).sent&&staleWrite.m.input==8&&staleWrite.writes==2);
    Rig timeout;timeout.run();timeout.run(0,true,true,.14);CHECK(!timeout.a.outstanding()&&!timeout.m.slot);
    Rig dropped;dropped.run();
    for(int k=0;k<5;++k){dropped.consume();dropped.m.gate=false;CHECK(!dropped.run().command||k>=2);}
    CHECK(dropped.writes==3&&!std::strcmp(dropped.run().status,"suspended"));
    Rig fail;fail.fault=true;
    CHECK(!fail.run().sent&&!fail.run().sent&&fail.writes==1);
    std::puts("BoneAccess: verified 18 channels, fresh zero preflight, scene guards, response, expiry and release.");
}
