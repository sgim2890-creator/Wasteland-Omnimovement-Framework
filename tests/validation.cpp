// The input PE is read as data only. No process attachment, executable mapping
// or game code execution. Mutations are confined to this test's private vector.
#include "Runtime.h"
#include "CameraProbe.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
namespace wof {bool testE46aBindings();bool testGameplayReady();bool testLoopVerified();bool testAnimationReady();const char* testPressPath(bool&); bool testValidation(P,const wchar_t*,Backend,bool&,bool&);}
using namespace wof;
namespace {
constexpr U inputSlot=0x2571a30;
constexpr U earlySlot=0x256d798+8;  // ID 1488087 slot 1, original 2233281
constexpr U filterSlot=0x256d798+56;
constexpr U speedSlot=0x256d520+80;
// Distinct callback addresses even with linker identical-code folding.
// All are sentinels: installation alone must never invoke any of them.
volatile unsigned called=0;
void inputStub(P,P){called=1;}
void filterStub(P,P,P){called=2;}
void earlyStub(P,P,P,float){called=3;}
float angleStub(float,float){called=4;return 0;}
bool tableStub(P,P){called=5;return false;}
bool foreignTable(P,P){called=6;return false;}
void foreignEarly(P,P,P,float){called=7;}
}
int verifyOffline(const wchar_t* exe,const wchar_t* library){
    std::ifstream file(exe,std::ios::binary);
    auto read=[&](size_t off,void* out,size_t n){
        return bool(file.seekg(off).read(static_cast<char*>(out),n));
    };
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 pe{};
    if(!read(0,&dos,sizeof dos)||dos.e_lfanew<=0||dos.e_lfanew>0x1000||
       !read(dos.e_lfanew,&pe,sizeof pe)||pe.Signature!=IMAGE_NT_SIGNATURE||
       pe.OptionalHeader.SizeOfImage!=0x425a000||pe.FileHeader.TimeDateStamp!=0x6a727fcc)return 1;
    std::vector<unsigned char> image(pe.OptionalHeader.SizeOfImage);
    if(!read(0,image.data(),0x1000))return 2;
    for(unsigned i=0;i<pe.FileHeader.NumberOfSections;++i){
        IMAGE_SECTION_HEADER part{};
        if(!read(dos.e_lfanew+sizeof pe+sizeof part*i,&part,sizeof part))return 3;
        if(!part.SizeOfRawData)continue;
        if(size_t(part.VirtualAddress)+part.SizeOfRawData>image.size()||
           !read(part.PointerToRawData,image.data()+part.VirtualAddress,part.SizeOfRawData))return 4;
    }
    const P base=P(image.data());
    auto pointer=[&](U slot){
        P value{};
        memcpy(&value,image.data()+slot,sizeof value);
        return value;
    };
    auto put=[&](U slot,P value){memcpy(image.data()+slot,&value,sizeof value);};
    for(U slot:{inputSlot,earlySlot,filterSlot,speedSlot,0x256d798u+40,0x256d450u+24,0x256c938u+0x488,
                0x2f34798u,0x2f348e8u,0x2f1fde8u,0x2f1fdd0u,0x2f1fe18u,0x2f1fe00u,0x2f1d7a0u,0x256d520u+168,0x256d520u+248,
                0x256d450u+8,0x256d450u+48,0x25aa6d8u-8,0x2522a88u-8,
                0x2522a88u+13*8,0x2f4cf60u+8}){
        put(slot,pointer(slot)+base-pe.OptionalHeader.ImageBase);
    }
    for(unsigned index:{1,2,4,19,20,21}){
        const U slot=0x256d358+index*8;
        put(slot,pointer(slot)+base-pe.OptionalHeader.ImageBase);
    }
    if(pointer(earlySlot)!=base+0xd7f8a0)return 10;
    bool graph=false,hud=false;
    auto test=[&](Backend b){return testValidation(base,library,b,graph,hud);};
    if(!test(Backend::Hybrid)||!graph||!hud)return 5;
    // Only the private PE copy is mutated. Another plugin's OnIdle
    // hook must remain compatible. A touched loop tail must fail closed.
    if(!testLoopVerified())return 190;
    image[0xc315bb]^=1;
    if(!testLoopVerified())return 191;
    image[0xc315bb]^=1;
    for(U probe:{0xc314f0u,0xc31510u,0xc316dbu,0xc316ddu,0xc316deu,0xc316e2u,0x22af2e0u,0x22af34cu}){
        image[probe]^=1;
        if(!test(Backend::E2)||testLoopVerified()||!testAnimationReady())return 192;
        image[probe]^=1;
    }
    if(!test(Backend::Hybrid)||!testLoopVerified())return 193;
    // Check the live-write guard separately from the input decision. Bind the
    // singleton addresses to test storage only, with no game calls.
    {
        alignas(16) std::array<unsigned char,0x1000> player{};
        alignas(16) std::array<unsigned char,0x200> camera{},state{};
        auto field=[](auto& bytes,unsigned at,auto value){
            memcpy(bytes.data()+at,&value,sizeof(value));
        };
        const P p=P(player.data()),cam=P(camera.data()),st=P(state.data());
        put(0x31ede50,p);put(0x30e6e58,cam);
        field(image,0x32dd36c,1u);field(camera,0x64,1u);
        field(camera,0x20,cam);field(camera,0x28,st);field(camera,0x120,st);
        camera[0x30]=1;field(state,0x20,8u);field(state,0x18,cam);
        // Sample two known fixture objects only. No virtual functions are called.
        field(camera,0,base+0x25aa6d8);
        field(state,0,base+0x2522a88);
        field(state,0x48,-32.f);field(state,0x4c,40.f);field(state,0x50,92.f);
        field(state,0x54,-41.f);field(state,0x58,53.f);field(state,0x5c,97.f);
        field(state,0xec,.5f);
        field(camera,0x168,100.f);field(camera,0x170,-5.f);
        camera[0x1a9]=1;
        if(!CameraProbe::validate(base))return 60;
        const auto beforeCamera=camera,beforeState=state;
        auto sample=[&]{return CameraProbe::read(cam,st);};
        const auto view=sample();
        if(std::strcmp(view.status,"ok")||view.x!=-32||view.y!=40||view.z!=92||
           view.preX!=-41||view.preY!=53||view.preZ!=97||view.zoom!=.5f||view.worldFOV!=100||
           view.adjustEnabled!=1||view.adjust!=-5||view.resolvedFOV!=95||
           camera!=beforeCamera||state!=beforeState)return 61;
        field(camera,0x17c,4.f);
        if(std::isfinite(sample().resolvedFOV)||sample().animator!=4)return 62;
        camera[0x1a9]=0;
        if(sample().resolvedFOV!=100||sample().adjustEnabled!=0)return 63;
        field(state,0x20,0u);if(std::isfinite(sample().x))return 64;
        field(state,0x20,8u);field(state,0x48,nanf32);
        if(std::isfinite(sample().y))return 65;
        field(state,0x48,-32.f);
        // A changed FOV routine must not take down XYZ or movement. A changed
        // translation binding must disable the camera readings alone.
        image[0x1029eb0]^=1;
        if(!CameraProbe::validate(base)||sample().x!=-32||sample().worldFOV!=100||
           std::isfinite(sample().resolvedFOV))return 66;
        image[0x1029eb0]^=1;image[0x102d9d0]^=1;
        if(CameraProbe::validate(base)||std::isfinite(sample().x)||!test(Backend::E2))return 67;
        image[0x102d9d0]^=1;
        if(!CameraProbe::validate(base))return 68;
        puts("Offline camera probe passed: read-only XYZ, zoom, FOV branches and optional failure.");
        field(player,0xb8,p);field(player,0xf0,p);field(player,0x300,p);
        Snapshot s;s.stop=Stop::ok;s.player=s.cell=p;s.actions=0x114106;
        field(player,0x134,s.actions);field(player,0x130,0x800000a5u);
        if(recheck(s,true)||!recheck(s,false))return 21;
        for(U gun:{2u,4u,6u,7u,8u,15u}){
            field(player,0x134,(s.actions&~0x3c000u)|(gun<<14));
            if(!recheck(s,true))return 22;
        }
        field(player,0x134,s.actions);field(player,0x130,0x800001a9u);
        if(!recheck(s,true)||recheck(s,false))return 23;
        field(player,0x130,0x800000a5u);field(state,0x20,0u);
        if(!recheck(s,true))return 24;
        field(state,0x20,8u);field(player,0x43c,0x08000000u);
        if(!recheck(s,true))return 25;
        field(player,0x43c,0u);
        if(recheck(s,true))return 26;
        s.speed.ready=s.speed.permitted=true;
        if(recheckSpeed(s))return 193;
        state[0x129]=1;
        if(!recheckSpeed(s))return 194;
        s.speed.ads=true;s.actions=(s.actions&~0x3c000u)|(6u<<14);
        field(player,0x134,s.actions);
        if(recheckSpeed(s)||!recheck(s,true))return 195;
        camera[0x1aa]=1;
        if(!recheckSpeed(s))return 196;
        camera[0x1aa]=0;
        field(player,0x134,(s.actions&~0x3c000u)|(8u<<14));
        if(!recheckSpeed(s))return 197;
        field(player,0x134,s.actions);field(player,0x130,0x800001a9u);
        if(!recheckSpeed(s))return 198;
        field(player,0x130,0x800000a5u);
        field(state,0x20,0u);
        if(!recheckSpeed(s))return 199;
        put(0x31ede50,0);put(0x30e6e58,0);
        puts("Offline recheck passed: drawn Ready, ADS, fire, reload, vanilla, blocked movement and POV.");
    }
    if(!test(Backend::E2)||!testAnimationReady())return 88;
    if(!testGameplayReady())return 201;
    if(!testE46aBindings())return 211;
    for(U point:{0xd7fda3u,0x165bab0u,0x1e43acfu,0x2f34798u,0x2f1fe18u,0xcc9670u,
                 0x256c938u+0x488,0x68b540u,0xd7fe41u,0xca72b0u,0x2a0350u,0x621514u,0x308113u}){
        image[point]^=1;
        if(testE46aBindings()||!test(Backend::E2))return 212;
        image[point]^=1;
    }
    puts("E46a offline damper, clock and AP observations verified, modified paths rejected.");
    image[0x6f9400+0x5c7]^=1;
    if(!test(Backend::E2)||testGameplayReady()||!testAnimationReady())return 202;
    image[0x6f9400+0x5c7]^=1;
    if(!test(Backend::E2)||!testGameplayReady())return 203;
    puts("E46 offline gameplay signatures, optional failure and ADS filter rechecks passed.");
    if(!e4APReady())return 91;
    {
        constexpr P mod=0x11000000,native=0x22000000;
        P slot=native;
        NotifyRoute notify;
        constexpr P mwb=mod+0x237190;
        if(!notify.matches(native,native)||notify.matches(native+1,native)||
           !NotifyRoute::contract(mwb,native,mod,native,true)||
           NotifyRoute::contract(mwb+1,native,mod,native,true)||
           NotifyRoute::contract(mwb,native,mod,native+1,true)||
           NotifyRoute::contract(mwb,native,mod,native,false))return 114;
        puts("Notify route: native, verified owner, changed slot, downstream and wrapper rejection.");
        APRouting path;
        if(!path.bind(P(&slot),native)||!path.matches(P(&slot),native))return 110;
        ++slot;
        if(path.matches(P(&slot),native)||path.bind(P(&slot),native)||path.target)return 111;
        std::array<P,15> hook{};
        hook[0]=mod+0x5734d0;hook[4]=P(&slot);hook[13]=native;hook[14]=mod+0xeb3a0;
        auto accepts=[&](P p){return hydraOwnerMatches(p,mod,P(&slot),native);};
        P p=P(hook.data());
        if(!accepts(p)||accepts(0)||accepts(8)||accepts(p+1))return 112;
        for(int i:{0,4,13,14}){
            hook[i]^=1;
            if(accepts(p))return 113;
            hook[i]^=1;
        }
        puts("AP provider checks: native, slot change, unknown, invalid owner and all four holder fields.");
    }
    for(auto site:{0x46e690,0xcca350,0x6ceab0,0xcc9b40,0x256d450+48,0xcb1751}){
        image[site]^=1;
        if(!test(Backend::E2)||e4APReady()||!testAnimationReady())return 92;
        image[site]^=1;
    }
    for(auto site:{0x167dae0,0xcb2d90,0x167de30,0x256d358+8}){
        image[site]^=1;
        if(!test(Backend::E2)||testAnimationReady())return 89;
        image[site]^=1;
    }
    image[0x167d4a0]^=1;
    if(!test(Backend::E2)||graph||!testAnimationReady())return 90;
    puts("Independent animation validation isolated from legacy release and movement.");
    for(auto b:{Backend::Hybrid,Backend::BackProbe,Backend::BackTable})
        if(!test(b)||graph||!hud)return 6;
    image[0xa37270]^=1;
    if(!test(Backend::BackProbe)||graph||hud)return 7;
    image[0xd7ff30]^=1;
    if(test(Backend::BackProbe))return 8;
    image[0xd7ff30]^=1;
    image[inputSlot]^=1;
    if(test(Backend::BackTable))return 9;
    image[inputSlot]^=1;
    image[0xa37270]^=1;

    // Reproduce the combined 0.1.1 conflict without copying either mod.
    // The graph dependency is still changed; a foreign provider owns slot 10.
    put(speedSlot,P(foreignTable));
    for(auto mode:{Backend::BackProbe,Backend::BackRequest,Backend::Observe,Backend::E1,Backend::E2}){
        if(!test(mode)||graph||!hud)return 11;
    }
    for(auto mode:{Backend::BackTable,Backend::Hybrid,Backend::Native}){
        if(test(mode))return 12;
    }
    const P savedEarly=pointer(earlySlot);
    put(earlySlot,P(foreignEarly));
    if(test(Backend::BackRequest)||pointer(earlySlot)!=P(foreignEarly))return 27;
    if(!test(Backend::BackProbe)||graph||!hud||pointer(earlySlot)!=P(foreignEarly))return 13;
    put(earlySlot,savedEarly);
    for(U slot:{inputSlot,filterSlot}){
        image[slot]^=1;
        if(test(Backend::BackProbe)||test(Backend::E2))return 14;
        image[slot]^=1;
    }
    // WOF_TEST directs the real install routine to the vector via testValidation.
    // Only pointer values in the fixture are changed. Never dispatch those slots.
    const P savedInput=pointer(inputSlot),savedFilter=pointer(filterSlot);
    if(!install(inputStub,filterStub,angleStub,tableStub,Backend::E2,earlyStub))return 42;
    if(pointer(inputSlot)!=P(inputStub)||pointer(filterSlot)!=P(filterStub)||
       pointer(earlySlot)!=P(earlyStub)||pointer(speedSlot)!=P(foreignTable)||called)return 43;
    if(!fullSupported())return 69;
    // An altered SprintHandler call on the fixture must invalidate only
    // the Full Forward guard. Neither input callbacks nor the toggle run.
    constexpr U sprintCall=0xde06c0+0x4b;  // ID 2234889
    image[sprintCall]^=1;
    const bool incorrectlyEnabled=fullSupported();
    image[sprintCall]^=1;
    if(incorrectlyEnabled||!fullSupported()||called)return 70;
    puts("Offline Full Forward guard passed: mismatched SprintHandler call disabled.");
    // Only emulate the layout in the PE data vector. Do not follow a jump.
    constexpr U handler=0xde06c0;
    bool wrapped=false;
    if(testPressPath(wrapped)||wrapped)return 71;
    image[handler]=0xe9;
    if(fullSupported()||testPressPath(wrapped)||!wrapped)return 72;
    for(U off:{handler+5, sprintCall, 0xd764d0u+18, 0xd7e830u+0x145, earlySlot, filterSlot}){
        image[off]^=1;
        const auto failed=testPressPath(wrapped);
        image[off]^=1;
        if(!failed||called)return 73;
    }
    image[handler]=0xcc;
    if(!testPressPath(wrapped))return 74;
    image[handler]=0x40;
    if(testPressPath(wrapped)||wrapped||!fullSupported()||called)return 75;
    puts("Offline Full entry: post-load wrapper isolated, code and slot mismatches rejected.");
    put(inputSlot,savedInput);put(filterSlot,savedFilter);put(earlySlot,savedEarly);
    if(!install(inputStub,filterStub,angleStub,tableStub,Backend::E1,earlyStub))return 40;
    if(pointer(inputSlot)!=P(inputStub)||pointer(filterSlot)!=P(filterStub)||
       pointer(earlySlot)!=P(earlyStub)||pointer(speedSlot)!=P(foreignTable)||called)return 41;
    put(inputSlot,savedInput);put(filterSlot,savedFilter);put(earlySlot,savedEarly);
    if(!install(inputStub,filterStub,angleStub,tableStub,Backend::BackRequest,earlyStub))return 28;
    for(unsigned index:{1,2,4,19,20,21}){
        const U slot=0x256d358+index*8;
        put(slot,pointer(slot)+base-pe.OptionalHeader.ImageBase);
    }
    if(pointer(earlySlot)!=P(earlyStub)||pointer(speedSlot)!=P(foreignTable))return 29;
    put(inputSlot,savedInput);put(filterSlot,savedFilter);put(earlySlot,savedEarly);
    if(!test(Backend::BackProbe)||graph||!hud)return 15;
    if(!install(inputStub,filterStub,angleStub,tableStub,Backend::BackProbe,earlyStub))return 16;
    if(pointer(inputSlot)!=P(inputStub)||pointer(filterSlot)!=P(filterStub)||
       pointer(earlySlot)!=P(earlyStub)||pointer(speedSlot)!=P(foreignTable))return 17;
    if(P(originalInput)!=savedInput||P(originalFilter)!=savedFilter||
       P(originalEarly)!=savedEarly||called!=0)return 18;
    // Repeat with an occupied early observer. The main filter must still be
    // installed while leaving both foreign slots intact.
    put(inputSlot,savedInput);
    put(filterSlot,savedFilter);
    put(earlySlot,P(foreignEarly));
    if(!install(inputStub,filterStub,angleStub,tableStub,Backend::BackProbe,earlyStub))return 19;
    if(pointer(inputSlot)!=P(inputStub)||pointer(filterSlot)!=P(filterStub)||
       pointer(earlySlot)!=P(foreignEarly)||pointer(speedSlot)!=P(foreignTable)||called!=0)return 20;
    puts("Offline regression passed: combined graph and speed-slot conflicts isolated; "
         "BackProbe installed in test memory only; no callbacks executed.");
    return 0;
}
