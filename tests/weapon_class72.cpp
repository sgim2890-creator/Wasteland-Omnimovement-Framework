#include "WeaponDynamics.h"
#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

// The fixture emulates only the already-observed form layout. The category,
// cache, mass, lock and exception handling below are the production code.
namespace wof {
using P=std::uintptr_t;
using U=std::uint32_t;
struct Snapshot {
    WeaponDynamics dynamicsMass;
    P player=0,cell=0;
    U form=0;
    int camera=8,weapon=3;
    std::uint64_t frame=0;
    struct {int weaponType=9;} e4;
    struct {P loaded=0,root=0;} clock;
};
constexpr P base=0x140000000ull;
bool animationReady=true;
P testPlayer=0;
template<U Id> P addr(){
    static_assert(Id==4798212);
    return reinterpret_cast<P>(&testPlayer);
}
namespace slide_ammo {
constexpr P dataVtable=0x256aee0;
bool layoutMatches(){return true;}
P watched=0;
unsigned probes=0;
template<class T> static T peek(P p) noexcept {
    if(p==watched)++probes;
    return *reinterpret_cast<const volatile T*>(p);
}
}
#include "WeaponDynamics.inl"
}

using namespace wof;
using namespace wof::weapon_dynamics;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::abort();}}while(0)
struct alignas(8) Record {
    unsigned char bytes[0x400]{};
    P ptr() noexcept {return reinterpret_cast<P>(bytes);}
    template<class T> void set(U index,T value){std::memcpy(bytes+index,&value,sizeof(value));}
};

int main(){
    auto kind=[](std::initializer_list<U> ids){
        CameraKeywords keys;
        for(auto k:ids)keys.add(k);
        return keys.category();
    };
    CHECK(kind({})==0&&kind({0x04a0a2,0xdeadbeef})==0);
    CHECK(kind({0x04a0a0})==1&&kind({0x04a0a0,0x04a0a1})==0);
    CHECK(kind({0x04a0a1,0x188a5a,0x1a6aef})==2);
    CHECK(kind({0x04a0a1,0x04a0a2})==3&&kind({0x226455})==3);
    CHECK(kind({0x226454,0x04a0a1})==4&&kind({0x1e325d,0x04a0a1})==5);
    CHECK(kind({0x04a0a3})==7&&kind({0x22575d,0x04a0a3})==7);
    CHECK(kind({0x1e325d,0x226454})==0&&kind({0x04a0a3,0x188a5a})==0);

    Record player,cell,proc,middle,loaded,root,form,slot,gun,equip,kw,list,item;
    Snapshot s;
    s.player=testPlayer=player.ptr();s.cell=cell.ptr();s.form=0xabc;
    player.set(0xb8,s.cell);player.set(0xf0,loaded.ptr());
    player.set(0x134,6u);player.set(0x300,proc.ptr());
    loaded.set(8,root.ptr());proc.set(8,middle.ptr());middle.set(0x3e0,root.ptr());
    middle.set(0x288,slot.ptr());middle.set(0x290,1u);middle.set(0x298,1u);
    slot.set(0,form.ptr());slot.set(8,gun.ptr());slot.set(0x20,equip.ptr());
    equip.set(0,base+slide_ammo::dataVtable);form.set(0,base+formVtable);
    form.set(0x14,s.form);form.set<unsigned char>(0x1a,0x2b);form.set<unsigned char>(0x2cf,9);
    form.set(0x198,base+embeddedVtable);form.set(0x198+0xec,6.f);
    gun.set(0,base+instanceVtable);gun.set<unsigned char>(0x137,9);gun.set(0xec,7.f);
    gun.set(0x80,kw.ptr());kw.set(0x10,list.ptr());kw.set(0x18,1u);
    list.set(0,item.ptr());item.set<unsigned char>(0x1a,4);item.set(0x14,0x226454u);
    U epoch=1;
    auto tick=[&](){
        ++s.frame;
        observeWeaponDynamics(s,epoch);
        CHECK(!slide_ammo::peek<P>(middle.ptr()+0x280));
        const auto m=s.dynamicsMass;
        CHECK(m.massValid&&m.weaponMass==7.f&&m.bodyResponse()==evaluate(6.f,7.f,true).bodyResponse());
        return m;
    };
    slide_ammo::watched=gun.ptr()+0x80;
    const auto initial=tick();
    CHECK(initial.cameraClass==4&&!initial.massCached);
    const unsigned probes=slide_ammo::probes;
    CHECK(probes>0);
    for(int i=0;i<10000;++i){
        auto m=tick();
        CHECK(m.massCached&&m.cameraClass==4&&m.massGeneration==initial.massGeneration);
    }
    CHECK(slide_ammo::probes==probes);
    kw.set(0x18,129u);++epoch;CHECK(tick().cameraClass==0);
    kw.set(0x18,1u);item.set<unsigned char>(0x1a,0x2b);++epoch;CHECK(tick().cameraClass==0);
    auto page=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_NOACCESS);
    CHECK(page);list.set(0,reinterpret_cast<P>(page));++epoch;
    auto unreadable=tick();
    CHECK(!unreadable.cameraClass&&!unreadable.massCached&&tick().massCached);
    CHECK(VirtualFree(page,0,MEM_RELEASE));
    gun.set(0x80,P{});list.set(0,item.ptr());item.set<unsigned char>(0x1a,4);
    form.set(0x160,list.ptr());form.set(0x168,1u);item.set(0x14,0x04a0a0u);
    ++epoch;CHECK(tick().cameraClass==1);
    s.camera=0;++s.frame;observeWeaponDynamics(s,epoch);
    CHECK(!s.dynamicsMass.massValid&&!s.dynamicsMass.cameraClass);
    std::printf("E7.2 camera weapon class: %u checks, cache hit and unreadable keyword isolation passed.\n",checks);
}
