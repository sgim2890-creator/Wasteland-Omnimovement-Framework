#include "MotionFrame66a.h"
#include "SlidePanel66a.h"
#include "ControlTrace66a.h"
#include <iostream>
#include <string>
#include <cstdarg>

using namespace wof;
#define VERIFY(x) do{ if(!(x)){std::cerr<<__LINE__<<" "#x<<"\n"; return 1;} }while(0)
struct Log {
    std::string text;
    void log(const char* fmt,...){
        char line[1024];
        va_list ap;
        va_start(ap,fmt);
        std::vsnprintf(line,sizeof line,fmt,ap);
        va_end(ap);
        text+=line;
    }
};
int main(){
    Snapshot s{},old{};
    s.player=1;s.camera=8;s.actor=0;s.yaw=3;s.time=1;s.frame=8;s.e4.token.generation=1;
    s.clock.simTime=.85;s.gameDt=.01f;s.revision=1;s.gun=6;
    motion::BodyMotion body;
    body.frame=s.frame;body.rigSerial=18;body.epoch=1;body.rev=1;
    body.haveSpeed=true;body.lastV={300.,0.,0.};
    motion::Output out;
    out.accelerationValid=true;out.worldAccel={0.,-2.,0.};out.speed=300.;
    auto read=[&](){return MotionFrame66a::sample(s,1,body,out,22,true,true,4.3);};
    const auto sample=read();
    VERIFY(sample.current(1,18,8,1.01)&&sample.ads&&sample.virtualSprint&&!sample.massValid);
    VERIFY(sample.velocity.x==300&&sample.acceleration.y==-2&&sample.commandGain==4.3);
    VERIFY(!sample.current(2,18,8,1.01)&&!sample.current(1,19,8,1.01));
    VERIFY(!sample.current(1,18,8,1.08)&&!sample.current(1,18,9,1.01));
    s.camera=0;VERIFY(!read().valid);
    s.camera=8;s.yaw=nanf32;VERIFY(!read().valid);s.yaw=0;
    s.slide.id=4;
    VERIFY(read().phase==MotionFrame66a::Phase::Idle);
    s.slide.lower=s.slide.reserve=true;
    s.slide.contact=true;s.slide.authorized=true;
    s.slide.distance=420;s.slide.progress=.6f;s.slide.actual=250;s.slide.error=2.5;
    VERIFY(read().phase==MotionFrame66a::Phase::Glide&&!read().propelled);
    s.slide.rising=true;VERIFY(read().phase==MotionFrame66a::Phase::Rise);
    s.slide.cleanupID=4;VERIFY(read().phase==MotionFrame66a::Phase::Cleanup);s.slide.cleanupID=0;
    SlidePanel66a panel;
    char msg[480]{};
    auto render=[&](){return panel.format(msg,s,old,1,false,true,"Signature430",true);};
    old=s;old.frame=7;old.time=.99;
    VERIFY(render()&&std::strstr(msg,"PENDING")&&!std::strstr(msg,"Owner WOF"));
    VERIFY(!render());
    s.time=1.25;old.time=1.24;old.slide.write=true;
    VERIFY(render()&&std::strstr(msg,"Owner WOF")&&std::strstr(msg,"6.00 m"));
    s.time=1.55;old.time=1.54;old.slide.id=2;
    VERIFY(render()&&!std::strstr(msg,"Owner WOF"));
    ControlTrace66a trace;Log log;
    trace.reset(1,1);
    s.slide.reject="slideActorBlocked";s.slide.actorBlockFlags=4;
    trace.observe(log,s,{});
    VERIFY(log.text.find("to=Suspended")!=std::string::npos&&log.text.find("actorBlocks=4")!=std::string::npos);
    s.slide.write=true;s.slide.reject="none";s.time=5;s.frame++;
    trace.observe(log,s,{});
    s.frame++;s.slide.actual=180;s.slide.error=11;
    trace.observe(log,s,{});
    VERIFY(log.text.find("state=diverged")!=std::string::npos);
    s.frame++;s.slide.error=4;trace.observe(log,s,{});
    VERIFY(log.text.find("state=aligned")!=std::string::npos);
    VERIFY(log.text.find("from=Suspended to=Active")!=std::string::npos&&log.text.find("E66aBudget")!=std::string::npos);
}

