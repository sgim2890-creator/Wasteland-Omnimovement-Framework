#include "Runtime.h"
#include "CameraRuntime.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace wof;
namespace wof::camera7 {
 Command command;
 void submit(const Command& cmd) noexcept {command=cmd;}
 Receipt latest() noexcept {return {};}
}
struct Record{void log(const char*,...){ }};
#define CHECK(e) do{ if(!(e)){std::fprintf(stderr,"failed at %d: %s\n",__LINE__,#e);std::exit(1);} }while(false)
int main(){
  for(int fps:{30,60,90,120,144,165}){
    camera7::Options cfg{};cfg.legacy=true;cfg.limitX=26;cfg.limitY=38;cfg.limitZ=21;
    Record log;
    camera7::Runtime rt{};
    Snapshot s{},old{};Result prior{}; MotionFrame66a prev{};
    s.frame=1;s.player=0x1234000;s.cell=0xa011;s.camera=8;s.ground=1;s.stop=Stop::ok;
    s.clock.root=11;s.clock.manager=30;s.clock.loaded=45;
    s.pos={0,0,0};s.time=11;s.yaw=0;s.cameraPitch=0;s.actor=0;
    s.gun=5;s.weapon=3;s.e4.weaponType=9;s.e4.driven=0;s.graphDriven=-1;
    s.external=Yield::none;s.camSample.worldFOV=100;
    s.gameDt=.85f/fps;
    int generation=1;
    auto tick=[&](bool safe=true){
       s.camSample.x=s.pos.x+24;s.camSample.y=s.pos.y-206;s.camSample.z=s.pos.z+55;
       rt.update(s,old,prior,prev,cfg,generation,safe,2560./1080,log,[&](){return s.time;},[](auto...){});
       auto c=camera7::command;
       old=s;
       if(old.slide.reserve){old.stop=Stop::limited; old.guard="slideExclusive";}
       if(c.enabled){
         CHECK(c.player==s.player&&c.frame==s.frame&&c.expectedCell==s.cell&&c.expectedLoaded==s.clock.loaded);
         if(cfg.legacy)CHECK(std::abs(c.x)<=26&&std::abs(c.y)<=38&&std::abs(c.z)<=21);
         else CHECK(std::isfinite(c.x+c.y+c.z));
       }
       ++s.frame;s.time+=1./fps;
       return c.enabled;
    };
    CHECK(!tick()); CHECK(!tick()); CHECK(tick());
    for(int i=0;i<fps;++i){s.pos.y+=350*s.gameDt;CHECK(tick());}
    CHECK(camera7::command.y<-1);
    s.slide.reserve=true;s.slide.lower=true;s.slide.mask=1;s.slide.id=1000;
    float minimum=0;
    for(int i=0;i<2*fps;++i){
        s.gameDt=(i<fps?.85f:1.f)/fps;
        s.pos.y+=260*s.gameDt;s.slide.progress=i/(2.f*fps);CHECK(tick());
        minimum=std::min(minimum,camera7::command.z);CHECK(rt.sent.sliding);
    }
    CHECK(minimum<-4);
    std::printf("%d fps normal + SlideExclusive OK, slide Z min %.4f\n",fps,minimum);
    s.slide={};
    auto prime=[&](){tick();tick();CHECK(tick());};
    for(auto stop:{Stop::otherCamera,Stop::armor,Stop::external,Stop::loading,Stop::controls,Stop::actor,Stop::menu,Stop::combat,Stop::air,Stop::invalid}){
        s.stop=stop; CHECK(!tick()); s.stop=Stop::ok; prime();
    }
    ++s.cell;CHECK(!tick());prime();
    ++s.clock.loaded;CHECK(!tick());prime();
    ++s.clock.root;CHECK(!tick());prime();
    ++s.clock.manager;CHECK(!tick());prime();
    ++generation;CHECK(!tick());prime();
    s.camera=0;CHECK(!tick());s.camera=8;prime();
    s.external=Yield::traversal;CHECK(!tick());s.external=Yield::none;prime();
    s.e4.driven=1;CHECK(!tick());s.e4.driven=0;prime();
    s.secondaryHeld=true;s.gun=6; tick(); CHECK(!camera7::command.enabled||camera7::command.ads);
    s.secondaryHeld=false;s.gun=5; prime();
    s.time+=.3; CHECK(!tick());prime();
    CHECK(!tick(false));prime();
    cfg.enabled=false;CHECK(!tick());cfg.enabled=true;prime();
    cfg.legacy=false;s.gun=6;s.secondaryHeld=true;s.camSample.safeWeapon=true;
    s.camSample.adjustEnabled=0;s.camSample.adjust=0;s.camSample.animator=0;
    prime();const auto oldSerial=rt.owner.serial;
    ++s.cell;CHECK(tick());CHECK(rt.owner.serial>oldSerial&&camera7::command.goal.right>0);
    ++s.cell;++s.clock.root;CHECK(!tick());prime();
    ++s.cell;s.pos.y+=300;CHECK(!tick());prime();
    s.gameDt=NAN; const bool invalid=tick();CHECK(!invalid);
    std::printf("%d fps all guards passed; nonfinite current gameDt sent=%d\n",fps,invalid);
  }
}
