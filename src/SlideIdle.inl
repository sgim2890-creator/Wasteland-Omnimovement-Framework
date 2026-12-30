// Included at the end of Runtime.cpp, inside namespace wof. Isolated, optional
// 1.11.240 third-person IDLE probe. No ZK function pointer or ZK state access.
// See tools/verify_slide_idle.py for the cross-check against the installed game.
namespace slide_idle {
constexpr char graph[]="Actors\\Character\\Behaviors\\RaiderRootBehavior.hkx";
constexpr char eventName[]="dyn_Activation"; // drawn weapon only
constexpr char clip[]="Actors\\Character\\Animations\\ZKFluidMovement\\Slide.hkx";
constexpr P factoryTable=0x30eb9d0, factoryVtable=0x24d4ec0, idleVtable=0x24d4f08;
constexpr P create=0x648fd0, play=0xcfb0d0;
constexpr Binding checks[]={
    {4796464,factoryTable},{176342,factoryVtable},{908419,idleVtable},
    {2207218,create,"40574883ec30833db3cc8203027413488d15aacc8203488d0dc3ba8203e8bef3"},
    {2231704,play,"48895c241044894424185556574154415541564157488d6c24e94881ecb00000"},
    {2268729,0x167dd20,"448844241848894c2408555356574154415541564157488d6c24e14881ec8800"},
    {2231798,0xcffa00}
};
static std::atomic_bool ready{};
static bool stepLeft=false,stepRight=false;
static HMODULE provider=nullptr;
// Game-thread only. The engine owns the runtime form. Never reuse it across
// F4SE epochs. Keep the original three factory references for process life,
// with an absolute bound even across repeated reloads. No calls to 2268720.
struct Record {
    U epoch=0,id=0;
    P idle=0,defaults[3]{},player=0,cell=0,manager=0;
    uint64_t session=0;
    P loadedName=0;
};
static Record records[8]{};
static unsigned count=0;
static Record* owned=nullptr;

static bool exactFile(const wchar_t* path,DWORD size,const char* digest){
    if(!path)return false;
    const HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                               nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    auto bytes=std::unique_ptr<UCHAR[]>(new(std::nothrow) UCHAR[size]);
    LARGE_INTEGER len{};DWORD n=0;
    const bool ok=bytes&&GetFileSizeEx(f,&len)&&len.QuadPart==size&&
                  ReadFile(f,bytes.get(),size,&n,nullptr)&&n==size;
    CloseHandle(f);
    UCHAR result[32]{};
    return ok&&BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,bytes.get(),n,result,sizeof result)>=0&&
           signature(P(result),digest);
}
// An optional dependency must never make the ordinary movement bindings fail.
static bool libraryMatches(){
    wchar_t path[MAX_PATH]{};
    if(!dataPath(L"Data\\F4SE\\Plugins\\version-1-11-240-0.bin",path))return false;
    FILE* raw=nullptr;
    if(_wfopen_s(&raw,path,L"rb")||!raw)return false;
    std::unique_ptr<FILE,decltype(&fclose)> file(raw,fclose);
    P n=0;
    if(fread(&n,sizeof n,1,raw)!=1||n>2000000)return false;
    struct Entry{P id,rva;};
    Entry rows[256];
    bool seen[std::size(checks)]{};
    while(n){
        const auto amount=std::min<P>(n,std::size(rows));
        if(fread(rows,sizeof(Entry),amount,raw)!=amount)return false;
        for(P r=0;r<amount;++r)for(size_t i=0;i<std::size(checks);++i){
            if(rows[r].id!=checks[i].id)continue;
            if(seen[i]||checks[i].rva!=rows[r].rva)return false;
            seen[i]=true;
        }
        n-=amount;
    }
    for(auto b:seen)if(!b)return false;
    return true;
}
static bool codeMatches(){
    for(const auto& x:checks)if(x.signature&&!signature(base+x.rva,x.signature))return false;
    return get(base+factoryVtable,8)==base+create&&
        signature(base+0x64902b,"488d05d6bee801488d4f20488907e872f81100488d4f48e8c9300301488d4f50")&&
        signature(base+0x649069,"c6471a5148894730668947286689472c88472a4889473848894740e857310301")&&
        signature(base+0xcfb34b,"498d5750488d4ddfe8281098004c897dff4c8b4610488d55b74981c020040000")&&
        signature(base+0xcfb35c,"4c8b4610488d55b74981c0200400004533c9498bcee85a8a1100")&&
        signature(base+0xe13e54,"488b43484885c07406488d5058eb08")&&
        signature(base+0xe13f70,"488d95f0000000498bcfe801848600")&&
        signature(base+0xcfb779,"4881c220040000e8bb891100e8569c61ff488b4e10488bd04881c120040000e8e30b9800")&&
        signature(base+0xcffaa4,"488b43084889b8b0030000488b431048")&&
        signature(base+0xd11b9d,"488b47084c89b0b00300004d85f6752d");
}
template<size_t N>
static bool exactName(P entry,const char (&name)[N]){
    // Follow the same leaf format as ID 2268738. Never traverse an arbitrary
    // alias chain or read a wide entry as a narrow string.
    for(unsigned i=0;i<4&&entry;++i){
        const auto flags=get<uint16_t>(entry,8);
        if(flags&0x8000)return false;
        if(flags&0x4000){entry=get(entry,0x10);continue;}
        return get<U>(entry,0x10)==N-1&&!_strnicmp(reinterpret_cast<const char*>(entry+0x18),name,N);
    }
    return false;
}
static bool isIdle(P form){
    return form&&get(form)==base+idleVtable&&get<unsigned char>(form,0x1a)==81;
}
// HighProcessData.loadingDynamicIdleFilename. PlayIdle sets this through
// 0xe13f70 after dispatch, then the engine releases the file at 0xcfb779.
// An empty BSFixedString need not have a null pool entry.
// AE leaves HighProcessData filename metadata even with both IDLE
// selectors empty. Never follow unknown encodings, aliases or unbounded data.
static unsigned clipFingerprint75(P entry){
    for(unsigned i=0;i<4&&entry;++i){
        const auto flags=get<uint16_t>(entry,8);
        if(flags&0x8000)return 0;
        if(flags&0x4000){entry=get(entry,0x10);continue;}
        const auto n=get<U>(entry,0x10);
        if(n<6||n>=260)return 0;
        const char* raw=reinterpret_cast<const char*>(entry+0x18);
        if(_strnicmp(raw+n-4,".hkx",4)||raw[n])return 0;
        const char* first=raw;
        if(n>7&&!_strnicmp(first,"Meshes\\",7))first+=7;
        constexpr char path[]="Actors\\Character\\Animations\\";
        if(size_t(raw+n-first)<=sizeof(path)||_strnicmp(first,path,sizeof(path)-1))return 0;
        unsigned hash=2166136261u;
        for(unsigned j=0;j<n;++j){
            auto byte=static_cast<unsigned char>(raw[j]);
            if(byte<32||byte==':'||(byte=='.'&&raw[j+1]=='.'))return 0;
            hash=(hash^byte)*16777619u;
        }
        return hash;
    }
    return 0;
}
static int dynamicName(P entry){
    if(!entry||exactName(entry,""))return 0;
    if(exactName(entry,clip)||exactName(entry,"Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Slide.hkx"))
        return 1;
    if((exactName(entry,"Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighLeft.hkx")||
       exactName(entry,"Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighLeft.hkx")))
        return stepLeft?SlideStepWitness::left:2;
    if((exactName(entry,"Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighRight.hkx")||
       exactName(entry,"Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighRight.hkx")))
        return stepRight?SlideStepWitness::right:2;
    return clipFingerprint75(entry)?SlideStepWitness::residual:2;
}
static bool matches(const Record& r){
    return isIdle(r.idle)&&get<U>(r.idle,0x14)==r.id&&r.id>=0xff000000u&&
        get<unsigned char>(r.idle,0x2a)==1&&exactName(get(r.idle,0x48),graph)&&
        exactName(get(r.idle,0x50),eventName)&&exactName(get(r.idle,0x58),clip);
}
static bool context(const Snapshot& s,P manager){
    return ready&&animationReady&&GetCurrentThreadId()==alignmentThread.load()&&
           manager&&s.player&&s.cell&&s.camera==8&&s.player==get(addr<4798212>())&&
           get(s.player,0xb8)==s.cell&&get(s.player,0xf0)&&managerIdentity(s)==manager&&
           third(s.player);
}
static int observe(Snapshot& s,U generation){
    if(!ready||!animationReady||GetCurrentThreadId()!=alignmentThread.load()||
       !s.player||!s.cell||s.camera!=8||s.player!=get(addr<4798212>()))return -1;
    const P manager=managerIdentity(s);
    if(!context(s,manager)&&!(s.slide.lower&&s.gun>=4&&s.gun<=8&&s.slide.safeGround&&
        manager&&manager==s.clock.manager&&s.cell==get(s.player,0xb8)&&!cameraBlock(s.player,true)))return -1;
    const P proc=get(s.player,0x300),mid=proc?get(proc,8):0;
    if(!mid||!get(mid,0x3e0))return -1;
    const P form=get(mid,0x3b0),high=get(proc,0x10);
    if(!high)return -1;
    const auto activeName=get(high,0x420);
    const auto dynamic=dynamicName(activeName);
    const bool driven=s.graphDriven==1||s.e4.driven==1;
    const bool empty=!form&&!get(mid,0x3c0);
    static SlideStepWitness step; // only the verified main-loop thread reaches here
    s.slide.fileHash75=dynamic==SlideStepWitness::residual?clipFingerprint75(activeName):0;
    const bool stepDone=step.observe(s,generation,manager,activeName,dynamic,empty);
    s.slide.slotEmpty75=empty;
    s.slide.fileCount75=step.samples;
    if(s.slide.id&&dynamic&&!s.slide.fileHash75)s.slide.fileHash75=clipFingerprint75(activeName);
    if(!s.slide.id)return -1; // passive step sampling never grants or dispatches anything
    static SlideFileWitness witness; // checked main-loop thread only
    if(witness.allows(s,generation,manager,activeName,dynamic==1,empty)){
        s.slide.retainedName=activeName;
        return 0;
    }
    s.slide.retainedName=0;
    const bool same=owned&&s.slide.id&&owned->session==s.slide.id&&owned->player==s.player&&
        owned->cell==s.cell&&owned->manager==manager;
    if(SlideStepWitness::known(dynamic)){
        if(stepDone){
            s.slide.retainedName=activeName;
            s.slide.fileGuard=dynamic==SlideStepWitness::residual?"retiredByPairedMotion":dynamic==SlideStepWitness::left?"retiredStepHighLeft":"retiredStepHighRight";
            return 0;
        }
        s.slide.fileGuard=!empty?"stepOccupied":driven?"stepDriven":
            dynamic==SlideStepWitness::residual?"checkingIdleMotion":dynamic==SlideStepWitness::left?"checkingStepHighLeft":"checkingStepHighRight";
        if(empty&&!driven&&s.slide.lower&&s.slide.reserve&&s.slide.mask==0&&
           !std::strcmp(s.slide.state,"Requested"))return -2;
        return 2;
    }
    if(dynamic==2){s.slide.fileGuard="unknownDynamicName";return 2;}
    if(!form){
        if(!dynamic)return 0;
        // A dynamic action can bypass the AI package currentIdle selector.
        // Only correlate the synchronous empty -> matching file receipt with
        // this exact session and a separate animation-driven observation.
        if(!driven)return -2;
        if(same&&owned->loadedName==activeName&&!s.sneakEdge)return 1;
        return 3;
    }
    if(!isIdle(form))return -4;
    if(!exactName(get(form,0x58),clip)){s.slide.fileGuard="otherIdleForm";return 2;}
    if(!driven)return -3;
    return same&&owned->idle==form&&matches(*owned)?1:3;
}
static const char* prepare(U generation){
    if(owned&&owned->epoch==generation)return matches(*owned)?nullptr:"idleIdentityChanged";
    owned=nullptr;
    if(count>=std::size(records))return "idleEpochLimit";
    const P factory=get(base+factoryTable,81*8);
    if(!factory||get(factory)!=base+factoryVtable)return "idleFactoryUnavailable";
    auto& r=records[count++];
    r.epoch=generation;
    // IFormFactory::Create, pinned to the TESIdleForm concrete implementation.
    r.idle=reinterpret_cast<P(*)(P)>(base+create)(factory);
    if(!isIdle(r.idle))return "idleCreationFailed";
    r.id=get<U>(r.idle,0x14);
    if(r.id<0xff000000u||r.id==0xffffffffu||get(r.idle,0x20)||get(r.idle,0x30)||
       get(r.idle,0x38)||get(r.idle,0x40)||get<unsigned char>(r.idle,0x2a))return "unexpectedIdle";
    const char* idleNames[]{graph,eventName,clip};
    P entries[3]{};
    for(int i=0;i<3;++i){
        invoke<2268729,void>(&entries[i],idleNames[i],false);
        if(!entries[i])return "idleStringUnavailable";
    }
    // Transfer, never copy, the acquired pool references to this fresh form.
    for(int i=0;i<3;++i){
        auto slot=reinterpret_cast<P*>(r.idle+0x48)+i;
        r.defaults[i]=*slot;*slot=entries[i];
    }
    *reinterpret_cast<unsigned char*>(r.idle+0x2a)=1;
    if(!matches(r))return "idleContractMismatch";
    owned=&r;
    return nullptr;
}
static const char* gate(const Snapshot& s,P manager,U generation,CurrentTask current){
    if(!current||!current(generation,s.frame)||!context(s,manager))return "idleContext";
    if(!provider||GetModuleHandleW(L"ZKFluidMovement.dll")!=provider)return "zkUnavailable";
    if(!codeMatches())return "idleBindingChanged";
    if(!s.form||s.weapon!=3||s.e4.weaponType!=9||s.external!=Yield::none||
       s.e4.primary||s.secondaryHeld||s.otherCombatHeld||s.vanilla||s.ground!=1||
       s.move.dir==None||s.pose.held||s.pose.pending||s.e4.driven!=0)return "idleStateBusy";
    if(const auto why=recheck(s,true))return why;
    const P p=s.player;
    Snapshot live;
    if(controlStop(get(addr<4799306>()),p,live)!=Stop::ok)return "idleControls";
    const P proc=get(p,0x300),mid=proc?get(proc,8):0;
    if(!mid||!get(proc,0x10)||!get(mid,0x3e0)||get(mid,0x3b0)||get(mid,0x3c0)||
       dynamicName(get(get(proc,0x10),0x420)))return "idleOccupied";
    if(weapon(mid)!=s.form||get<U>(p,0x134)!=s.actions||bit(p,0xe00,8)||
       invoke<2230520,int>(p+0x128)!=0)return "idleActionChanged";
    const auto keys=currentEventNames();
    if(!keys.driven||!keys.sprinting||!keys.sync||!keys.weaponState||
       get(addr<1276847>(),20*8)!=addr<2230540>()||get(addr<1276847>(),21*8)!=addr<2230539>()||
       !signature(addr<2230539>(),"48895c2408574883")||!signature(addr<2230540>(),"48895c2408574883"))
        return "idleGraphUnavailable";
    auto off=[p](P key){bool v=true;return invoke<2230539,bool>(p+0x48,&key,&v)&&!v;};
    auto zero=[p](P key){int v=-1;return invoke<2230540,bool>(p+0x48,&key,&v)&&!v;};
    if(!off(keys.driven)||!off(keys.sprinting)||!zero(keys.sync)||!zero(keys.weaponState))
        return "idleGraphBusy";
    if(!context(s,manager)||proc!=get(p,0x300)||mid!=get(proc,8)||get(mid,0x3b0)||
       bit(p,0x131,1)||!current(generation,s.frame))return "idleSuperseded";
    return nullptr;
}
static bool dispatch(const Snapshot& s,P manager,U generation,CurrentTask current,
                     int& accepted,const char*& why){
    if((why=gate(s,manager,generation,current))!=nullptr)return false;
    if((why=prepare(generation))!=nullptr)return false;
    if((why=gate(s,manager,generation,current))!=nullptr)return false;
    const auto proc=get(s.player,0x300),high=get(proc,0x10);
    owned->player=s.player;owned->cell=s.cell;owned->manager=manager;
    owned->session=0;owned->loadedName=0;
    using PlayIdle=bool(*)(P,P,U,P,bool,P);
    accepted=int(reinterpret_cast<PlayIdle>(base+play)(proc,s.player,0x35u,owned->idle,false,0));
    if(accepted&&current(generation,s.frame)&&context(s,manager)&&get(s.player,0x300)==proc&&
       high&&get(proc,0x10)==high){
        owned->session=s.slide.id;
        const auto file=get(high,0x420);
        if(dynamicName(file)==1)owned->loadedName=file;
    }
    why=accepted?"idleAccepted":"idleRejected";
    return true; // dispatch receipt only, never a graph or movement confirmation
}
}

bool initSlideIdle(){
    using namespace slide_idle;
    ready=false;
    if(!animationReady||!base)return false;
    provider=GetModuleHandleW(L"ZKFluidMovement.dll");
    wchar_t path[MAX_PATH]{};
    auto size=provider?GetModuleFileNameW(provider,path,MAX_PATH):0;
    if(!size||size>=MAX_PATH||
       !exactFile(path,6556160,"f5dcb21a7270f277e95d63f0a5489fe028296b10cc9d204857a0967692555e9a")||
       !exactFile(dataPath(L"Data\\Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Slide.hkx",path),
                  29616,"2ea316b0280acbb69773f0de1607f2d6c549e7d2e45303821d5b99847fb50938")||
       !libraryMatches()||!codeMatches())return false;
    // Optional: a missing or changed step clip must not disable WOF. It only
    // prevents retirement of that exact path as a retained filename.
    stepLeft=exactFile(dataPath(L"Data\\Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighLeft.hkx",path),
                        11216,"3eb4394372dea0dbafd7837ae741ed971d2b3fabc6c3281b8afdb8f01bd095fe");
    stepRight=exactFile(dataPath(L"Data\\Meshes\\Actors\\Character\\Animations\\ZKFluidMovement\\Parkour\\StepHighRight.hkx",path),
                         11216,"242558bef004508429df133cad3b496edd43e90053bb435ef22adffd4be96b21");
    ready=true;return true;
}
int observeSlideIdle(Snapshot& s,U generation){
    __try{return slide_idle::observe(s,generation);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        slide_idle::ready=false;return -5;
    }
}
bool dispatchSlideIdle(const Snapshot& s,P manager,U generation,CurrentTask current,
                       int& accepted,const char*& why){
    accepted=-1;
    __try{return slide_idle::dispatch(s,manager,generation,current,accepted,why);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        slide_idle::ready=false;why="idleProbeFault";return false;
    }
}
