// Optional E7.2 third-person FOV. Only change the float returned to the three
// native world-view callers. No edits to stored world, INI, hands, aim,
// projector, renderer or user FOV. Never change the getter itself.
bool exchange(P addr,P expected,P desired,DWORD flags);
namespace fov72 {
constexpr P getWorld=0x1029eb0, setting=0x2f4cf60, scene=0x32dd338;
struct Site {
    P call,word,stock;
    // Replace only rel32 in an aligned comparison, preserving surrounding
    // instruction bytes (the second opcode is in the preceding word).
    bool encode(P image,P destination,P& out)const{
        const auto d=std::int64_t(destination)-std::int64_t(image+call+5);
        if(d<INT32_MIN||d>INT32_MAX||call+1<word||call+5>word+8)return false;
        const unsigned shift=unsigned((call+1-word)*8);
        out=(stock&~(P(0xffffffffu)<<shift))|(P(U(d))<<shift);
        return true;
    }
};
constexpr Site sites[]{
    {0xc34062,0xc34060,0x48003f5e49e8024bull},
    {0xc34507,0xc34508,0xbd058b48003f59a4ull},
    {0xc37630,0xc37630,0x058b48003f287be8ull}
};
P relayFov{},installed[std::size(sites)]{};
std::atomic<bool> liveFov{};
std::atomic<const char*> installation{"notInstalled"};

bool compatibleImage(P image){
    if(!image||read(image+getWorld)!=0xb98030ec83485740ull||
       read(image+getWorld+0x15)!=0x00000168b1100ff3ull||
       read(image+getWorld+0xb2)!=0x0000017cb7580ff3ull)return false;
    for(const auto& s:sites){
        P code=0;
        if(!s.encode(image,image+getWorld,code)||code!=s.stock||
           read(image+s.word)!=code||read<B>(image+s.call)!=0xe8)return false;
        // Main uses the same result for its world camera and secondary FOV consumer.
        const P first=s.call+0x2a,second=s.call+0x32;
        if(read<B>(image+first)!=0xe8||read<B>(image+second)!=0xe8||
           first+5+read<U>(image+first+1)!=0x21c8cc0||
           second+5+read<U>(image+second+1)!=0x2183870)return false;
    }
    return true;
}
bool verifyImage(P image,const wchar_t* path){
    if(!compatibleImage(image)||!path)return false;
    constexpr Symbol expected[]{
        {2248398,getWorld},{2666593,setting},{2698065,scene},
        {2228917,0xc339d0},{2228949,0xc37620},{2317601,0x21c8cc0},{2316567,0x2183870}
    };
    FILE* f{};
    if(_wfopen_s(&f,path,L"rb")||!f)return false;
    P count=0;
    bool seen[std::size(expected)]{};
    bool ok=std::fread(&count,8,1,f)==1&&count&&count<=2000000;
    Symbol rows[256];
    while(ok&&count){
        const auto n=std::min(count,std::size(rows));
        if(std::fread(rows,sizeof(Symbol),n,f)!=n){ok=false;break;}
        for(P i=0;i<n;++i)for(P j=0;j<std::size(expected);++j)
            if(rows[i].id==expected[j].id){
                if(seen[j]||rows[i].offset!=expected[j].offset)ok=false;
                seen[j]=true;
            }
        count-=n;
    }
    ok=ok&&std::fgetc(f)==EOF&&!std::ferror(f);
    std::fclose(f);
    return ok&&std::all_of(std::begin(seen),std::end(seen),[](bool b){return b;});
}

struct Ticket {
    Mail mail{};
    P cam{},state{},root{};
    std::uint64_t update{};
};
// Veto when the producer and caller are on different engine threads.
thread_local Ticket ticket{};
struct Report {
    std::uint64_t update{},calls{},epoch{};
    float delta{};
    const char* result="idle";
};
SRWLOCK reportLock=SRWLOCK_INIT;
Report report{};
void record(const Ticket& t,const char* result,float delta){
    if(!TryAcquireSRWLockExclusive(&reportLock))return;
    if(t.update>=report.update){
        report.update=t.update;
        report.epoch=t.mail.fence;
        report.result=result;
        report.delta=delta;
        if(delta>0)++report.calls;
    }
    ReleaseSRWLockExclusive(&reportLock);
}
void observe(Receipt& r){
    r.fovStatus=installation.load();
    if(!TryAcquireSRWLockShared(&reportLock))return;
    const auto prior=report;
    ReleaseSRWLockShared(&reportLock);
    r.fovCalls=prior.calls;
    if(liveFov&&prior.update&&prior.epoch==fence.load()&&
       r.update>=prior.update&&r.update-prior.update<=1){
        r.fovUpdate=prior.update;r.fovApplied=prior.delta;r.fovStatus=prior.result;
    }
}
bool eligible(const Cycle& c){
    const auto& cmd=c.mail.cmd;
    return cmd.enabled&&!cmd.ads&&!cmd.proof&&cmd.fovDelta>.001f&&cmd.fovDelta<=7.f&&
        c.authorized&&c.called&&c.r.restored&&c.r.observed&&!c.r.external&&
        c.r.level>=3&&c.r.collision<=12.f;
}
void arm(const Cycle& c){
    if(!liveFov||faulted||!eligible(c)){ticket.update=0;return;}
    ticket={c.mail,c.cam,c.state,c.root,c.r.update};
    record(ticket,"awaitWorldCall",0);
}
float effective(float native,float user,float actual,float adjust,float animator,float add){
    if(!(native>=45.f&&native<=130.f&&std::abs(native-user)<.01f&&
         std::abs(native-actual)<.01f&&std::abs(adjust)<.01f&&std::abs(animator)<.01f&&
         add>.001f&&add<=7.f))return native;
    return std::min(native+add,135.f);
}
bool stillOwned(){
    if(read(module+getWorld)!=0xb98030ec83485740ull)return false;
    for(P i=0;i<std::size(sites);++i)
        if(read(module+sites[i].word)!=installed[i]||read<B>(module+sites[i].call)!=0xe8)return false;
    return true;
}
float result(P cam,float native,const Ticket& t){
    if(t.cam!=cam||!cam||hookCount.load()!=t.update||!current(t.mail,Clock::now())){
        record(t,"fovStale",0);return native;
    }
    Cycle guard{};
    guard.cam=cam;guard.state=t.state;guard.mail=t.mail;
    // +1A9 enables adding adjustment channels even when both are zero.
    // Session 9124 has enabled=1 in ordinary gameplay. Reject invalid flags
    // here, then check both adjustments AND the native result in effective().
    if(!stillOwned()||!guard.allowed(module)||guard.root!=t.root||installedPaths()!=gate.last||
       !compatible(gate.last)||read<B>(t.state,0x130)||read<B>(cam,0x1a9)>1){
        record(t,"fovYield",0);return native;
    }
    const auto gun=(read<U>(t.mail.cmd.player,0x134)>>14)&15;
    const auto graph=read(module+scene);
    if(!graph||read<B>(graph,0x158)||!read(graph,0x140)||gun==6||gun==8){
        record(t,"fovNonWorld",0);return native;
    }
    const auto value=effective(native,read<float>(module+setting),read<float>(cam,0x168),
        read<float>(cam,0x170),read<float>(cam,0x17c),t.mail.cmd.fovDelta);
    if(!(value>native)){record(t,"fovExternal",0);return native;}
    record(t,"nativeReturn",value-native);
    return value;
}
float world(P cam){
    // Call the original getter exactly once. Do not catch native exceptions.
    const auto original=reinterpret_cast<float(*)(P)>(module+getWorld);
    const float native=original(cam);
    if(!liveFov||!enabled||faulted||!ticket.update)return native;
    __try{return result(cam,native,ticket);}
    __except(trap(GetExceptionCode())){
        liveFov=false;installation="fovAccessFault";return native;
    }
}
const char* bindWorld(const wchar_t* path){
    if(!relayFov)return "fovNoPool";
    if(!verifyImage(module,path))return "fovSignatureOrOwner";
    for(P i=0;i<std::size(sites);++i)
        if(!sites[i].encode(module,relayFov,installed[i]))return "fovRange";
    B stub[14]{0xff,0x25};
    const auto dst=P(&world);
    std::memcpy(stub+6,&dst,sizeof dst);
    std::memcpy(reinterpret_cast<void*>(relayFov),stub,sizeof stub);
    const auto proc=GetCurrentProcess();
    if(!FlushInstructionCache(proc,reinterpret_cast<void*>(relayFov),sizeof stub))return "fovRelay";
    P count=0;
    for(const auto& site:sites){
        const auto at=module+site.word;
        if(read<B>(module+site.call)!=0xe8||!exchange(at,site.stock,installed[count],PAGE_EXECUTE_READWRITE))break;
        ++count;
        if(!FlushInstructionCache(proc,reinterpret_cast<void*>(at),8))break;
        if(count==std::size(sites)&&stillOwned()){
            liveFov.store(true,std::memory_order_release);
            return "ready";
        }
    }
    // Until all three sites pass, all callbacks return the untouched native value.
    while(count){
        --count;
        const auto at=module+sites[count].word;
        exchange(at,installed[count],sites[count].stock,PAGE_EXECUTE_READWRITE);
        FlushInstructionCache(proc,reinterpret_cast<void*>(at),8);
    }
    return "fovSiteBusy";
}
void install(const wchar_t* path){
    __try{installation=bindWorld(path);}
    __except(trap(GetExceptionCode())){liveFov=false;installation="fovInstallFault";}
}
#ifdef WOF_CAMERA_OUTPUT_TEST
bool selfTest(){
    for(const auto& site:sites){
        P encoded{};
        if(!site.encode(0,getWorld,encoded)||encoded!=site.stock||
           site.encode(0,P(0x200000000ull),encoded))return false;
    }
    Cycle c{};
    c.mail.cmd.enabled=true;c.mail.cmd.fovDelta=4;
    c.authorized=c.called=c.r.restored=c.r.observed=true;c.r.level=3;
    if(!eligible(c))return false;
    c.mail.cmd.ads=true;if(eligible(c))return false;c.mail.cmd.ads=false;
    c.mail.cmd.proof=3;if(eligible(c))return false;c.mail.cmd.proof=0;
    c.r.external=true;if(eligible(c))return false;c.r.external=false;
    c.r.collision=25;if(eligible(c))return false;
    for(unsigned n=0;n<10000;++n){
        const float add=float(n%8);
        if(effective(100,100,100,0,0,add)!=100+add||
           effective(100,100,100,0,1,add)!=100||
           effective(70,100,70,0,0,add)!=70||
           effective(100,100,90,0,0,add)!=100||
           effective(100,100,100,1,0,add)!=100||
           effective(100,100,100,0,0,NAN)!=100||
           effective(100,100,100,0,0,8)!=100)return false;
    }
    return effective(130,130,130,0,0,7)==135;
}
#endif
} // namespace fov72
