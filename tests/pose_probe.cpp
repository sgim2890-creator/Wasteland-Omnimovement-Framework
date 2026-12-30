// Standalone x64 test. All pointers below refer to local fixture buffers.
// Exercise the production reader and admission code without an engine.
#include "PoseProbe.h"
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdio>

namespace wof {
static constexpr P base=0x140000000;
template<class T=P> static T get(P ptr,int off=0){
    T value{};
    std::memcpy(&value,reinterpret_cast<const void*>(ptr+off),sizeof(T));
    return value;
}
static bool third(P){return true;}
static P managerIdentity(const Snapshot& s){return s.clock.manager;}
static bool animationReady=true,alignmentReady=true,parentReady=true;
static std::atomic<U> alignmentThread{GetCurrentThreadId()};
static bool alignmentBindings(){return true;}
static struct {struct {P parent=1;} alignment;P weaponState=2;} graphNames;
static float stored=0;
template<U id,class R,class T> static R invoke(P,P*,T* out){
    static_assert(id==2230540||id==2230541); // no setter or other engine call
    if constexpr(id==2230540)*out=48;
    else *out=stored;
    return true;
}
#include "PoseProbe.inl"
}

namespace {
using namespace wof;
#define CHECK(expr) do {if(!(expr)){std::fprintf(stderr,"probe line %d: %s\n",__LINE__,#expr);return 1;}} while(false)
template<int N> struct alignas(16) Buffer {
    unsigned char bytes[N]{};
    P ptr(){return P(bytes);}
    template<class T>void at(unsigned offset,T value){std::memcpy(bytes+offset,&value,sizeof(value));}
};
static ProbeBasis rot(float degrees){
    const auto a=degrees*pi/180.f,cs=std::cos(a),sn=std::sin(a);
    return {{{cs,-sn,0,0},{sn,cs,0,0},{0,0,1,0}},10,-7,4,1};
}
struct Fixture {
    Buffer<512> player,loaded,tree;
    Buffer<0xa0> records[PoseProbe::count];
    Buffer<80> labels[PoseProbe::count];
    Snapshot s;
    Fixture(){
        s.player=player.ptr();s.clock.loaded=loaded.ptr();s.clock.root=tree.ptr();
        s.clock.manager=200;s.form=9;s.cell=3;s.revision=4;
        s.settingsEnabled=s.run=s.sprint=true;
        s.frame=20;s.time=6;s.stop=Stop::ok;s.camera=8;s.ground=1;
        s.weapon=3;s.gun=0;s.ap=90;s.actions=6;s.flags=0;
        s.e4.weaponType=9;s.e4.graphAvailable=1;
        s.e4.driven=s.e4.sprinting=s.e4.sync=s.e4.camera=0;
        s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.forwardMode=ForwardMode::FullWOFForward;s.right=1;s.move=resolve(1,0,0);s.buttons=24;
        s.sector.virtualPose=s.sector.poseAllowed=true;s.sector.session=31;
        s.pose.held=true;s.pose.graph=48;s.pose.request=17;s.pose.generation=18;
        s.upper.parentCommand=10;s.upper.parentRead=0;s.upper.turnGoal=10;
        player.at(0xf0,loaded.ptr());player.at(0x130,s.flags);player.at(0x134,s.actions);
        loaded.at(8,tree.ptr());tree.at(0,base+0x2684fc0);
        tree.at(0x10,labels[0].ptr());tree.at(0x70,rot(0));
        tree.at(0x140,U(PoseProbe::count));tree.at(0x148,records[0].ptr());
        for(int i=0;i<PoseProbe::count;++i){
            auto name=PoseProbe::names[i];
            std::memcpy(labels[i].bytes+0x18,name,std::strlen(name)+1);
            records[i].at(0x90,labels[i].ptr());records[i].at(0x80,int16_t(PoseProbe::parents[i]));
            records[i].at(0x40,rot(0));
        }
    }
    PoseProbeSample step(PoseProbe& probe,float offset=1,bool enable=true,bool write=true,U epoch=1){
        ++s.frame;s.time+=.034;
        return probe.prepare(s,s.clock.manager,epoch,s.time,enable,write,offset,s.upper);
    }
    void commit(PoseProbe& probe,PoseProbeSample& sample,bool fresh=true){
        stored=s.upper.parentCommand;
        s.upper.parentStatus="submitted";
        probe.finish(s,s.clock.manager,1,fresh?+[](U,uint64_t){return true;}:
                     +[](U,uint64_t){return false;},s.upper,sample);
        s.upper.parentRead=stored;
    }
};
}

int main(){
    using namespace wof;
    for(float a:{0.f,23.f,90.f,-90.f,179.999f,180.f,-179.999f}){
        const auto t=ProbeTransform::decode(rot(a));
        CHECK(t.valid&&t.x==10&&t.y==-7&&t.z==4);
        CHECK(std::abs(wrap(t.yaw()-a*pi/180.f))<.00001f);
    }
    for(int i=0;i<3;++i){
        auto b=rot(0);
        for(int k=0;k<3;++k)if(k!=i)b.axis[k][k]=-1;
        auto t=ProbeTransform::decode(b);
        CHECK(t.valid&&t.qw==0);
        CHECK((i==0?t.qx:i==1?t.qy:t.qz)==1);
    }
    auto bad=rot(0);bad.axis[2][2]=-1;CHECK(!ProbeTransform::decode(bad).valid);
    bad=rot(0);bad.x=nanf32;CHECK(!ProbeTransform::decode(bad).valid);
    bad=rot(0);bad.axis[1][0]=.5f;CHECK(!ProbeTransform::decode(bad).valid);
    Fixture f;PoseProbe probe;
    auto p=f.step(probe,1,false);
    CHECK(!p.bones&&!p.overrideCommand&&f.s.upper.parentCommand==10);
    p=f.step(probe);
    CHECK(p.bones==(1u<<PoseProbe::count)-1&&p.poseLevel==3&&p.level==2&&!p.overrideCommand);
    CHECK(p.pelvis.valid&&p.leftThigh.valid&&p.rightThigh.valid&&p.spine.valid);
    p=f.step(probe,5);
    CHECK(p.overrideCommand&&p.delta==2&&p.baseline==10&&f.s.upper.parentCommand==12);
    CHECK(PoseProbe::currentRig(f.s,200));
    CHECK(!PoseProbe::currentRig(f.s,201));
    {
        auto prep=f.s;
        prep.stop=Stop::limited;prep.guard="slideExclusive";
        prep.vanilla=true;prep.e4.sprinting=1;
        auto& t=prep.e4.token;t.generation=71;t.pending=t.watchArmed=t.proof=true;
        prep.slide.prepTicket=t.id=5;prep.slide.id=33;prep.slide.mask=0;
        prep.slide.reserve=prep.slide.lower=true;
        CHECK(!PoseProbe::currentRig(prep,200));
        CHECK(!PoseProbe::currentRig(prep,200,false,70));
        CHECK(PoseProbe::currentRig(prep,200,false,71));
        prep.slide.dispatch=true;
        CHECK(!PoseProbe::currentRig(prep,200,false,71));
    }
    f.loaded.at(8,P(0));CHECK(!PoseProbe::currentRig(f.s,200));
    f.loaded.at(8,f.tree.ptr());CHECK(PoseProbe::currentRig(f.s,200));
    f.records[2].at(0x80,int16_t(0));CHECK(!PoseProbe::currentRig(f.s,200));
    f.records[2].at(0x80,int16_t(1));CHECK(PoseProbe::currentRig(f.s,200));
    f.tree.at(0x148,P(0));CHECK(!PoseProbe::currentRig(f.s,200));
    f.tree.at(0x148,f.records[0].ptr());
    f.commit(probe,p);
    CHECK(p.level==4&&p.poseLevel==3&&p.readback==12);
    f.records[3].at(0x40,rot(3));
    f.s.upper.parentCommand=10;p=f.step(probe,5);
    CHECK(p.level==5&&std::abs(p.spineYawDelta-3)<.001f&&f.s.upper.parentCommand==12);
    auto dup=probe.prepare(f.s,f.s.clock.manager,1,f.s.time,true,true,1,f.s.upper);
    CHECK(!dup.overrideCommand&&f.s.upper.parentCommand==12);
    f.commit(probe,p);
    for(int i=0;i<100;++i){
        f.s.upper.parentCommand=10;
        p=f.step(probe,1);CHECK(f.s.upper.parentCommand==11);
        f.commit(probe,p);
    }
    f.s.upper.parentCommand=10;
    p=f.step(probe,0);CHECK(p.overrideCommand&&f.s.upper.parentCommand==10);
    f.commit(probe,p);
    f.s.upper.parentCommand=24.5f;p=f.step(probe,2);
    CHECK(p.delta==.5f&&f.s.upper.parentCommand==25);
    f.commit(probe,p,false);CHECK(!std::isfinite(p.readback)&&p.level==3);
    f.s.upper.parentCommand=-24.5f;p=f.step(probe,-4);
    CHECK(p.delta==-.5f&&f.s.upper.parentCommand==-25);
    f.commit(probe,p);f.s.upper.parentRead=7;
    f.s.upper.parentCommand=0;p=f.step(probe,1);
    CHECK(!p.overrideCommand&&f.s.upper.parentCommand==0);
    p=f.step(probe,nanf32);CHECK(!p.overrideCommand);
    p=f.step(probe,1,true,false);CHECK(!p.overrideCommand);
    f.records[3].at(0x80,int16_t(2));p=f.step(probe);
    CHECK(!p.overrideCommand&&!p.poseLevel);
    f.records[3].at(0x80,int16_t(1));f.step(probe);
    f.records[16].at(0x40,bad);p=f.step(probe);
    CHECK(p.poseLevel==2&&!p.overrideCommand);
    f.records[16].at(0x40,rot(0));
    for(int scenario=0;scenario<19;++scenario){
        const auto before=f.s;
        f.step(probe);
        U epoch=1;
        switch(scenario){
        case 0:f.s.camera=0;break;
        case 1:f.s.ground=0;break;
        case 2:f.s.external=Yield::slide;break;
        case 3:f.s.gun=4;break;
        case 4:f.s.e4.primary=true;break;
        case 5:f.s.secondaryHeld=true;break;
        case 6:f.s.pose.generation++;break;
        case 7:f.s.pose.request++;break;
        case 8:f.s.slide.reserve=true;break;
        case 9:f.s.pose.pending=true;break;
        case 10:f.s.cell++;break;
        case 11:f.s.form++;break;
        case 12:f.s.clock.manager++;break;
        case 13:f.s.clock.loaded=0;break;
        case 14:f.s.time+=.5;break;
        case 15:f.s.revision++;break;
        case 16:epoch++;break;
        case 17:f.s.move=resolve(0,1,0);break;
        case 18:f.s.sector.session++;break;
        }
        f.s.upper.parentCommand=8;
        p=f.step(probe,1,true,true,epoch);
        CHECK(!p.overrideCommand&&f.s.upper.parentCommand==8&&p.level<=2);
        f.s=before;probe={};
    }
    std::puts("PoseProbe: synthetic rig, quaternion, lifecycle, guard and graph receipt tests passed.");
}
