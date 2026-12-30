#pragma once
#include "MovementOwnership.h"
#include <algorithm>

// Input-side only. No engine objects, resource grants, or delayed callbacks.
namespace wof::intentbuf {
using ownership::Action;
using ownership::Id;
using ownership::Binding;
using Tick=std::int64_t;
inline Tick micros(double wall){
    return wall>=0&&wall<9.e12?std::llround(wall*1000000.):-1;
}
enum class Trigger { Press, Hold, Release, DoubleTap, LongPress, Chord };
struct Signal {
    bool pressed=false,released=false,held=false,chord=false;
};
struct Gesture {
    Tick down=-1,tap=-1;
    bool fired=false;
    bool observe(Trigger type,Signal s,Tick now,int ms){
        if(now<0||now<tap||now<down){*this={};return false;}
        if(s.released||!s.held){down=-1;fired=false;}
        if(s.pressed&&s.held){down=now;fired=false;}
        const Tick span=Tick(ms)*1000;
        switch(type){
        case Trigger::Press:return s.pressed;
        case Trigger::Release:return s.released;
        case Trigger::Hold:return s.held;
        case Trigger::Chord:return s.held&&s.pressed&&s.chord;
        case Trigger::DoubleTap:
            if(!s.pressed)return false;
            if(tap>=0&&now-tap<=span){tap=-1;return true;}
            tap=now;return false;
        case Trigger::LongPress:
            if(s.held&&!fired&&down>=0&&now-down>=span){fired=true;return true;}
            return false;
        }
        return false;
    }
};
enum class State { Idle, Requested, Pending, Ready, Consumed, Cancelled, Expired };
inline const char* name(State s){
    constexpr const char* words[]{"Idle","Requested","Pending","Ready","Consumed","Cancelled","Expired"};
    return words[unsigned(s)];
}
struct Policy {
    int ms=200;
    unsigned group=0,priority=0,limit=3;
    bool requireHeld=true,requireMovement=true;
    unsigned cancelMask=~0u;
};
struct Sample {
    Binding binding{};
    Id frame=0,sequence=0;
    Tick time=-1;
    double sim=0;
    bool held=false,moving=false;
    unsigned hazards=0;
};
struct Key {
    Action action=Action::None;
    Id id=0,generation=0;
    explicit operator bool()const{return id!=0;}
    bool operator==(const Key&)const=default;
};
struct Request {
    Key key{};
    State state=State::Idle;
    Policy policy{};
    Sample origin{};
    Id previousSession=0,previousLease=0,attemptFrame=0;
    Tick deadline=0,last=0;
    const char* reason="none";
    unsigned retries=0;
    bool live()const{return state==State::Requested||state==State::Pending||state==State::Ready;}
    bool valid(const Sample& s)const{
        return s.binding.valid()&&origin.binding==s.binding&&s.frame>=origin.frame&&s.time>=last&&
            !(s.hazards&policy.cancelMask)&&(!policy.requireHeld||s.held)&&(!policy.requireMovement||s.moving);
    }
};
class InputBufferManager {
    // Only simultaneous outstanding actions take space. Terminal slots are reusable.
    std::array<Request,6> slots{};
    Id serial=0,generation=1;
    std::array<Id,unsigned(Action::Crouch)+1> newest{};
    Request* lookup(Key k){
        if(k&&k.generation==generation)for(auto& r:slots)if(r.key==k)return &r;
        return nullptr;
    }
public:
    Id duplicates=0,merges=0;
    void reset(){
        ++generation;newest={};
        slots={};
    }
    const Request& get(Key k)const{
        static constexpr Request empty{};
        if(k&&k.generation==generation)for(const auto& r:slots)if(r.key==k)return r;
        return empty;
    }
    bool cancel(Key k,const char* why){
        auto r=lookup(k);
        if(!r||!r->live())return false;
        r->state=State::Cancelled;r->reason=why;return true;
    }
    bool check(Key k,const Sample& s){
        auto r=lookup(k);
        if(!r||!r->live())return false;
        if(!r->valid(s)){
            cancel(k,!s.held&&r->policy.requireHeld?"released":!s.moving&&r->policy.requireMovement?"neutral":
                s.hazards?"protected":"context");
            return false;
        }
        r->last=s.time;
        // A zero window permits just the registering sample. Otherwise [start,end).
        if(r->policy.ms?s.time>=r->deadline:s.frame!=r->origin.frame||s.time!=r->origin.time){
            r->state=State::Expired;r->reason="window";return false;
        }
        return true;
    }
    Key submit(Action a,Policy p,Sample s,Id previous=0,Id lease=0){
        if(!s.frame||!s.sequence||s.time<0||s.time>INT64_MAX-500000||a==Action::None||
           p.ms<0||p.ms>500||!s.binding.valid())return {};
        Request next{};
        next.origin=s;next.policy=p;next.last=s.time;
        if(!next.valid(s)||unsigned(a)>=newest.size()||s.sequence<newest[unsigned(a)])return {};
        Request* free=nullptr;
        for(auto& r:slots){
            // Other actions have different held and cancellation inputs.
            // Retire only globally stale clocks and bindings on submission.
            if(r.live()&&s.time>=r.last){
                if(r.origin.binding!=s.binding)cancel(r.key,"context");
                else if(r.policy.ms?s.time>=r.deadline:s.frame!=r.origin.frame){
                    r.state=State::Expired;r.reason="window";
                }
            }
            if(!r.live()){
                if(!free||r.key.id<free->key.id)free=&r;
                continue;
            }
            if(r.key.action==a){
                if(r.origin.sequence==s.sequence&&r.origin.binding==s.binding){
                    ++merges;return check(r.key,s)?r.key:Key{};
                }
                if(s.sequence<r.origin.sequence)return {};
                free=&r;
            }else if(p.group&&p.group==r.policy.group){
                if(r.policy.priority>=p.priority)return {};
                free=&r;
            }
        }
        if(!free||s.sequence==newest[unsigned(a)])return {};
        newest[unsigned(a)]=s.sequence;
        for(auto& r:slots)if(r.live()&&(r.key.action==a||(p.group&&p.group==r.policy.group)))
            cancel(r.key,"superseded");
        next.key={a,++serial,generation};
        next.state=State::Requested;next.previousSession=previous;next.previousLease=lease;
        next.deadline=s.time+Tick(p.ms)*1000;
        *free=next;return next.key;
    }
    bool defer(Key k,const Sample& s,const char* why){
        if(!check(k,s))return false;
        auto& r=*lookup(k);
        if(!r.policy.ms||r.retries>=r.policy.limit){cancel(k,"retryLimit");return false;}
        r.state=State::Pending;r.reason=why;return true;
    }
    // The adapter supplies fresh action-specific eligibility. A proposal is
    // not a receipt. Do not replay a proposal on a second filter callback.
    bool offer(Key k,const Sample& s,bool eligible){
        if(!check(k,s)||!eligible)return false;
        auto& r=*lookup(k);
        if(r.state==State::Ready||r.attemptFrame==s.frame)return false;
        if(r.state==State::Pending){
            if(r.retries>=r.policy.limit){cancel(k,"retryLimit");return false;}
            ++r.retries;
        }
        r.attemptFrame=s.frame;r.state=State::Ready;r.reason="eligible";return true;
    }
    bool consume(Key k,Id executedFrame,const Binding& binding){
        auto r=lookup(k);
        if(!r||r->state!=State::Ready||r->attemptFrame!=executedFrame||r->origin.binding!=binding){
            if(r&&r->state==State::Consumed)++duplicates;
            return false;
        }
        r->state=State::Consumed;r->reason="write";return true;
    }
};
}
