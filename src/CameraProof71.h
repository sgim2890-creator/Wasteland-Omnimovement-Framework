#pragma once
#include "DynamicCamera.h"
#include "Ownership/MovementOwnership.h"

namespace wof::camera7 {
// The locomotion ledger delegates Camera. The camera adapter borrows one
// placement only. Never put a camera failure in the horizontal lease ledger.
inline auto loaded3D(const Snapshot& s){return s.clock.loaded?s.clock.loaded:s.camSample.loaded;}
inline auto cameraRoot(const Snapshot& s){return s.clock.loaded?s.clock.root:s.camSample.root;}
inline auto cameraManager(const Snapshot& s){return s.camSample.manager?s.camSample.manager:s.clock.manager;}
struct CameraAuthority {
    static_assert(ownership::policy(ownership::Camera)==ownership::Policy::Delegated);
    ownership::Binding identity{};
    std::uint64_t serial=0;
    bool held=false;
    bool acquire(const Snapshot& s,unsigned epoch){
        const ownership::Binding next{s.player,cameraRoot(s),cameraManager(s),loaded3D(s),epoch,0};
        if(!held||identity!=next){identity=next;++serial;}
        return held=true;
    }
    void release(){held=false;identity={};}
};

struct Proof {
    std::uint64_t serial{},id{};
    int mode=0,axis=0;
    unsigned phase=0;
    double stable=0,begin=0;
    bool waiting=false,active=false;
    const char* label="idle";
    static const char* name(unsigned p){
        constexpr const char* stages[]={"waiting","baseX","left","centerX","right","returnX",
            "baseZ","up","centerZ","down","returnZ","baseY","back","centerY","close","returnY"};
        return p<=15?stages[p]:"unknown";
    }
    static constexpr double segment=.95+1.35+.95+1.35+1.10;
    bool busy()const{return active||waiting;}
    template<class Log>
    void event(Log& log,const Snapshot& s,const char* tag,const char* why){
        log.log("E71Proof frame=%llu time=%.6f proof=%llu mode=%d event=%s phase=%u axis=%d step=%s reason=%s",
            s.frame,s.time,id,mode,tag,phase,axis,name(phase),why);
    }
    template<class Log>
    void cancel(Log& log,const Snapshot& s,const char* why){
        if(busy())event(log,s,"cancel",why);
        waiting=active=false;phase=0;stable=begin=0;label=why;
    }
    template<class Log>
    void request(int cmd,Log& log,const Snapshot& s,bool enabled){
        if(cmd<1||cmd>5)return;
        cancel(log,s,cmd==5?"user":"replaced");
        if(cmd==5)return;
        mode=cmd;axis=mode==4?1:cmd;id=++serial;
        if(!enabled){label="cameraOff";event(log,s,"reject",label);return;}
        waiting=true;label="waiting";event(log,s,"pending","menuExit");
    }
    // Wall clock begins after a continuous stationary stretch. A menu cannot
    // consume a pending experiment. During playback any lost binding aborts it.
    template<class Log>
    bool step(Log& log,const Snapshot& s,bool still,const Options& opt,Demand& d){
        if(!busy())return false;
        d={};
        if(!still||!std::isfinite(s.time)){
            if(active)cancel(log,s,"movementOrView");
            else stable=0;
            return false;
        }
        if(waiting){
            if(!stable||s.time<stable)stable=s.time;
            if(s.time-stable<.60)return false;
            waiting=false;active=true;begin=s.time;
            event(log,s,"start","stationary");
            event(log,s,"axisStart","baseline");
        }
        double t=s.time-begin;
        if(t<0){cancel(log,s,"clock");return false;}
        if(t>=segment){
            event(log,s,"axisEnd","returned");
            if(mode!=4||axis==3){
                label="finished";event(log,s,"complete","sequenceOnly");
                active=false;phase=0;return false;
            }
            ++axis;begin+=segment;t-=segment;phase=0;
            event(log,s,"axisStart","baseline");
        }
        const unsigned part=t<.95?0:t<2.30?1:t<3.25?2:t<4.60?3:4;
        const unsigned code=(axis-1)*5+part+1;
        if(phase!=code){phase=code;label=name(code);event(log,s,"stage",label);}
        const auto pulse=[t](double at){return ease((t-at)/.44)*ease((at+1.80-t)/.45);};
        const auto a=pulse(.95),b=pulse(3.25);
        if(axis==1)d.x=std::min(24,opt.limitX)*(b-a);
        if(axis==2)d.z=std::min(18,opt.limitZ)*(a-b);
        if(axis==3)d.y=std::min(24,opt.limitY)*b-std::min(32,opt.limitY)*a;
        d.tx=d.x;d.ty=d.y;d.tz=d.z;d.ready=true;
        return true;
    }
};
}
