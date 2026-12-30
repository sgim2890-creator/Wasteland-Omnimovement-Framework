// Included in Runtime.cpp, namespace wof. Only the input-thread slide sampler
// calls this. No console evaluation, event registration or ammunition changes.
namespace slide_ammo {
constexpr P dataVtable = 0x256aee0;  // EquippedWeaponData, Steam 1.11.240

static bool layoutMatches() noexcept {
    return signature(addr<2192245>(),"4889742418574883ec20488bf9") &&
           signature(base+0x2dd834,"33c0bd01000000f00fb16f04741f") &&
           signature(base+0x2dd861,"89370faef0") &&
           signature(base+0xcf318c,"8b43048d48ff85c9750e44893b0faef0f0440fb17b04eb04f0ff4b04") &&
           signature(base+0xc793d0,"488b89000300004885c90f85a0870b00") &&
           signature(base+0xd31b92,"e8599a01000fb6c8488b44244884c974038b5818") &&
           signature(base+0xd4b63a,"e8a17afaff84c07420488b4c24404885c97416488b01ff50208bd8e816ffffff3bd87505") &&
           signature(base+0xcf314e,"488d0c80498b8088020000397cc818") &&
           signature(base+0xcf9af3,"488b4f20488b4320") &&
           get(base+dataVtable,0x20)==base+0xd30d60 &&
           signature(base+0xd30d60,"e90ba80100");
}

// Same equipped entry as the magazine. Failure only loses the ammo identity.
static U ammoID(P data) noexcept {
    __try{
        if(!signature(base+0xd31b32,"e8b99a0100488b4c244884c07404488b5910"))return 0;
        const P ammo=get(data,0x10);
        if(ammo&&get<unsigned char>(ammo,0x1a)==0x2c)return get<U>(ammo,0x14);
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return 0;
}

static int countLocked(Snapshot& s,P middle) noexcept {
    const U n=get<U>(middle,0x298);
    const P list=get(middle,0x288);
    if(!list||!n||n>16||n>get<U>(middle,0x290))return -1;
    P data=0;
    for(U i=0;i<n;++i){
        const P entry=list+0x28*i, form=get(entry);
        if(!form||get<unsigned char>(form,0x1a)!=0x2b||
           get<unsigned char>(form,0x2cf)!=9)continue;
        // Refuse ambiguous guns, including duplicate instances of one form.
        if(data||get<U>(form,0x14)!=s.form)return -1;
        data=get(entry,0x20);
        if(!data||get(data)!=base+dataVtable)return -1;
    }
    if(!data)return -1;
    const U count=get<U>(data,0x18);
    if(count>0x7fffffffu)return -1;
    s.slide.ammoForm=ammoID(data);
    // Ephemeral equality tag only. Never export or dereference across ticks.
    if(s.slide.ammoForm)s.slide.ammoInstance=data^s.player;
    return static_cast<int>(count);
}

static int read(Snapshot& s) noexcept {
    if(!layoutMatches()||get(addr<4798212>())!=s.player||
       get(s.player,0xb8)!=s.cell||!get(s.player,0xf0)||
       ((get<U>(s.player,0x134)>>1)&7)!=3)return -1;
    const P process=get(s.player,0x300), middle=process?get(process,8):0;
    if(!middle||(middle&7)||!get(middle,0x3e0))return -1;
    const P lock=middle+0x280;
    // One non-recursive attempt at the engine list lock. Calling the blocking
    // helper after a busy check still has a race with another reader.
    auto* owner=reinterpret_cast<volatile LONG*>(lock);
    auto* count=owner+1;
    if(*owner||InterlockedCompareExchange(count,1,0)!=0)return -1;
    int result=-1;
    __try{
        InterlockedExchange(owner,static_cast<LONG>(GetCurrentThreadId()));
        if(get(addr<4798212>())==s.player&&get(s.player,0xb8)==s.cell&&get(s.player,0xf0)&&
           get(s.player,0x300)==process&&get(process,8)==middle)
            result=countLocked(s,middle);
    }__finally{
        // Same release as weapon() and 0xcf318c. Never retain the data pointer.
        if(*count==1){
            InterlockedExchange(owner,0);
            InterlockedCompareExchange(count,0,1);
        }else InterlockedDecrement(count);
    }
    return result;
}

// This is the HUD's optional PlayerAmmoCounts value, not an inventory query.
// Ignore mixed ticks and the engine's infinite/invalid count sentinels.
static constexpr int decodeReserve(std::uint64_t packed,int loaded) noexcept {
    const auto reserve=static_cast<U>(packed>>32);
    return loaded>=0&&static_cast<U>(packed)==static_cast<U>(loaded)&&reserve<=0x7fffffffu
        ?static_cast<int>(reserve):-1;
}
static_assert(decodeReserve(0x0000002800000006ull,6)==40);
static_assert(decodeReserve(0x0000002800000006ull,5)==-1);
static_assert(decodeReserve(0x0000000000000000ull,0)==0);
static_assert(decodeReserve(0xffffffff00000006ull,6)==-1);
static_assert(decodeReserve(0xffffffffffffffffull,-1)==-1);

template<class T> static T peek(P p) noexcept {
    return *reinterpret_cast<const volatile T*>(p);
}

static int hudReserve(const Snapshot& s,int loaded) noexcept {
    __try{
        if(loaded<0||!s.slide.ammoForm||
           !signature(base+0x9df23a,"488b35b7538902")||
           !signature(base+0x9df271,"488d8ee0090000e8c380fdff")||
           !signature(base+0x9df98d,"488db7e0090000488d056519b501488906")||
           !signature(base+0x9b7362,"4c8b3d07609202")||
           !signature(base+0x9b7420,"498bcfe8a81f2c00488bcb448bf0")||
           !signature(base+0x9b7442,"e869b1b4ff8bf0")||
           !signature(base+0x9b748d,"412bf6488d5f14897554488bcbe8216287ff")||
           !signature(base+0x9b74a7,"44397708750539770c742284c0740a488b455048894708")||
           !signature(base+0x9b74c0,"488b455048894708c6471001"))return -1;
        const P hud=peek<P>(base+0x32745f8);
        const P source=hud+0x9e0;
        if(!hud||(hud&7)||peek<P>(base+0x32dd370)!=s.player||
           peek<P>(hud)!=base+0x2531498||peek<P>(source)!=base+0x2531300||
           peek<U>(source+0x18)||peek<unsigned char>(source+0x10)!=1)return -1;
        // The publisher stores clip + reserve in a single aligned qword.
        // Observe it twice outside the weapon lock. Never acquire a HUD lock,
        // invoke UI code, request an event or follow an inventory stack.
        const auto packed=peek<std::uint64_t>(source+8);
        if(peek<std::uint64_t>(source+8)!=packed||peek<unsigned char>(source+0x10)!=1||
           peek<U>(source+0x18)||peek<P>(base+0x32745f8)!=hud||
           peek<P>(base+0x32dd370)!=s.player||peek<P>(addr<4798212>())!=s.player)return -1;
        return decodeReserve(packed,loaded);
    }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
}
}

void observeSlideAmmo(Snapshot& s,bool readReserve) noexcept {
    s.slide.ammoBefore=-1;
    s.slide.ammoReserve=-1;
    s.slide.ammoForm=0;
    s.slide.ammoInstance=0;
    s.slide.actualShot=-1; // No reliable discharge acknowledgement in an ammo sample.
    if(!animationReady||!s.player||!s.cell||!s.form||s.camera!=8||
       s.weapon!=3||s.e4.weaponType!=9)return;
    __try{
        s.slide.ammoBefore=slide_ammo::read(s);
        if(readReserve)s.slide.ammoReserve=slide_ammo::hudReserve(s,s.slide.ammoBefore);
    }__except(EXCEPTION_EXECUTE_HANDLER){
        s.slide.ammoBefore=-1;
        s.slide.ammoReserve=-1;
        s.slide.ammoForm=0;
        s.slide.ammoInstance=0;
    }
}
