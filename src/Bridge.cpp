#include "Runtime.h"
#include <bcrypt.h>
#include <array>
#include <cstring>
#include <memory>
extern "C" {
    void WofAdmission();
    alignas(8) volatile LONG64 gatePlayer=0;
    uintptr_t gateCamera=0;
    volatile LONG gatePasses=0;
}
namespace wof {
void setTicket(P p){InterlockedExchange64(&gatePlayer,LONG64(p));}
unsigned passes(){return unsigned(InterlockedCompareExchange(&gatePasses,0,0));}

// A 7-byte comparison leaves room for an indirect call via a read-only
// pointer. The separate 5-byte Native call needs a nearby jump relay.
static void* nearby(P where){
    SYSTEM_INFO si{};GetSystemInfo(&si);
    const P step=si.dwAllocationGranularity;
    const P start=where&~(step-1);
    for(P d=step;d<0x7ff00000;d+=step){
        for(P p:{start+d,start-d}){
            MEMORY_BASIC_INFORMATION region{};
            if(VirtualQuery((void*)p,&region,sizeof region)&&region.State==MEM_FREE)
                if(void* page=VirtualAlloc((void*)p,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE))return page;
        }
    }
    return nullptr;
}
bool redirect(P where,P target,bool indirect,const unsigned char* expected){
    auto page=static_cast<unsigned char*>(nearby(where));
    if(!page)return false;
    unsigned char call[7]{0xff,0x15,0,0,0,0,0x90};
    const auto size=indirect?7u:5u;
    auto disp=int32_t(P(page)-where-(indirect?6:5));
    if(indirect){
        memcpy(page,&target,8);
        memcpy(call+2,&disp,4);
    }else{
        // jmp qword ptr [rip+0]
        page[0]=0xff;page[1]=0x25;
        memcpy(page+6,&target,8);
        call[0]=0xe8;memcpy(call+1,&disp,4);
    }
    DWORD old=0,tmp=0;
    if(!VirtualProtect(page,4096,indirect?PAGE_READONLY:PAGE_EXECUTE_READ,&tmp)||
       !FlushInstructionCache(GetCurrentProcess(),page,16)||
       !VirtualProtect((void*)where,size,PAGE_EXECUTE_READWRITE,&old)){
        VirtualFree(page,0,MEM_RELEASE);return false;
    }
    // Load/PostPostLoad only, before the first game update.
    if(expected&&memcmp((const void*)where,expected,size)!=0){
        VirtualProtect((void*)where,size,old,&tmp);
        VirtualFree(page,0,MEM_RELEASE);
        return false;
    }
    memcpy((void*)where,call,size);
    VirtualProtect((void*)where,size,old,&tmp);
    FlushInstructionCache(GetCurrentProcess(),(void*)where,size);
    return true;
}
static bool moduleMatches(HMODULE mod,DWORD size,const UCHAR (&digestExpected)[32],
                          U imageSize,U timestamp,U rva,U length){
    wchar_t path[MAX_PATH]{};
    auto n=GetModuleFileNameW(mod,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    std::unique_ptr<unsigned char[]> bytes(new(std::nothrow) unsigned char[size]);
    if(!bytes){CloseHandle(file);return false;}
    DWORD read=0;
    bool ok=GetFileSize(file,nullptr)==size&&ReadFile(file,bytes.get(),size,&read,nullptr)&&read==size;
    CloseHandle(file);
    if(!ok)return false;
    UCHAR digest[32]{};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,bytes.get(),size,digest,32)<0||
       memcmp(digest,digestExpected,32))return false;
    auto base=(unsigned char*)mod;
    auto nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    if(nt->OptionalHeader.SizeOfImage!=imageSize||nt->FileHeader.TimeDateStamp!=timestamp)return false;
    auto section=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<nt->FileHeader.NumberOfSections;++i,++section){
        if(section->VirtualAddress>rva||section->VirtualAddress+section->SizeOfRawData<rva+length)continue;
        P off=P(section->PointerToRawData)+rva-section->VirtualAddress;
        if(off+length>size)return false;
        return !memcmp(base+rva,bytes.get()+off,length);
    }
    return false;
}
static bool supported(HMODULE mod){
    constexpr UCHAR expected[]{0xf5,0xdc,0xb2,0x1a,0x72,0x70,0xf2,0x77,0xe9,0x5d,0x63,0xf0,0xa5,0x48,0x9f,0xe0,
        0x28,0x29,0x6b,0x10,0xcc,0x9d,0x20,0x48,0x57,0xa0,0x96,0x76,0x92,0x55,0x5e,0x9a};
    return moduleMatches(mod,6556160,expected,0x649000,0x6b0e0ada,0x14800,0x2a0);
}
bool verifiedWadeTable(P target,P stock){
    // Called only for backends that actually require the speed table.
    const auto mod=GetModuleHandleW(L"WadeInWaterRD.dll");
    constexpr UCHAR wadeHash[]{0x0a,0x0a,0x4f,0xc5,0x70,0x78,0x8d,0x57,0x2f,0x6b,0x5d,0x6e,0xb2,0x6a,0x32,0x9f,
        0xc9,0x21,0x1f,0x2b,0x0c,0xed,0x9a,0x7b,0xa4,0x80,0xac,0x3c,0x22,0x0d,0x31,0xd1};
    return mod&&target==P(mod)+0xc910&&moduleMatches(mod,924672,wadeHash,0xe6000,0x6aa583f9,0xc910,0x180)&&
        *reinterpret_cast<const P*>(P(mod)+0xdd4d0)==stock;
}
// Hydra 1.0.2.0 wraps the existing slot and forwards both branches to
// the function saved by its installer. See tools/verify_hydra.py.
static bool readableSpan(P address,P size){
    MEMORY_BASIC_INFORMATION m{};
    if(!address||!VirtualQuery(reinterpret_cast<const void*>(address),&m,sizeof m)||
       m.State!=MEM_COMMIT||(m.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !(m.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY|
                    PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
    const auto offset=address-P(m.BaseAddress);
    return offset<m.RegionSize&&size<=m.RegionSize-offset;
}
static P pointerAt(P address){return *reinterpret_cast<const P*>(address);}
bool hydraOwnerMatches(P object,P module,P slotAddress,P native){
    return module&&native&&slotAddress&&!(object%alignof(P))&&readableSpan(object,0x78)&&
        pointerAt(object)==module+0x5734d0&&pointerAt(object+0x20)==slotAddress&&
        pointerAt(object+0x68)==native&&pointerAt(object+0x70)==module+0xeb3a0;
}
bool APRouting::matches(P slotAddress,P native)const{
    if(!target||!native||!slotAddress||pointerAt(slotAddress)!=target)return false;
    if(!module)return target==native;
    return target==module+0xeb3a0&&readableSpan(target,sizeof wrapper)&&
        !memcmp(reinterpret_cast<const void*>(target),wrapper,sizeof wrapper)&&
        readableSpan(module+0x937e70,sizeof(P))&&
        hydraOwnerMatches(pointerAt(module+0x937e70),module,slotAddress,native);
}
bool APRouting::bind(P slotAddress,P native){
    *this={};
    if(!slotAddress||!native)return false;
    const P live=pointerAt(slotAddress);
    if(live==native){target=native;return true;}
    auto mod=GetModuleHandleW(L"Hydra.dll");
    constexpr UCHAR digest[]{
        0xa6,0x40,0xdd,0x7f,0x70,0x5f,0xf6,0xa9,0xdd,0xb0,0x91,0xb5,0x96,0x8e,0xc3,0xfc,
        0xed,0x67,0x62,0x90,0x67,0x4c,0xb2,0xa8,0x7a,0xf9,0x95,0x42,0x69,0x31,0xa9,0x1c};
    if(!mod||live!=P(mod)+0xeb3a0||
       !moduleMatches(mod,11830272,digest,0xb4d000,0x69f7a1f1,0xeb3a0,sizeof wrapper))return false;
    module=P(mod);target=live;
    memcpy(wrapper,reinterpret_cast<const void*>(target),sizeof wrapper);
    if(matches(slotAddress,native))return true;
    report("E4 AP Hydra wrapper present but saved chain unverified");
    *this={};return false;
}
// MWB 3.1.0 installs PlayerCharacter's animation holder slot 1 late.
// Only call a known wrapper whose downstream pointer is still the game.
// The file is checked once. No file operations in the steady-state path.
bool NotifyRoute::matches(P current,P original){
    if(!current||!original)return false;
    if(current==original)return true;
    const auto mod=GetModuleHandleW(L"MWB.dll");
    if(!mod||current!=P(mod)+0x237190)return false;
    if(!checked){
        checked=true;
        constexpr UCHAR digest[]{
            0x0a,0xf5,0xd0,0x01,0x73,0x15,0x02,0xb2,0xb3,0x9b,0x7f,0xa0,0xcb,0x19,0x52,0x14,
            0x3d,0x8e,0x96,0x50,0x2e,0x6b,0x5d,0xdb,0x32,0xf0,0xbc,0xfc,0xaf,0x96,0x34,0x0a};
        if(!moduleMatches(mod,6391296,digest,0x623000,0x6b1c748f,0x237190,sizeof code))return false;
        module=P(mod);
        memcpy(code,reinterpret_cast<const void*>(current),sizeof code);
    }
    if(module!=P(mod)||!readableSpan(current,sizeof code)||!readableSpan(module+0x5bb3f8,sizeof(P)))
        return false;
    return contract(current,original,module,pointerAt(module+0x5bb3f8),
                    !memcmp(reinterpret_cast<const void*>(current),code,sizeof code));
}
bool installGate(){
    auto mod=GetModuleHandleW(L"ZKFluidMovement.dll");
    if(!mod||!supported(mod))return false;
    gateCamera=P(GetModuleHandleW(nullptr))+0x30e6e58; // validated ID 4796065
    return redirect(P(mod)+0x14a3b,P(WofAdmission),true,nullptr);
}
}
