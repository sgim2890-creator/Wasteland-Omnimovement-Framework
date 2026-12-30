#pragma once
#include "InputBuffer.h"
namespace wof::ownership {
// A short one-shot recheck. Holds input intent only. The action adapter must
// still pass live entry checks, acquire its own lease and issue a receipt.
struct Recheck75 {
    intentbuf::InputBufferManager queue{};
    intentbuf::Key key{};
    Id cell{},weapon{},direction{},revision{},origin{},lastOffer{};
    const char* event="none";
    bool pending()const{return key&&queue.get(key).live();}
    double remaining(double time)const{
        return pending()?std::max(0.,double(queue.get(key).deadline-intentbuf::micros(time))*.001):0.;
    }
    void discard(const char* why){
        if(pending()){queue.cancel(key,why);event=why;}
        key={};
    }
    bool begin(Action action,const intentbuf::Sample& obs,Id room,Id form,Id dir,Id rev,int ms){
        discard("superseded");
        // A tap, not a held acceleration. Releasing movement or sprint
        // cancels immediately. Holding C cannot extend this absolute deadline.
        key=queue.submit(action,{ms,1,2,1,false,true},obs);
        if(!key||!queue.defer(key,obs,"bindingRecheck"))return false;
        cell=room;weapon=form;direction=dir;revision=rev;origin=obs.frame;
        event="buffered";return true;
    }
    bool offer(const intentbuf::Sample& obs,Id room,Id form,Id dir,Id rev,bool ready){
        if(!pending()||obs.frame<=origin||obs.frame==lastOffer)return false;
        if(room!=cell||weapon!=form||direction!=dir||revision!=rev){discard("context");return false;}
        if(!queue.check(key,obs)){event=queue.get(key).reason;key={};return false;}
        if(!ready||!queue.offer(key,obs,true))return false;
        lastOffer=obs.frame;event="offered";
        return true;
    }
    void complete(const intentbuf::Sample& obs){
        if(queue.consume(key,obs.frame,obs.binding))event="admitted";
        else discard("handoffRejected");
        key={};
    }
};

// Keep retry accounting separate from the lifetime of movement resources.
// An alarm invalidates provisional measurements only, never a live lease.
struct Watch75 {
    const char* why="none";
    double lostAt=-1,elapsedMs=-1,lastAlarm=-5,lastReady=-5,healthySince=-1;
    unsigned attempts{},restored{},consecutive{},flaps{};
    bool pending{},alarm{};
    void lost(double now,const char* reason){
        if(!pending){lostAt=now;pending=true;flaps=now-lastReady<.35?flaps+1:0;}
        why=reason;
    }
    void recovered(double now){
        if(pending){++restored;elapsedMs=std::max(0.,(now-lostAt)*1000.);}
        pending=alarm=false;lastReady=now;consecutive=0;healthySince=-1;
    }
    bool poll(double now,bool healthy,bool blocked){
        if(!healthy||!blocked){healthySince=-1;return false;}
        if(healthySince<0)healthySince=now;
        if((now-healthySince<1.25&&consecutive<2&&flaps<3)||now-lastAlarm<1.25)return false;
        lastAlarm=now;alarm=true;healthySince=now;consecutive=flaps=0;
        return true;
    }
};
}
