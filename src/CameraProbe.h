#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace wof {
struct CameraSample {
    // Camera binding for stationary observations with no movement provider.
    std::uintptr_t loaded=0,root=0;
    static constexpr float missing=std::numeric_limits<float>::quiet_NaN();
    float x=missing,y=missing,z=missing,preX=missing,preY=missing,preZ=missing;
    float worldFOV=missing,adjust=missing,animator=missing,zoom=missing;
    // Only when the actor-dependent branch cannot alter the answer.
    // Neither this candidate nor worldFOV is the final rendered projection.
    float resolvedFOV=missing;
    int adjustEnabled=-1;
    std::uintptr_t manager{};
    bool detached{};
    bool safeWeapon=false; // presentation only, never a locomotion grant
    const char* status="unavailable";
};

// Optional diagnostics on the existing, authorized player-camera input path.
// No camera hooks, scene-graph walks, virtual dispatch or retained game objects.
// Only use after Runtime.cpp has validated 1.11.240 and the singleton binding.
class CameraProbe {
    using Addr=std::uintptr_t;
    static constexpr Addr playerTable=0x25aa6d8; // AL 474615
    static constexpr Addr thirdTable=0x2522a88; // AL 728085
    static constexpr Addr playerType=0x3072db0; // AL 4854440
    static constexpr Addr thirdType=0x2fc9f18; // AL 4844220
    static constexpr Addr translation=0x102d9d0; // AL 2248458
    static constexpr Addr update=0x102cd50; // AL 2248456
    static constexpr Addr fovDefault=0x1029fb0; // AL 2248400
    static constexpr Addr fovRead=0x1029eb0; // AL 2248398
    static constexpr Addr worldSetting=0x2f4cf60; // AL 2666593
    static inline Addr image{};
    static inline bool worldReady{},adjustReady{};

    template<class T> static T field(Addr p,std::size_t offset) noexcept {
        T value;
        std::memcpy(&value,reinterpret_cast<const void*>(p+offset),sizeof(T));
        return value;
    }
    template<std::size_t N>
    static bool at(Addr p,const char (&bytes)[N]) noexcept {
        return std::memcmp(reinterpret_cast<const void*>(p),bytes,N-1)==0;
    }
    static bool finitePosition(float x,float y,float z) noexcept {
        return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);
    }
public:
    // Only compare known module locations. Never follow a modified vtable entry.
    static bool validate(Addr module) noexcept {
        image=0;
        worldReady=adjustReady=false;
        if(!module||
           field<Addr>(module+playerTable-8,0)!=module+0x2a53638||
           field<Addr>(module+thirdTable-8,0)!=module+0x29832d0||
           field<std::uint32_t>(module+0x2a53638,12)!=playerType||
           field<std::uint32_t>(module+0x29832d0,12)!=thirdType||
           !at(module+playerType+16,".?AVPlayerCamera@@\0")||
           !at(module+thirdType+16,".?AVThirdPersonState@@\0")||
           field<Addr>(module+thirdTable,13*8)!=module+translation||
           !at(module+translation,"\x8b\x41\x48\x89\x02\x8b\x41\x4c\x89\x42\x04\x8b\x41\x50\x89\x42\x08\xc3")||
           !at(module+update+0x4ce,"\xf3\x44\x0f\x10\x5f\x54\xf3\x44\x0f\x10\x67\x58\xf3\x44\x0f\x10\x6f\x5c")||
           !at(module+update+0x125,"\xf3\x0f\x5c\x87\xec\x00\x00\x00\xf3\x0f\x11\x8f\xec\x00\x00\x00"))
            return false;
        // Keep state positions usable even if the FOV routine is customized.
        worldReady=field<Addr>(module+worldSetting,8)==module+0x26a0c78&&
            at(module+0x26a0c78,"fDefaultWorldFOV:Display\0")&&
            at(module+fovDefault+0x10,"\xf3\x0f\x10\x0d\x98\x2f\xf2\x01\xf3\x0f\x11\x89\x68\x01\x00\x00");
        adjustReady=worldReady&&
            at(module+fovRead,"\x40\x57\x48\x83\xec\x30\x80\xb9\xa9\x01\x00\x00\x00\x48\x8b\xf9\x0f\x29\x74\x24\x20")&&
            at(module+fovRead+0x15,"\xf3\x0f\x10\xb1\x68\x01\x00\x00\x0f\x84\x97\x00\x00\x00\xf3\x0f\x58\xb1\x70\x01\x00\x00")&&
            at(module+fovRead+0xb0,"\x75\x08\xf3\x0f\x58\xb7\x7c\x01\x00\x00\x0f\x28\xc6");
        image=module;
        return true;
    }
    // cam and state must be the live pair already checked by cameraBlock.
    static CameraSample read(Addr cam,Addr state) noexcept {
        CameraSample out;
        if(!image||!cam||!state)return out;
        if(field<Addr>(cam,0)!=image+playerTable||field<Addr>(state,0)!=image+thirdTable||
           field<Addr>(cam,0x28)!=state||field<Addr>(cam,0x120)!=state||
           field<Addr>(state,0x18)!=cam||field<std::uint32_t>(state,0x20)!=8){
            out.status="identityMismatch";return out;
        }
        const float x=field<float>(state,0x48),y=field<float>(state,0x4c),z=field<float>(state,0x50);
        if(!finitePosition(x,y,z)){out.status="invalidTranslation";return out;}
        out.x=x;out.y=y;out.z=z;
        const float px=field<float>(state,0x54),py=field<float>(state,0x58),pz=field<float>(state,0x5c);
        if(finitePosition(px,py,pz)){out.preX=px;out.preY=py;out.preZ=pz;}
        const float zoom=field<float>(state,0xec);
        if(zoom>=0&&zoom<=1)out.zoom=zoom;
        out.status="stateOnly";
        if(!worldReady)return out;
        const float world=field<float>(cam,0x168);
        if(!(world>0&&world<180))return out;
        out.worldFOV=world;
        out.status="worldOnly";
        if(!adjustReady)return out;
        const int enabled=field<unsigned char>(cam,0x1a9);
        const float adjust=field<float>(cam,0x170),animator=field<float>(cam,0x17c);
        if(enabled>1||!std::isfinite(adjust)||!std::isfinite(animator))return out;
        out.adjustEnabled=enabled;out.adjust=adjust;out.animator=animator;
        const float candidate=enabled?world+adjust:world;
        if((!enabled||animator==0)&&candidate>0&&candidate<180)out.resolvedFOV=candidate;
        out.status="ok";
        return out;
    }
};
}
