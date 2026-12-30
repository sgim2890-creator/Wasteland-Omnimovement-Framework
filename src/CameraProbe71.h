#pragma once
#include "CameraOutput.h"
#include <cmath>
#include <cstdint>

// Read-only AE 1.11.240 camera observations. The caller checks the active
// player/state/target before and after the native update, inside an SEH guard.
// No command magnitude or cached transform enters the node reader.
namespace wof::camera7::observation {
using Address=std::uintptr_t;
inline constexpr Address lensTable=0x2685e80;  // AL 1305073
inline bool aligned(Address p){
    return p>=65536&&p<0x00007fffffff0000ULL&&(p&7)==0;
}
template<class T> inline T load(Address p,Address offset){
    return *reinterpret_cast<const volatile T*>(p+offset);
}
inline Point readPoint(Address node,Address field){
    return {load<float>(node,field),load<float>(node,field+4),load<float>(node,field+8)};
}
inline bool valid(Point p,float limit=1.e7f){
    return std::abs(p.x)<=limit&&std::abs(p.y)<=limit&&std::abs(p.z)<=limit;
}
inline Point diff(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline float norm2(Point p){return p.x*p.x+p.y*p.y+p.z*p.z;}
inline bool direction(Point n,Point& out){
    const float sq=norm2(n);
    if(!(sq>.90f&&sq<1.10f))return false;
    const float inv=1.f/std::sqrt(sq);
    out={n.x*inv,n.y*inv,n.z*inv};
    return true;
}
struct Transform {
    Point local{},world{},forward{};
    bool worldValid{},hasForward{};
};
inline Transform node(Address root){
    Transform v;
    if(!aligned(root))return v;
    const auto local=readPoint(root,0x60);
    if(valid(local))v.local=local;
    // NiAVObject world translation and forward basis. The local position
    // can change before the world is propagated through the scene graph.
    const auto world=readPoint(root,0xa0);
    const float scale=load<float>(root,0xac);
    if(valid(world)&&std::isfinite(scale)&&scale>0.f&&scale<100.f){
        v.world=world;v.worldValid=true;
        v.hasForward=direction(readPoint(root,0x80),v.forward);
    }
    return v;
}
// Report an unambiguous perspective child only. No recursive scene walk,
// update call, or render-level claim. A child may lag the root independently.
inline void lens(Address image,Address root,Receipt& r){
    if(!aligned(root))return;
    const auto size=load<std::uint16_t>(root,0x132);
    if(!size||size>32||size>load<std::uint16_t>(root,0x130))return;
    const auto children=load<Address>(root,0x128);
    if(!aligned(children))return;
    Address eye=0;
    for(unsigned i=0;i<size;++i){
        const auto p=load<Address>(children,i*8);
        if(!aligned(p)||load<Address>(p,0)!=image+lensTable||load<Address>(p,0x28)!=root||
           load<unsigned char>(p,0x178))continue;
        if(eye)return;
        eye=p;
    }
    if(!eye)return;
    const auto t=node(eye);
    const auto nearPlane=load<float>(eye,0x170),farPlane=load<float>(eye,0x174);
    Point forward;
    if(!t.worldValid||!t.hasForward||!(nearPlane>0&&nearPlane<farPlane&&std::isfinite(farPlane))||
       !direction(readPoint(eye,0x150),forward)||norm2(diff(forward,t.forward))>.01f)return;
    r.hasLens=true;r.lensWorld=t.world;r.lensForward=forward;
    // Only use a centered perspective projection if both independent scales
    // agree with the frustum, the optical axis and the current root position.
    // A stale, off-center or orthographic lens cannot define Studio framing.
    if(!r.postValid||norm2(diff(t.world,r.postWorld))>.25f)return;
    const auto a=readPoint(eye,0x120),b=readPoint(eye,0x130);
    const float l=load<float>(eye,0x160),right=load<float>(eye,0x164);
    const float top=load<float>(eye,0x168),bottom=load<float>(eye,0x16c);
    const auto dot=[](Point x,Point y){return x.x*y.x+x.y*y.y+x.z*y.z;};
    const float fx=std::sqrt(norm2(a)),fy=std::sqrt(norm2(b));
    if(!(fx>.12f&&fx<8&&fy>.12f&&fy<8&&l<0&&right>0&&top>0&&bottom<0&&
        std::abs(l+right)<.01f&&std::abs(top+bottom)<.01f&&
        std::abs(dot(a,b))<.01f&&std::abs(dot(a,forward))<.01f&&std::abs(dot(b,forward))<.01f&&
        std::abs(fx*right-1)<.015f&&std::abs(fy*top-1)<.015f))return;
    r.tanX=1/fx;r.tanY=1/fy;
}
inline void stateFields(Address st,Receipt& r){
    const auto target=readPoint(st,0x60),base=readPoint(st,0x90),side=readPoint(st,0x9c);
    if(!valid(target)||!valid(base)||!valid(side))return;
    r.hasCameraObject=load<Address>(st,0xd0)!=0;
    r.targetShoulder=target;r.rootOffset=base;r.sideBlend=side;
    r.targetZoom=load<float>(st,0xe8);r.currentZoom=load<float>(st,0xec);
    r.cameraHeight=load<float>(st,0xf8);r.savedZoom=load<float>(st,0xfc);r.pitchZoom=load<float>(st,0x100);
    r.fieldValid=std::isfinite(r.targetZoom+r.currentZoom+r.cameraHeight+r.savedZoom+r.pitchZoom);
}
}
