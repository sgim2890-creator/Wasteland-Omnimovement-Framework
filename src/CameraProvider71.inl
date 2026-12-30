// Fusion Vehicles 4.0 is optional. Its on-foot StateUpdate forwards to
// the saved slot before vehicle handling. Only this exact locally verified
// image is eligible. Never load it, write its state, or call into it.
constexpr P vehicleUpdate=0x2620b0, savedUpdate=0x3d4c60;
P vehicleModule{};
bool verifiedVehicleFile(const wchar_t* path){
    constexpr DWORD length=4084224;
    constexpr BYTE expected[]{
        0xa4,0xcd,0x84,0x17,0x64,0xad,0x2d,0x2a,0x0e,0xa0,0x97,0x44,0xa7,0x5a,0x1b,0x2d,
        0x9f,0xa1,0x1b,0xcb,0x27,0xc6,0x07,0xae,0x8b,0xcd,0x13,0x53,0x71,0x9a,0xf4,0x0f};
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                             nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    BYTE digest[32]{};
    bool ok=false;
    if(GetFileSizeEx(file,&size)&&size.QuadPart==length){
        auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr);
        if(mapping){
            auto bytes=static_cast<BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,length));
            if(bytes){
                ok=BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,bytes,length,digest,sizeof digest)>=0&&
                    !std::memcmp(digest,expected,sizeof expected);
                UnmapViewOfFile(bytes);
            }
            CloseHandle(mapping);
        }
    }
    CloseHandle(file);
    return ok;
}
P optionalVehicles(){
    const auto mod=GetModuleHandleW(L"B21_Vehicles.dll");
    if(!mod)return 0;
    wchar_t file[1024]{};
    const auto n=GetModuleFileNameW(mod,file,DWORD(std::size(file)));
    if(!n||n>=std::size(file)||!verifiedVehicleFile(file))return 0;
    const auto base=P(mod);
    const auto mz=read<IMAGE_DOS_HEADER>(base);
    if(mz.e_magic!=IMAGE_DOS_SIGNATURE||mz.e_lfanew<0x40||mz.e_lfanew>4096)return 0;
    const auto pe=read<IMAGE_NT_HEADERS64>(base,mz.e_lfanew);
    return pe.Signature==IMAGE_NT_SIGNATURE&&pe.FileHeader.TimeDateStamp==0x6b2c88f2&&
        pe.OptionalHeader.SizeOfImage==0x3fc000?base:0;
}
static void providerName(P value,char (&out)[80]){
    HMODULE h{};
    wchar_t path[512]{};
    if(!value||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(value),&h)){
        strcpy_s(out,"unknown");return;
    }
    const auto n=GetModuleFileNameW(h,path,DWORD(std::size(path)));
    if(!n||n>=std::size(path)){strcpy_s(out,"unknown");return;}
    const auto sep=std::wcsrchr(path,L'\\');
    auto src=sep?sep+1:path;
    unsigned i=0;
    for(;src[i]&&i+1<std::size(out);++i){
        const auto ch=src[i];
        out[i]=ch>32&&ch<127&&ch!='='?char(ch):'_';
    }
    out[i]=0;
}
void dispatch(P state,P next);
struct Paths {
    P updateOwner{},rotationGetter{},translationGetter{},rotationUpdate{},placement{};
    unsigned mask{};
    bool forwarded{};
    bool operator==(const Paths&) const=default;
};
Paths paths(P base,P bridge,P branch,P vehicles){
    const auto t=base+third;
    Paths p{read(t,11*8),read(t,12*8),read(t,13*8),read(t,20*8),read(base+callSite)};
    if(p.updateOwner!=bridge)p.mask|=1;
    if(p.rotationGetter!=base+0x102d9c0)p.mask|=2;
    if(p.translationGetter!=base+0x102d9d0)p.mask|=4;
    if(p.rotationUpdate!=base+rotation)p.mask|=8;
    if(p.placement!=branch)p.mask|=16;
    if(vehicles){
        // Read-only compatibility for the pinned 4.0 image. Only trust its
        // direct forwarding edge back to this dispatcher, never another hook.
        if(observation::load<B>(vehicles,0x3d0960)!=0)p.mask|=32;
        if(p.updateOwner==vehicles+vehicleUpdate&&
           observation::load<P>(vehicles,savedUpdate)==bridge)p.forwarded=true;
    }
    return p;
}
bool compatible(const Paths& p){return !p.mask||(p.mask==1&&p.forwarded);}
struct ProviderGate {
    Paths last{};
    unsigned consecutive{};
    bool changed=false,seen=false;
    char owners[4][80]{};
    bool check(const Paths& p,Receipt& r){
        if(!seen||last!=p){
            changed|=seen;
            seen=true;
            consecutive=0;
            last=p;
            providerName(p.updateOwner,owners[0]);providerName(p.rotationGetter,owners[1]);
            providerName(p.translationGetter,owners[2]);providerName(p.rotationUpdate,owners[3]);
        }
        std::memcpy(r.owners,owners,sizeof owners);
        r.providerMask=p.mask;
        if(!compatible(p)){
            changed=true;consecutive=0;
            r.providerState=p.mask&16?"placementChanged":p.mask&32?"vehicleActive":"foreignProvider";
            return false;
        }
        if(consecutive<4)++consecutive;
        r.stable=consecutive;
        if((changed||p.forwarded)&&consecutive<4){r.providerState="providerWait";return false;}
        r.providerState=p.forwarded?"fusionForward":"stock";
        return true;
    }
};
thread_local ProviderGate gate{};
Paths installedPaths(){return paths(module,P(&dispatch),linked,vehicleModule);}
