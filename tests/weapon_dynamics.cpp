#include "WeaponDynamics.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

// Exercise the production reader and lock release on synthetic equip records,
// with no game process, writable game files or Papyrus required.
namespace wof {
using P=std::uintptr_t;
using U=std::uint32_t;
struct Snapshot {
    WeaponDynamics dynamicsMass;
    P player=0, cell=0;
    U form=0;
    int camera=8, weapon=3;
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
bool supported=true;
bool layoutMatches(){return supported;}
template<class T> static T peek(P p) noexcept {return *reinterpret_cast<const volatile T*>(p);}
}
#include "WeaponDynamics.inl"
}

using namespace wof;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::abort();}}while(0)

struct alignas(8) Block {
    unsigned char data[0x400]{};
    P address() noexcept {return reinterpret_cast<P>(data);}
    template<class T=P> void set(U off,T val){std::memcpy(data+off,&val,sizeof(val));}
};

int main(){
    using namespace weapon_dynamics;
    auto neutral=[](WeaponDynamics d){
        CHECK(!d.massValid&&!d.massCached&&!d.massGeneration&&std::isnan(d.weaponMass));
        CHECK(d.bodyResponse()==1.);
        CHECK(d.normalizedMass==1&&d.weaponLagMultiplier==1&&d.cameraLagMultiplier==1&&
            d.bodyInertiaMultiplier==1&&d.recoveryMultiplier==1&&
            d.anticipationMultiplier==1&&d.shoulderLagMultiplier==1);
    };
    for(float x:{-1.f,0.f,.01f,201.f,1.e30f,std::numeric_limits<float>::quiet_NaN(),
                 std::numeric_limits<float>::infinity()})neutral(evaluate(7,x,true));
    neutral(evaluate(7,7,false));
    CHECK(evaluate(7,12,true).normalizedMass==1);
    CHECK(evaluate(7,.1f,true).normalizedMass==.55f);
    CHECK(evaluate(7,200,true).normalizedMass==1.65f);
    CHECK(evaluate(7,1.3f,true).normalizedMass<evaluate(7,2.f,true).normalizedMass);
    CHECK(evaluate(7,.1f,true).bodyResponse()==.75);
    CHECK(evaluate(7,12,true).bodyResponse()==1.);
    CHECK(evaluate(7,25,true).bodyResponse()>1.20);
    CHECK(evaluate(7,200,true).bodyResponse()==1.35);
    float prev=0;
    double response=.75;
    for(int i=1;i<=2000;++i){
        auto d=evaluate(7,i/10.f,true);
        CHECK(d.massValid&&d.normalizedMass>=prev&&d.normalizedMass>=.55f&&d.normalizedMass<=1.65f);
        CHECK(d.cameraLagMultiplier>=.8874f&&d.cameraLagMultiplier<=1.1626f);
        CHECK(d.bodyResponse()>=response&&d.bodyResponse()<=1.35);
        response=d.bodyResponse();
        prev=d.normalizedMass;
    }
    Block player,process,loaded,root,cell,middle,list,form,equipment,instance,second;
    Snapshot s;
    s.player=testPlayer=player.address();s.cell=cell.address();s.form=0xabc;
    player.set(0xb8,s.cell);player.set(0xf0,loaded.address());
    player.set(0x134,6u);player.set(0x300,process.address());
    loaded.set(8,root.address());process.set(8,middle.address());
    middle.set(0x3e0,root.address());middle.set(0x288,list.address());
    middle.set(0x290,2u);middle.set(0x298,1u);
    list.set(0,form.address());list.set(8,instance.address());list.set(0x20,equipment.address());
    form.set(0,base+formVtable);form.set(0x14,s.form);
    form.set<unsigned char>(0x1a,0x2b);form.set<unsigned char>(0x2cf,9);
    form.set(0x198,base+embeddedVtable);form.set(0x198+0xec,6.f);
    equipment.set(0,base+slide_ammo::dataVtable);
    instance.set(0,base+instanceVtable);instance.set<unsigned char>(0x137,9);
    instance.set(0xec,5.8f);second=instance;
    U epoch=1;
    auto next=[&](){++s.frame;observeWeaponDynamics(s,epoch);return s.dynamicsMass;};
    auto first=next();
    CHECK(first.massValid&&!first.massCached&&first.baseWeaponMass==6.f&&first.weaponMass==5.8f);
    auto same=next();CHECK(same.massCached&&same.massGeneration==first.massGeneration);
    instance.set(0xec,8.2f);
    auto modified=next();
    CHECK(!modified.massCached&&modified.massGeneration>same.massGeneration&&modified.weaponMass==8.2f);
    CHECK(modified.weaponLagMultiplier>first.weaponLagMultiplier);
    second.set(0xec,8.2f);list.set(8,second.address());
    CHECK(!next().massCached);CHECK(next().massCached);
    second.set(0x110,0x4000u);CHECK(!next().massCached);
    second.set(0x90,root.address());CHECK(!next().massCached);
    ++epoch;CHECK(!next().massCached);
    s.frame+=4;CHECK(!next().massCached);
    middle.set(0x280,111u);neutral(next());middle.set(0x280,0u);CHECK(!next().massCached);
    middle.set(0x284,1u);neutral(next());CHECK(slide_ammo::peek<U>(middle.address()+0x284)==1);
    middle.set(0x284,0u);
    list.set<P>(8,0);auto missing=next();neutral(missing);
    CHECK(missing.baseWeaponMass==6&&!std::strcmp(missing.massSource,"BaseOnly"));
    list.set(8,form.address()+0x198);neutral(next());
    list.set(8,instance.address());instance.set(0,base+embeddedVtable);neutral(next());
    instance.set(0,base+instanceVtable);
    list.set(0x28,form.address());middle.set(0x298,2u);neutral(next());
    middle.set(0x298,1u);s.camera=0;neutral(next());s.camera=8;
    s.weapon=0;neutral(next());s.weapon=3;
    s.clock.loaded=player.address();neutral(next());s.clock.loaded=loaded.address();
    s.clock.root=cell.address();neutral(next());s.clock.root=root.address();
    CHECK(next().massValid);
    player.set(0xb8,root.address());neutral(next());player.set(0xb8,s.cell);
    CHECK(!next().massCached);
    s.form++;neutral(next());s.form--;
    player.set(0x134,0u);neutral(next());player.set(0x134,6u);
    ++epoch;slide_ammo::supported=false;neutral(next());slide_ammo::supported=true;
    CHECK(next().massValid);
    // Simulate a disappearing instance during the protected read. Never
    // access a real process address: allocate our own inaccessible page.
    auto page=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_NOACCESS);
    CHECK(page);list.set(8,reinterpret_cast<P>(page));auto fault=next();neutral(fault);
    CHECK(!std::strcmp(fault.massReason,"unreadable"));
    CHECK(slide_ammo::peek<P>(middle.address()+0x280)==0);
    list.set(8,instance.address());CHECK(VirtualFree(page,0,MEM_RELEASE));
    auto recovered=next();CHECK(recovered.massValid&&!recovered.massCached);
    std::printf("Weapon dynamics passed %u checks. Synthetic equipment only.\n",checks);
}
