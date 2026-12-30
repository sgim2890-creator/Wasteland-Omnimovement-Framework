#include "CameraOutput.h"
#include "CameraProbe71.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <intrin.h>

// Adapted from the user's Wasteland Motion Camera 0.2.8 AE recovery route C.
// Position path is camera-local translation. No mouse, quaternion, zoom,
// root, collision output, persistent shoulder setting or look target ownership.
namespace wof::camera7 {
namespace {
using P=std::uintptr_t;
using U=std::uint32_t;
using B=unsigned char;
using Clock=std::chrono::steady_clock;
constexpr P third=0x2522a88, update=0x102cd50, rotation=0x102ecb0, place=0x102e8a0,
            collide=0x102f6a0, callSite=update+0x3d8;
constexpr P originalCall=0xf6854800001773e8ull;
struct Symbol { P id,offset; };
constexpr Symbol symbols[]{
    {728085,third},{2248456,update},{2248473,rotation},{2248472,place},{2248477,collide},
    {2248457,0x102d9c0},{2248458,0x102d9d0},{474615,0x25aa6d8},{4796065,0x30e6e58},
    {4798212,0x31ede50},{2698072,0x32dd36c},{4796314,0x30e8930},{4797733,0x30f9fd0},
    {4796297,0x30e88b0},{2664603,0x2f39390},{2664605,0x2f393a8},
    {1305073,observation::lensTable}
};
P module{},relay{},linked{};
std::atomic<bool> hooked{},faulted{};
template<class T=P> T read(P address,P offset=0) noexcept {
    T t;
    std::memcpy(&t,reinterpret_cast<void*>(address+offset),sizeof t);
    return t;
}
bool library(const wchar_t* path){
    FILE* f{};
    if(_wfopen_s(&f,path,L"rb")||!f)return false;
    P count=0;
    bool seen[std::size(symbols)]{};
    bool valid=fread(&count,8,1,f)==1&&count>0&&count<=2000000;
    Symbol rows[256];
    while(valid&&count){
        const auto n=std::min(count,std::size(rows));
        if(fread(rows,sizeof(Symbol),n,f)!=n){valid=false;break;}
        for(P i=0;i<n;++i)for(P j=0;j<std::size(symbols);++j)if(rows[i].id==symbols[j].id){
            if(seen[j]||rows[i].offset!=symbols[j].offset)valid=false;
            seen[j]=true;
        }
        count-=n;
    }
    valid=valid&&std::fgetc(f)==EOF&&!std::ferror(f);
    std::fclose(f);
    return valid&&std::all_of(std::begin(seen),std::end(seen),[](bool b){return b;});
}
// image addresses mapped in this process, separate preferred VA for offline tests.
bool matches(P image,P va){
    const auto mz=read<IMAGE_DOS_HEADER>(image);
    if(mz.e_magic!=IMAGE_DOS_SIGNATURE||mz.e_lfanew<0x40||mz.e_lfanew>4096)return false;
    const auto pe=read<IMAGE_NT_HEADERS64>(image,mz.e_lfanew);
    if(pe.Signature!=IMAGE_NT_SIGNATURE||pe.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
       pe.FileHeader.TimeDateStamp!=0x6a727fcc||pe.OptionalHeader.SizeOfImage!=0x425a000)return false;
    const P u=image+update,p=image+place,t=image+third;
    return read(t,11*8)==va+update&&read(t,12*8)==va+0x102d9c0&&
        read(t,13*8)==va+0x102d9d0&&read(t,20*8)==va+rotation&&
        read(u)==0xa88d485355c48b48ull&&read(image+rotation)==0x894840ec83485540ull&&
        read(u,0x213)==0x8b4c000000a092ffull&&read(u,0x224)==0x75f685486050ff41ull&&
        read(u,0x3cd)==0x2024548d48c68b4cull&&read(u,0x3d5)==0x00001773e8cf8b48ull&&
        read(u,0x3d8)==originalCall&&u+0x3dd+0x1773==p&&
        read(u,0x3dd)==0x000576840ff68548ull&&read(u,0x4ce)==0x44f3545f100f44f3ull&&
        read(u,0x585)==0x44f3545f100f44f3ull&&read(u,0x597)==0x0000a09e5c0f44f3ull&&
        read(u,0xb89)==0x8b41604189068b41ull&&read(p)==0xd0ec814855c48b48ull&&
        read(p,0x238)==0x44f36c5e100f44f3ull&&read(p,0x293)==0x44f30846100f45f3ull&&
        read(p,0x2e0)==0x44f31056590f41f3ull&&read(p,0x374)==0x4689d78b4948468bull&&
        read(p,0x38c)==0xbc8b4800000a6fe8ull&&p+0x391+0xa6f==image+collide&&
        read(image+collide)==0xe8a88d4855c48b48ull;
}
struct Vec {
    float x{},y{},z{};
    bool operator==(const Vec&)const=default;
    Vec operator+(Vec v)const{return {x+v.x,y+v.y,z+v.z};}
    Vec operator-(Vec v)const{return {x-v.x,y-v.y,z-v.z};}
    Vec operator*(float v)const{return {x*v,y*v,z*v};}
    float dot(Vec v)const{return x*v.x+y*v.y+z*v.z;}
    float length()const{return std::sqrt(dot(*this));}
    bool valid(float limit=1e7f)const{return std::abs(x)<=limit&&std::abs(y)<=limit&&std::abs(z)<=limit;}
    Point point()const{return {x,y,z};}
};
static_assert(sizeof(Vec)==12);
struct Basis {
    Vec x,y,z;
    bool valid()const{
        return std::abs(x.z)<.08f&&std::abs(x.dot(x)-1)<.025f&&std::abs(y.dot(y)-1)<.025f&&
            std::abs(z.dot(z)-1)<.025f&&std::abs(x.dot(y))<.025f&&
            std::abs(y.dot(z))<.025f&&std::abs(z.dot(x))<.025f&&
            (x.x*y.y-x.y*y.x)*z.z+(x.y*y.z-x.z*y.y)*z.x+(x.z*y.x-x.x*y.z)*z.y>.96f;
    }
    Vec world(Vec d)const{return x*d.x+y*d.y+z*d.z;}
};
// A stale command is worse than skipping one camera update. Never wait on
// the input, camera or diagnostics thread. A cancellation invalidates a
// command even if the mailbox was busy.
struct Mail {
    Command cmd{};
    Clock::time_point time{};
    std::uint64_t sequence{};
    std::uint64_t fence{};
};
Mail pending{};
Receipt last{};
std::uint64_t receiptFence{};
SRWLOCK inputGuard=SRWLOCK_INIT,receiptGuard=SRWLOCK_INIT;
std::atomic<std::uint64_t> serial{},fence{},hookCount{},placementCount{};
std::atomic<bool> enabled{};
bool readCommand(Mail& m){
    if(!TryAcquireSRWLockShared(&inputGuard))return false;
    m=pending;
    ReleaseSRWLockShared(&inputGuard);
    return m.cmd.enabled&&m.sequence==serial.load(std::memory_order_acquire)&&m.fence==fence.load();
}
bool current(const Mail& m,Clock::time_point at){
    return m.cmd.enabled&&m.sequence==serial.load()&&m.fence==fence.load()&&at>=m.time&&
        at-m.time<std::chrono::milliseconds(100);
}
void publish(const Receipt& r,std::uint64_t generationFence){
    if(!TryAcquireSRWLockExclusive(&receiptGuard))return;
    last=r;receiptFence=generationFence;
    ReleaseSRWLockExclusive(&receiptGuard);
}
bool live(P image,P cam,P state){
    return cam&&state&&read(image+0x30e6e58)==cam&&read(cam)==image+0x25aa6d8&&
        read(cam,0x28)==state&&read(cam,0x120)==state&&read(state)==image+third&&
        read(state,0x18)==cam&&read<U>(state,0x20)==8;
}
struct Temporary {
    P address{};
    Vec before{},written{};
    static Vec observed(P p){
        // Force a memory readback even under optimized Release builds.
        const auto* value=reinterpret_cast<const volatile float*>(p);
        return {value[0],value[1],value[2]};
    }
    bool set(P p,Vec expected,Vec replacement){
        if(!p||address||!(observed(p)==expected))return false;
        address=p;before=expected;written=replacement;
        std::memcpy(reinterpret_cast<void*>(p),&written,sizeof(Vec));
        return observed(p)==written;
    }
    bool undo(){
        if(!address)return true;
        const P p=address;
        address=0;
        if(!(observed(p)==written))return false;
        std::memcpy(reinterpret_cast<void*>(p),&before,sizeof(Vec));
        return observed(p)==before;
    }
};

// Identity tokens are used only for comparison. The next probe re-reads
// pointers from the live singleton and never dereferences a prior token.
struct Witness {
    P state{},root{},player{},loaded{},cell{};
    std::uint64_t update{},frame{},generation{},fence{},proof{};
    Clock::time_point time{};
    Point expected{};
    int level{};
    bool independent{};
    composition::ShoulderReceipt path{};
    U weapon{};
};
thread_local Witness lastWitness{};
thread_local unsigned quietUpdates{};
int trap(DWORD code);
void inspectLens(P image,P root,Receipt& r){
    __try{observation::lens(image,root,r);}
    __except(trap(GetExceptionCode())){r.hasLens=false;}
}

#include "CameraProvider71.inl"

struct Cycle {
    Mail mail{};
    Receipt r{};
    P cam{},state{},root{},cell{};
    Basis axes{};
    Vec actor{},requested{};
    composition::ShoulderReceipt path{};
    Temporary shoulder{},sight{};
    bool called{},delivered{},authorized{};
    Clock::duration own{};

    void reject(const char* why,bool external=false){r.reason=why;r.external=external;}
    // Use the same subject, state and target identities as Runtime::cameraBlock,
    // re-read at placement. WFS normally activates free camera (state 3).
    bool allowed(P image){
        const auto player=mail.cmd.player;
        // Report a foreign state only while the current singleton owns it.
        if(cam&&read(image+0x30e6e58)==cam&&read(cam)==image+0x25aa6d8&&
           state&&read(cam,0x28)==state&&read(state,0x18)==cam)r.state=int(read<U>(state,0x20));
        if(!player||read(image+0x31ede50)!=player||!live(image,cam,state)||
           !(root=read(cam,0x20))||!read<B>(cam,0x30)||!read<U>(cam,0x64)||
           read<U>(cam,0x64)!=read<U>(image+0x32dd36c)||
           read<B>(cam,0x1aa)||read<B>(cam,0x1ab)||read<B>(cam,0x1a5)){
            reject("externalView",true);return false;
        }
        r.level=1;
        const auto ui=read(image+0x30e8930),vats=read(image+0x30f9fd0),controls=read(image+0x30e88b0);
        if(!ui||read<U>(ui,0x1e0)||read<U>(ui,0x1e4)||read<U>(ui,0x1f0)||(vats&&read<U>(vats,0x40))||
           !controls||read<B>(controls,0x178)||((read<U>(controls,0x118)|read<U>(controls,0x120))&3)!=3){
            reject("menuOrControls",true);return false;
        }
        if(!(cell=read(player,0xb8))||cell!=mail.cmd.expectedCell||!mail.cmd.expectedLoaded||
           read(player,0xf0)!=mail.cmd.expectedLoaded){
            reject("bindingChanged",true);return false;
        }
        if(!read(player,0x300)||
           read(player,0xa00)||(read<U>(player,0x130)&(0xffu<<17))||
           (read<U>(player,0x134)&((3u<<18)|(1u<<21)))||(read<U>(player,0x43c)&0x8a004000)||
           (read<B>(player,0xe00)&32)||(read<B>(player,0xe01)&4)||(read<B>(player,0xe02)&0x36)){
            reject("sceneOrPlayer",true);return false;
        }
        const auto action=read<U>(player,0x134),gun=(action>>14)&15;
        const bool sighted=(((action>>1)&7)==3&&(gun==6||gun==8));
        const auto& cmd=mail.cmd;
        const auto& g=cmd.goal;
        if((read<B>(player,0xdfe)&3)||(read<B>(player,0xdfd)&128)){
            reject("sceneOrScope",true);return false;
        }
        const double candidate=composition::ordinaryFov(read<float>(cam,0x168),read<B>(cam,0x1a9),
            read<float>(cam,0x170),read<float>(cam,0x17c));
        const bool canFrame=cmd.allowAim&&cmd.studio&&!cmd.proof&&g.valid&&candidate>0&&
            ((action>>1)&7)==3;
        const bool plainAim=canFrame&&cmd.ads&&g.aim&&sighted;
        const bool returning=canFrame&&!cmd.ads&&g.retiring&&!sighted&&(gun==5||gun==4||gun==7);
        if(g.valid&&!plainAim&&!returning){reject("aimOwnerChanged",true);return false;}
        r.goal=g;
        r.projection.fov=candidate>0?candidate:composition::unknown;
        if(!returning&&!plainAim&&(mail.cmd.ads||read<B>(state,0x130)||sighted)){
            reject("adsYield",true);return false;
        }
        if(read<B>(state,0x129)){reject("zoomTransition",true);return false;}
        if(read<B>(state,0x12c)||read(state,0xe0)){reject("animatedView",true);return false;}
        if(!read<B>(state,0x12d)){reject("offsetsDisabled",true);return false;}
        return true;
    }

    void begin(P image){
        cam=read(image+0x30e6e58);
        const auto& cmd=mail.cmd;
        r.frame=cmd.frame;r.proof=cmd.proof;r.phase=cmd.phase;r.generation=cmd.generation;
        const auto prior=lastWitness;
        lastWitness={};
        if(!allowed(image))return;
        const auto snap=observation::node(root);
        r.preValid=snap.worldValid;r.localBefore=snap.local;r.preWorld=snap.world;
        if(r.preValid&&prior.frame&&prior.update+1==r.update&&prior.root==root&&prior.state==state&&
           prior.cell==cell&&prior.player==cmd.player&&prior.loaded==cmd.expectedLoaded&&
           prior.fence==mail.fence&&prior.generation==cmd.generation&&prior.proof==cmd.proof&&
           cmd.frame>=prior.frame&&mail.time>=prior.time&&mail.time-prior.time<std::chrono::milliseconds(100)){
            r.nextFrame=prior.frame;r.nextUpdate=prior.update;r.nextWorld=snap.world;r.nextValid=true;
            if(cmd.studio&&!cmd.proof&&cmd.stableShoulder&&cmd.weaponForm&&cmd.weaponForm==prior.weapon&&
               cmd.frame==prior.frame+1&&cmd.stableShoulder==prior.path.sign&&prior.path.clear()&&
               observation::norm2(observation::diff(snap.world,prior.expected))<=.08f*.08f){
                path=prior.path;r.pairedShoulder=true;
            }
            r.nextLevel=std::min(4,prior.level);
            if(prior.independent&&observation::norm2(observation::diff(snap.world,prior.expected))<=.08f*.08f)
                r.nextLevel=5;
        }
        if(quietUpdates){--quietUpdates;reject("ownerRecheck",true);return;}
        authorized=true;
    }

    void prepare(P image,P matrix){
        if(!authorized)return;
        if(!same(image)){reject("bindingChanged",true);return;}
        if(!allowed(image))return;
        if(!matrix){reject("noAxes");return;}
        axes={read<Vec>(matrix),read<Vec>(matrix,16),read<Vec>(matrix,32)};
        actor=read<Vec>(mail.cmd.player,0xd0);
        const auto base=read<Vec>(state,0x6c);
        const auto pre=read<Vec>(state,0x54),final=read<Vec>(state,0x48);
        const auto zoom=read<float>(state,0xec),pitch=read<float>(state,0x100);
        const auto nearArm=read<float>(image+0x2f39390),farArm=read<float>(image+0x2f393a8);
        const auto fov=read<float>(cam,0x168);
        const float arm=nearArm+(farArm-nearArm)*zoom+pitch-base.y;
        if(!axes.valid()||!actor.valid()||!base.valid(1000)||!pre.valid()||!final.valid()||
           !(fov>=30&&fov<=145&&zoom>=-.01f&&zoom<=1.01f&&nearArm>=0&&farArm>=nearArm&&
             farArm<=3000&&arm>=(r.goal.valid?-80.f:24.f)&&arm<=900&&std::abs(base.x)<=140&&std::abs(base.z)<=140)){
            reject("baseInvalid");return;
        }
        r.level=2;r.bx=base.x;r.by=base.y;r.bz=base.z;r.fov=fov;r.distance=arm;
        observation::stateFields(state,r);
        const auto& c=mail.cmd;
        Vec delta{c.x,c.y,c.z};
        // Keep the historical proof bounds. Studio has a separate absolute
        // envelope plus current-arm constraints, even after a zoom change.
        if(c.goal.valid){
            const auto guarded=composition::resolve(c.goal,arm,base.x,base.z,r.projection.fov);
            if(!guarded.valid){reject("invalidFraming");return;}
            delta={float(guarded.x),float(guarded.y),float(guarded.z)};
            r.limited=guarded.limited;
        }else if(c.studio&&!c.proof){
            if(!delta.valid(150)||std::abs(c.z)>70){reject("commandInvalid");return;}
            const auto xRoom=std::min(arm*.60f,std::max(0.f,139.f-std::abs(base.x)));
            const auto zRoom=std::min(arm*.36f,std::max(0.f,139.f-std::abs(base.z)));
            delta.x=std::clamp(delta.x,-xRoom,xRoom);
            delta.y=std::clamp(delta.y,-arm*.54f,arm*.40f);
            delta.z=std::clamp(delta.z,-zRoom,zRoom);
            const auto radius=std::min(166.f,arm*.76f);
            if(delta.length()>radius)delta=delta*(radius/delta.length());
            r.limited=!(delta==Vec{c.x,c.y,c.z});
        }else if(!delta.valid(65)||std::abs(c.x)>45||std::abs(c.z)>32||delta.length()>85){
            reject("commandInvalid");return;
        }
        const Vec neutral=delta;
        if(c.studio&&!c.proof&&c.gun.active){
            r.sinPitch=axes.y.z;
            const auto shot=gun75::project(c.gun,delta.y,axes.y.z,axes.z.z);
            r.gunLift=float(shot.lift);
            const auto wanted=delta+Vec{float(shot.x),float(shot.y),float(shot.z)};
            if(c.goal.valid){
                auto guarded=c.goal;
                // Re-evaluate the same limits after optical zoom with just
                // the residual. The slide allowance was applied exactly once.
                guarded.slideReserve=0;
                guarded.depth=arm-wanted.y;guarded.right=base.x+wanted.x;
                guarded.up=base.z+wanted.z;
                const auto aim=composition::resolve(guarded,arm,base.x,base.z,r.projection.fov);
                if(aim.valid)delta={float(aim.x),float(aim.y),float(aim.z)};
            }else{
                const auto xRoom=std::min(arm*.60f,std::max(0.f,139.f-std::abs(base.x)));
                const auto zRoom=std::min(arm*.36f,std::max(0.f,139.f-std::abs(base.z)));
                delta={std::clamp(wanted.x,-xRoom,xRoom),std::clamp(wanted.y,-arm*.54f,arm*.40f),
                       std::clamp(wanted.z,-zRoom,zRoom)};
                const auto radius=std::min(166.f,arm*.76f);
                if(delta.length()>radius)delta=delta*(radius/delta.length());
            }
            r.limited|=!(delta==wanted);
        }
        r.level=3;
        r.requestedWorld=axes.world(delta).point();
        // Baseline/return windows in a proof are actual engine observations.
        // Keep the native pipeline intact, including an exact zero offset.
        if(c.proof&&delta.length()<.001f){r.reason="proofBaseline";return;}
        // Native collision is mandatory even if optional extra damping is off.
        // The legacy pre-placement gap is an extra fade, not an observation
        // of the collision that will run below. With a linked sweep retain
        // lateral composition only. No Y/Z, optical or gun correction here.
        const float gap=(final-pre).length();
        const float gain=c.collisionGuard?std::clamp((36.f-gap)/32.f,0.f,1.f):1.f;
        // Never restore a collapsed boom by fading the entire depth proposal
        // on alternating frames. The engine owns the final swept distance.
        auto applied=c.goal.valid?Vec{delta.x*gain,delta.y,delta.z*gain}:delta*gain;
        r.beforeGap=gap;r.fadeGain=gain;r.legacyX=applied.x;
        float kept=neutral.x*gain;
        if(r.pairedShoulder&&gain<1){
            const auto held=float(path.protect(c.stableShoulder,base.x,neutral.x,gain,arm-applied.y));
            applied.x+=held-kept;kept=held;
        }
        const auto proposed=base+applied;
        r.limited=r.limited||gain<1.f;
        if(!(applied.length()>=.001f&&arm-applied.y>=20.f&&proposed.valid(1100)&&
             std::abs(proposed.x)<=140&&std::abs(proposed.z)<=140)){
            reject(r.limited?"compression":"neutralOrLimit");return;
        }
        if(!shoulder.set(state+0x6c,base,proposed)){reject("baseChanged",true);return;}
        r.immediate=Temporary::observed(state+0x6c).point();
        requested=proposed-base;
        if(c.gun.active){
            const auto extra=applied-Vec{kept,c.goal.valid?neutral.y:neutral.y*gain,neutral.z*gain};
            r.gunX=extra.x;r.gunY=extra.y;r.gunZ=extra.z;r.gunWorldZ=axes.world(extra).z;
        }
        r.level=4;r.x=requested.x;r.y=requested.y;r.z=requested.z;
        r.reason="submitted";r.accepted=delivered=true;
    }
    bool same(P image)const{
        return live(image,cam,state)&&read(cam,0x20)==root&&
            read(image+0x31ede50)==mail.cmd.player&&read(mail.cmd.player,0xb8)==cell&&
            read(mail.cmd.player,0xf0)==mail.cmd.expectedLoaded;
    }
    // The native placement just performed collision and determined the eye.
    // Separate only our displacement from the transient node look reference.
    // Leave collision output (+48), the look-at node and the root untouched.
    void measure(P image,P target){
        if(r.level<3||!same(image))return;
        const auto pre=read<Vec>(state,0x54),final=read<Vec>(state,0x48);
        if(!pre.valid()||!final.valid()||(pre-actor).length()>1024||(final-actor).length()>1024){
            reject("placementInvalid");return;
        }
        r.px=pre.x;r.py=pre.y;r.pz=pre.z;r.fx=final.x;r.fy=final.y;r.fz=final.z;
        r.collision=(final-pre).length();r.observed=true;
        r.pivotX=(pre-actor).dot(axes.x)-(delivered?shoulder.written.x:r.bx);
        r.eyeX=(final-actor).dot(axes.x);
        if(!delivered)return;
        if(r.collision>12.f){
            r.limited=true;
            const bool ordinary=r.goal.valid&&r.goal.continuous&&mail.cmd.studio&&
                mail.cmd.allowAim&&!mail.cmd.proof;
            r.translatedRay=ordinary&&r.pairedShoulder&&path.translated(mail.cmd.stableShoulder,
                shoulder.written.x,r.pivotX,r.eyeX,r.distance-requested.y,r.collision,(final-pre).dot(axes.y));
            if(!(r.translatedRay||(ordinary&&composition::onShoulderRay(shoulder.written.x,
                    r.eyeX,r.distance-requested.y,r.collision)))){
                reject("nativeCollision");return;
            }
        }
        if(!target){reject("nativeNoTarget");return;}
        if(std::abs(r.pivotX)>16.f&&!r.translatedRay){
            reject("otherPivot",true);return;
        }
        const auto reference=pre-axes.world(requested);
        if(!reference.valid()||(reference-actor).length()>1024||
           !sight.set(state+0x54,pre,reference)){reject("referenceChanged",true);return;}
        r.separated=true;
        r.reason=r.collision>12.f?"sweptShoulder":"separated";
    }
    void finish(P image,P next){
        if(!r.observed||!same(image)||(next&&read(next))||read<B>(state,0x129)){
            if(delivered)reject("transition",true);
            return;
        }
        const auto post=observation::node(root);
        r.postWorld=post.world;r.postValid=post.worldValid;r.localAfter=post.local;
        r.forward=post.forward;r.forwardValid=post.hasForward;
        if(r.preValid&&r.postValid)r.delta=observation::diff(r.postWorld,r.preWorld);
        r.rx=post.world.x;r.ry=post.world.y;r.rz=post.world.z;
        if(r.postValid&&(r.proof||(mail.cmd.studio&&(mail.cmd.calibrate||r.update%12==0))))
            inspectLens(image,root,r);
        const Vec out{r.fx,r.fy,r.fz};
        if(mail.cmd.joints.frame&&r.postValid&&r.forwardValid){
            const auto& j=mail.cmd.joints;
            auto& obs=r.projection;
            const auto lens=composition::Lens::from(r.goal.aspect,obs.fov,r.tanX,r.tanY);
            obs.lens=r.hasLens&&lens.certified;
            const Vec forward{r.forward.x,r.forward.y,r.forward.z};
            const auto origin=Vec{r.rx,r.ry,r.rz};
            const auto project=[&](composition::Position p){
                const auto offset=Vec{p.x,p.y,p.z}-origin;
                if(!offset.valid(1500)||axes.y.dot(forward)<.999f)return composition::Projected{};
                return lens.project(offset.dot(axes.x),offset.dot(forward),offset.dot(axes.z));
            };
            obs.head=project(j.head);obs.left=project(j.left);obs.right=project(j.right);
            obs.weapon=project(j.weapon);obs.pelvis=project(j.pelvis);
            obs.shoulder=project({(j.left.x+j.right.x)*.5f,(j.left.y+j.right.y)*.5f,(j.left.z+j.right.z)*.5f});
            const auto check=[&](const composition::Projected& p){
                return p.good()&&(p.depth<42||p.x<.06||p.x>.94||p.y<.075||p.y>.94);
            };
            obs.risk=check(obs.head)||check(obs.shoulder)||check(obs.weapon);
            const auto add=[&](const composition::Projected& p,double y){
                if(!p.good())return;
                const double dx=(p.x-.5)*lens.aspect-r.goal.targetX,dy=p.y-y;
                obs.errorX=obs.measured?.5*(obs.errorX+dx):dx;
                obs.errorY=obs.measured?.5*(obs.errorY+dy):dy;
                obs.measured=true;
            };
            if(mail.cmd.watchHead)add(obs.head,r.goal.targetY-.08);
            if(mail.cmd.watchShoulder)add(obs.shoulder,r.goal.targetY);
        }
        // The camera can finish a native update while ignoring our input.
        // Require a measurable component that follows this placement, not
        // merely an unchanged root. The vertical pivot can be animated and
        // is not an independent witness. Keep Z-only samples at level 4.
        const auto local=Vec{r.px,r.py,r.pz}-actor;
        const bool side=std::abs(requested.x)>.2f&&
            std::abs(local.dot(axes.x)-shoulder.written.x)<.08f;
        const auto planar=local-axes.x*shoulder.written.x-axes.z*shoulder.written.z;
        const float xy=axes.y.x*axes.y.x+axes.y.y*axes.y.y;
        const bool depth=std::abs(requested.y)>.2f&&xy>.55f&&
            std::abs(-(planar.x*axes.y.x+planar.y*axes.y.y)/xy-(r.distance-requested.y))<.08f;
        const bool independent=delivered&&r.restored&&!r.external&&r.collision<=.25f&&
            (read<Vec>(state,0x48)-out).length()<=.08f&&(side||depth);
        // An update can return between local and world propagation. If so,
        // only promote the preceding receipt on a matching future observation.
        r.worldMatched=post.worldValid&&observation::norm2(observation::diff(post.world,out.point()))<=.08f*.08f;
        if(independent&&r.worldMatched)r.level=5;
        if(!r.external&&r.restored&&r.update&&mail.fence==fence.load()){
            lastWitness={state,root,mail.cmd.player,mail.cmd.expectedLoaded,cell,r.update,r.frame,
                r.generation,mail.fence,r.proof,mail.time,out.point(),r.level,independent};
            if(mail.cmd.stableShoulder&&r.worldMatched&&r.forwardValid&&
               axes.y.dot({r.forward.x,r.forward.y,r.forward.z})>.999f&&
               (r.collision<=4.f||r.separated)&&
               (r.collision<=12.f||r.goal.valid)){
                lastWitness.path={r.pivotX,r.collision,r.distance-requested.y,mail.cmd.stableShoulder};
                lastWitness.weapon=mail.cmd.weaponForm;
            }
        }
    }
};
#include "CameraFov72.inl"
thread_local Cycle* active{};
std::atomic_flag busy=ATOMIC_FLAG_INIT;
int trap(DWORD code){
    return code==EXCEPTION_ACCESS_VIOLATION||code==EXCEPTION_IN_PAGE_ERROR?
        EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH;
}
void fault(Cycle& c){
    faulted.store(true);
    c.reject("cameraAccessFault",true);
}
bool safeRestore(Cycle& c,Temporary& tmp){
    if(!tmp.address)return true;
    // Old identity is used only within the original update call. Never
    // restore into the current owner's state, or follow an old pointer later.
    __try{
        if(!c.cam||read(module+0x30e6e58)!=c.cam||read(c.cam,0x120)!=c.state||
           read(c.state,0x18)!=c.cam||read(c.state)!=module+third){
            // Retire the old identity. Never write into a replacement object.
            quietUpdates=4;
            c.reject("stateRetired",true);
            return false;
        }
        if(!tmp.undo()){
            // A changed value belongs to another writer. Re-evaluate after a
            // brief quiet window. A failed restoration of our own value is
            // a real fault and must never become tomorrow's new baseline.
            if(Temporary::observed(c.state+(&tmp==&c.shoulder?0x6c:0x54))==tmp.written)
                faulted.store(true);
            else quietUpdates=4;
            c.reject("replacementDetected",true);
            return false;
        }
        return true;
    }__except(trap(GetExceptionCode())){fault(c);return false;}
}
using PlaceFn=void(*)(P,P,P);
using UpdateFn=void(*)(P,P);
// Resource cleanup is separate from fault handling. Never catch native
// exceptions. Release the scoped write on both normal and abnormal exits.
void nativePlacement(Cycle& c,P matrix,P target,PlaceFn original){
    __try{original(c.state,matrix,target);}
    __finally{
        const auto start=Clock::now();
        c.r.restored=safeRestore(c,c.shoulder);
        if(AbnormalTermination())fault(c);
        c.own+=Clock::now()-start;
    }
}
void nativeUpdate(Cycle& c,P next,UpdateFn original){
    __try{original(c.state,next);}
    __finally{
        active=nullptr;
        const auto start=Clock::now();
        const bool ok=safeRestore(c,c.sight);
        c.r.restored=c.r.restored&&ok;
        if(AbnormalTermination())fault(c);
        c.own+=Clock::now()-start;
    }
}
void placement(P state,P matrix,P target){
    auto original=reinterpret_cast<PlaceFn>(module+place);
    placementCount.fetch_add(1,std::memory_order_relaxed);
    auto* f=active;
    if(!f||f->called||state!=f->state){original(state,matrix,target);return;}
    auto& c=*f;
    c.called=c.r.called=true;
    const auto start=Clock::now();
    __try{
        if(!current(c.mail,start))
            c.reject("staleSample");
        else if(c.authorized&&installedPaths()!=gate.last){
            gate.check(installedPaths(),c.r);
            c.reject("ownershipTransition",true);
        }else c.prepare(module,matrix);
    }__except(trap(GetExceptionCode())){fault(c);}
    const auto nativeStart=Clock::now();
    c.own+=nativeStart-start;
    nativePlacement(c,matrix,target,original);
    const auto end=Clock::now();
    if(!faulted&&c.r.restored&&c.mail.fence==fence.load()){
        __try{c.measure(module,target);}__except(trap(GetExceptionCode())){fault(c);}
    }
    c.own+=Clock::now()-end;
}
void dispatch(P state,P next);
void cycle(P state,P next,Cycle& c){
    const auto start=Clock::now();
    c.state=state;c.r.frame=c.mail.cmd.frame;c.r.reason="noPlacement";
    // Stale/foreign-provider refusals must still map to their actual ticket.
    c.r.generation=c.mail.cmd.generation;c.r.proof=c.mail.cmd.proof;c.r.phase=c.mail.cmd.phase;
    __try{
        if(!gate.check(installedPaths(),c.r)){
            // Yield this update. A changed callback is not a memory fault.
            lastWitness={};
            c.reject(c.r.providerState,true);
        }else if(current(c.mail,start))c.begin(module);
        else c.reject("staleSample");
    }__except(trap(GetExceptionCode())){fault(c);}
    if(!faulted)active=&c;
    c.own+=Clock::now()-start;
    nativeUpdate(c,next,reinterpret_cast<UpdateFn>(module+update));
    const auto end=Clock::now();
    if(!faulted&&c.called&&c.mail.fence==fence.load()){
        __try{c.finish(module,next);}__except(trap(GetExceptionCode())){fault(c);}
    }
    c.r.costUs=std::chrono::duration<float,std::micro>(c.own+(Clock::now()-end)).count();
    fov72::arm(c);
    publish(c.r,c.mail.fence);
}
void dispatch(P state,P next){
    const auto updateID=hookCount.fetch_add(1,std::memory_order_relaxed)+1;
    auto original=reinterpret_cast<UpdateFn>(module+update);
    if(!hooked||!enabled||faulted||busy.test_and_set(std::memory_order_acquire)){
        auto saved=active;active=nullptr;
        __try{original(state,next);}
        __finally{active=saved;}
        return;
    }
    __try{
        Cycle c{};
        c.r.update=updateID;
        if(readCommand(c.mail))cycle(state,next,c);
        else original(state,next);
    }__finally{busy.clear(std::memory_order_release);}
}

bool exchange(P addr,P expected,P desired,DWORD flags){
    if(addr%8||read(addr)!=expected)return false;
    DWORD original{},ignored{};
    if(!VirtualProtect(reinterpret_cast<void*>(addr),8,flags,&original))return false;
    const auto old=InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(addr),
                                                LONG64(desired),LONG64(expected));
    VirtualProtect(reinterpret_cast<void*>(addr),8,original,&ignored);
    return P(old)==expected;
}
const char* bind(){
    if(hooked)return "alreadyInstalled";
    if(!relay||faulted)return "noF4SEPool";
    for(auto dll:{L"WMC_Core_Minimal.dll",L"WastelandMotionCamera.dll",L"WMC_CameraProbe.dll",L"TrueThirdPerson.dll",
                  L"DynamicThirdPersonCombat.dll",L"CommonwealthCamera.dll",L"SomaticCameraFO4.dll",
                  L"CinematicCamera.dll",L"custom-camera.dll"})
        if(GetModuleHandleW(dll))return "otherCameraMod";
    wchar_t file[MAX_PATH]{};
    const auto count=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!count||count>=MAX_PATH)return "gamePath";
    auto sep=std::wcsrchr(file,L'\\');
    if(!sep||wcscpy_s(sep+1,std::size(file)-std::size_t(sep+1-file),
        L"Data\\F4SE\\Plugins\\version-1-11-240-0.bin")||!library(file))return "addressLibrary";
    module=P(GetModuleHandleW(nullptr));
    if(!module||!matches(module,module))return "cameraSignatureOrOwner";
    vehicleModule=optionalVehicles();
    const auto site=module+callSite,t=module+third+11*8;
    const auto distance=std::int64_t(relay)-std::int64_t(site+5);
    if(distance<INT32_MIN||distance>INT32_MAX)return "branchRange";
    // One F4SE-owned branch. No second WMC updater, permanent native variable
    // replacement, private executable allocation, or chaining foreign code.
    B stub[14]{0xff,0x25};
    const auto dst=P(&placement);
    std::memcpy(stub+6,&dst,sizeof dst);
    std::memcpy(reinterpret_cast<void*>(relay),stub,sizeof stub);
    const auto proc=GetCurrentProcess();
    if(!FlushInstructionCache(proc,reinterpret_cast<void*>(relay),sizeof stub))return "branchFlush";
    linked=(originalCall&0xffffff0000000000ull)|(P(U(distance))<<8)|0xe8;
    if(!exchange(t,module+update,P(&dispatch),PAGE_READWRITE))return "slotBusy";
    if(!exchange(site,originalCall,linked,PAGE_EXECUTE_READWRITE)){
        exchange(t,P(&dispatch),module+update,PAGE_READWRITE);return "placementBusy";
    }
    if(!FlushInstructionCache(proc,reinterpret_cast<void*>(site),8)){
        exchange(site,linked,originalCall,PAGE_EXECUTE_READWRITE);
        FlushInstructionCache(proc,reinterpret_cast<void*>(site),8);
        exchange(t,P(&dispatch),module+update,PAGE_READWRITE);return "placementFlush";
    }
    hooked.store(true,std::memory_order_release);
    fov72::install(file);
    return "installedWMCPlacement";
}
}
void reserve(void* pool,std::uint32_t handle) noexcept{
    struct BranchPool { U version;void* (*allocate)(U,std::size_t);void* (*local)(U,std::size_t); };
    auto p=static_cast<BranchPool*>(pool);
    if(!relay&&p&&p->version==1&&p->allocate&&handle!=0xffffffffu)
        relay=P(p->allocate(handle,14));
    if(!fov72::relayFov&&p&&p->version==1&&p->allocate&&handle!=0xffffffffu)
        fov72::relayFov=P(p->allocate(handle,14));
}
const char* install() noexcept{
    __try{return bind();}
    __except(trap(GetExceptionCode())){faulted.store(true);return "cameraInstallFault";}
}
void submit(const Command& cmd) noexcept{
    const auto seq=serial.fetch_add(1)+1;
    enabled=false;
    if(!cmd.enabled||!cmd.player||!cmd.frame||!cmd.expectedCell||!cmd.expectedLoaded||!hooked||faulted){
        fence.fetch_add(1);
        return;
    }
    if(!TryAcquireSRWLockExclusive(&inputGuard))return;
    pending={cmd,Clock::now(),seq,fence.load()};
    ReleaseSRWLockExclusive(&inputGuard);
    enabled=true;
}
Receipt latest() noexcept{
    Receipt copy;
    if(TryAcquireSRWLockShared(&receiptGuard)){
        if(receiptFence==fence.load())copy=last;
        ReleaseSRWLockShared(&receiptGuard);
    }
    copy.hooks=hookCount.load(std::memory_order_relaxed);
    copy.placements=placementCount.load(std::memory_order_relaxed);
    copy.fault=faulted.load();
    fov72::observe(copy);
    return copy;
}

#ifdef WOF_CAMERA_OUTPUT_TEST
namespace {
constexpr DWORD fixtureSignal=0xe0070070;
void testPlacement(P,P,P){RaiseException(fixtureSignal,0,0,nullptr);}
void testUpdate(P,P){RaiseException(fixtureSignal,0,0,nullptr);}
bool checkUnwind(Cycle& c,bool second){
    __try{
        if(second)nativeUpdate(c,0,testUpdate);
        else nativePlacement(c,0,0,testPlacement);
    }__except(GetExceptionCode()==fixtureSignal?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        return faulted.load();
    }
    return false;
}
}
bool verifyVehicles(const wchar_t* file) noexcept{return verifiedVehicleFile(file);}
bool runFixture(std::uintptr_t image,std::uintptr_t native,const wchar_t* path) noexcept{
    return library(path)&&matches(image,native)&&fov72::verifyImage(image,path);
}
bool runFixture() noexcept{
    if(!fov72::selfTest())return false;
    const auto image=P(VirtualAlloc(nullptr,0x3400000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!image)return false;
    alignas(16) B arena[0x3400]{};
    const P player=P(arena),camera=player+0x1000,st=camera+0x200,
        root=st+0x200,ui=root+0x200,en=ui+0x200,axes=en+0x200;
    const auto write=[](P at,auto value){std::memcpy(reinterpret_cast<void*>(at),&value,sizeof value);};
    write(image+0x31ede50,player);write(image+0x30e6e58,camera);
    write(image+0x32dd36c,12u);write(image+0x30e8930,ui);write(image+0x30e88b0,en);
    write(image+0x2f39390,20.f);write(image+0x2f393a8,380.f);
    write(camera,image+0x25aa6d8);write(camera+0x28,st);write(camera+0x120,st);
    write(camera+0x20,root);write(camera+0x30,B(1));write(camera+0x64,12u);write(camera+0x168,100.f);
    write(st,image+third);write(st+0x18,camera);write(st+0x20,8u);
    write(st+0x12d,B(1));write(st+0xec,.5f);
    write(player+0xb8,P(1));write(player+0xf0,P(1));write(player+0x300,P(1));write(en+0x118,3u);
    write(axes,Vec{1,0,0});write(axes+16,Vec{0,1,0});write(axes+32,Vec{0,0,1});
    const Vec shoulder{24,0,8},eye{24,-200,8};
    write(st+0x6c,shoulder);write(st+0x54,eye);write(st+0x48,eye);
    write(root+0x60,eye);write(root+0xa0,eye);write(root+0xac,1.f);write(root+0x80,Vec{0,1,0});
    auto exercise=[&]() -> bool {
    // Simulate each slot transition using inert data, including the optional
    // vehicle chain, lost forwarding, actual vehicle ownership and release.
    const P bridge=P(&dispatch),vehicles=image+0x100000,branch=12345;
    const auto table=image+third;
    write(table+11*8,bridge);write(table+12*8,image+0x102d9c0);
    write(table+13*8,image+0x102d9d0);write(table+20*8,image+rotation);
    write(image+callSite,branch);
    ProviderGate g{};
    auto permitted=[&](P v,unsigned mask,const char* expected){
        Receipt r{};
        bool ok=g.check(paths(image,bridge,branch,v),r);
        return r.providerMask==mask&&!std::strcmp(expected,r.providerState)&&
            ok==(!std::strcmp(expected,"stock")||!std::strcmp(expected,"fusionForward"));
    };
    if(!permitted(0,0,"stock"))return false;
    write(table+11*8,vehicles+vehicleUpdate);
    write(vehicles+savedUpdate,bridge);
    if(!permitted(0,1,"foreignProvider"))return false;
    auto resume=[&](){
        for(int n=0;n<3;++n)if(!permitted(vehicles,1,"providerWait"))return false;
        return permitted(vehicles,1,"fusionForward");
    };
    if(!resume())return false;
    for(unsigned i=0;i<10000;++i){
        write(vehicles+0x3d0960,B(1));
        if(!permitted(vehicles,33,"vehicleActive"))return false;
        write(vehicles+0x3d0960,B(0));
        if(!resume())return false;
    }
    write(vehicles+savedUpdate,bridge+8);
    if(!permitted(vehicles,1,"foreignProvider"))return false;
    write(vehicles+savedUpdate,bridge);
    if(!resume())return false;
    int bit=2;
    for(auto offset:{table+12*8,table+13*8,table+20*8,image+callSite}){
        const auto saved=read(offset);write(offset,P(0));
        if(!permitted(vehicles,1|bit,bit==16?"placementChanged":"foreignProvider"))return false;
        write(offset,saved);
        if(!resume())return false;
        bit*=2;
    }
    write(table+11*8,bridge);
    for(int n=0;n<3;++n)if(!permitted(0,0,"providerWait"))return false;
    if(!permitted(0,0,"stock")||faulted)return false;
        // Test the actual nonblocking producer, expiry and disable path.
        // No hooks or real engine addresses are involved.
        Mail m{};
        hooked=true;
        submit({1,player,3,4,5,true,false,true,1,1});
        if(!readCommand(m)||!current(m,m.time)||!current(m,m.time+std::chrono::milliseconds(99))||
           current(m,m.time-std::chrono::milliseconds(1))||current(m,m.time+std::chrono::milliseconds(100)))
            return false;
        Receipt lag{};lag.frame=1;publish(lag,m.fence);
        if(latest().frame!=1)return false;
        submit({});
        if(current(m,m.time)||enabled||readCommand(m)||latest().frame)return false;
        hooked=false;
        std::uint64_t sample=0;
        auto check=[&](float x,float y,float z,bool ads=false,std::uint64_t generation=1,std::uint64_t proof=0,bool studio=false){
            Cycle f{};
            f.mail.cmd={++sample,player,x,y,z,true,ads,true,1,1,generation,proof,2};
            f.mail.cmd.studio=studio;f.r.update=sample;f.mail.fence=fence.load();f.mail.time=Clock::now();f.state=st;
            f.begin(image);
            f.prepare(image,axes);return f;
        };
        {
            auto strong=check(97,-100,-50,false,1,0,true);
            if(!strong.delivered||strong.r.x<90||strong.r.z>-45||
               !strong.shoulder.undo()||!(read<Vec>(st,0x6c)==shoulder))return false;
            auto clipped=check(125,100,55,false,1,0,true);
            if(!clipped.delivered||clipped.r.x>115||clipped.r.y>80||
                !clipped.shoulder.undo()||!(read<Vec>(st,0x6c)==shoulder))return false;
            if(check(90,40,52,true,1,0,true).delivered||check(90,40,52,false,1,3,true).delivered)return false;
        }
        // Recreate a collapsed native boom, the entire zoom ramp and its
        // reverse. Use the actual placement adapter and both scoped restores.
        for(const bool releasing:{false,true})for(int step=0;step<=30;++step){
            const float zoom=(releasing?step:30-step)/30.f;
            write(image+0x2f39390,0.f);write(image+0x2f393a8,150.f);
            write(st+0xec,zoom);write(st+0x130,B(!releasing));
            write(player+0x134,U((3<<1)|((releasing?5:6)<<14)));
            write(camera+0x1a9,B(1));write(camera+0x170,-50.f*(1-zoom));
            write(st+0x6c,Vec{});write(st+0x48,eye);write(st+0x54,eye);
            auto scoped=[&](){
                Cycle f{};auto& cmd=f.mail.cmd;
                cmd={++sample,player,0,0,0,true,!releasing,true,1,1,2};
                cmd.studio=cmd.allowAim=true;
                cmd.goal={true,!releasing,true,releasing,2560./1080.,1.-zoom,100.,110.,38.,3.};
                cmd.joints.frame=1;cmd.joints.head={0,0,3};cmd.watchHead=true;
                f.state=st;f.r.update=sample;f.mail.fence=fence.load();f.mail.time=Clock::now();
                f.begin(image);f.prepare(image,axes);return f;
            };
            write(player+0xdfe,B(1));
            if(scoped().delivered)return false;
            write(player+0xdfe,B(0));
            auto f=scoped();
            if(!f.delivered||f.r.distance-f.r.y<99.99f||f.r.distance-f.r.y>241)return false;
            const Vec result{f.r.x,f.r.y-f.r.distance,f.r.z};
            f.r.restored=f.shoulder.undo();
            write(st+0x48,result);write(st+0x54,result);f.measure(image,player);
            if(!f.r.restored||!f.r.separated||!f.sight.undo())return false;
            write(root+0xa0,result);f.finish(image,0);
            if(f.r.level!=5||!f.r.projection.measured||!f.r.projection.head.good()||
               !(read<Vec>(st,0x6c)==Vec{})||read<float>(st,0xec)!=zoom)return false;
        }
        // RC1. A verified sweep followed by mismatched pre-placement fields
        // must retain the selected shoulder, but must not extend the eye.
        for(int side:{-1,1}){
            const float sign=float(side);
            write(st+0xec,1.f);write(st+0x130,B(1));
            write(player+0x134,U((3<<1)|(6<<14)));
            write(camera+0x170,0.f);write(st+0x6c,Vec{});
            write(st+0x48,eye);write(st+0x54,eye);write(root+0xa0,eye);
            auto aim=[&](U form){
                Cycle f{};auto& c=f.mail.cmd;
                c={++sample,player,0,0,0,true,true,true,1,1,8};
                c.studio=c.allowAim=true;c.weaponForm=form;c.stableShoulder=side;
                c.goal={true,true,true,false,2560./1080.,1.,100.,110.,38.*side,3.};
                c.goal.continuous=true;
                f.state=st;f.r.update=sample;f.mail.fence=fence.load();f.mail.time=Clock::now();
                f.begin(image);f.prepare(image,axes);return f;
            };
            auto clear=aim(11);
            const Vec pos{50*sign,-110,3};
            if(!clear.delivered||!clear.shoulder.undo())return false;
            clear.r.restored=true;
            write(st+0x48,pos);write(st+0x54,pos);clear.measure(image,player);
            write(root+0xa0,pos);if(!clear.sight.undo())return false;
            clear.finish(image,0);
            write(st+0x54,pos+Vec{0,60,0});
            auto compressed=aim(11);
            if(!compressed.r.pairedShoulder||compressed.r.legacyX!=0||
               compressed.r.x!=28*sign||compressed.r.z!=0||!compressed.shoulder.undo())return false;
            compressed.r.restored=true;
            const Vec proposal{40*sign,-110,0},actual{32*sign,-79,0};
            write(st+0x48,actual);write(st+0x54,proposal);
            compressed.measure(image,player);
            if(!compressed.r.separated||!compressed.r.translatedRay||
               !(read<Vec>(st+0x48)==actual)||!compressed.sight.undo())return false;
            write(root+0xa0,actual);compressed.finish(image,0);
            write(st+0x54,actual+Vec{0,60,0});
            auto changed=aim(12);
            if(changed.r.pairedShoulder||changed.r.x||!changed.shoulder.undo())return false;
        }
        write(st+0x130,B(0));
        // Compressed ADS eye. Separating the transient look pivot never
        // changes the native collision result, even on abrupt zoom reversal.
        {
            const Vec pre{38,-221,3};
            const Vec eye74{24,-139,2};
            for(int test=0;test<4;++test){
                Cycle x{};
                x.state=st;x.cam=camera;x.root=root;x.cell=read(player,0xb8);
                x.mail.cmd.player=player;x.mail.cmd.expectedLoaded=read(player,0xf0);
                x.mail.cmd.studio=x.mail.cmd.allowAim=true;
                x.r.level=4;x.r.goal.valid=true;x.r.goal.continuous=test!=1;
                x.r.distance=0;x.delivered=true;x.requested=pre;x.shoulder.written=pre;
                x.axes={{1,0,0},{0,1,0},{0,0,1}};
                const Vec eyeTest=test==2?Vec{-20,-139,2}:test==3?Vec{2,-9,0}:eye74;
                write(st+0x48,eyeTest);write(st+0x54,pre);
                x.measure(image,player);
                if(!x.r.observed||x.r.separated!=(test==0)||!(read<Vec>(st,0x48)==eyeTest))return false;
                if(x.r.separated&&!x.sight.undo())return false;
                if(!(read<Vec>(st,0x54)==pre))return false;
            }
        }
        write(st+0xec,.5f);write(image+0x2f39390,20.f);write(image+0x2f393a8,380.f);
        write(player+0x134,U(0));write(camera+0x170,0.f);write(camera+0x1a9,B(0));
        write(st+0x6c,shoulder);write(st+0x48,eye);write(st+0x54,eye);write(root+0xa0,eye);
        for(int i=0;i<10000;++i){
            const Vec add{i%2?-8.f:8.f,-15.f,1.f};
            auto f=check(add.x,add.y,add.z);
            if(!f.delivered||f.r.level!=4||!(read<Vec>(st,0x6c)==shoulder+add))return false;
            // Fixture return values of native placement and collision, on a flat surface.
            const Vec result=eye+add;
            write(st+0x48,result);write(st+0x54,result);
            f.r.restored=f.shoulder.undo();
            f.measure(image,player);
            if(!f.r.separated||!(read<Vec>(st,0x54)==eye)||!(read<Vec>(st,0x48)==result))return false;
            write(root+0x60,result);write(root+0xa0,result);if(!f.sight.undo())return false;
            f.finish(image,0);
            if(f.r.level!=5||!f.r.accepted||!f.r.preValid||!f.r.postValid||!f.r.forwardValid||
               !f.r.worldMatched||f.r.forward.y!=1.f||f.r.immediate.x!=shoulder.x+add.x||
               f.r.requestedWorld.x!=add.x||!(read<Vec>(st,0x6c)==shoulder)||
               !(read<Vec>(st,0x54)==result)||f.r.collision!=0)return false;
        }
        // Local propagation without a changed world cannot prove level 5.
        // The next native observation may supply the missing independent evidence.
        write(root+0x60,eye);write(root+0xa0,eye);
        const Vec lateral=eye+Vec{12,0,0};
        const auto native=[&](Cycle& f,Vec result,Vec world){
            write(st+0x48,result);write(st+0x54,result);
            f.r.restored=f.shoulder.undo();
            f.measure(image,player);
            write(root+0x60,result);write(root+0xa0,world);
            if(!f.sight.undo())return false;
            f.finish(image,0);return true;
        };
        auto delayed=check(12,0,0,false,11,42);
        if(!native(delayed,lateral,eye)||delayed.r.level!=4||delayed.r.worldMatched||
           delayed.r.delta.x!=0.f||delayed.r.localAfter.x!=lateral.x)return false;
        write(root+0xa0,lateral);
        auto baseline=check(0,0,0,false,11,42);
        if(!baseline.r.nextValid||baseline.r.nextLevel!=5||baseline.r.nextFrame!=delayed.r.frame||
           baseline.r.nextUpdate!=delayed.r.update||baseline.r.nextWorld.x!=lateral.x||
           baseline.r.accepted||baseline.shoulder.address||!native(baseline,eye,eye)||baseline.r.level!=3)return false;
        auto bound=check(0,0,0,false,12,42);
        if(bound.r.nextValid||!native(bound,eye,eye))return false;
        auto trial=check(0,0,0,false,12,43);
        if(trial.r.nextValid||!native(trial,eye,eye))return false;
        submit({});
        auto afterCancel=check(0,0,0,false,12,43);
        if(afterCancel.r.nextValid)return false;
        // A single unambiguous, validated NiCamera can independently report
        // its own world transform. Two candidates must remain unclassified.
        const auto child=axes+0x200, list=child+0x200;
        write(root+0x128,list);write(root+0x130,std::uint16_t(2));write(root+0x132,std::uint16_t(1));
        write(list,child);write(child,image+observation::lensTable);write(child+0x28,root);
        write(child+0x80,Vec{0,1,0});write(child+0xa0,lateral);write(child+0xac,1.f);
        write(child+0x150,Vec{0,1,0});write(child+0x170,1.f);write(child+0x174,1000.f);
        if(!native(afterCancel,eye,eye)||!afterCancel.r.hasLens||afterCancel.r.lensWorld.x!=lateral.x||
           afterCancel.r.postWorld.x!=eye.x||afterCancel.r.lensForward.y!=1)return false;
        write(child+0xa0,eye);
        write(child+0x120,Vec{.625f,0,0});write(child+0x130,Vec{0,0,1.5f});
        write(child+0x160,-1.6f);write(child+0x164,1.6f);
        write(child+0x168,2.f/3);write(child+0x16c,-2.f/3);
        Receipt projection{};projection.postWorld=eye.point();projection.postValid=true;
        inspectLens(image,root,projection);
        if(!(std::abs(projection.tanX-1.6f)<.001f&&std::abs(projection.tanY-2.f/3)<.001f))return false;
        write(child+0x164,2.f);
        Receipt wrong{};wrong.postWorld=eye.point();wrong.postValid=true;
        inspectLens(image,root,wrong);
        if(std::isfinite(wrong.tanX))return false;
        write(root+0x132,std::uint16_t(2));write(list+8,child);
        auto ambig=check(0,0,0,false,12,43);
        if(!native(ambig,eye,eye)||ambig.r.hasLens)return false;
        write(root+0x132,std::uint16_t(0));
        // Retargeting the active state between update and placement must
        // never grant a write to the new binding, even in a proof.
        auto retarget=check(0,0,0,false,12,44);
        write(camera+0x20,root+0x100);retarget.mail.cmd.x=12;
        retarget.prepare(image,axes);
        if(retarget.r.accepted||!retarget.r.external||retarget.shoulder.address)return false;
        write(camera+0x20,root);
        write(st+0x20,7u);auto animated=check(1,0,0);
        if(animated.r.accepted||animated.r.state!=7||!animated.r.external)return false;
        write(st+0x20,8u);
        // Neither translation alone nor the readback of a local +0x60
        // position proves that a valid world camera has moved.
        write(root+0xac,NAN);
        auto invalid=check(12,0,0,false,12,44);
        if(!native(invalid,lateral,lateral)||invalid.r.level>4||invalid.r.postValid||
           invalid.r.preValid||invalid.r.forwardValid)return false;
        write(root+0xac,1.f);
        write(root+0x80,Vec{0,0,0});
        if(observation::node(root).hasForward)return false;
        write(root+0x80,Vec{0,1,0});
        write(st+0x48,eye);write(st+0x54,eye);
        // A surviving root alone is insufficient. Likewise, a collision
        // correction must remain exactly the one from native placement.
        for(int scenario=0;scenario<3;++scenario){
            write(st+0x48,eye);write(st+0x54,eye);
            auto probe=check(scenario==1?0.f:6.f,0,1);
            const auto pre=scenario==0?eye:eye+Vec{probe.r.x,0,1};
            const auto result=scenario==2?pre+Vec{0,35,0}:pre;
            write(st+0x48,result);write(st+0x54,pre);
            if(!probe.delivered||probe.r.fov!=100||probe.r.distance!=200)return false;
            probe.r.restored=probe.shoulder.undo();
            probe.measure(image,player);
            if(scenario==2&&(!probe.r.limited||probe.r.separated))return false;
            write(root+0x60,result);if(!probe.sight.undo())return false;
            probe.finish(image,0);
            if(probe.r.level!=4||!(read<Vec>(st,0x48)==result))return false;
        }
        write(st+0x48,eye);write(st+0x54,eye);
        if(check(1,0,0,true).delivered||check(NAN,0,0).delivered||check(0,0,42).delivered||
           check(0,0,0).delivered||check(0,INFINITY,0).delivered)return false;
        for(auto p:{st+0x129,st+0x12c,st+0x130,camera+0x1aa,camera+0x1ab,ui+0x1e0,player+0xa00}){
            write(p,B(1));if(check(1,0,0).delivered)return false;write(p,B(0));
        }
        write(st+0x20,3u);if(check(1,1,1).delivered)return false;write(st+0x20,8u);
        for(auto binding:{player+0xb8,player+0xf0}){
            write(binding,P(2));if(check(1,1,1).delivered)return false;write(binding,P(1));
        }
        write(camera+0x64,99u);if(check(1,1,1).delivered)return false;write(camera+0x64,12u);
        // A turn through 180 degrees changes the measured basis, never the
        // input axes. Separation uses this update's rotation.
        write(axes,Vec{-1,0,0});write(axes+16,Vec{0,-1,0});
        auto reverse=check(8,-4,1);
        if(!reverse.delivered||!reverse.shoulder.undo())return false;
        write(st+0x54,Vec{-32,204,9});write(st+0x48,Vec{-32,204,9});
        reverse.measure(image,player);
        if(!reverse.r.separated||!(read<Vec>(st,0x54)==Vec{-24,200,8})||!reverse.sight.undo())return false;
        write(axes,Vec{1,0,0});
        if(check(1,2,3).delivered)return false; // mirrored basis
        write(axes+16,Vec{0,1,0});
        write(st+0x48,eye);write(st+0x54,eye+Vec{0,-48,0});
        auto wall=check(2,0,-1);
        if(wall.delivered||!wall.r.limited)return false;
        write(st+0x54,eye);
        module=image;
        for(bool second:{false,true}){
            auto unwind=check(8,0,0);
            if(!unwind.delivered)return false;
            if(second){
                unwind.r.restored=unwind.shoulder.undo();
                if(!unwind.sight.set(st+0x54,eye,eye+Vec{8,0,0}))return false;
                active=&unwind;
            }
            // An outer handler must see the original test exception after
            // each scoped value has been released, including callback TLS.
            if(!checkUnwind(unwind,second)||!unwind.r.restored||active||
               !(read<Vec>(st,0x6c)==shoulder)||!(read<Vec>(st,0x54)==eye))return false;
            faulted=false;
        }
        module=0;
        auto owner=check(4,2,1);
        if(!owner.delivered)return false;
        write(st+0x6c,Vec{55,3,2});
        module=image;
        if(safeRestore(owner,owner.shoulder)||faulted||!owner.r.external)return false;
        for(int i=0;i<4;++i)if(check(4,2,1).delivered)return false;
        auto fresh=check(4,2,1);
        if(!fresh.delivered||!safeRestore(fresh,fresh.shoulder))return false;
        module=0;
        return !owner.shoulder.address&&read<Vec>(st,0x6c)==Vec{55,3,2};
    };
    const bool ok=exercise();
    VirtualFree(reinterpret_cast<void*>(image),0,MEM_RELEASE);
    return ok;
}
#endif
}
