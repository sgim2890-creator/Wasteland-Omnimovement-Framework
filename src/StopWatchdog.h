#pragma once
#include "Core.h"

namespace wof {
// No game pointers are dereferenced here. One receipt per generation.
// A label such as Vanilla/External is not authority to create or erase a debt.
struct StopWatchdog {
    uint64_t id=0;
    U generation=0;
    bool linked=false,ack=false,pausedForInput=false;
    unsigned sent=0,failedChecks=0;
    double lastCheck=-1;
    void arm(Ownership& t){
        *this={};id=t.id;generation=t.generation;t.watchArmed=true;t.watchResult="armed";
    }
    bool tracks(const Ownership& t)const{
        return id&&id==t.id&&generation==t.generation;
    }
    void sentStop(Ownership& t,double ms,bool accepted){
        if(!tracks(t)||!std::isfinite(ms))return;
        if(!sent)t.firstStop=ms;
        ++sent;ack|=accepted;failedChecks=0;
        t.extraStops=sent-1;t.stop=ms;
        t.watchResult=sent==1?"monitoring":"retrySent";
    }
    void distance(Ownership& t,const Snapshot& old,const Snapshot& s)const{
        if(!sent||!tracks(t))return;
        // A lower bound. Never charge a whole interval that straddles dispatch.
        if(old.time*1000<t.firstStop||s.frame!=old.frame+1||s.time<=old.time||
           s.time-old.time>=.12||old.player!=s.player||old.cell!=s.cell||
           old.camera!=8||s.camera!=8||old.stop!=Stop::ok||s.stop!=Stop::ok||
           externalAnimation(old)||externalAnimation(s)){
            t.partialXY=true;return;
        }
        const double step=std::hypot(double(s.pos.x)-old.pos.x,double(s.pos.y)-old.pos.y);
        if(std::isfinite(step))t.afterStopXY+=step;
        else t.partialXY=true;
    }
    enum class Action { wait, primary, retry, failed };
    Action poll(Ownership& t,double now){
        if(!tracks(t)||!linked||!t.pending||!t.proof)return Action::wait;
        const double ms=1000*now;
        // Refused tasks are not engine deliveries. Bound their own retry budget.
        if(failedChecks>=3)return Action::failed;
        if(failedChecks&&now-lastCheck<.08)return Action::wait;
        if(!sent)return Action::primary;
        if(sent>=3)return ms-t.stop>=700.?Action::failed:Action::wait;
        // Accepted exits in session 082545 needed 304-346 ms. Never interrupt
        // a normal blend at 80/200 ms. A rejected exit has no such grace.
        const double due=ack?(sent==1?380.:760.):(sent==1?80.:200.);
        if(ms-t.firstStop<due||ms-t.stop<(ack?380.:80.))return Action::wait;
        return Action::retry;
    }
};
}
