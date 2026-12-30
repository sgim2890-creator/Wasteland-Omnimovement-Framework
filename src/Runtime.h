#pragma once
#include "Core.h"
#include <windows.h>
namespace wof {
void observeWeaponDynamics(Snapshot& s,std::uint64_t epoch) noexcept;
struct Message {const char* sender;U type,length;void* data;};
struct Messaging {U version;bool (*listen)(U,const char*,void(*)(Message*));};
struct Host {U version,runtime,editorVersion,editor;void* (*query)(U);U (*handle)();};
constexpr U gameVersion=0x010b0f00, hostVersion=0x00070090;
using InputFn=void(*)(P,P);
using FilterFn=void(*)(P,P,P);
using AngleFn=float(*)(float,float);
using TableFn=bool(*)(P,P);
using EarlyFn=void(*)(P,P,P,float);
extern EarlyFn originalEarly;
extern TableFn originalTable;
extern InputFn originalInput;
extern FilterFn originalFilter;
extern AngleFn originalAngle;
struct Buttons {
    // Ordered edges of the mapped game action, not inferred keyboard times.
    unsigned sprintEdges=0,pressBits=0;
    bool overflow=false,release=false,renewal=false;
    bool doublePress()const{
        if(!held||overflow||!renewal)return false;
        // A release and one press is a renewal, not two taps.
        bool first=false,gap=false;
        for(unsigned i=0;i<sprintEdges;i++){
            if(pressBits&(1u<<i)){if(first&&gap)return true;first=true;}
            else if(first)gap=true;
        }
        return false;
    }
    void sprintSample(bool active,bool pressed){
        if(!active||pressed){
            if(sprintEdges<32){if(pressed)pressBits|=1u<<sprintEdges;++sprintEdges;}
            else overflow=true;
        }
        if(!active){release=true;held=press=renewal=false;}
        else {held=true;press|=pressed;renewal|=release&&pressed;}
    }
    unsigned actionBits=0;
    bool held=false,press=false,sneak=false,jump=false,combat=false,opposedX=false,opposedY=false;
    U mask=0;
    bool secondary=false,otherCombat=false,primary=false;
};
Buttons events(P head);
bool install(InputFn input,FilterFn filter,AngleFn angle,TableFn table,Backend mode,EarlyFn early);
// Valid only for the verified player ActorValueOwner slot. Never patch or
// bypass an installed provider. Revalidate the saved chain at settlement.
struct APRouting {
    P target=0,module=0;
    unsigned char wrapper[0x1a9]{};
    bool bind(P slotAddress,P native);
    bool matches(P slotAddress,P native)const;
};
bool hydraOwnerMatches(P object,P module,P slotAddress,P native);
bool verifiedWadeTable(P target,P stock);
bool playerTableCaller(P address);
void showHUD(const char* text);
void hookStatus(InputFn input,FilterFn filter,TableFn table);
bool installGate();
bool redirect(P where,P target,bool indirect,const unsigned char* expected=nullptr);
bool installAnimationPump(void (*tick)());
void setTicket(P player);
unsigned passes();
bool third(P p);
bool slideCameraSample(const Snapshot& s);
const char* recheckSpeed(const Snapshot& s);
const char* recheck(const Snapshot& s,bool requireNonSprint);
void capture(Snapshot& s,P controls,const Buttons& b,const Settings& cfg,bool slideMotion=false);
void graph(Snapshot& s,bool detailed);
P animationSample(Snapshot& s);
// Observation only, invoked from the registered main-loop sample, never from a filter.
void sampleGraphAlignment(const Snapshot& s,Snapshot::PostureSample& sample);
const char* applyParentHeading(const Snapshot&,P,U,bool(*)(U,uint64_t),const Snapshot::PostureSample&);
// The current slot may be installed after plugin initialization.
struct NotifyRoute {
    P module=0;
    unsigned char code[0x551]{};
    bool checked=false;
    static bool contract(P target,P original,P image,P saved,bool intact){
        return original&&target&&image&&target==image+0x237190&&saved==original&&intact;
    }
    bool matches(P current,P original);
};
// Names have process-lifetime references. Never hand a graph object to F4SE.
struct EventNames {P start,stop,sprinting,sync,camera,driven;
    P armsOn{},armsOff{},weaponState{};};
EventNames currentEventNames();
using CurrentTask=bool(*)(U,uint64_t);
bool initSlideIdle();
bool verifiedSlideProvider();
bool legacyGraphUnavailable();
void useLowerGraph(bool verified);
const char* applySlideEntry(Snapshot&,P,U,CurrentTask);
const char* slideMovementBlock(Snapshot&);
bool sendLowerEvent(const Snapshot&,P,U,CurrentTask,int&,const char*&);
int observeSlideIdle(Snapshot&,U);
void observeSlideAmmo(Snapshot&,bool readReserve=true) noexcept;
bool dispatchSlideIdle(const Snapshot&,P,U,CurrentTask,int&,const char*&);
bool animationNotify(const Snapshot&,P,bool,int&,Integration&,EventNames,CurrentTask,bool arms=false);
void cacheAnimationProvider();
bool toggle(P p);
bool fullSupported();
PressCheck beforeSprintPress(bool inspectZoom);
void withdrawNewRequest(Snapshot&,const Snapshot&,PressCheck,bool same,bool previousFilter);
float spend(P p,float cost);
bool e4APReady();
float sprintCost(P player,float dt,CostTrace* trace=nullptr);
bool liveLease67(const Snapshot&);
bool refreshSlideNeutral67(const Snapshot&,P);
bool sameSpeedContext(const Snapshot& s);
float settleSprint(Snapshot& s,float amount);
float settleSlide(Snapshot& s,float amount);
void report(const char* text);
const wchar_t* dataPath(const wchar_t* suffix,wchar_t (&path)[MAX_PATH]);
}
