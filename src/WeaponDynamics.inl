// Runtime.cpp, namespace wof, after SlideAmmo.inl. Input-thread observation
// only. No call into inventory/Papyrus and no saved engine object references.
namespace weapon_dynamics {
// Primary (offset zero) RTTI vftables in Fallout4.exe 1.11.240 Steam.
constexpr P formVtable=0x249d988, embeddedVtable=0x249d8e8, instanceVtable=0x249d848;
using slide_ammo::peek;

struct Reading {
    std::uint64_t tag=14695981039346656037ull;
    U embeddedBits=0, instanceBits=0;
    bool separate=false;
    int cameraClass=0;
    void note(std::uint64_t value) noexcept {
        // Equality hint only. No type check, dereference or weight decision
        // uses this tag. Both weights must also match freshly sampled bits.
        tag=(tag^value)*1099511628211ull;
    }
};
struct Cache {
    Reading last{};
    WeaponDynamics value{};
    std::uint64_t generation=0, epoch=0, frame=0;
    bool bound=false;
};

static bool plausible(P p) noexcept {
    return p>=0x10000&&!(p&7)&&p<0x7ffffff00000ull;
}

static bool cacheHit(const Cache& cache,const Reading& r,std::uint64_t frame) noexcept {
    return frame>cache.frame&&frame-cache.frame==1&&cache.value.massValid&&
        r.tag==cache.last.tag&&r.separate&&r.embeddedBits==cache.last.embeddedBits&&
        r.instanceBits==cache.last.instanceBits;
}

// AE 1.11.240: TESObjectWEAP::InstanceData::keywords, BGSKeywordForm,
// TESForm::formID. Borrow pointers only under the existing equipment lock.
// A bad optional keyword list must not poison an otherwise valid mass sample.
static int optionalCameraClass(P live,P form) noexcept {
    __try{
        const P instanceKeys=peek<P>(live+0x80);
        const P keys=instanceKeys?instanceKeys:form+0x150;
        if(!plausible(keys))return 0;
        const U count=peek<U>(keys+0x18);
        const P list=peek<P>(keys+0x10);
        if(!count||count>128||!plausible(list))return 0;
        CameraKeywords result;
        for(U i=0;i<count;++i){
            const P key=peek<P>(list+8*i);
            if(!plausible(key)||peek<unsigned char>(key+0x1a)!=4)return 0;
            result.add(peek<U>(key+0x14));
        }
        if(peek<P>(live+0x80)!=instanceKeys||peek<U>(keys+0x18)!=count||
           peek<P>(keys+0x10)!=list)return 0;
        return result.category();
    }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
              EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        return 0;
    }
}

static const char* readLocked(Reading& r,const Snapshot& s,P middle,const Cache& cache) noexcept {
    const P list=peek<P>(middle+0x288);
    const U count=peek<U>(middle+0x298);
    if(!plausible(list)||!count||count>16||count>peek<U>(middle+0x290))return "invalidList";
    P chosen=0, form=0;
    for(U i=0;i<count;++i){
        const P entry=list+0x28*i, candidate=peek<P>(entry);
        if(!candidate)continue;
        if(!plausible(candidate))return "invalidForm";
        if(peek<unsigned char>(candidate+0x1a)!=0x2b)continue;
        if(peek<P>(candidate)!=base+formVtable)return "formType";
        if(peek<unsigned char>(candidate+0x2cf)!=9)continue;
        if(chosen||peek<U>(candidate+0x14)!=s.form)return "ambiguousGun";
        chosen=entry;
        form=candidate;
    }
    if(!chosen)return "noGun";
    const P embedded=form+0x198, instance=peek<P>(chosen+8);
    const P slot=peek<P>(chosen+0x10), equipped=peek<P>(chosen+0x20);
    if(!plausible(equipped)||peek<P>(equipped)!=base+slide_ammo::dataVtable)return "equipmentType";
    if(peek<P>(embedded)!=base+embeddedVtable)return "baseDataType";
    r.separate=instance&&instance!=embedded;
    const P live=r.separate?instance:embedded;
    if(r.separate&&(!plausible(live)||peek<P>(live)!=base+instanceVtable||
                    peek<unsigned char>(live+0x137)!=9))return "instanceType";
    r.embeddedBits=peek<U>(embedded+0xec);
    r.instanceBits=peek<U>(live+0xec);
    r.note(s.form);r.note(form);r.note(instance);r.note(equipped);r.note(slot);
    r.note(peek<P>(live+0x68)); // ammo and zoom are identity hints only
    r.note(peek<P>(live+0x90));
    r.note(peek<U>(live+0x110));
    if(r.separate&&!cacheHit(cache,r,s.frame)){
        const auto weight=std::bit_cast<float>(r.instanceBits);
        if(weight>=.1f&&weight<=200.f)r.cameraClass=optionalCameraClass(live,form);
    }
    if(peek<P>(middle+0x288)!=list||peek<U>(middle+0x298)!=count||
       peek<P>(chosen)!=form||peek<P>(chosen+8)!=instance||
       peek<P>(chosen+0x10)!=slot||peek<P>(chosen+0x20)!=equipped||
       peek<U>(embedded+0xec)!=r.embeddedBits||peek<U>(live+0xec)!=r.instanceBits)
        return "equipmentChanged";
    return nullptr;
}

static const char* sample(Reading& r,const Snapshot& s,const Cache& cache) noexcept {
    const P p=s.player;
    if(!plausible(p)||peek<P>(addr<4798212>())!=p||peek<P>(p+0xb8)!=s.cell||
       ((peek<U>(p+0x134)>>1)&7)!=3)return "playerChanged";
    const P loaded=peek<P>(p+0xf0), process=peek<P>(p+0x300);
    if(!plausible(loaded)||!plausible(process))return "notLoaded";
    const P root=peek<P>(loaded+8), middle=peek<P>(process+8);
    if(!plausible(root)||!plausible(middle))return "noRoot";
    if((s.clock.loaded&&s.clock.loaded!=loaded)||(s.clock.root&&s.clock.root!=root))
        return "rigChanged";
    const P controller=peek<P>(middle+0x3e0);
    if(!controller)return "noController";
    r.note(p);r.note(s.cell);r.note(loaded);r.note(root);
    r.note(process);r.note(middle);r.note(controller);
    // One non-recursive try, same verified ownership and release contract as
    // slide_ammo::read. Only synchronization words are ever written.
    auto* owner=reinterpret_cast<volatile LONG*>(middle+0x280);
    auto* count=owner+1;
    if(*owner||InterlockedCompareExchange(count,1,0)!=0)return "busy";
    const char* reason="playerChanged";
    __try{
        InterlockedExchange(owner,static_cast<LONG>(GetCurrentThreadId()));
        if(peek<P>(p+0x300)==process&&peek<P>(process+8)==middle)
            reason=readLocked(r,s,middle,cache);
    }__finally{
        if(*count==1){
            InterlockedExchange(owner,0);
            InterlockedCompareExchange(count,0,1);
        }else InterlockedDecrement(count);
    }
    if(reason)return reason;
    if(peek<P>(addr<4798212>())!=p||peek<P>(p+0xb8)!=s.cell||
       peek<P>(p+0x300)!=process||peek<P>(process+8)!=middle||
       peek<P>(middle+0x3e0)!=controller||peek<P>(p+0xf0)!=loaded||
       peek<P>(loaded+8)!=root||((peek<U>(p+0x134)>>1)&7)!=3)return "playerChanged";
    return nullptr;
}

static const char* guarded(Reading& r,const Snapshot& s,Cache& cache) noexcept {
    __try{
        if(!cache.bound)cache.bound=slide_ammo::layoutMatches();
        return cache.bound?sample(r,s,cache):"unverifiedLayout";
    }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
              EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        cache.bound=false;
        return "unreadable";
    }
}

static WeaponDynamics refresh(Cache& cache,const Snapshot& s,std::uint64_t epoch) noexcept {
    if(cache.epoch!=epoch){
        cache.bound=false;
        cache.value={};
        cache.epoch=epoch;
    }
    Reading r;
    const char* reason=!animationReady?"notReady":
        !s.player||!s.cell||s.camera!=8?"outsideThirdPerson":
        !s.form||s.weapon!=3||s.e4.weaponType!=9?"noDrawnGun":guarded(r,s,cache);
    const bool reuse=!reason&&cacheHit(cache,r,s.frame);
    cache.frame=s.frame;
    if(reason){
        cache.value={};
        cache.value.massReason=reason;
        return cache.value;
    }
    if(reuse){
        cache.value.massCached=true;
        return cache.value;
    }
    cache.last=r;
    cache.value=evaluate(std::bit_cast<float>(r.embeddedBits),
                         std::bit_cast<float>(r.instanceBits),r.separate);
    cache.value.cameraClass=r.cameraClass;
    if(cache.value.massValid)cache.value.massGeneration=++cache.generation;
    return cache.value;
}
}

void observeWeaponDynamics(Snapshot& s,std::uint64_t epoch) noexcept {
    static thread_local weapon_dynamics::Cache cache{};
    s.dynamicsMass=weapon_dynamics::refresh(cache,s,epoch);
}
