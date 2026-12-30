#pragma once
#include <array>
#include <cstdint>
#include <cmath>
#include <type_traits>

// Value-only ledger. The caller serializes input/publication and the player
// filter. No engine pointers are dereferenced, and no destructor sends events.
namespace wof::ownership {
using Id=std::uint64_t;
using Mask=std::uint32_t;
enum class Action : unsigned char { None, VanillaLocomotion, Walk, Run, Sprint, TacticalSprint, Slide,
    Jump, Fall, Swim, Parkour, ExternalMovement, Recovery, Dive, Roll, Prone, Aim, Crouch };
inline const char* name(Action a){
    constexpr const char* actionNames[]{"None","Vanilla","Walk","Run","Sprint","TacticalSprint",
        "Slide","Jump","Fall","Swim","Parkour","External","Recovery","Dive","Roll","Prone","ADS","Crouch"};
    return actionNames[unsigned(a)];
}
enum Resource : Mask {
    Horizontal=1, Vertical=2, Direction=4, SprintState=8, Upper=16, Lower=32,
    Procedural=64, AP=128, Camera=256, Intent=512
};
enum class Policy { Exclusive, SharedRead, Additive, Delegated, Observed };
constexpr Policy policy(Resource r){
    switch(r){
    case Vertical: case Camera:return Policy::Delegated;
    case Procedural:return Policy::Additive;
    case Intent:return Policy::SharedRead;
    case Upper:return Policy::Observed;
    default:return Policy::Exclusive;
    }
}
constexpr Mask exclusive=Horizontal|Direction|SprintState|Lower|AP;
constexpr Mask claimable=exclusive|Intent|Procedural;
struct Binding {
    Id actor=0,root=0,manager=0,loaded=0;
    unsigned generation=0,rig=0;
    bool valid()const{return actor&&root&&manager&&loaded&&generation&&rig;}
    bool operator==(const Binding&)const=default;
};
struct Context {
    Binding binding{};
    Id frame=0;
    double wall=0;
    bool eligible=false,external=false,ground=false;
    bool ok()const{return binding.valid()&&frame&&std::isfinite(wall)&&wall>=0&&eligible&&!external;}
};
struct Token {
    Id id=0;
    explicit operator bool()const{return id!=0;}
    bool operator==(const Token&)const=default;
};
struct Lease {
    Token token{};
    Id session=0,lastFrame=0,lastWrite=0;
    Binding binding{};
    double since=0,lastTime=0;
    Mask resources=0;
    Action action=Action::None;
    bool suspended=false,cleanup=false,paid=false;
    const char* reason="none";
};
struct Counters {Id attempts=0,grants=0,releases=0,rejects=0,transfers=0;};
struct Manager {
private:
    // Fixed slots leave room for independent additive contributors.
    std::array<Lease,5> slots{};
    Id serial=0,written=0,charged=0;
    const char* reject="none";
    Lease retired{};
    Counters counts{};
    Lease* find(Token t){
        if(t)for(auto& l:slots)if(l.token==t)return &l;
        return nullptr;
    }
    bool fail(const char* why){reject=why;++counts.rejects;return false;}
    const char* check(Action a,Id session,Mask bits,const Context& c,Token replace)const{
        if(!c.ok())return c.external?"external":"invalidContext";
        if(!session||a==Action::None||!bits||(bits&~claimable))return "invalidClaim";
        if(!c.ground&&(bits&(Horizontal|Direction|SprintState|AP)))return "offGround";
        bool room=false;
        for(const auto& l:slots){
            if(!l.token||l.token==replace){room=true;continue;}
            if(l.binding!=c.binding)return "staleBinding";
            if(l.session==session&&l.action==a)return "duplicateRequest";
            if(l.resources&bits&exclusive)return "resourceBusy";
        }
        return room?nullptr:"capacity";
    }
    Token assign(Lease& l,Action a,Id session,Mask bits,const Context& c){
        l={};l.token={++serial};l.action=a;l.session=session;l.resources=bits;
        l.binding=c.binding;l.since=l.lastTime=c.wall;l.lastFrame=c.frame;
        ++counts.grants;reject="none";return l.token;
    }
    void retire(Lease& l,const char* reason){
        retired=l;retired.reason=reason;l={};++counts.releases;
    }
public:
    Lease GetSnapshot(Token t)const{
        if(t)for(const auto& l:slots)if(l.token==t)return l;
        return {};
    }
    Token GetOwner(Resource bit)const{
        if(policy(bit)==Policy::Exclusive)for(const auto& l:slots)
            if(l.resources&bit)return l.token;
        return {};
    }
    const char* GetRejectReason()const{return reject;}
    const Lease& lastRelease()const{return retired;}
    Counters stats()const{return counts;}
    bool CanAcquire(Action a,Id session,Mask bits,const Context& c)const{
        return !check(a,session,bits,c,{});
    }
    Token TryAcquire(Action a,Id session,Mask bits,const Context& c){
        ++counts.attempts;
        if(auto why=check(a,session,bits,c,{})){fail(why);return {};}
        for(auto& l:slots)if(!l.token)return assign(l,a,session,bits,c);
        return {};
    }
    bool Validate(Token t,const Context& c)const{
        const auto l=GetSnapshot(t);
        return l.token&&l.binding==c.binding&&c.ok()&&
            c.frame>=l.lastFrame&&c.frame-l.lastFrame<=1&&c.wall>=l.lastTime&&
            c.wall-l.lastTime<.12&&(!(l.resources&(Horizontal|Direction|SprintState|AP))||c.ground);
    }
    bool renew(Token t,const Context& c){
        auto* l=find(t);
        if(!l||!Validate(t,c)||l->suspended||l->cleanup)return fail("notRenewable");
        l->lastFrame=c.frame;l->lastTime=c.wall;return true;
    }
    Token TryTransfer(Token t,Action a,Id session,Mask bits,const Context& c){
        ++counts.attempts;
        auto* l=find(t);
        if(!l||!Validate(t,c)||l->cleanup||l->suspended||
           (l->action==a&&l->session==session)){fail("staleTransfer");return {};}
        if(auto why=check(a,session,bits,c,t)){fail(why);return {};}
        retire(*l,"transfer");++counts.transfers;
        return assign(*l,a,session,bits,c);
    }
    bool CanWrite(Token t,Resource r,const Context& c)const{
        const auto l=GetSnapshot(t);
        if(!Validate(t,c)||l.lastFrame!=c.frame||l.suspended||l.cleanup||
            !(l.resources&r)||policy(r)==Policy::SharedRead)return false;
        if(r==Horizontal||r==Direction)return written!=c.frame;
        return r!=AP||(charged!=c.frame&&!l.paid);
    }
    bool commit(Token t,const Context& c,bool direction){
        if(!CanWrite(t,Horizontal,c)||(direction&&!CanWrite(t,Direction,c)))return fail("writeDenied");
        written=c.frame;find(t)->lastWrite=c.frame;return true;
    }
    // Charge once on receipt, not on proposal. Sprint bills each interval,
    // slide bills only its first confirmed displacement.
    bool charge(Token t,const Context& c,Id receipt){
        auto* l=find(t);
        if(!l||!Validate(t,c)||l->suspended||l->cleanup||!(l->resources&AP)||
           charged==c.frame||l->paid||!receipt||receipt+1!=c.frame||
           receipt!=l->lastWrite)return fail("apReceipt");
        charged=c.frame;l->paid=l->action==Action::Slide;return true;
    }
    bool Suspend(Token t,const char* reason){
        auto* l=find(t);if(!l)return false;
        l->suspended=true;l->reason=reason;return true;
    }
    bool Resume(Token t,const Context& c){
        auto* l=find(t);
        if(!l||!l->suspended||l->cleanup||!Validate(t,c)||c.frame<=l->lastFrame)return fail("resumeDenied");
        l->suspended=false;l->reason="none";return renew(t,c);
    }
    bool ReleasePartial(Token t,Mask bits,bool cleanup=false){
        auto* l=find(t);
        if(!l||!bits||(l->resources&bits)!=bits)return false;
        l->resources&=~bits;
        if(!l->resources)retire(*l,"empty");
        else if(cleanup){l->cleanup=true;l->reason="pendingMask";}
        return true;
    }
    bool Release(Token t,const char* reason){
        if(auto* l=find(t)){retire(*l,reason);return true;}
        return false;
    }
    void Invalidate(const char* why){
        for(auto& l:slots)if(l.token)retire(l,why);
    }
};
static_assert(std::is_trivially_copyable_v<Manager>);
}
