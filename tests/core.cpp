#include "Runtime.h"
#include <array>
#include <intrin.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
using namespace wof;
void wof::report(const char* message){puts(message);}
#define CHECK(test) do{if(!(test)){printf("failed line %d: %s\n",__LINE__,#test);return 1;}}while(0)
extern "C" bool TestAdmission(void*,void*);
extern "C" bool TestRedirect(void*,void*);
extern "C" void TestSlot();
extern "C" void TestTimingLoop(int);
extern "C" void TestTimingSite();
extern "C" void TestTimingReturn();
static int clockCalls=0, lastSlot=-1, ticks=0;
extern "C" void TestEndTiming(int slot){
    ++clockCalls;lastSlot=slot;
}
static void testTimingHook(int slot){
    const P caller=P(_ReturnAddress());
    TestEndTiming(slot);
    if(slot==0&&caller==P(TestTimingReturn))++ticks;
}
extern "C" void WofAdmission();
extern "C" uintptr_t gateCamera;
int verifyOffline(const wchar_t* exe,const wchar_t* library);
int replayRear(const wchar_t* csv);
int wmain(int argc,wchar_t** argv){
    if(argc==3&&!wcscmp(argv[1],L"--replay"))return replayRear(argv[2]);
    if(argc==3)return verifyOffline(argv[1],argv[2]);
    Settings cfg;
    // 0.1.2: every observed rear + sprint sample had these actions.
    constexpr U ready=0x00114106;
    for(U flags:{0x800000a5u,0x80000095u,0x800000a9u,0x800001a9u})
        CHECK(actorGate(flags,ready).stop==Stop::ok);
    for(U w=0;w<8;++w)for(U g=0;g<16;++g){
        U actions=(ready&~0x3c00eu)|(w<<1)|(g<<14);
        bool valid=((w==0||w==3)&&(g==0||g==1||g==3))||(w==3&&g==5);
        CHECK((actorGate(0x800000a5,actions).stop==Stop::ok)==valid);
    }
    CHECK(actorGate(0x800004a5,ready).stop==Stop::actor);
    CHECK(actorGate(0x800000a5,ready|0x800).stop==Stop::stance);
    CHECK(actorGate(0x800000a5,ready|0x200).stop==Stop::actor);
    CHECK(actorGate(0x800000a5,ready|0x200000).stop==Stop::actor);
    // Hand-constructed button queue with deliberately non-default physical codes.
    struct alignas(8) Entry {P pad;U flags,unused;P length;char name[24];};
    struct Event{P v,dev;U kind,pad;Event* next;P flags;Entry* action;U code,disabled;float value,age;};
    static_assert(sizeof(Event)==64&&offsetof(Event,action)==40);
    {
    Entry sprint{0,0,0,6,"Sprint"},back{0,0,0,4,"Back"},forward{0,0,0,7,"Forward"};
    Event a{0,0,0,0,nullptr,0,&sprint,53,0,1,0},b=a,c=a;
    a.next=&b;b.next=&c;b.action=&back;c.action=&forward;
    auto keys=events(P(&a));CHECK(keys.press&&keys.held&&keys.opposedY&&a.flags==0);
    a.age=.04f;c.value=0;keys=events(P(&a));CHECK(!keys.press&&keys.held&&!keys.opposedY);
    sprint.name[0]='s';CHECK(events(P(&a)).mask==18);
    Entry left{0,0,0,10,"StrafeLeft"},right{0,0,0,11,"StrafeRight"};
    Event d=b,e=b;
    c.next=&d;d.next=&e;d.action=&left;e.action=&right;e.value=0;
    CHECK(events(P(&a)).mask==22);
    e.value=1;keys=events(P(&a));CHECK(keys.opposedX&&!keys.opposedY&&keys.mask==30);
    c.value=1;keys=events(P(&a));CHECK(keys.opposedX&&keys.opposedY&&keys.mask==31);
    b.value=d.value=0;CHECK(events(P(&a)).mask==25);
    a.value=0;CHECK(!events(P(&a)).held);
    }
    for(int i=0;i<8;i++){
        float a=pi*i/4;
        auto m=resolve(std::round(sinf(a)),std::round(cosf(a)),pi/2);
        CHECK(m.dir==i && m.magnitude==1);
        CHECK(std::abs(m.unit.x-cosf(a))<1e-5 && std::abs(m.unit.y+sinf(a))<1e-5);
    }
    CHECK(resolve(0,0,0).dir==None&&resolve(NAN,1,0).dir==None&&resolve(0,1,INFINITY).dir==None);
    Snapshot s;s.stop=Stop::ok;s.ap=100;s.sprint=true;s.charge=.2f;s.cap=441;s.actor=.2f;
    for(int hz:{30,60,165,240}){
        Controller c;
        s.dt=1.f/hz;
        s.move=resolve(0,-1,s.actor);
        for(int i=0;i<hz;i++){
            auto d=c.update(s,cfg,i>0);CHECK(d.virt&&d.extend);
            float speed=313,local=0;Result r;adjust(s,d,r,speed,local);
            CHECK(speed<=441&&speed>=313&&r.applied&&r.virt);
            CHECK(std::abs(std::abs(local)-pi)<1e-5);
            if(i>hz/5)CHECK(speed==441);
        }
        for(int i:{2,6,7,4,5}){
            float a=pi*i/4;s.move=resolve(sinf(a),cosf(a),0);
            auto d=c.update(s,cfg,true);Result r;float speed=520,local=0;
            adjust(s,d,r,speed,local);CHECK(r.applied&&speed<=441.001f);
            speed=0;r={};adjust(s,d,r,speed,local);CHECK(!r.applied&&speed==0);
        }
        s.vanilla=true;CHECK(!c.update(s,cfg,true).extend);
        cfg.mode=Backend::Native;CHECK(c.update(s,cfg,false).extend&&!c.update(s,cfg,false).virt);
        s.move=resolve(0,1,0);CHECK(!c.update(s,cfg,false).extend);
        cfg.mode=Backend::Hybrid;s.vanilla=false;CHECK(!c.update(s,cfg,false).extend);
        s.move=resolve(-1,0,0);
        c.budget=0;CHECK(!c.update(s,cfg,false).extend);
        s.sprint=false;CHECK(!c.update(s,cfg,false).extend);s.sprint=true;
        s.stop=Stop::external;CHECK(!c.update(s,cfg,true).extend);s.stop=Stop::ok;
    }
    for(auto mode:{Backend::BackProbe,Backend::BackTable}){
        Settings opts;opts.mode=mode;opts.zkGate=true;
        Controller controller;
        Snapshot q;q.stop=Stop::ok;q.sprint=true;q.forward=-1;q.backCap=319;
        q.backReference=319;
        q.move=resolve(0,-1,.78f);q.actor=1.2f;
        auto d=controller.update(q,opts,false);
        CHECK(d.extend&&!d.virt&&d.target==478.5f&&d.blend==1);
        float speed=315,angle=-2.88f;
        for(int n=0;n<400;++n){
            Result r;
            if(mode==Backend::BackTable){
                float cap=q.backCap;
                CHECK(scaleTable(r,cap)&&cap==478.5f&&r.before==319);
            }
            adjust(q,d,r,speed,angle,mode);
            CHECK(r.applied&&!r.virt&&angle==-2.88f&&r.after==478.5f);
            CHECK(speed==(mode==Backend::BackProbe?478.5f:315.f));
        }
        for(auto stop:{Stop::air,Stop::loading,Stop::menu,Stop::combat,Stop::actor,Stop::armor,Stop::external,Stop::otherCamera}){
            q.stop=stop;CHECK(!controller.update(q,opts,false).extend);
        }
        q.stop=Stop::ok;q.vanilla=true;CHECK(!controller.update(q,opts,false).extend);
        q.vanilla=false;q.sprint=false;
        float stock=313;Result released;
        adjust(q,controller.update(q,opts,false),released,stock,angle,mode);
        CHECK(!released.applied&&stock==313);
        q.sprint=true;q.right=.8f;CHECK(!controller.update(q,opts,false).extend);
        q.right=0;q.backCap=q.backReference=NAN;CHECK(!controller.update(q,opts,false).extend);
        float invalid=INFINITY;CHECK(!scaleTable(released,invalid));
        q.backCap=319;float idle=0;
        adjust(q,d,released,idle,angle,mode);CHECK(!released.applied&&idle==0);
    }
    {
        BackReference rear;
        Snapshot q;q.stop=Stop::ok;q.forward=-1;q.move=resolve(0,-1,0);q.backCap=350;q.dt=.01f;
        Settings opts;opts.mode=Backend::BackProbe;
        Controller ctrl;
        for(int frame=0;frame<400;++frame){
            auto last=q;
            q.time=frame*.01;q.sprint=frame>=110;
            rear.observe(q,last,true,last.sprint,last.sprint?510.f:340.f);
            if(q.sprint)CHECK(std::abs(ctrl.update(q,opts,false).target-510.f)<.01f);
        }
        auto last=q;q.sprint=false;q.time+=.01;
        rear.observe(q,last,true,true,510);
        CHECK(!ctrl.update(q,opts,false).extend&&std::isnan(q.backReference));
        last=q;q.sprint=true;q.time+=.01;
        rear.observe(q,last,true,false,507);
        CHECK(!ctrl.update(q,opts,false).extend);
        q.backCap=NAN;
        for(int n=0;n<500;++n){
            Result r;float speed=n?510.f:340.f,angle=2.7f;
            auto decision=ctrl.update(q,opts,false);
            observeRequest(q,decision,r,340);
            adjust(q,decision,r,speed,angle,opts.mode);
            CHECK(r.applied&&speed==510&&angle==2.7f&&!r.virt);
        }
        Result r;auto d=ctrl.update(q,opts,false);
        observeRequest(q,d,r,0);CHECK(!d.extend);
        q.sprint=false;observeRequest(q,d,r,340);CHECK(!d.extend);
        q.sprint=true; q.stop=Stop::air;observeRequest(q,d,r,340);CHECK(!d.extend);
        // Without the optional slot 1 and without a speed table, wait for clean
        // samples even if sprint was held from rest; never multiply feedback.
        q.stop=Stop::ok;rear={};
        for(int n=0;n<300;++n){
            last=q;q.time+=.01;
            const bool written=n>100;
            rear.observe(q,last,true,written,written?510.f:340.f);
            if(n>=100)CHECK(std::abs(ctrl.update(q,opts,false).target-510.f)<.01f);
        }
    }
    {
        Settings opts;opts.mode=Backend::BackRequest;
        Controller ctrl;
        Snapshot q;q.stop=Stop::ok;q.sprint=true;q.forward=-1;q.move=resolve(0,-1,0);
        for(unsigned i=0;i<200;i++){
            auto d=ctrl.update(q,opts,false);
            CHECK(!d.extend);
            float speed=247.35f,local=pi;
            Result r;
            observeRequest(q,d,r,speed);
            CHECK(d.extend&&!d.virt&&writeRequest(d,r,speed,local));
            CHECK(std::abs(speed-371.025f)<.001f&&!writeRequest(d,r,speed,local));
            float later=266.f,angle=-2.9f;
            adjust(q,d,r,later,angle,opts.mode);
            CHECK(later==266.f&&angle==-2.9f&&r.filterSpeed==later&&r.seen);
            CHECK(r.before==247.35f&&r.after==speed&&r.local==pi&&!r.virt);
        }
        auto d=ctrl.update(q,opts,false);Result r;
        observeRequest(q,d,r,247.35f);
        float zero=0;
        CHECK(!writeRequest(d,r,zero,pi)&&!r.applied&&zero==0);
        q.sprint=false;d=ctrl.update(q,opts,false);r={};
        observeRequest(q,d,r,247.35f);
        float normal=247.35f;
        CHECK(!d.extend&&!writeRequest(d,r,normal,pi)&&normal==247.35f);
    }
    Reference ref;
    Snapshot trial=s;
    trial.vanilla=true;trial.move=resolve(0,1,0);trial.yaw=0;
    trial.gameDt=.01f;trial.pos={0,0,0};trial.cap=500;
    for(int i=1;i<=310;++i){
        auto prev=trial;
        trial.time=i*.01;trial.ap=100-i*.1f;trial.pos.y+=4.7f;
        ref.observe(trial,prev,470,true);
        if(i<240)CHECK(std::isnan(trial.referenceCap));
    }
    CHECK(std::abs(trial.referenceCap-470)<.001f&&std::abs(trial.referenceDrain-10)<.05f);
    ref.observe(trial,trial,470,false);CHECK(std::isnan(trial.referenceCap));
    std::array<unsigned char,0x400> context{},cam{},state{};
    std::array<unsigned char,0x1000> player{};
    P camera=P(cam.data());gateCamera=P(&camera);
    P statePtr=P(state.data());memcpy(cam.data()+0x28,&statePtr,8);
    state[0x20]=8;
    auto admitted=[&](){return TestAdmission(context.data(),player.data());};
    CHECK(!admitted());
    context[0x2ac]=1;CHECK(admitted()&&passes()==0);
    context[0x2ac]=0;setTicket(P(player.data())+1);CHECK(!admitted());
    setTicket(P(player.data()));CHECK(admitted()&&passes()==1);
    state[0x20]=0;CHECK(!admitted());state[0x20]=8;state[0x129]=1;CHECK(!admitted());
    state[0x129]=0;player[0xe02]=2;CHECK(!admitted());setTicket(0);
    player[0xe02]=0;setTicket(P(player.data()));
    CHECK(!TestRedirect(context.data(),player.data()));
    TestTimingLoop(0);
    CHECK(clockCalls==1&&lastSlot==0&&ticks==0);
    unsigned char callBytes[5]{};
    std::memcpy(callBytes,reinterpret_cast<const void*>(TestTimingSite),sizeof callBytes);
    CHECK(callBytes[0]==0xe8);
    CHECK(redirect(P(TestTimingSite),P(testTimingHook),false,callBytes));
    CHECK(!redirect(P(TestTimingSite),P(testTimingHook),false,callBytes));
    TestTimingLoop(2);
    CHECK(clockCalls==2&&lastSlot==2&&!ticks);
    TestTimingLoop(0);
    CHECK(clockCalls==3&&lastSlot==0&&ticks==1);
    const unsigned char foreign[7]{0xff,0xff,0xff,0xff,0xff,0xff,0xff};
    CHECK(!redirect(P(TestSlot),P(WofAdmission),true,foreign));
    CHECK(redirect(P(TestSlot),P(WofAdmission),true));
    CHECK(TestRedirect(context.data(),player.data())&&passes()==2);
    setTicket(0);CHECK(!TestRedirect(context.data(),player.data()));
    context[0x2ac]=1;CHECK(TestRedirect(context.data(),player.data())&&passes()==2);
    namespace fs=std::filesystem;
    auto path=fs::absolute("invalid-test.ini");
    std::ofstream(path)<<"[Movement]\nBackend=Bad\n[Transition]\nAccelerationTime=nan\n[Diagnostics]\nLogIntervalMs=1\nEnableMovementCSV=1\n";
    auto st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.errors==3&&st.interval==100&&st.accel==.12f&&st.csv&&st.mode==Backend::Observe);
    std::ofstream(path)<<"[Movement]\nBackend=BackProbe\n[Diagnostics]\nEnableDebugHUD=1\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.iniFound&&st.mode==Backend::BackProbe&&st.hud&&!st.errors);
    std::ofstream(path)<<"[Movement]\nBackend=BackRequest\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.iniFound&&st.mode==Backend::BackRequest&&!st.errors);
    std::ofstream(path)<<"[Movement]\nBackend=E1\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.iniFound&&st.mode==Backend::E1&&!st.errors);
    std::ofstream(path)<<"[Movement]\nBackend=E2\nEnableForwardDiagonals=0\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.mode==Backend::E2&&!st.forwardDiagonals&&!st.errors);
    std::ofstream(path)<<"[Movement]\nBackend=E2\nEnableForwardDiagonals=0.5\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.mode==Backend::E2&&st.forwardDiagonals&&st.errors==1);
    std::ofstream(path)<<"[Movement]\nBackend=E2\nResumeAfterAim=0\n[Validation]\nEnableBaselineCollection=0\n"
        "[SpeedNormalization]\nEnabled=1\nBackwardMultiplier=1.05\nRightMultiplier=nan\n"
        "LeftMultiplier=0.94\nBackwardLeftMultiplier=0.95\nForwardRightMultiplier=2\n";
    st=readSettings(path.c_str());fs::remove(path);
    CHECK(st.errors==3&&st.normalization&&!st.returnAfterAim&&!st.collectBaseline);
    CHECK(st.multiplier[B]==1.05f&&st.multiplier[BL]==.95f&&st.multiplier[FR]==1&&
          st.multiplier[L]==1&&st.multiplier[R]==1);
    puts("Direction, transition, speed, AP, ZK comparison and config tests passed.");
}
