// Isolated camera journal benchmark. Build with Recorder.cpp only, against
// E7.4.0 headers with /DWOF_DIRECT74 or E7.5 headers without that define.
// Run at the repo root. No engine, profile, game log path or Recorder::open.
#include "Recorder.h"
#include "CameraTrace71.h"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
namespace wof {
struct RecorderFixture {
    static bool start(Recorder& rec,const fs::path& root,bool enabled) {
        Settings cfg;
        cfg.log=enabled;
        cfg.csv=false;
        return rec.openFiles(cfg,root.c_str());
    }
    static unsigned dropped(const Recorder& rec){return rec.lostPoseRows;}
};
}

namespace {
using namespace wof::camera7;
using Clock=std::chrono::steady_clock;
constexpr int rates[]{30,45,60,90,120,144,165};
constexpr int seconds=8;
struct Mode {const char* name; bool enabled,detail,bones;};
constexpr Mode cases[]={{"disabled",false,true,true},{"events",true,false,true},
                        {"detail",true,true,false},{"bones",true,true,true}};

// Deterministic value-only stand-ins for input and placement callbacks.
// Only assembly of the trace and the logger path are under test.
void fixture(CameraTrace::Ticket& a,Receipt& r,unsigned f,double t,bool bones){
    a.frame=r.frame=31400ull+f;
    a.generation=r.generation=19;
    a.strength=500;
    a.actor=std::sin(t)*1.45;
    a.pitch=std::cos(t*3)*.26;
    auto& s=a.sample;
    auto& d=a.demand;
    s.ads=t>=6;s.sprint=t>=1&&t<4;s.sliding=t>=4&&t<6;
    const auto h=std::sin(t*11.64),v=std::cos(t*23.28);
    s.yaw=a.actor+.08;s.vx=255*h;s.vy=s.sprint?400:140;s.ax=1200*v;s.ay=-838*h;
    s.mass=12.768;s.wall=178.25+t;s.weaponClass=3;s.aspect=2560./1080;
    s.hasPelvis=true;s.pelvisZ=52.41+v;s.projectedTan=1.8;
    d.tx=49.412+h;d.ty=-31.78*h;d.tz=-4.12+v;
    d.x=d.tx*.83;d.y=d.ty*.81;d.z=d.tz*.89;
    d.look=2;d.group=3;d.massLife=.97;d.rawX=h;d.rawY=3*v;d.rawZ=1.12*v;
    d.microX=h*.723;d.microZ=-v*.319;d.contact=1;d.footPhase=t;d.hit=.34;d.pulse=.309;
    d.shoulder=1;d.refArm=190;d.span=480;d.t90=.28;
    d.baseX=30;d.baseY=-11.3;d.baseZ=7.9;d.lateral=h;d.longitudinal=v;
    d.rhythm=.61;d.bobHz=1.827;d.slideZ=s.sliding?-22.43:0;d.rollDeg=2*h;
    if(bones){
        auto& b=d.skeletal;
        b.mask=63;b.roll=.22*h;b.shift={.623*h,.54*v,1.13*v};
        for(int i=0;i<6;++i){
            const auto w=std::sin(t*9.3+i*.21);
            b.raw[i]=.43*w;b.angle[i]=w*1.81;b.drive[i]=w*2.96;b.filtered[i]=w*.76;
        }
    }
    r.update=31741ull+f;r.state=8;r.called=true;r.providerMask=1;r.stable=35;
    r.providerState="stable";
    for(auto& owner:r.owners)strcpy_s(owner,"Fallout4.exe");
    r.limited=t>=5.5&&t<6;r.accepted=true;r.level=5;r.reason=r.limited?"collision":"accepted";
    r.observed=r.worldMatched=r.preValid=r.postValid=r.nextValid=r.forwardValid=true;
    r.hasCameraObject=r.fieldValid=true;r.hasLens=f%15!=0;
    r.x=float(d.x);r.y=float(d.y);r.z=float(d.z);
    r.bx=12.85f;r.by=-7;r.bz=2.1f;r.distance=188.57f;r.fov=s.ads?59.22f:96.8f;
    r.collision=r.limited?.528f:1.f;r.costUs=1.8734f;
    r.preWorld={-81525.21f+float(t*245),12355.55f,751.3f};
    r.postWorld={r.preWorld.x+r.x,r.preWorld.y+r.y,r.preWorld.z+r.z};
    r.fx=r.postWorld.x;r.fy=r.postWorld.y;r.fz=r.postWorld.z;
    r.px=r.preWorld.x;r.py=r.preWorld.y;r.pz=r.preWorld.z;
    r.forward={float(std::sin(s.yaw)),float(std::cos(s.yaw)),0};
    r.delta=r.requestedWorld=r.immediate={r.x,r.y,r.z};
    r.localBefore=r.targetShoulder={r.bx,r.by,r.bz};
    r.localAfter={r.bx+r.x,r.by+r.y,r.bz+r.z};
    r.nextFrame=r.frame-1;r.nextUpdate=r.update-1;r.nextWorld=r.preWorld;r.nextLevel=5;
    r.rootOffset={1.2f,.4f,3.2f};r.sideBlend={0,0,0};
    if(r.hasLens){r.lensForward=r.forward;r.lensWorld=r.postWorld;}
    r.targetZoom=160;r.currentZoom=155.8f;r.cameraHeight=41.32f;r.savedZoom=159;
}

void replay(wof::Recorder& rec,CameraTrace& trace,const Receipt& r,Mode mode,bool batch){
#ifndef WOF_DIRECT74
    if(batch){
        trace.read(rec.beginCamera(mode.enabled),r,mode.detail);
        rec.endCamera();
        return;
    }
#else
    (void)batch;
#endif
    trace.read(rec,r,mode.detail);
}

bool run(const fs::path& folder,std::ofstream& timing,Mode mode,bool batch,int paced){
    auto rec=std::make_unique<wof::Recorder>();
    if(!fs::create_directory(folder)||!wof::RecorderFixture::start(*rec,folder,mode.enabled))return false;
    CameraTrace trace;
    unsigned frames=0;
    std::vector<long long> ns;
    ns.reserve(seconds*165);
    std::vector<ULONG64> cycles;
    cycles.reserve(seconds*165);
    for(const int hz:rates){
        if(paced&&hz!=paced)continue;
        ns.clear();
        cycles.clear();
        for(int i=0;i<hz*seconds;++i){
            if(paced)std::this_thread::sleep_for(std::chrono::microseconds(1'000'000/hz));
            CameraTrace::Ticket ticket;
            Receipt receipt;
            fixture(ticket,receipt,++frames,double(i)/hz,mode.bones);
            trace.submitTicket(ticket);
            ULONG64 c0{},c1{};
            if(paced&&!QueryThreadCycleTime(GetCurrentThread(),&c0))return false;
            const auto before=Clock::now();
            replay(*rec,trace,receipt,mode,batch);
            const auto after=Clock::now();
            if(paced&&!QueryThreadCycleTime(GetCurrentThread(),&c1))return false;
            cycles.push_back(c1-c0);
            ns.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(after-before).count());
        }
        // Do not charge offline report output or the final I/O barrier to a game update.
        rec->flush();
        for(size_t j=0;j<ns.size();++j)timing<<mode.name<<','<<hz<<','<<ns[j]<<','<<cycles[j]<<'\n';
    }
    auto lost=wof::RecorderFixture::dropped(*rec);
    rec.reset();
    unsigned rows=0;
    for(const auto& file:fs::directory_iterator(folder)){
        std::ifstream log(file.path());
        for(std::string row;std::getline(log,row);){
            if(row.find("] E7")==std::string::npos)return false;
            ++rows;
        }
        if(!log.eof())return false;
    }
    const auto events=1u+2u*(paced?1u:unsigned(std::size(rates)));
    const auto expected=mode.enabled?1u+(mode.detail?frames*(mode.bones?5u:4u):events*2u):0u;
    std::cout<<mode.name<<" matched="<<trace.matched<<" accepted="<<trace.accepted
             <<" missing="<<trace.dropped<<" lost="<<lost<<" rows="<<rows<<" expected="<<expected<<'\n';
    return trace.matched==frames&&trace.accepted==frames&&!trace.dropped&&!lost&&rows==expected;
}
}

int main(int argc,char** argv){
    if(argc!=3&&argc!=4)return 1;
    const std::string tag=argv[1],method=argv[2];
    if(tag.empty()||tag.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)return 2;
    if(method!="direct"&&method!="batch")return 3;
    const int paced=argc==4?std::stoi(argv[3]):0;
    if(argc==4&&std::find(std::begin(rates),std::end(rates),paced)==std::end(rates))return 8;
#ifdef WOF_DIRECT74
    if(method!="direct")return 4;
#endif
    const auto path=fs::absolute(fs::path("audit/E75/bench/results")/tag);
    if(!fs::create_directories(path))return 5;
    std::ofstream timing(path/"timings.csv");
    timing<<"mode,hz,ns,threadCycles\n";
    for(auto mode:cases){
        if(paced&&!std::string_view(mode.name).starts_with("bones"))continue;
        if(!run(path/mode.name,timing,mode,method=="batch",paced))return 6;
    }
    return timing.flush()?0:7;
}
