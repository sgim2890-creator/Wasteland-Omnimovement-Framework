#include "Runtime.h"
#include "MovementSpeed.h"
#include "ActionPoints.h"
#include "DiagonalPose.h"
#include "SlideController.h"
#include "PoseProbe.h"
#include "BoneAccess.h"
#include "MultiBone.h"
#include <cstdio>
#include <cstring>
#include <string_view>
#include <array>
#include <memory>
#include <atomic>
#include <intrin.h>
#include <bcrypt.h>

namespace wof {
InputFn originalInput{};
FilterFn originalFilter{};
AngleFn originalAngle{};
TableFn originalTable{};
EarlyFn originalEarly{};
static P installedEarly=0,installedFilter=0;
static bool forwardBindings=false,earlyInstalled=false,earlyReady=false,waterReady=false,resumeReady=false;
static APRouting apRoute;
static NotifyRoute notifyRoute;
static bool graphReady=false,hudReady=false,apReady=false;
static std::atomic_bool animationReady{false};
static std::atomic_bool alignmentReady{false};
static std::atomic<U> alignmentThread{};
static bool worldReady=false,pumpReady=false,godModeReady=false,godFlagReady=false;
static bool gameplayReady=false;
static bool movementTypeReady=false;
static std::atomic_bool parentReady{false};
#ifdef WOF_TEST
static P base{};
static const wchar_t* testLibrary{};
#else
static const P base=reinterpret_cast<P>(GetModuleHandleW(nullptr));
#endif
template<typename T=P> static T get(P p,int off=0) {return *reinterpret_cast<const T*>(p+off);}
struct Binding { U id,rva;const char* signature=nullptr; };
// PlayerCharacter::IsGodMode, Steam 1.11.240. Optional read only.
// The native predicate also applies difficulty restrictions.
static constexpr auto godSignature="803d860a5a0200743448833d4fd357020074278b055f451d0283f8067f0985c0781883f8057c0e33c03805c9461d020f95c083c00583f8067403b001c332c0c3";
static constexpr Binding map[]{
    {1515855,0x24a34d8},{227184,0x24a7070},
    // Player race resolver and the first movement type used by slot 5.
    {1400465,0x256c938},{2230429,0xca72b0},{2190604,0x290990},
    {2190936,0x2a0350},{2201081,0x510460},{2208124,0x68b540},
    {2206471,0x6214e0},{2192850,0x308100},{1101240,0x24d8110},{1357362,0x24d17b0},
    // E4.6. ActorValueList, ActorValueInfo vtable and native effective
    // CarryWeight getter. The inventory accessors are verified but NOT
    // called: rebuilding their invalid cache can issue a gameplay event.
    {4796188,0x30e7460},{651546,0x2508648},
    {2209707,0x6f9400,"488bc45557488d68a14881eca8000000"},
    {2229868,0xc71050,"40534883ec20488bd9e8e2235fff4c8b4358488d4b58488b908000000041ff50084c8d442430488bd3b90a000000f30f11442430e8d7779afff30f104424304883c4205bc3"},
    {2201001,0x507da0,"40574883ec60488bf9488b89f8000000"},
    {2194181,0x34ea70,"48896c242041564883ec20f30f104170"},
    {2232986,0xd60010,godSignature},
    // Independent read-only fallback. The TGM command toggles this one
    // byte through 2232985. Neither a patched getter nor a setter is run.
    {2232985,0xd60000,"880d970a5a02c3"},
    {2698645,0x3300a9d},
    {2214545,0x8190f0,"f30f115424184883ec284c8d442440e85c2200004883c428c3"},
    {2214601,0x81b360,"405341544883ec48488b0132db4889742470488bf248897c2478488d5424604c896c2440498bf84533ed4c896c2460ff5020"},
    {4484191,0xc314f0,"48895c2410574883ec400f297424304032ff"},
    {4506295,0x22af2e0,"48895c24104889742418574883ec204863f9488d35372fbc01488d1c7f"},
    {2233279,0xd7f550,"40534883ec30448b0523aa37020fb6da488d5424204881c1d8feffffe89f17f5ff84db755b488b4424204885c0745180b8cf020000097548"},
    {1276847,0x256d358},{2230537,0xcb2d90,"e9cb70b6ff"},{2718278,0xcaaed0,"c20000"},
    {2214561,0x819e60,"48895c24104889742418574883ec20488b01488bf2488d542430"},
    {2230535,0xcb2c30,"488b89b80200004885c90f8590fa070032c0c3"},
    {2232316,0xd326d0,"40534883ec20488b4108488bda488b0a4885c0741a488b8058020000"},
    {2232318,0xd32840,"488b41084885c07408488b8060020000c3c3"},
    {2256664,0x130eed0,"48895c24105556574154415541564157488bec4881ec80000000"},
    {2256675,0x130fce0,"488954241048894c240853415641574883ec6048896c2458"},
    {2256862,0x13213d0,"4c8bdc49895b10555657415641574881eca000000065"},
    {2257046,0x1330400,"48895c24104889742418574883ec20498bf0488bfa488b12488bd9"},
    {2258354,0x13aaae0,"4883ec38488b41304c8d49384d8bd048894424204c8b"},
    {2258355,0x13aab10,"4883ec38488b41304c8d49384d8bd048894424204c8b"},
    // Optional 1.11.240 player graph reader, slot 0x13. Calls cache retrieval
    // (2232318), then the float reader (2258356) and its typed lookup (2258362).
    {2230541,0xcb2e70,"48895c2408574883ec20488b89b8020000498bd8488bfa4885c97429e8aff907004885c0741f4c8bc3488bd7488bc8e89c7c6f0084c0"},
    {2258356,0x13aab40,"4883ec38488b41304c8d49384d8bd048894424204c8bda4c8bc1498bd2498bcbe8eb020000"},
    {2258362,0x13aae50,"40534154415541574883ec28498339004d8be1498bd84c8bea4c8bf9"},
    {2268727,0x167dae0,"48895c2408488974241048897c241841564883ec20410fb6f1410fb7d8488bfa"},
    {2268736,0x167eb20,"40534883ec2065488b0425580000008b0de3447f02"},
    {2268738,0x167ec00,"8b4108c1e80ea8017409488b4910e9edffffff488d4118c3"},
    {2703281,0x33a1900},{2703282,0x3421900},{2703283,0x3422100},
    {2198759,0x46e690,"4883ec288b813c040000d1e8a801754e48895c24"},
    {2230997,0xcca350,"4883ec28e8e79059ff488b40084883c428c3"},
    {2230498,0xcb1550},
    {2234889,0xde06c0,"40534883ec200f57c0488bda0f2e4238744b0f2e423c7545"},
    {2267897,0x1659400,"40574883ec2048"},{2267903,0x16596d0,"f0ff4904c3"},
    {2703259,0x339fb98},{2192245,0x2dd800,"48897424185748"},
    {2230540,0xcb2e10,"48895c2408574883"},{2230539,0xcb2db0,"48895c2408574883"},
    {2268729,0x167dd20,"448844241848894c"},{2268720,0x167d4a0,"40564883ec404883"},
    {4798212,0x31ede50},{4796065,0x30e6e58},{4799306,0x31f0b80},{4796314,0x30e8930},
    {4797733,0x30f9fd0},{4796297,0x30e88b0},{2698072,0x32dd36c},{4799307,0x31f0b88},
    {1342378,0x256d520},{385483,0x256d450},{1410640,0x2571a30},{1488087,0x256d798},
    {2703181,0x339f430},{466554,0x2f34868},{1124821,0x2f34880},
    {2234814,0xddbe50,"488bc456574883ec"},{2233287,0xd7ff30,"f30f1015803b1b02"},
    {2230520,0xcb2200,"4883ec28488b89d8"},{2230508,0xcb1bc0,"48895c240848896c"},
    {2230533,0xcb2900,"405341564883ec48"},{2189587,0x263440,"40534883ec206548"},
    {2209071,0x6ceab0,"f30f101d28138502"},{2206243,0x618860,"488bc4488950104c"},
    {2230980,0xcc93d0,"40574883ec608b82"},{2230986,0xcc9b40,"4883ec384883c1a8"},
    {2219437,0x9893f0,"48895c2408488974"},{2229630,0xc5b7d0,"40555641564883ec"},
    {2233198,0xd764d0,"0fb681000e00000f"},{2231469,0xceb350,"8b4108c1e8082401"},
    {2233272,0xd7e830},{4818528,0x22c487c},{2196089,0x3e6c90},
    {2222440,0xa37270,"4883ec58c64424280044884c"},{2301611,0x1e429a0},
    {2233281,0xd7f8a0,"488bc45341574881ec98000000"},{2201189,0x518ba0,"488b81f00000004885c0740f"}
};
template<U id> consteval P offset(){
    for(auto m:map)if(m.id==id)return m.rva;
    throw "unregistered Address Library ID";
}
template<U id> static P addr(){return base+offset<id>();}
template<U id,typename R,typename... Args> static R invoke(Args... args) {
    return reinterpret_cast<R(*)(Args...)>(addr<id>())(args...);
}
const wchar_t* dataPath(const wchar_t* suffix,wchar_t (&path)[MAX_PATH]){
    if(!GetModuleFileNameW(nullptr,path,MAX_PATH)||!wcsrchr(path,L'\\'))return nullptr;
    *(wcsrchr(path,L'\\')+1)=0;
    if(wcslen(path)+wcslen(suffix)>=MAX_PATH)return nullptr;
    wcscat_s(path,suffix);return path;
}
static bool signature(P address,const char* hex){
    // Fixed lowercase literals only. No formatted conversions in the hot path.
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?10+c-'a':256;};
    for(;*hex;hex+=2,++address){
        if(get<unsigned char>(address)!=16*digit(hex[0])+digit(hex[1]))return false;
    }
    return true;
}
static bool alignmentBindings(){
    const P table=addr<1276847>();
    return get(table,19*8)==addr<2230541>()&&get(table,20*8)==addr<2230540>()&&
           get(table,21*8)==addr<2230539>()&&
           signature(addr<2230541>(),"48895c2408574883")&&
           signature(addr<2230540>(),"48895c2408574883")&&
           signature(addr<2230539>(),"48895c2408574883")&&
           signature(addr<2232318>(),"488b41084885c07408488b8060020000c3c3")&&
           signature(addr<2258356>(),"4883ec38488b41304c8d4938")&&
           signature(addr<2258362>(),"40534154415541574883ec28")&&
           signature(addr<2258362>()+0x190,"8b0141894500b001")&&
           signature(addr<2258354>(),"4883ec38488b4130")&&
           signature(addr<2258355>(),"4883ec38488b4130")&&
           signature(addr<2268727>(),"48895c2408488974")&&
           signature(addr<2268736>(),"40534883ec206548");
}
void showHUD(const char* text){
    if(hudReady&&third(get(addr<4798212>())))
        invoke<2222440,void>(text,static_cast<const char*>(nullptr),true,false);
}
bool playerTableCaller(P address){return address==addr<2196089>()+0xba;}
static const char* owner(P address,char (&out)[96]){
    HMODULE mod{};wchar_t path[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(address),&mod)||!GetModuleFileNameW(mod,path,MAX_PATH))return "unknown";
    const auto leaf=wcsrchr(path,L'\\');
    if(!leaf||!WideCharToMultiByte(CP_UTF8,0,leaf+1,-1,out,80,nullptr,nullptr))return "unknown";
    auto n=strlen(out);sprintf_s(out+n,sizeof(out)-n,"+%llX",address-P(mod));return out;
}
void hookStatus(InputFn input,FilterFn filter,TableFn table){
    P c=get(addr<4799306>()),a=get(addr<1410640>()),b=get(addr<1488087>(),56),t=get(addr<1342378>(),80);
    P live=c&&get(c)?get(get(c)):0;
    char msg[512]{},x[96]{},y[96]{},z[96]{},w[96]{};
    sprintf_s(msg,"Slot snapshot input=%s filter=%s table=%s controlsUsesGameVtable=%d liveInput=%s",
        a==P(input)?"WOF":owner(a,x),b==P(filter)?"WOF":owner(b,y),t==P(table)?"WOF":owner(t,z),
        c?int(get(c)==addr<1410640>()):-1,live==P(input)?"WOF":live?owner(live,w):"notReady");
    report(msg);
}
static bool slot(P table,unsigned index,P target){
    P value=get(table,index*8);
    if(value==target)return true;
    char msg[210],module[96]{};
    sprintf_s(msg,"Unexpected vtable RVA=%llX slot=%u expectedRVA=%llX owner=%s",
        table-base,index,target-base,owner(value,module));report(msg);
    return false;
}
// Optional, read-only 1.11.240 observations. Do not use a compiled-in
// replacement for an unknown control setting or a modified damper.
static bool verifiedDamping(){
    return get(addr<1488087>(),40)==base+0xd7fd00&&
        signature(base+0x3e745f,"ff502884c00f847f010000")&&
        signature(base+0xd7fd41,"803d984b1b0200")&&
        signature(base+0xd7fda3,"f3440f1005e4491b02")&&
        signature(base+0xd7fe48,"f30f5fcff3410f5ec8f30f110e")&&
        signature(base+0x3e74b0,"f30f10442450f30f104d40f30f1145a0f30f10442438")&&
        signature(base+0x3e75c3,"f30f1080c4000000f30f11442420e82ac4a501")&&
        signature(base+0x1e43acf,"f30f59b424c0000000")&&
        get(base+0x2f34798)==base+0x256c130&&get(base+0x2f348e8)==base+0x256c3b0;
}
static bool verifiedTimer(){
    return signature(base+0x165bab0,"f3410f11401449895020f30f590576ff8e014d894828f3410f114010")&&
        signature(base+0x165bb60,"f30f100dd0fe8e01f30f1015ccfe8e01");
}
// 1.11.240. Read the same race MOVT as the existing slot 5 damper.
// No stack inspection, additional hook, lookup by mod name or fixed speed.
static bool verifiedMovementType(){
    return movementTypeReady&&get(addr<1400465>(),0x488)==addr<2230429>()&&
        signature(base+0xd7fe08,"498b8640fbffff498d8e40fbffff0f28f8ff90880400004885c0746833d2488bc8e812b790ff4885c07459f30f104050f30f5ec6f30f114500f30f104850")&&
        signature(addr<2230429>(),"40534883ec20488bd9488b8900010000e8cb965eff4885c0750d488bcb4883c4205be9899186ff4883c4205bc3")&&
        signature(addr<2190604>(),"4883ec28b2bbe8b5f900004885c07409488b40204883c428c34883c428c3")&&
        signature(addr<2190936>(),"48895c240848896c24104889742418574883ec20488d5920488be9488bcb0fb6f2e88a903b014c8b45184533c9418bf94d85c0744b400fb6ce8bc1c1e80383f81b733d83e107ba01000000d3e242841400742d488b4d084885c974240f1f4000488bc14885ff751840387112488d5112488b4908488bf8490f45f94885c975e04885db7408488bcbe8f3923b01488b5c2430488bc7488b6c2438488b7424404883c4205fc3")&&
        signature(addr<2267897>(),"40574883ec20488bf9ff15996ede0039078b4704")&&
        signature(addr<2267903>(),"f0ff4904c3")&&
        signature(addr<2201081>(),"488b81e00000004885c0740e80781a2d7508488b80b8010000c333c0c3")&&
        signature(addr<2208124>(),"4863c2488b84c1780600004885c075078bcae9895ff9ffc3")&&
        signature(addr<2206471>(),"85c97430")&&signature(addr<2206471>()+0x34,"b9d9000000e9e26bceff")&&
        signature(addr<2192850>(),"48895c2408574883ec2065488b042558000000488d3dc6f7dd028b15f8aeb6034863d9b9701500004c8b04d0428b04013905ba05de027f10488b44df20");
}
// The verified race getter checks extra-data 0xBB under its own read lock.
// Sample only at input capture, never from the speed filter. Record scalars,
// not the object address. Do not call or initialise the default object manager.
static void sampleMovementType(Snapshot& s,P p){
    __try{
        if(!verifiedMovementType()||!p||p!=get(addr<4798212>())||get(p)!=addr<1400465>()||!get(p,0x100))return;
        const P race=invoke<2230429,P>(p);
        if(!race||get(race)!=addr<1101240>()||p!=get(addr<4798212>()))return;
        const P specific=get(race,0x678);
        const P type=specific?specific:get(base+0x30e78e0,0x20+0xd9*8);
        if(!type||get(type)!=addr<1357362>())return;
        const auto form=get<U>(type,0x14);
        const auto run=get<float>(type,0x50);
        if(!form||!(run>0&&run<=900))return;
        s.clock.damperForm=form;
        s.clock.damperReference=run;
    } __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        movementTypeReady=false;
    }
}
static bool verifiedCostData(){
    return get(base+0x2f1fde8)==base+0x24f8a58&&get(base+0x2f1fdd0)==base+0x24f8a38&&
        get(base+0x2f1fe18)==base+0x24f8a98&&get(base+0x2f1fe00)==base+0x24f8a78&&
        get(base+0x2f1d7a0)==base+0x24f5838;
}
static bool verifiedBaseStat(){
    return get(addr<385483>(),24)==base+0xcc9670&&
        signature(base+0x59af74,"488b41584883c158ff5018")&&
        signature(base+0xcc9670,"40534883ec4048896c24604c8d442450");
}
static bool validate(Backend mode){
    auto pe=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+get<U>(base,0x3c));
    if(pe->OptionalHeader.SizeOfImage!=0x425a000||pe->FileHeader.TimeDateStamp!=0x6a727fcc){
        report("Unexpected Fallout4.exe PE");return false;
    }
    wchar_t path[MAX_PATH]{};
#ifdef WOF_TEST
    if(!testLibrary||wcscpy_s(path,testLibrary))return false;
#else
    if(!dataPath(L"Data\\F4SE\\Plugins\\version-1-11-240-0.bin",path))return false;
#endif
    FILE* raw=nullptr;
    if(_wfopen_s(&raw,path,L"rb")){report("Address Library open failed");return false;}
    std::unique_ptr<FILE,decltype(&fclose)> file(raw,fclose);
    if(!file){report("No Address Library in VFS");return false;}
    struct Pair{P id,rva;};
    P count=0;
    if(!fread(&count,sizeof count,1,file.get())||count>2000000)return false;
    std::array<unsigned char,std::size(map)> seen{};
    Pair pairs[512];
    while(count){
        auto n=std::min<P>(512,count);
        if(fread(pairs,sizeof(Pair),n,file.get())!=n)return false;
        for(P j=0;j<n;++j)for(size_t k=0;k<seen.size();++k)if(pairs[j].id==map[k].id){
            seen[k]=(seen[k]||pairs[j].rva!=map[k].rva)?2:1;
        }
        count-=n;
    }
    bool required=true;worldReady=true;pumpReady=true;animationReady=true;apReady=mode==Backend::E2;
    gameplayReady=mode==Backend::E2;
    movementTypeReady=mode==Backend::E2;
    alignmentReady=true;godModeReady=godFlagReady=mode==Backend::E2;parentReady=mode==Backend::E2;
    const bool useTable=!useEarly(mode)&&mode!=Backend::Observe;
    installedEarly=installedFilter=0;earlyInstalled=false;forwardBindings=true;graphReady=true;hudReady=true;earlyReady=useEarly(mode);waterReady=true;
    resumeReady=mode==Backend::E2||mode==Backend::Hybrid||mode==Backend::Native;
    originalTable=nullptr;
    for(size_t k=0;k<seen.size();++k){
        auto m=map[k];
        if(seen[k]!=1||(m.signature&&!signature(base+m.rva,m.signature))){
            const char* scope="required";
            switch(m.id){
            case 1400465:case 2230429:case 2190604:case 2190936:case 2201081:
            case 2208124:case 2206471:case 2192850:case 1101240:case 1357362:
                movementTypeReady=false;scope="optional-damper-movement-type";break;
            case 4796188:case 651546:case 2209707:case 2229868:case 2201001:case 2194181:
                gameplayReady=false;scope="optional-gameplay-speed";break;
            case 2214545:case 2214601:parentReady=false;scope="optional-parent-heading";break;
            case 2232985:case 2698645:godFlagReady=false;scope="optional-tgm-flag";break;
            case 2232986:godModeReady=false;if(seen[k]!=1)godFlagReady=false;
                scope="optional-god-mode";break;
            case 2230541:case 2258356:case 2258362:
                alignmentReady=false;scope="alignment-diagnostics-only";break;
            case 1515855:case 227184:worldReady=false;scope="optional-world-identity";break;
            case 4484191:case 4506295:pumpReady=false;scope="animation-pump-only";break;
            case 2234889:forwardBindings=false;scope="forward-experiment-only";break;
            case 2233279:case 1276847:case 2230537:case 2718278:case 2214561:case 2230535:
            case 2232316:case 2232318:case 2256664:case 2256675:case 2256862:
            case 2257046:case 2258354:case 2258355:case 2268727:case 2268736:
            case 2268738:case 2703281:case 2703282:case 2703283:
                animationReady=false;scope="animation-only";break;
            case 2230539:case 2230540:case 2268729:
                animationReady=false;[[fallthrough]];
            case 2268720:
                graphReady=false;scope="graph-only";break;
            case 2222440:hudReady=false;scope="hud-only";break;
            case 2233281:earlyReady=false;scope="early-filter-only";break;
            case 2201189:waterReady=false;scope="water-query-only";break;
            case 2230508:case 2301611:
                if(!useTable)scope="unused-table";break;
            case 2198759:case 2230997:case 2230498:
                apReady=false;scope="optional-ap";break;
            case 2230533:case 2209071:case 2206243:case 2230986:
                apReady=false;if(mode!=Backend::Hybrid)scope="optional-ap";break;
            case 2229630:case 2233198:
                resumeReady=false;
                if(mode==Backend::E2)scope="return-to-forward-only";
                else if(probe(mode)||mode==Backend::Observe)scope="unused-sprint";
                break;
            case 2233272:case 4818528:
                if(mode!=Backend::Native)scope="unused-native";break;
            }
            char text[240]{},actual[17]{};
            if(seen[k]==1)for(unsigned i=0;i<8;i++)
                sprintf_s(actual+2*i,sizeof(actual)-2*i,"%02x",get<unsigned char>(base+m.rva,i));
            sprintf_s(text,"Validation ID=%u RVA=%X scope=%s failure=%s expected=%s actual=%s",m.id,m.rva,
                scope,!seen[k]?"missingID":seen[k]==2?"wrongRVAorDuplicate":"changedCode",
                m.signature?m.signature:"-",actual);
            report(text);
            if(!strcmp(scope,"required"))required=false;
        }
    }
    report(graphReady?"Legacy graph validated":"Legacy graph disabled, no legacy string calls");
    if(animationReady){
        const P v=addr<1276847>();
        animationReady=slot(v,1,addr<2230537>())&&slot(v,2,addr<2718278>())&&slot(v,4,addr<2230535>())&&
            slot(v,20,addr<2230540>())&&slot(v,21,addr<2230539>())&&
            signature(addr<2268729>()+0xd5,"83e77f48c745c7000000004881c700800000c7457f0000000048c1e7044903fe")&&
            signature(addr<2268729>()+0x110,"8b070fbaf01f8d4801f00fb10f")&&
            signature(addr<2268729>()+0x151,"440fb6cb488d4dc7450fb7c4498bd5e85bfcffff")&&
            signature(addr<2268729>()+0x200,"f0ff0f")&&
            signature(addr<2268727>()+0xce,"49891e4885db742b8b43080f1f80000000008bc88bd081e1ff3f000081f9ff3f0000730c8d4801f00fb14b08")&&
            signature(addr<2268736>()+0x29,"488d05b02dd201");
    }
    report(animationReady?"E4 existing-name reader and event slots verified":"E4 animation bindings unavailable");
    alignmentReady=animationReady&&alignmentReady&&alignmentBindings();
    report(alignmentReady?"E45 graph observation slots 19/20/21 verified":"E45 graph observation unavailable");
    report(hudReady?"HUD API validated":"HUD disabled; see journal");
    if(mode==Backend::E2)report(resumeReady?"Forward return API validated":"Forward return request disabled");
    if(!required)return false;
    report(CameraProbe::validate(base)?"Camera read-only probe validated":"Camera probe unavailable, movement independent");
    required&=slot(addr<1410640>(),0,addr<2234814>());
    required&=slot(addr<1488087>(),7,addr<2233287>());
    // E1/BackProbe/BackRequest/Observe consume the engine's resulting normal request. They
    // neither invoke the max-speed provider nor replace its vtable entry.
    const P provider=get(addr<1342378>(),80);
    if(!useTable){
        char description[180]{},module[96]{};
        sprintf_s(description,"Speed table slot=10 owner=%s dependency=none untouched",owner(provider,module));
        report(description);
    }else if(provider==addr<2230508>()){
        originalTable=TableFn(provider);
    }else if(verifiedWadeTable(provider,addr<2230508>())){
        originalTable=TableFn(provider);
        report("Verified Wade In Water 1.2.0 provider, preserving its speed calculation");
    }else{
        required&=slot(addr<1342378>(),10,addr<2230508>());
    }
    required&=slot(addr<1342378>(),21,addr<2230520>());
    required&=slot(addr<1342378>(),31,addr<2231469>());
    required&=slot(addr<385483>(),1,addr<2230980>());
    if(mode==Backend::E2){
        report(verifiedDamping()?"E46a damper path verified":"E46a damper unknown, strict externalSpeed");
        report(verifiedMovementType()?"MOVT damper reference verified":"Unknown MOVT, no new vector exemptions");
        report(verifiedTimer()?"E46a BSTimer verified":"E46a timer unverified, strict externalSpeed");
        report(verifiedCostData()&&verifiedBaseStat()?"E46a AP diagnostics verified":"E46a AP diagnostics partial");
    }
    if(gameplayReady){
        gameplayReady=signature(addr<2209707>()+0x5c7,"48898738020000")&&
            signature(addr<2209707>()+0x628,"48898780000000")&&
            signature(addr<2209707>()+0x2a92,"48898728010000")&&
            signature(addr<2209707>()+0x2adb,"48898708020000")&&
            signature(addr<2201001>()+0x81,"488b054855dd02488b88800d00004885c97409e867fffffff30f58f0")&&
            signature(addr<2194181>()+0x30,"8b456885c0743f")&&
            signature(addr<2194181>()+0x8e,"f30f114570")&&
            signature(addr<2206243>(),"488bc4488950104c");
        report(gameplayReady?"E46 gameplay AV and cached inventory layout verified":
            "E46 gameplay speed unavailable, AV or inventory layout changed");
    }
    report(parentReady&&alignmentReady?"E45 private REAL setter verified":"E45 parent correction unavailable");
    godFlagReady=godFlagReady&&signature(addr<2232986>(),"803d860a5a0200");
    report(godModeReady?"E45 native IsGodMode verified":
        godFlagReady?"E45 TGM read-only flag verified, changed function not called":
        "E45 IsGodMode unavailable, normal AP rules");
    if(apReady)apReady=apRoute.bind(addr<385483>()+48,addr<2230986>())&&
        signature(addr<2230498>()+0x201,"b960000000e8057196fff30f105d67488d4f58488b47584d8bc60f571d1e87c701ba02000000ff5030");
    if(apReady)report(apRoute.module?"E4 AP provider=Hydra 1.0.2.0 verified slot and saved native":"E4 AP provider=native");
    else if(mode==Backend::E2&&!slot(addr<385483>(),6,addr<2230986>()))
        report("E4 AP disabled: unverified player AP provider or cost path");
    if(mode==Backend::Hybrid)required&=slot(addr<385483>(),6,addr<2230986>());
    if(earlyReady&&(!slot(addr<1488087>(),1,addr<2233281>())||
       !signature(addr<2196089>()+0x42c,"498b074c8d45e04d8b0e488d542430498bcef30f1098c400000041ff5108")))
        earlyReady=false;
    if(!signature(addr<2196089>()+0x95e,"498b064c8d4520488d542430498bceff5038")||
       (useTable&&(!signature(addr<2196089>()+0xa1,"488b4ef8488d95800000000f29bc2470020000488b01ff5050488b4ef8")||
       !signature(addr<2301611>()+0x145,"0f2ff2b8340000000f28cd0f43c1b928000000f3420f590c00b8380000000f43c1f3420f591c00")))){
        report("Unexpected movement controller or backward speed selection");return false;
    }
    if(mode==Backend::BackRequest&&!earlyReady){
        report("BackRequest requires a verified controller request slot");return false;
    }
    return required;
}
#ifdef WOF_TEST
bool testAnimationReady(){return animationReady;}
bool testGameplayReady(){return gameplayReady;}
bool testE46aBindings(){return verifiedDamping()&&verifiedTimer()&&verifiedCostData()&&verifiedBaseStat()&&verifiedMovementType();}
bool testValidation(P image,const wchar_t* library,Backend mode,bool& graph,bool& hud){
    base=image;testLibrary=library;
    bool valid=validate(mode);
    graph=graphReady;hud=hudReady;
    return valid;
}
#endif
static bool swapSlot(P slot,P expected,P replacement){
    DWORD old=0,tmp=0;
    if(!VirtualProtect((void*)slot,8,PAGE_READWRITE,&old))return false;
    auto found=InterlockedCompareExchangePointer((PVOID volatile*)slot,(void*)replacement,(void*)expected);
    VirtualProtect((void*)slot,8,old,&tmp);
    return P(found)==expected;
}

// Fallout 4 1.11.240.0, ID 4484191. This is the single loop tail,
// after Main::OnIdle and its existing plugin chain. ID 4506295 takes
// one timing index in ECX. The caller discards its result and loops.
// Refuse any replacement or different destination. Never follow an
// unknown hook or touch the OnIdle site itself.
static constexpr unsigned char timingCall[]{0xe8,0xfe,0xdb,0x67,0x01};
static const char* loopBlocked(){
    const P loop=addr<4484191>(),site=loop+0x1ed,target=addr<4506295>();
    int32_t disp=0;
    if(!pumpReady)return "pumpBindings";
    if(!animationReady)return "animationBindings";
    if(!signature(loop,"48895c2410574883ec400f297424304032ff"))return "loopEntry";
    if(!signature(loop+0x20,"33c9e879dd6701488b0d12bc6a02e88d210000"))return "loopBegin";
    if(!signature(site-2,"33c9e8fedb6701e929feffff"))return "loopTail";
    if(!signature(target,"48895c24104889742418574883ec204863f9488d35372fbc01488d1c7f")||
       !signature(target+0x3c,"f30f1144de1085ff7517488d542430f30f11442430488d0d982ebc01e863200000488b5c2438488b7424404883c4205fc3"))
        return "timingFunction";
    memcpy(&disp,reinterpret_cast<const void*>(site+1),sizeof disp);
    return site+5+disp==target?nullptr:"timingDestination";
}
#ifdef WOF_TEST
bool testLoopVerified(){return !loopBlocked();}
#endif
static void (*animationTick)()=nullptr;
static void endTiming(int slotIndex){
    const P caller=P(_ReturnAddress());
    invoke<4506295,void>(slotIndex);
    if(slotIndex==0&&caller==addr<4484191>()+0x1f2&&animationTick)animationTick();
}
bool installAnimationPump(void (*tick)()){
    if(!tick||animationTick)return false;
    if(const auto* why=loopBlocked()){
        char msg[130]{};
        sprintf_s(msg,"E42 main loop dispatch disabled reason=%s",why);
        report(msg);return false;
    }
    animationTick=tick;
    if(redirect(addr<4484191>()+0x1ed,P(endTiming),false,timingCall)){
        alignmentThread=GetCurrentThreadId();
        return true;
    }
    animationTick=nullptr;
    report("E42 main loop dispatch disabled reason=callInstallation");
    return false;
}
bool install(InputFn input,FilterFn filter,AngleFn angle,TableFn table,Backend mode,EarlyFn early){
    if(!validate(mode)){report("Address or vtable validation failed. Disabled.");return false;}
    originalInput=InputFn(addr<2234814>());originalFilter=FilterFn(addr<2233287>());
    originalAngle=AngleFn(addr<4818528>());
    P a=addr<1410640>(),b=addr<1488087>()+56;
    if(!swapSlot(a,P(originalInput),P(input))){report("Input hook installation failed");return false;}
    if(!swapSlot(b,P(originalFilter),P(filter))){
        report("Filter hook installation failed");swapSlot(a,P(input),P(originalInput));return false;
    }
    if(useEarly(mode)){
        originalEarly=EarlyFn(addr<2233281>());
        if(earlyReady&&early&&swapSlot(addr<1488087>()+8,P(originalEarly),P(early))){
            installedEarly=P(early);installedFilter=P(filter);
            earlyInstalled=true;
            report(mode==Backend::E2?"E2 observer installed, single scalar at final filter":
                   mode==Backend::E1?"E1 controller observer installed, B/L/R speed only at final filter":
                   mode==Backend::BackProbe?"BackProbe early request observer installed, writes only at final filter":
                   "BackRequest installed, writes only at request, final filter observation only");
        }else if(mode==Backend::BackRequest){
            swapSlot(b,P(filter),P(originalFilter));swapSlot(a,P(input),P(originalInput));
            report("BackRequest slot changed or unavailable");return false;
        }else report(mode==Backend::E2?"E2 request observer unavailable, rear fallback only":
                       mode==Backend::E1?"E1 side disabled: request observer unavailable, rear fallback only":
                       "BackProbe using stable unmodified rear samples, early observer unavailable");
    }
    if(mode==Backend::BackTable&&!swapSlot(addr<1342378>()+80,P(originalTable),P(table))){
        swapSlot(b,P(filter),P(originalFilter));swapSlot(a,P(input),P(originalInput));
        report("Backward table hook installation failed");return false;
    }
    if(mode==Backend::Native){
        P entry=addr<2233272>();
        if(!signature(entry+0xbb,"f30f104f48f30f104744e8825f54010f28f0")||
           !signature(entry+0x164,"f30f1005cc5e1b02f30f5905647c6e010f5435657c6e010f2ff07332")||
           !redirect(entry+0xc5,P(angle),false)){
            swapSlot(b,P(filter),P(originalFilter));swapSlot(a,P(input),P(originalInput));
            report("Native angle site unavailable");return false;
        }
    }
    return true;
}
static std::string_view nameOf(P event){
    P entry=get(event,0x28);
    for(int n=0;entry&&n<4;++n){
        auto flags=get<unsigned short>(entry,8);
        if(flags&0x8000)return {};
        if(!(flags&0x4000))return {(const char*)(entry+0x18),std::min(48u,get<U>(entry,16))};
        entry=get(entry,16);
    }
    return {};
}
Buttons events(P head){
    Buttons b{};
    bool f=false,r=false,l=false,back=false;
    for(int i=0;head&&i<512;++i,head=get(head,0x18)){
        if(get<U>(head,16)!=0||get<unsigned char>(head,0x34))continue;
        const auto value=get<float>(head,0x38);
        if(!std::isfinite(value)||value<0)continue;
        auto name=nameOf(head);
        bool down=get<float>(head,0x3c)==0;
        auto is=[&](std::string_view action){
            return name.size()==action.size()&&!_strnicmp(name.data(),action.data(),name.size());
        };
        if(is("Sprint"))b.sprintSample(value>0,value>0&&down);
        else if(!(value>0))continue;
        else if(is("Sneak"))b.sneak|=down;
        else if(is("Jump"))b.jump|=down;
        else if(is("Forward"))f=true;
        else if(is("Back"))back=true;
        else if(is("StrafeLeft"))l=true;
        else if(is("StrafeRight"))r=true;
        else if(is("SecondaryAttack")){b.actionBits|=2;b.secondary=b.combat=true;}
        else if(is("PrimaryAttack")){b.actionBits|=1;b.primary=b.otherCombat=b.combat=true;}
        else if(is("Melee")||is("ReadyWeapon")||is("Activate")||is("VATS")){
            b.actionBits|=is("Melee")?4:is("ReadyWeapon")?8:is("Activate")?16:32;
            b.otherCombat=b.combat=true;
        }else if(is("Grenade")||is("Throw"))b.actionBits|=64;
    }
    b.opposedX=l&&r;b.opposedY=f&&back;
    b.mask=U(f)|(U(back)<<1)|(U(l)<<2)|(U(r)<<3)|(U(b.held)<<4)|(U(b.press)<<5)|
           (U(b.sneak)<<6)|(U(b.jump)<<7)|(U(b.combat)<<8);
    return b;
}
static bool bit(P p,int off,int mask=255){return (get<unsigned char>(p,off)&mask)!=0;}
static const char* cameraBlock(P p,bool sighted=false){
    if(!p||p!=get(addr<4798212>()))return "playerChanged";
    P cam=get(addr<4796065>()),st=cam?get(cam,0x28):0;
    if(!st||get<U>(st,0x20)!=8)return "notThirdPerson";
    if(st!=get(cam,0x120)||get(st,0x18)!=cam)return "stateOwner";
    if(!bit(cam,0x30)||!get(cam,0x20))return "cameraDisabled";
    if(!get<U>(cam,0x64)||get<U>(cam,0x64)!=get<U>(addr<2698072>()))return "otherTarget";
    if(bit(cam,0x1aa)||bit(cam,0x1ab)||bit(cam,0x1a5))return "specialCamera";
    if(!sighted&&(bit(st,0x129)||bit(st,0x12c)||bit(st,0x130)))return "zoomAnimationADS";
    if(bit(p,0xe02,0x36))return "povOrFrozen";
    return nullptr;
}
bool third(P p){return !cameraBlock(p);}
// The zoom-animation bit can be set while still in the player's verified
// third-person view. Permit COM measurement only, never an E6 command.
bool slideCameraSample(const Snapshot& s){
    return s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")&&
        s.slide.safeGround&&s.slide.mask==1&&s.slide.lower&&s.slide.reserve&&
        s.camera==8&&s.ground==1&&!externalAnimation(s)&&!cameraBlock(s.player,true);
}
static Stop controlStop(P controls,P p,Snapshot& s){
    P ui=get(addr<4796314>()),en=get(addr<4796297>()),vats=get(addr<4797733>()),cm=get(addr<4799307>());
    if(!ui||get<U>(ui,0x1e0)||get<U>(ui,0x1e4)||get<U>(ui,0x1f0)){s.guard="ui";return Stop::menu;}
    if(vats&&get<U>(vats,0x40)){s.guard="vats";return Stop::menu;}
    if(!en||!controls||bit(controls,0x251)||bit(en,0x178)){s.guard="blockedOrLoading";return Stop::controls;}
    if(((get<U>(en,0x118)|get<U>(en,0x120))&3)!=3){s.guard="moveLookDisabled";return Stop::controls;}
    if(bit(p,0xdfe,3)||bit(p,0xdfd,128)||bit(p,0xe00,32)||bit(p,0xe01,4)){
        s.guard="aiSceneOrScope";return Stop::controls;
    }
    if(cm){
        invoke<2267897,void>(addr<2703259>());
        struct Release {~Release(){invoke<2267903,void>(addr<2703259>());}} release;
        U size=get<U>(cm,0x138);P ids=get(cm,0x128);
        if(size>64||(size&&!ids)){s.guard="badContexts";return Stop::controls;}
        for(U i=0;i<size;++i){
            U id=get<U>(ids,4*i);
            if(id==6||id==10||id==12||(id>=13&&id<=24)||id==29||id==30){
                s.guard="inputContext";s.context=id;return Stop::menu;
            }
        }
    }
    return Stop::ok;
}
// Unlike the legacy accessors, these paths never construct or release
// BSFixedString. Only existing names are eligible. Keep one engine reference
// per constant until process exit (nine animation + six diagnostic names).
namespace {
static std::atomic_bool lowerGraphReady{};
// 1.11.240 only. Compare identities, never dereference a previous sample.
// Unknown, transitioning and interior cells cannot grant a streamed handoff.
static P exteriorWorld(P player,P cell) noexcept {
    if(!worldReady||!cell||(cell&7)||!player)return 0;
    __try {
        if(get(player,0xb8)!=cell||get(cell)!=addr<1515855>()||
           get<unsigned char>(cell,0x1a)!=0x3f||(get<unsigned short>(cell,0x40)&1)||
           get<unsigned char>(cell,0x44)!=8||!get(cell,0xd0))return 0;
        const P world=get(cell,0xc8);
        if(world<0x10000||world>=0x800000000000ULL||(world&7)||get(world)!=addr<227184>()||
           get<unsigned char>(world,0x1a)!=0x4a||!get<U>(world,0x14))return 0;
        return get(player,0xb8)==cell&&get(cell,0xc8)==world?world:0;
    } __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
struct GraphNames {
    P slideOn{},slideOff{},slideState{},entryWeight{},entryFade{};
    P legsRate{},lowerTimeout{},lowerRelease{};
    P start{},stop{},sprinting{},sync{},camera{},driven{},armsOn{},armsOff{},weaponState{};
    double retry=-1;
    static void acquire(P& dest,const char* name){
        if(dest)return;
        unsigned crc=0;
        for(auto p=name;*p;++p){
            unsigned ch=static_cast<unsigned char>(*p);
            crc^=ch>='A'&&ch<='Z'?ch+32:ch;
            for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xa001u:0u);
        }
        // Match the validated reader protocol, but never wait for a busy
        // stripe. Do not create entries or touch its writer or release API.
        auto stripe=reinterpret_cast<volatile LONG*>(addr<2703282>()+16*(crc&127u));
        if(InterlockedCompareExchange(stripe,1,0)!=0)return;
        P entry=0;
        bool found=false;
        __try {found=invoke<2268727,bool>(&entry,name,static_cast<uint16_t>(crc),false);}
        __finally {InterlockedDecrement(stripe);}
        if(found)dest=entry;
    }
    // Separate cache and timer. Only the verified main loop observes these
    // fields. Input sampling and event submission never depend on this probe.
    struct Alignment {
        P direction{},heading{},enabled{},active{},sync{},locomotion{},playback{},leftTurn{},turnGoal{},parent{};
        double retry=-1;
        void resolve(double now){
            if(now<retry)return;
            retry=now+1.;
            if(get<unsigned char>(addr<2703283>())!=1||invoke<2268736,P>()!=addr<2703281>())return;
            acquire(direction,"Direction");acquire(heading,"AimHeadingCurrent");
            acquire(enabled,"bAimEnabled");acquire(active,"bAimActive");
            acquire(leftTurn,"fWOF43LeftTurn");acquire(turnGoal,"fWOF45TurnGoal");
            acquire(parent,"fWOF45Parent");acquire(playback,"fLocomotionRunPlaybackSpeed");
            acquire(sync,"iSyncDirection");acquire(locomotion,"iLocomotionSpeedState");
        }
    } alignment;
    void resolve(double now){
        if(now<retry)return;
        retry=now+1.;
        if(get<unsigned char>(addr<2703283>())!=1||invoke<2268736,P>()!=addr<2703281>())return;
        acquire(start,"sprintStart");acquire(stop,"sprintStop");acquire(sprinting,"IsSprinting");
        acquire(sync,"iSyncSprintState");acquire(camera,"iMWB_SprintCamera");acquire(driven,"bAnimationDriven");
        acquire(armsOn,"WOF43PoseOn");acquire(armsOff,"WOF43PoseOff");
        acquire(weaponState,"RifleDrawnCurrentState");
        if(lowerGraphReady){
            acquire(slideOn,"WOF5SlideOn");acquire(slideOff,"WOF5SlideOff");
            acquire(slideState,"bWOF5SlideActive");
            acquire(entryWeight,"fWOF5EntryWeight");acquire(entryFade,"fWOF5EntryFade");
            acquire(legsRate,"fWOF5LegsRate");acquire(lowerTimeout,"fWOF5LowerTimeout");
            acquire(lowerRelease,"fWOF5LowerRelease");
        }
    }
} graphNames;
P managerIdentity(const Snapshot& s){
    if(!animationReady||!s.player||s.camera!=8||s.player!=get(addr<4798212>())||
       get(s.player,0x48)!=addr<1276847>()||get(s.player,0xb8)!=s.cell)return 0;
    P process=get(s.player,0x300),middle=process?get(process,8):0;
    // Compare the current manager only. Never dereference a retained manager.
    return middle&&get(middle,0x260)?get(middle,0x258):0;
}
void readAlignment(const Snapshot& s,Snapshot::PostureSample& out){
    if(!alignmentBindings()){
        alignmentReady=false;
        report("E45 optional alignment reader changed. Graph diagnostics disabled");
        return;
    }
    const P manager=managerIdentity(s);
    if(!manager||recheck(s,!s.vanilla))return;
    const P holder=s.player+0x48;
    auto& keys=graphNames.alignment;
    keys.resolve(s.time);
    // IAnimationGraphManagerHolder::GetGraphVariableImplFloat(const
    // BSFixedString&, float&) const. The two integer variables are not REAL.
    const auto real=[holder](P key){
        float value=nanf32;
        return key&&invoke<2230541,bool>(holder,&key,&value)&&std::isfinite(value)?value:nanf32;
    };
    const auto boolean=[holder](P key){
        bool value=false;
        return key&&invoke<2230539,bool>(holder,&key,&value)?int(value):-1;
    };
    const auto integer=[holder](P key){
        int value=-1;
        return key&&invoke<2230540,bool>(holder,&key,&value)?value:-1;
    };
    const float direction=real(keys.direction),heading=real(keys.heading),playback=real(keys.playback);
    const float left=s.pose.graph==48?real(keys.leftTurn):nanf32;
    const float goal=s.pose.graph==48?real(keys.turnGoal):nanf32;
    const float parent=s.pose.graph==48?real(keys.parent):nanf32;
    const int enabled=boolean(keys.enabled),active=boolean(keys.active);
    const int sync=integer(keys.sync),locomotion=integer(keys.locomotion);
    if(managerIdentity(s)!=manager||recheck(s,!s.vanilla))return;
    // Preserve normalized turns as supplied by the graph. Never manufacture
    // Direction from input, clamp a bad reading or convert AimHeadingCurrent.
    if(direction>=0.f&&direction<=1.f)out.direction=direction;
    out.aimHeading=heading;
    out.runPlayback=playback;
    out.parentRead=parent;out.turnGoal=goal;out.leftTurn=left; // graph demand in degrees, not a measured bone rotation
    out.aimEnabled=enabled;out.aimActive=active;
    out.syncDirection=sync;out.locomotionState=locomotion;
}
}
void sampleGraphAlignment(const Snapshot& s,Snapshot::PostureSample& sample){
    sample.runPlayback=sample.direction=sample.aimHeading=sample.leftTurn=sample.turnGoal=sample.parentRead=nanf32;
    sample.aimEnabled=sample.aimActive=sample.syncDirection=sample.locomotionState=-1;
    if(!alignmentReady||!animationReady||alignmentThread.load()!=GetCurrentThreadId()||
       !s.player||!s.cell||s.camera!=8||s.stop!=Stop::ok||!std::isfinite(s.time))return;
    __try {readAlignment(s,sample);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        alignmentReady=false;
        report("E45 alignment read fault. Graph diagnostics disabled");
    }
}
P animationSample(Snapshot& s){
    // Other plugins may have installed hooks after our initial validation.
    if(animationReady&&(!signature(addr<2268727>(),"48895c2408488974")||
        !signature(addr<2268736>(),"40534883ec206548")||
        !signature(addr<2230539>(),"48895c2408574883")||
        !signature(addr<2230540>(),"48895c2408574883")||
        get(addr<1276847>(),20*8)!=addr<2230540>()||get(addr<1276847>(),21*8)!=addr<2230539>())){
        animationReady=false;report("E4 optional animation bindings changed, disabled");
    }
    if(!animationReady){s.e4.fallback="bindingsUnavailable";return 0;}
    const bool adsRead=(s.speed.ready||s.slide.safeGround)&&(s.gun==6||(s.slide.safeGround&&s.gun>=4&&s.gun<=8))&&
        s.weapon==3&&s.stop==Stop::otherCamera&&
        !std::strcmp(s.guard,"zoomAnimationADS")&&!cameraBlock(s.player,true);
    if(!adsRead&&((s.stop!=Stop::ok&&s.stop!=Stop::combat&&s.stop!=Stop::stance&&
        s.stop!=Stop::air&&s.stop!=Stop::exhausted&&s.stop!=Stop::opposed&&s.stop!=Stop::limited)||!third(s.player)))return 0;
    const auto identity=managerIdentity(s);
    s.e4.graphAvailable=identity?1:0;
    if(!identity){s.e4.fallback="noGraphManager";return 0;}
    graphNames.resolve(s.time);
    auto integer=[&](P name){
        int out=-1;
        return name&&invoke<2230540,bool>(s.player+0x48,&name,&out)?out:-1;
    };
    auto boolean=[&](P name){
        bool out=false;
        return name&&invoke<2230539,bool>(s.player+0x48,&name,&out)?int(out):-1;
    };
    s.pose.names=graphNames.armsOn&&graphNames.armsOff;
    if(s.pose.names)s.pose.graph=integer(graphNames.weaponState);
    if(lowerGraphReady&&graphNames.slideState)s.slide.mask=boolean(graphNames.slideState);
    s.e4.sync=integer(graphNames.sync);s.e4.camera=integer(graphNames.camera);
    s.e4.sprinting=boolean(graphNames.sprinting);s.e4.driven=boolean(graphNames.driven);
    if(!graphNames.start||!graphNames.stop)s.e4.fallback="missingEventNames";
    if(adsRead)s.clock.manager=identity; // Movement receipt identity only.
    return adsRead?0:identity; // Read-only ADS. Never publish an animation route for zoom.
}
static U weapon(P middle,int* baseType);
void cacheAnimationProvider(){
    if(!animationReady)return;
    // Read and verify at PostPostLoad, before any movement. MWB can install
    // its hook later. A candidate here is never authority to call the slot.
    if(auto mod=GetModuleHandleW(L"MWB.dll"))
        notifyRoute.matches(P(mod)+0x237190,addr<2230537>());
}
EventNames currentEventNames(){
    return {graphNames.start,graphNames.stop,graphNames.sprinting,
            graphNames.sync,graphNames.camera,graphNames.driven,
            graphNames.armsOn,graphNames.armsOff,graphNames.weaponState};
}
static int playerGodMode(P p){
    if(!p||p!=get(addr<4798212>()))return -1;
    if(godModeReady&&signature(addr<2232986>(),godSignature))
        return int(invoke<2232986,bool>(p));
    // The live getter differs from the disk copy, but the
    // two RIP-relative accesses must still point to the same database ID.
    if(!godFlagReady||!signature(addr<2232986>(),"803d860a5a0200")||
       !signature(addr<2232985>(),"880d970a5a02c3"))return -1;
    return tgmFlag(get<unsigned char>(addr<2698645>()));
}
static float value(P,P);
static bool checkedNotify(const Snapshot& s,P identity,bool enter,int& accepted,Integration& a,
                     EventNames keys,CurrentTask current,bool arms,bool lower){
    if(arms){keys.start=keys.armsOn;keys.stop=keys.armsOff;}
    if(lower){keys.start=graphNames.slideOn;keys.stop=graphNames.slideOff;}
    a.phase=enter?"taskEntry":"taskExit";
    a.checked=a.failed=a.gateLine=0;a.gateReason="none";a.transient=false;
    bool permanent=false;
    auto gate=[&](unsigned bitIndex,bool ok,const char* reason,int line,bool wait=false){
        const auto mask=1u<<bitIndex;a.checked|=mask;
        if(ok)return true;
        a.failed|=mask;
        if(!a.gateLine){a.gateLine=U(line);a.gateReason=reason;}
        if(!wait)permanent=true;
        return false;
    };
    if(!gate(0,current&&current(a.taskThread,s.frame),"TaskSuperseded",__LINE__,true)){
        a.transient=true;return false;
    }
    gate(1,animationReady,"UnverifiedRuntime",__LINE__);
    gate(2,keys.start&&keys.stop,"MissingEventName",__LINE__);
    const P v=addr<1276847>(),live=get(v,8),native=addr<2230537>();
    const bool provider=notifyRoute.matches(live,native);
    a.route=live==native?"Native":provider?"MWB_3.1":"Unverified";
    gate(3,provider,"NotifySlotProvider",__LINE__);
    gate(4,get(v,16)==addr<2718278>(),"HolderSlot2",__LINE__);
    gate(5,get(v,32)==addr<2230535>(),"ManagerSlot4",__LINE__);
    gate(6,signature(native,"e9cb70b6ff"),"NotifyThunkChanged",__LINE__);
    gate(7,signature(addr<2214561>(),"48895c24104889742418574883ec20"),"NotifyCodeChanged",__LINE__);
    gate(8,signature(addr<2256664>(),"48895c24105556574154415541564157488bec4881ec80000000"),
         "ManagerCodeChanged",__LINE__);
    const P p=s.player;
    if(!gate(9,p&&p==get(addr<4798212>()),"InvalidPlayer",__LINE__))return false;
    gate(10,s.camera==8&&third(p),"InvalidCamera",__LINE__);
    gate(11,s.cell&&get(p,0xb8)==s.cell,"ChangedCell",__LINE__);
    const bool loaded=gate(12,get(p,0xf0)&&get(p,0x300),"ActorNotReady",__LINE__,true);
    const P found=loaded?managerIdentity(s):0;
    a.graphAvailable=found?1:0;
    gate(13,found&&identity==found,found?"GraphChanged":"NoGraphManager",__LINE__,!found);
    // Only a receipt linked to a clean pre-state and an observed rise
    // may cross the actor bit for STOP. Starting still requires two zeros.
    const bool ownedStop=!arms&&!enter&&stopEligible(s,a.token)&&a.token.id==s.e4.token.id&&
        a.token.generation==s.e4.token.generation&&a.token.start>=0&&
        a.token.actorBefore==0&&a.token.graphBefore==0;
    const bool poseExit=arms&&!enter&&s.pose.held&&s.pose.request&&s.pose.leaving&&
        s.pose.pending&&s.pose.stopSafe&&canDispatchPoseStop(s)&&
        !nativeGraph(s)&&!bit(p,0x131,1);
    const bool privateSlide=lower&&lowerGraphReady&&s.slide.lower&&s.slide.id&&s.slide.reserve&&
        s.slide.dispatch&&s.slide.off!=enter&&s.slide.mask==(enter?0:1)&&
        s.pose.graph==0&&!s.vanilla&&!s.pose.held&&!s.pose.pending&&s.e4.sync==0&&
        s.e4.sprinting==0&&s.e4.driven==0&&!s.e4.primary&&!s.otherCombatHeld&&
        !s.secondaryHeld&&s.stop==Stop::ok&&!bit(p,0x131,1)&&(!enter||slideStartGate(s));
    gate(14,lower?privateSlide:enter?((arms?canStartPose(s):startEligible(s))&&!bit(p,0x131,1)):(poseExit||ownedStop),
         enter?"VanillaSprint":"MissingGrant",__LINE__);
    gate(15,!bit(p,0xe00,8),"PendingVanilla",__LINE__);
    Snapshot check;
    const bool controls=controlStop(get(addr<4799306>()),p,check)==Stop::ok;
    gate(16,controls,controls?"controls":check.guard,__LINE__);
    gate(17,!(get<U>(p,0x43c)&0x8a004000),"ActorFlags",__LINE__);
    gate(18,s.external==Yield::none&&s.graphDriven!=1&&s.e4.driven!=1,
         "ExternalAnimation",__LINE__);
    const U actions=get<U>(p,0x134);
    if(!enter){
        // A pending aim/fire input may be present, but don't inject an
        // event into an already playing attack, reload, special action or jump.
        gate(19,actorGate(get<U>(p,0x130),actions).stop==Stop::ok&&
             !bit(p,0xe00,32)&&!bit(p,0xe01,4)&&((actions>>1)&7)==3,"ActionTookOver",__LINE__);
        if(loaded&&controls&&!permanent)
            gate(24,invoke<2230520,int>(p+0x128)==0,"NotGrounded",__LINE__);
    }
    if(enter){
        const auto why=recheck(s,true);
        gate(19,!why,why?why:"recheck",__LINE__);
        gate(20,s.e4.camera==0,"SprintCamera",__LINE__);
        gate(21,s.weapon==3&&s.e4.weaponType==9&&s.form,"WeaponType",__LINE__);
        const bool unchanged=actions==s.actions;
        const bool stableGun=((actions>>1)&7)==3&&actorGate(get<U>(p,0x130),actions).stop==Stop::ok;
        gate(22,unchanged,"ActionsChanged",__LINE__,stableGun);
        gate(23,s.canSprintAP(s.debit),"InsufficientAP",__LINE__);
        if(loaded&&controls&&!permanent)
            gate(24,invoke<2230520,int>(p+0x128)==0,"NotGrounded",__LINE__);
    }
    if(!permanent&&found&&found==identity){
        // Revalidate the equipped item using the normal actor lock. Do not
        // deliver an exit for a weapon which has already been replaced.
        const P process=get(p,0x300),middle=process?get(process,8):0;
        gate(25,middle&&s.form&&weapon(middle,nullptr)==s.form,"WeaponChanged",__LINE__);
    }
    if(!permanent&&found&&found==identity){
        const bool getters=get(v,21*8)==addr<2230539>()&&get(v,20*8)==addr<2230540>()&&
            signature(addr<2230539>(),"48895c2408574883")&&
            signature(addr<2230540>(),"48895c2408574883");
        auto boolean=[&](P key){
            bool out=false;
            return getters&&key&&invoke<2230539,bool>(p+0x48,&key,&out)?int(out):-1;
        };
        auto integer=[&](P key){
            int out=-1;
            return getters&&key&&invoke<2230540,bool>(p+0x48,&key,&out)?out:-1;
        };
        const int driven=boolean(keys.driven);
        gate(27,driven==0,driven==1?"NowExternal":"DrivenUnknown",__LINE__,driven<0);
        if(arms){
            const int state=integer(keys.weaponState);
            gate(28,(enter?state==0:state==PoseBridge::graphId),"WeaponStateChanged",__LINE__);
        }
        if(!arms&&s.pose.names&&integer(keys.weaponState)==PoseBridge::graphId)
            gate(28,false,"PrivatePoseActive",__LINE__);
        if(lower){
            gate(28,integer(keys.weaponState)==0&&boolean(graphNames.slideState)==(enter?0:1),
                 "LowerLayerChanged",__LINE__);
            if(s.slide.cleanupID)
                gate(28,!enter&&s.slide.id==s.slide.cleanupID&&s.clock.loaded&&s.clock.root&&
                     get(p,0xf0)==s.clock.loaded&&get(s.clock.loaded,8)==s.clock.root,
                     "LowerIdentityChanged",__LINE__);
        }
        if(poseExit||(lower&&!enter)){
            gate(29,integer(keys.sync)==0&&boolean(keys.sprinting)==0,"NativeTakeover",__LINE__);
        }else if(!enter){
            const int sprinting=boolean(keys.sprinting),sync=integer(keys.sync);
            const bool actor=bit(p,0x131,1);
            gate(29,ownedStop&&sync==0&&(sprinting==1||(sprinting==0&&actor)),
                 !actor&&sprinting==0?"AlreadyStopped":"OwnershipChanged",__LINE__);
        }else if(enter){
            const int camera=integer(keys.camera),sprinting=boolean(keys.sprinting),sync=integer(keys.sync);
            gate(28,camera==0,"LiveCameraGate",__LINE__,camera<0);
            gate(29,sprinting==0&&sync==0,"LiveSprintState",__LINE__);
            const P list=invoke<2189587,P>();
            const P av=list?get(list,8):0;
            const float remaining=av&&get(p,0x58)==addr<385483>()&&
                get(addr<385483>(),8)==addr<2230980>()?value(p,av):nanf32;
            gate(30,std::isfinite(remaining)&&(remaining>0||(remaining==0&&s.godMode==1&&playerGodMode(p)==1)),"LiveAP",__LINE__);
        }
    }
    if(!permanent){
        gate(14,ownedStop||!bit(p,0x131,1),"LateVanillaSprint",__LINE__);
        gate(15,!bit(p,0xe00,8),"LatePendingVanilla",__LINE__);
    }
    gate(31,current(a.taskThread,s.frame),"TaskInvalidated",__LINE__,true);
    gate(26,get(v,8)==live,"SlotChanged",__LINE__);
    if(!permanent){
        gate(13,managerIdentity(s)==identity&&third(p),"LateContextChange",__LINE__);
        gate(22,get<U>(p,0x134)==actions,"LateActionChange",__LINE__);
    }
    if(a.failed){
        a.transient=!permanent;
        char msg[450]{},mod[96]{};
        sprintf_s(msg,"E42 animationNotify Runtime.cpp:%u frame=%llu phase=%s rejected=%s evaluated=%08X failed=%08X expected=verified-slot1 actual=%s native=%d actionExpected=%08X actionActual=%08X managerMatch=%d taskTid=%u inputTid=%u",
            a.gateLine,s.frame,a.phase,a.gateReason,a.checked,a.failed,owner(live,mod),live==native,
            s.actions,actions,identity&&identity==found,a.taskThread,a.thread);
        report(msg);return false;
    }
    auto& event=enter?keys.start:keys.stop;
    // The installed provider sees exactly one call. Never call the saved
    // target directly. Recovery is a new, separately authorised STOP.
    using Notify=bool(*)(P,P*);
    accepted=reinterpret_cast<Notify>(live)(p+0x48,&event)?1:0;
    return true;
}
void useLowerGraph(bool verified){lowerGraphReady=verified;}
bool animationNotify(const Snapshot& s,P identity,bool enter,int& accepted,Integration& a,
                     EventNames keys,CurrentTask current,bool arms){
    return checkedNotify(s,identity,enter,accepted,a,keys,current,arms,false);
}
bool sendLowerEvent(const Snapshot& s,P manager,U generation,CurrentTask current,int& accepted,const char*& why){
    Integration a;
    a.taskThread=generation; // current() here validates epoch AND main thread.
    const bool sent=checkedNotify(s,manager,!s.slide.off,accepted,a,currentEventNames(),current,false,true);
    why=sent?(accepted==1?"maskAccepted":"notifyFalseAwaitMask"):a.gateReason;
    return sent;
}
void graph(Snapshot& s,bool detailed){
    if(graphReady&&(!signature(addr<2268720>(),"40564883ec404883")||
        !signature(addr<2268729>(),"448844241848894c")))graphReady=false;
    if(!graphReady||!s.player||s.camera!=8||s.stop==Stop::loading||s.stop==Stop::controls||
       s.stop==Stop::menu||s.stop==Stop::otherCamera||s.stop==Stop::actor)return;
    // Resolve by name instead of assuming fixed indices from a particular HKX.
    auto query=[&](const char* name,bool boolean){
        P str=0;
        invoke<2268729,void>(&str,name,false);
        if(!str)return -1;
        int out=-1;
        if(boolean){
            bool b=false;
            if(invoke<2230539,bool>(s.player+0x48,&str,&b))out=b;
        }else{
            int i=0;
            if(invoke<2230540,bool>(s.player+0x48,&str,&i))out=i;
        }
        invoke<2268720,void>(&str);
        return out;
    };
    s.graphDriven=query("bAnimationDriven",true);
    if(detailed){
        s.graphSprint=query("IsSprinting",true);
        s.graphPosture=query("iSyncReadyAlertRelaxed",false);
        s.graphLocomotion=query("iLocomotionSpeedState",false);
    }
}
bool liveLease67(const Snapshot& s){
    __try{
        const P p=get(addr<4798212>());
        return p&&p==s.player&&s.clock.loaded&&s.clock.root&&s.clock.manager&&
            get(p,0xf0)==s.clock.loaded&&get(s.clock.loaded,8)==s.clock.root&&
            managerIdentity(s)==s.clock.manager;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// Called only by the animation task after the accepted private sprint STOP.
// Prove the transition again at the live holder. Never edit the pose receipt.
bool refreshSlideNeutral67(const Snapshot& s,P manager){
    __try{
        const P p=get(addr<4798212>());
        if(!p||p!=s.player||!manager||managerIdentity(s)!=manager||s.clock.manager!=manager||
           !s.clock.loaded||get(p,0xf0)!=s.clock.loaded||!s.clock.root||get(s.clock.loaded,8)!=s.clock.root||
           cameraBlock(p,false)||bit(p,0x131,1)||bit(p,0xe00,8)||bit(p,0xe00,32)||
           !lowerGraphReady||!animationReady)return false;
        const P vt=get(p,0x48);
        if(vt!=addr<1276847>()||!s.cell||s.cell!=get(p,0xb8)||get(vt,21*8)!=addr<2230539>()||get(vt,20*8)!=addr<2230540>())return false;
        const P ints[]{graphNames.weaponState,graphNames.sync,graphNames.camera};
        const P bits[]{graphNames.sprinting,graphNames.slideState,graphNames.driven};
        for(P k:ints){
            int v=-1;
            if(!k||!invoke<2230540,bool>(p+0x48,&k,&v)||v!=0)return false;
        }
        for(P k:bits){
            bool v=true;
            if(!k||!invoke<2230539,bool>(p+0x48,&k,&v)||v)return false;
        }
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool sameSpeedContext(const Snapshot& s){
    // Never use a prior pointer to obtain a new pointer.
    __try{
        const P p=get(addr<4798212>());
        if(!p||s.player!=p||!s.clock.manager||s.clock.manager!=managerIdentity(s))return false;
        if(s.speed.state==Pace::Run&&bit(p,0xe00,8))return false; // late sprint request
        const P loaded=get(p,0xf0);
        return loaded&&loaded==s.clock.loaded&&get(loaded,8)==s.clock.root&&
            get(addr<1488087>(),8)==installedEarly&&get(addr<1488087>(),56)==installedFilter&&
            verifiedDamping()&&get<unsigned char>(base+0x2f348e0)==1&&
            get<float>(base+0x2f34790)==s.clock.dampen&&verifiedTimer()&&
            get<float>(base+0x2f4ba38)==s.clock.scale;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
const char* recheckSpeed(const Snapshot& s){
    const P p=s.player;
    if(!s.speed.ready||!s.speed.permitted||externalAnimation(s))return "noGrant";
    if(auto reason=cameraBlock(p,s.speed.ads))return reason;
    if(!s.cell||s.cell!=get(p,0xb8))return "cellChanged";
    const auto flags=get<U>(p,0x130),actions=get<U>(p,0x134);
    if(!paceActor(flags,actions)||((actions^s.actions)&0x3f80eu))return "actorChanged";
    if(bool(flags&0x100)!=s.speed.native)return "sprintChanged";
    if(!get(p,0x300)||!get(p,0xf0))return "playerNotReady";
    if(get<U>(p,0x43c)&0x8a004000)return "actorFlags";
    if(bit(p,0xe00,32)||bit(p,0xe01,4)||bit(p,0xdfe,3)||bit(p,0xdfd,128))return "sceneOrScope";
    return nullptr;
}
static const char* recheckActor(const Snapshot& s,bool requireNonSprint,bool pelvisOnly=false){
    const P p=s.player;
    if(auto reason=cameraBlock(p))return reason;
    if(s.cell!=get(p,0xb8))return "cellChanged";
    const auto flags=get<U>(p,0x130),actions=get<U>(p,0x134);
    const auto gate=actorGate(flags,actions);
    if(gate.stop!=Stop::ok&&!(pelvisOnly&&combatPelvis(s)&&s.actions==actions&&s.flags==flags&&
        !invoke<2219437,bool>(p)))return gate.reason;
    if(((actions^s.actions)&0xe)!=0)return "weaponChanged";
    if(bool(flags&0x100)==requireNonSprint)return "sprintChanged";
    if(!get(p,0x300)||!get(p,0xf0))return "playerNotReady";
    if(get<U>(p,0x43c)&0x8a004000)return "actorFlags";
    if(bit(p,0xe00,32)||bit(p,0xe01,4))return "sceneOrScope";
    return nullptr;
}
const char* recheck(const Snapshot& s,bool requireNonSprint){
    if(s.stop!=Stop::ok)return "suspended";
    return recheckActor(s,requireNonSprint);
}
static U weapon(P middle,int* baseType=nullptr){
    // Same lock and stride as the equipped-item lookup (ID 2231625).
    const P lock=middle+0x280;
    invoke<2192245,void>(lock,P{0});
    struct Guard {
        P ptr;
        ~Guard(){
            auto count=(volatile LONG*)(ptr+4);
            if(*count==1){
                InterlockedExchange((volatile LONG*)ptr,0);
                InterlockedCompareExchange(count,0,1);
            }else InterlockedDecrement(count);
        }
    } release{lock};
    U n=get<U>(middle,0x298);P list=get(middle,0x288);
    if(!list||n>16||n>get<U>(middle,0x290))return 0;
    for(U i=0;i<n;++i){
        P form=get(list,0x28*i);
        if(form&&get<unsigned char>(form,0x1a)==0x2b){
            // ID 2233279 compares the equipped TESObjectWEAP base type
            // (weaponData 0x198 + type 0x137) to kGun. No keyword inference.
            if(baseType&&animationReady)*baseType=get<unsigned char>(form,0x2cf);
            return get<U>(form,0x14);
        }
    }
    return 0;
}
// Player-only IAnimationGraphManagerHolder::SetGraphVariableFloat.
// 1.11.240 address-library entry 2214545 calls 2214601, which takes
// the manager via slot 4. Use the engine's own manager lifetime and lock.
const char* applyParentHeading(const Snapshot& s,P manager,U generation,
                               bool(*fresh)(U,uint64_t),const Snapshot::PostureSample& v){
    if(!parentReady||!alignmentReady||!animationReady||!manager||!fresh||
       alignmentThread.load()!=GetCurrentThreadId()||!fresh(generation,s.frame)||
       !wantArms(s)||inFrontSector(s.move.dir)||s.pose.graph!=48||s.pose.pending||
       !s.pose.request||!s.pose.held||!s.pose.generation||
       !std::isfinite(v.parentCommand)||std::abs(v.parentCommand)>25||
       !std::isfinite(v.turnGoal)||!std::isfinite(v.parentRead))return "guard";
    __try{
        if(!signature(addr<2214545>(),"f30f115424184883ec284c8d442440e85c2200004883c428c3")||
           !signature(addr<2214601>(),"405341544883ec48488b0132db4889742470488bf248897c2478488d5424604c896c2440498bf84533ed4c896c2460ff5020")||
           !signature(addr<2230535>(),"488b89b80200004885c90f8590fa070032c0c3")||
           get(addr<1276847>(),4*8)!=addr<2230535>()||!alignmentBindings()){
            parentReady=false;return "changedCode";
        }
        P key=graphNames.alignment.parent,weaponKey=graphNames.weaponState;
        if(!key||!weaponKey||managerIdentity(s)!=manager||recheck(s,true)||
           !third(s.player)||bit(s.player,0xe00,8)||get<U>(s.player,0x134)!=s.actions)
            return "changedPlayer";
        Snapshot gate;
        if(controlStop(get(addr<4799306>()),s.player,gate)!=Stop::ok||
           invoke<2230520,int>(s.player+0x128)!=0)return "control";
        const P process=get(s.player,0x300),middle=process?get(process,8):0;
        if(!middle||weapon(middle)!=s.form)return "weapon";
        int state=-1;
        float prior=nanf32;
        const auto holder=s.player+0x48;
        bool driven=true;
        P drivenKey=graphNames.driven,sprintKey=graphNames.sprinting;
        if(!drivenKey||!sprintKey||!invoke<2230539,bool>(holder,&drivenKey,&driven)||driven||
           !invoke<2230539,bool>(holder,&sprintKey,&driven)||driven||
           !invoke<2230540,bool>(holder,&weaponKey,&state)||state!=48||
           !invoke<2230541,bool>(holder,&key,&prior)||prior!=v.parentRead||
           !fresh(generation,s.frame)||managerIdentity(s)!=manager||recheck(s,true))
            return "changedGraph";
        return invoke<2214545,bool>(holder,&key,v.parentCommand)?"submitted":"declined";
    } __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        parentReady=false;return "setterFault";
    }
}
#include "SlideEntryGraph.inl"
static float value(P p,P av){return invoke<2230980,float>(p+0x58,av);}
// 2209707 passes these actor-value indices to 2209710. 2209711 stores
// them at +1A8. Check the live slot, class and index before every read.
static P movementAV(P list,int slotOffset,U index){
    const P av=get(list,slotOffset);
    return av&&get(av)==addr<651546>()&&get<U>(av,0x1a8)==index?av:0;
}
// Input capture only, after the third-person/control/controller gates.
// AV reads never take place in a movement filter or animation callback.
static const char* readGameplay(Snapshot& s,P p,P list){
    if(!gameplayReady)return "avBindings";
    if(!p||p!=s.player||p!=get(addr<4798212>())||list!=addr<4796188>()||
       get(p,0x58)!=addr<385483>()||get(addr<385483>(),8)!=addr<2230980>()||
       !signature(addr<2230980>(),"40574883ec608b82"))return "avOwner";
    const P speed=movementAV(list,0x238,0x1e),left=movementAV(list,0x128,0xb4),
        right=movementAV(list,0x208,0xb5),carry=movementAV(list,0x80,0x20);
    if(!speed||!left||!right||!carry)return "avLayout";
    auto& e=s.speed;
    e.modifier=value(p,speed)/100.f;
    e.legLeft=value(p,left);e.legRight=value(p,right);
    if(!std::isfinite(e.modifier)||e.modifier<0||!std::isfinite(e.legLeft)||
       !std::isfinite(e.legRight))return "avInvalid";
    // Non-PA branch of 2230996. A healthy limb can have partial damage.
    // The existing power-armor exclusion remains authoritative.
    e.injured=int(e.legLeft<=0)+int(e.legRight<=0);
    // 2232885 creates a secondary TESObjectREFR on player initialization.
    // 2201001 sums both inventories. Never invoke it, even indirectly via
    // 2229869: a cold cache can trigger 2230979 and a gameplay notification.
    const P inventory=get(p,0xf8),extra=get(p,0xd80);
    if(!inventory)return "inventoryUnavailable";
    if(extra&&(extra==p||get<unsigned char>(extra,0x1a)!=0x40))return "secondaryReference";
    const P secondary=extra?get(extra,0xf8):0;
    if(extra&&(!secondary||secondary==inventory))return "secondaryInventory";
    const auto cachedWeight=[](P inv){
        const float cached=get<float>(inv,0x70);
        // 2194181 returns the zero-initialized accumulator for an empty
        // cold list. Do not walk items or assume zero for a populated one.
        if(cached==-1.f&&!get<U>(inv,0x68))return 0.f;
        return std::isfinite(cached)&&cached>=0?cached:nanf32;
    };
    const float primaryWeight=cachedWeight(inventory);
    if(!std::isfinite(primaryWeight))return "weightUncached";
    const float weight=primaryWeight+(secondary?cachedWeight(secondary):0.f);
    if(!std::isfinite(weight))return "secondaryWeightUncached";
    struct CarrySample {
        P player,cell,inventory,extra,secondary;
        U epoch;
        double at;
        float weight;
        int over;
    };
    // Serial input callback. Pointer values here serve only as cache keys.
    static CarrySample last{};
    const U generation=s.e4.token.generation;
    if(last.player!=p||last.cell!=s.cell||last.epoch!=generation||last.inventory!=inventory||
       last.extra!=extra||last.secondary!=secondary||last.weight!=weight||
       s.time<last.at||s.time-last.at>=.12){
        if(!signature(addr<2229868>(),"40534883ec20488bd9e8e2235fff")||
           !signature(addr<2206243>(),"488bc4488950104c"))return "carryBinding";
        const float limit=invoke<2229868,float>(p);
        if(!std::isfinite(limit)||limit<0)return "carryInvalid";
        if(p!=get(addr<4798212>())||inventory!=get(p,0xf8)||extra!=get(p,0xd80)||
           (extra&&secondary!=get(extra,0xf8))||
           weight!=cachedWeight(inventory)+(secondary?cachedWeight(secondary):0.f))return "inventoryChanged";
        // Match the integer comparison in 2229869 without recomputing
        // inventory or granting unverified exemptions to the player.
        last={p,s.cell,inventory,extra,secondary,generation,s.time,weight,
            int(std::trunc(weight)>std::trunc(limit))};
    }
    e.encumbered=last.over;
    return "ok";
}
static void captureGameplay(Snapshot& s,P p,P list){
    // No read from the provisional frame used by PressCheck::sampleFresh.
    if(!s.frame||s.camera!=8||s.ground!=1||(!lowerGraphReady&&s.move.dir==None)||!s.cell)return;
    __try{
        if(std::isfinite(s.clock.dampen)||lowerGraphReady){
            s.clock.loaded=get(p,0xf0);
            if(s.clock.loaded)s.clock.root=get(s.clock.loaded,8);
        }
        if(s.move.dir!=None)s.speed.gameplay=readGameplay(s,p,list);
    } __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
             EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        gameplayReady=false;s.speed.gameplay="avFault";
    }
}
static float cost(P p,P avs,float dt,bool nativeWeight=false,CostTrace* trace=nullptr){
    float weight=nativeWeight&&invoke<2198759,bool>(p)?0:get<float>(p,0x3ac);
    if(weight<0)weight=invoke<2230533,float>(p);
    P endurance=get(avs,0xc0);
    if(!endurance||!(weight>=0&&std::isfinite(weight))||!(dt>0&&dt<=.15f))return nanf32;
    const float stat=value(p,endurance);
    if(!std::isfinite(stat))return nanf32;
    if(trace){
        trace->weight=weight;trace->endurance=stat;
        if(const auto av=movementAV(avs,0x2a8,0x1c))trace->apRate=value(p,av);
        if(verifiedCostData()){
            trace->weightMult=get<float>(base+0x2f1fde0);trace->weightBase=get<float>(base+0x2f1fdc8);
            trace->endMult=get<float>(base+0x2f1fe10);trace->endBase=get<float>(base+0x2f1fdf8);
            trace->drain=get<float>(base+0x2f1d798);
        }
        // The same read-only slot used inside GetValue. No AV setters.
        if(verifiedBaseStat()&&get(p,0x58)==addr<385483>())
            trace->baseEndurance=reinterpret_cast<float(*)(P,P)>(base+0xcc9670)(p+0x58,endurance);
    }
    float v=invoke<2209071,float>(weight,dt,stat);
    if(trace)trace->before=v;
    if(!std::isfinite(v)||(!nativeWeight&&v<0))return nanf32;
    if(nativeWeight&&v<0)return nonnegativeSprintCost(v);
    // The same Modify Sprint Cost entry point and actor/value argument order as Actor::UpdateSprinting.
    reinterpret_cast<void(*)(U,P,...)>(addr<2206243>())(0x60,p,&v);
    if(trace)trace->after=v;
    if(nativeWeight)return nonnegativeSprintCost(v);
    return std::isfinite(v)&&v>=0?v:nanf32;
}
bool e4APReady(){return apReady;}
float sprintCost(P p,float dt,CostTrace* trace){
    if(!apReady||!p||p!=get(addr<4798212>())||!get(p,0x100)||get(p,0x58)!=addr<385483>()||
       !signature(addr<2198759>(),"4883ec288b813c04")||!signature(addr<2230997>(),"4883ec28e8e79059")||
       !signature(addr<2209071>(),"f30f101d28138502")||!signature(addr<2206243>(),"488bc4488950104c")||
       !signature(addr<2230986>(),"4883ec384883c1a8"))return nanf32;
    const auto list=invoke<2189587,P>();
    return list==addr<4796188>()&&get(list,8)&&movementAV(list,0xc0,8)&&
        get(addr<385483>(),8)==addr<2230980>()&&signature(addr<2230980>(),"40574883ec608b82")?
        cost(p,list,dt,true,trace):nanf32;
}
static float spendChecked(P p,float amount,Integration* receipt,bool thirdADS=false);
float settleSprint(Snapshot& s,float amount){
    auto reject=[&](const char* why){s.e4.apFailure=why;return 0.f;};
    if(!apReady)return reject("bindingsUnavailable");
    if(s.godMode==1||playerGodMode(s.player)==1)return reject("godModeEdge");
    if(auto why=recheck(s,true))return reject(why);
    if(bit(s.player,0xe00,8))return reject("pendingVanilla");
    if(get(s.player,0x58)!=addr<385483>())return reject("changedAVOwner");
    if(invoke<2230520,int>(s.player+0x128)!=0)return reject("offGround");
    auto list=invoke<2189587,P>();
    if(!list||!get(list,8))return reject("missingAP");
    if(!(value(s.player,get(list,8))>=s.ap))return reject("interveningDrop");
    return spendChecked(s.player,amount,&s.e4);
}
float spend(P p,float amount){return spendChecked(p,amount,nullptr);}
static float spendChecked(P p,float amount,Integration* receipt,bool thirdADS){
    if(!(amount>0&&std::isfinite(amount))||cameraBlock(p,thirdADS)||bit(p,0x131,1))return 0;
    P list=invoke<2189587,P>(),ap=list?get(list,8):0;
    if(!ap)return 0;
    float before=value(p,ap);
    if(!(before>0&&std::isfinite(before)))return 0;
    if(receipt){
        if(get(p,0x58)!=addr<385483>()||!apRoute.matches(addr<385483>()+48,addr<2230986>())){
            receipt->apFailure="providerChanged";return 0;
        }
        using ModifyAV=void(*)(P,int,P,float);
        receipt->debitBefore=before;
        reinterpret_cast<ModifyAV>(apRoute.target)(p+0x58,2,ap,-std::min(before,amount));
    }else invoke<2230986,void>(p+0x58,2,ap,-std::min(before,amount));
    const float after=value(p,ap);
    if(receipt)receipt->debitAfter=after;
    return std::isfinite(after)?std::max(0.f,before-after):0.f;
}
bool toggle(P p){
    if(!resumeReady||!third(p)||bit(p,0xe00,8)||bit(p,0x131,1)||!invoke<2229630,bool>(p))return false;
    invoke<2233198,void>(p);return true;
}
// ID 2234889 processes a fresh Sprint press, calls 2233198 to flip
// request bit 3. ID 2233272 evaluates it separately from actor sprint.
// Require the exact call and the complete leaf toggle before opting in.
bool fullSupported(){
    return earlyInstalled&&resumeReady&&forwardBindings&&
        signature(addr<2234889>(),"40534883ec200f57c0488bda0f2e4238744b0f2e423c7545488b0d91cc4f02e87cb2e7ff488b0d85cc4f02e8805eecff84c07510488b0d75cc4f02e8a09beeff84c0750c488b0d65cc4f02e8c05df9ffc7432402000000")&&
        signature(addr<2233198>(),"0fb681000e00000fb6d0c0ea03f6d2c0e20332d080e20832d08891000e0000c3");
}
// Full starts only after the complete on-load verification above. A later
// five-byte jump at a dispatcher's entry can belong to another input listener.
// Never follow it, replace it or call that dispatcher. Independently validate
// the unmodified remainder (including the call), consumer and entire leaf.
// Require a previous clean run as well for this observation-only case.
static const char* pressPath(bool& wrapped){
    if(!earlyInstalled||!resumeReady||!forwardBindings)return "bindingsUnavailable";
    if(get(addr<1488087>(),8)!=installedEarly||get(addr<1488087>(),56)!=installedFilter)
        return "filterOwnerChanged";
    if(!signature(addr<2233198>(),"0fb681000e00000fb6d0c0ea03f6d2c0e20332d080e20832d08891000e0000c3"))return "toggleChanged";
    if(!signature(addr<2233272>()+0x145,"f683000e000008"))return "consumerChanged";
    if(!signature(addr<2234889>()+0x5,"200f57c0488bda0f2e4238744b0f2e423c7545488b0d91cc4f02e87cb2e7ff488b0d85cc4f02e8805eecff84c07510488b0d75cc4f02e8a09beeff84c0750c488b0d65cc4f02e8c05df9ffc7432402000000"))return "handlerBodyChanged";
    wrapped=get<unsigned char>(addr<2234889>())==0xe9;
    if(!wrapped&&!signature(addr<2234889>(),"40534883ec"))return "handlerEntryChanged";
    return nullptr;
}
#ifdef WOF_TEST
const char* testPressPath(bool& wrapped){return pressPath(wrapped);}
#endif
PressCheck beforeSprintPress(bool inspectZoom){
    PressCheck pre;
    if(auto reason=pressPath(pre.wrapped)){pre.state=reason;return pre;}
    const P player=get(addr<4798212>());
    if(auto why=cameraBlock(player)){
        if(!inspectZoom||std::strcmp(why,"zoomAnimationADS")||bit(player,0xe02,0x36)){
            pre.state=why;return pre;
        }
        pre.zoomProbe=true;
    }
    if(bit(player,0x131,1)){pre.state="alreadyActive";return pre;}
    pre.player=player;
    pre.pending=bit(player,0xe00,8);
    pre.state=pre.zoomProbe?"zoomEntry":pre.wrapped?"wrappedEntry":"stockEntry";
    return pre;
}
// The input callback can be on a different thread than the game window.
// Inspect the foreground GUI thread without attaching to its input queue.
static P focusedGameWindow(){
    const HWND window=GetForegroundWindow();
    DWORD pid=0;
    const DWORD tid=window?GetWindowThreadProcessId(window,&pid):0;
    GUITHREADINFO info{};info.cbSize=sizeof(info);
    if(!tid||pid!=GetCurrentProcessId()||!IsWindowVisible(window)||IsIconic(window)||
       !GetGUIThreadInfo(tid,&info)||info.hwndActive!=window||info.hwndFocus!=window||
       (info.flags&(GUI_INMENUMODE|GUI_INMOVESIZE|GUI_POPUPMENUMODE|GUI_SYSTEMMENUMODE)))return 0;
    return P(window);
}
void PressCheck::sampleFresh(P controls,P head,const Buttons& b,const Settings& cfg,double now){
    if(!wrapped||!player||pending!=0||zoomProbe||stanceProbe||!waterReady||
       !b.held||!b.press||(b.mask!=49&&!(cfg.animation==AnimationMode::OwnedSprintDirectional&&
           (b.mask==53||b.mask==57)))||b.combat||b.sneak||b.jump||
       cfg.animation==AnimationMode::Disabled)return;
    const P window=focusedGameWindow();
    if(!window){state="freshFocus";return;}
    // Reject additional mapped buttons, including menu/reload actions
    // not normally tracked by the movement observer.
    for(unsigned i=0;head&&i<512;++i,head=get(head,0x18)){
        if(get<U>(head,16)!=0||!(get<float>(head,0x38)>0))continue;
        const auto name=nameOf(head);
        if((name.size()==6&&!_strnicmp(name.data(),"Sprint",6))||
           (name.size()==7&&!_strnicmp(name.data(),"Forward",7))||
           (b.mask==53&&name.size()==10&&!_strnicmp(name.data(),"StrafeLeft",10))||
           (b.mask==57&&name.size()==11&&!_strnicmp(name.data(),"StrafeRight",11)))continue;
        state="freshOtherInput";return;
    }
    if(head){state="freshIncomplete";return;}
    Snapshot before;
    before.time=now;before.e4.mode=cfg.animation;
    capture(before,controls,b,cfg);
    if(before.player!=player||before.stop!=Stop::ok||before.toggled){
        state="freshPreBlocked";return;
    }
    const P manager=animationSample(before);
    if(!manager||!freshRun(before,Stop::ok)||recheck(before,true)){
        state="freshUnverified";return;
    }
    freshCell=before.cell;freshForm=before.form;freshWindow=window;
    freshManager=manager;captured=now;state="freshEntry";
}
// Only for a freshly observed 0 -> 1 request. A zoom snapshot stops
// before the normal control/gear checks. Perform those checks here without
// converting the snapshot into a movement-eligible one, even in the air.
static const char* checkZoomRequest(const Snapshot& s,U expectedForm){
    const P p=s.player;
    auto why=cameraBlock(p);
    if(!why||std::strcmp(why,"zoomAnimationADS")||bit(p,0xe02,0x36))return "zoomCameraChanged";
    if(!get(p,0xf0)||get(p,0xb8)!=s.cell||!get(p,0x300))return "zoomActorChanged";
    Snapshot check;
    if(controlStop(get(addr<4799306>()),p,check)!=Stop::ok)return check.guard;
    if(get<U>(p,0x134)!=s.actions||get<U>(p,0x130)!=s.flags||
       (get<U>(p,0x43c)&0x8a004000)||invoke<2219437,bool>(p))return "zoomActorBlocked";
    if(!waterReady||!std::isfinite(s.pos.z)||!(invoke<2201189,float>(p)<=s.pos.z))
        return "zoomWaterGuard";
    P middle=get(get(p,0x300),8);
    if(!middle||!get(middle,0x3e0)||weapon(middle)!=expectedForm)return "zoomWeaponChanged";
    P list=invoke<2189587,P>(),av=list?get(list,8):0;
    const float ap=av?value(p,av):nanf32;
    if(!std::isfinite(ap)||ap<0||(ap==0&&playerGodMode(p)!=1))return "zoomAPBlocked";
    return nullptr;
}
void withdrawNewRequest(Snapshot& s,const Snapshot& old,PressCheck pre,bool same,bool previousFilter){
    s.pressCheck=pre.state;
    s.previousRequest=same?int(old.toggled):-1;
    s.beforeRequest=pre.pending;
    s.afterRequest=s.player?int(s.toggled):-1;
    if(auto reason=pressBlock(s,old,pre,same,previousFilter)){s.admission=reason;return;}
    bool wrapped=false;
    if(auto reason=pressPath(wrapped)){s.admission=reason;return;}
    if(wrapped!=pre.wrapped){s.admission="dispatcherChanged";return;}
    const bool zoom=postZoomPress(s,old,pre,same);
    const bool fresh=freshPress(s,pre);
    const bool lowerExit=slideResumePress(s,old,pre,same,previousFilter);
    const auto* special=lowerExit?(pre.releasedSession&&!s.slide.mask?"withdrawnSlideReturn":"withdrawnSlideExit"):fresh?"withdrawnFresh":completedBoundaryRequest(s,old,pre,same,previousFilter)?
        (old.stanceGraphEdge?"withdrawnStanceGraphExit":"withdrawnReloadExit"):pre.stanceProbe?"withdrawnCrouchEdge":pre.zoomProbe?"withdrawnZoomOverlap":
        zoom?"withdrawnZoomExit":specialForwardPress(s,old,pre);
    if(lowerExit){
        Snapshot check;
        if(auto why=recheckActor(s,true)){s.admission=why;return;}
        if(!focusedGameWindow()||managerIdentity(s)!=s.clock.manager||
           get(s.player,0xf0)!=s.clock.loaded||get(s.clock.loaded,8)!=s.clock.root||
           get<U>(s.player,0x134)!=s.actions||!bit(s.player,0xe00,8)||
           controlStop(get(addr<4799306>()),s.player,check)!=Stop::ok||
           invoke<2230520,int>(s.player+0x128)!=0){s.admission="slideExitChanged";return;}
        if(pre.releasedSession){
            P mask=graphNames.slideState,drive=graphNames.driven;
            bool masked=true,driven=true;
            if(!lowerGraphReady||!verifiedSlideProvider()||!mask||!drive||
               get(s.player+0x48)!=addr<1276847>()||
               !invoke<2230539,bool>(s.player+0x48,&drive,&driven)||driven||
               !invoke<2230539,bool>(s.player+0x48,&mask,&masked)||int(masked)!=s.slide.mask){
                s.admission="slideReturnChanged";return;
            }
        }
    }else if(fresh){
        // This is request ownership only. Stop::cell stays in force.
        if(auto why=recheckActor(s,true)){s.admission=why;return;}
        Snapshot check;
        if(controlStop(get(addr<4799306>()),s.player,check)!=Stop::ok){
            s.admission=check.guard;return;
        }
        if(focusedGameWindow()!=pre.freshWindow||managerIdentity(s)!=pre.freshManager||
           get<U>(s.player,0x134)!=s.actions||get<U>(s.player,0x130)!=s.flags||
           invoke<2230520,int>(s.player+0x128)!=0){
            s.admission="freshChanged";return;
        }
    }else if(pre.stanceProbe){
        if(auto why=recheckActor(s,true)){s.admission=why;return;}
    }else if(pre.zoomProbe){
        if(auto why=checkZoomRequest(s,old.zoomForm)){s.admission=why;return;}
    }else if(s.stop==Stop::air&&special){
        // Only the request leaf is allowed here. Motion recheck() remains
        // ground-only and the snapshot retains Stop::air for the entire tick.
        if(auto why=recheckActor(s,true)){s.admission=why;return;}
        if(!waterReady||!(invoke<2201189,float>(s.player)<=s.pos.z)){
            s.admission="descentWaterGuard";return;
        }
    }else if(zoom&&s.stop==Stop::cell){
        if(auto why=recheckActor(s,true)){s.admission=why;return;}
    }else if(auto reason=recheck(s,true)){s.admission=reason;return;}
    if(!bit(s.player,0xe00,8)){s.admission="requestCleared";return;}
    // A single verified engine call on the button edge. No retry or state write.
    invoke<2233198,void>(s.player);
    s.toggled=bit(s.player,0xe00,8);
    s.suppressed=!s.toggled;
    s.admission=!s.suppressed?"unchanged":special?special:pre.pending?"withdrawnEarly":
        exitedForwardStance(old,s,pre)?"withdrawnStanceExit":
        pre.wrapped&&releasedForwardSide(old,s)?"withdrawnSideRelease":"withdrawn";
}
void capture(Snapshot& s,P c,const Buttons& b,const Settings& cfg,bool slideMotion){
    s.forwardMode=cfg.forwardMode;
    P p=get(addr<4798212>()),cam=get(addr<4796065>()),state=cam?get(cam,0x28):0;
    s.camera=state?get<int>(state,0x20):-1;
    s.sprint=b.held;s.buttons=b.mask;
    s.combatButtons=b.actionBits;s.secondaryHeld=b.secondary;s.otherCombatHeld=b.otherCombat;s.e4.primary=b.primary;
    if(!c||get(addr<4799306>())!=c){s.guard="wrongControls";return;}
    s.right=b.opposedX?0:get<float>(c,0x44);s.forward=b.opposedY?0:get<float>(c,0x48);
    s.run=bit(c,0x89);
    if(!p||!get(p,0xf0)||!get(p,0x300)||!get(p,0xb8)){s.guard="playerNotReady";return;}
    s.player=p;s.cell=get(p,0xb8);
    if(s.camera==8&&lowerGraphReady)s.slide.worldspace=exteriorWorld(p,s.cell);
    s.pos=get<Position>(p,0xd0);s.actor=get<float>(p,0xc8);s.pitch=get<float>(p,0xc0);
    s.flags=get<U>(p,0x130);s.actions=get<U>(p,0x134);
    s.weapon=(s.actions>>1)&7;s.gun=(s.actions>>14)&15;
    s.vanilla=(s.flags&0x100)!=0;s.toggled=bit(p,0xe00,8);
    s.inCombat=bit(p,0xdff,2);s.gameDt=get<float>(addr<2703181>());
    s.threshold=get<float>(addr<466554>());
    const bool pace=unifiedSpeed(cfg)&&s.frame!=0;
    if(pace&&s.camera==8){
        if((cfg.recognizeSelfResidual||s.clock.timeTrace)&&verifiedTimer()){
            s.clock.scale=get<float>(base+0x2f4ba38);
            s.clock.realEngineDt=get<float>(addr<2703181>(),4);
        }
        if(!cfg.recognizeSelfResidual)s.clock.binding="disabled";
        else if(!verifiedDamping())s.clock.binding="damperUnverified";
        else if(get<unsigned char>(base+0x2f348e0)!=1)s.clock.binding="dampingOff";
        else{
            s.clock.dampen=get<float>(base+0x2f34790);
            s.clock.binding=!std::isfinite(s.clock.scale)?"timerUnverified":
                s.clock.dampen>0&&s.clock.dampen<=1?"verified":"invalidSetting";
        }
    }
    const auto cameraReason=cameraBlock(p);
    const bool adsShot=lowerGraphReady&&cfg.slide.selected()==SlideMode::WOFControlled&&s.gun>=4&&s.gun<=8;
    const bool adsZoom=pace&&(s.gun==6||adsShot)&&s.weapon==3&&cameraReason&&
        !std::strcmp(cameraReason,"zoomAnimationADS")&&!cameraBlock(p,true);
    // A release/shot can outlive the sighted gun state. Sampling this tail
    // must not grant a speed, AP or animation path when slide is disabled.
    const bool cameraTail=cameraReason&&!adsZoom&&cfg.cam7.cameraOn()&&!cfg.cam7.legacy&&
        cfg.cam7.adsComposition&&s.weapon==3&&s.gun>=4&&s.gun<=8&&
        !std::strcmp(cameraReason,"zoomAnimationADS")&&!cameraBlock(p,true);
    if(cameraReason&&!adsZoom&&!cameraTail){s.guard=cameraReason;s.stop=Stop::otherCamera;return;}
    if((cfg.csv&&cfg.cameraDiagnostics)||cfg.cam7.cameraOn())s.camSample=CameraProbe::read(cam,state);
    s.yaw=get<float>(state,0xf4);
    struct Quat{float w,x,y,z;};
    auto q=get<Quat>(state,0x28);
    if(std::abs(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z-1)<.01f)
        s.cameraPitch=std::asin(std::clamp(2*(q.y*q.z+q.w*q.x),-1.f,1.f));
    if(cameraTail){
        const auto gate=actorGate(s.flags,s.actions);
        if((s.stop=controlStop(c,p,s))!=Stop::ok)return;
        s.guard=cameraReason;s.stop=Stop::otherCamera;
        if(waterReady&&(gate.stop==Stop::ok||gate.stop==Stop::combat)&&
           !(get<U>(p,0x43c)&0x8a004000)&&get(get(p,0x300),8)&&
           invoke<2230520,int>(p+0x128)==0&&!invoke<2219437,bool>(p)&&invoke<2201189,float>(p)<=s.pos.z){
            auto& view=s.camSample;
            view.loaded=get(p,0xf0);if(view.loaded)view.root=get(view.loaded,8);
            view.manager=managerIdentity(s);
            view.detached=view.safeWeapon=view.root!=0;
        }
        return;
    }
    s.move=resolve(s.right,s.forward,s.yaw);
    if((s.stop=controlStop(c,p,s))!=Stop::ok)return;
    if(!std::isfinite(s.actor)||!std::isfinite(s.yaw)||!std::isfinite(s.pos.x)||!std::isfinite(s.pos.y)||
        !std::isfinite(s.pos.z)||!std::isfinite(s.right)||!std::isfinite(s.forward)){s.stop=Stop::invalid;return;}
    P middle=get(get(p,0x300),8);
    if(!middle||!get(middle,0x3e0)){s.guard="noController";s.stop=Stop::loading;return;}
    s.form=weapon(middle,&s.e4.weaponType);
    s.ground=invoke<2230520,int>(p+0x128)==0;
    P list=invoke<2189587,P>();
    if(!list||!get(list,8)){s.stop=Stop::invalid;return;}
    s.ap=value(p,get(list,8));
    if(!pace&&cfg.enabled&&(cfg.procedural.enabled||cfg.procedural.singleTest||cfg.procedural.diagnostics)){
        s.clock.loaded=get(p,0xf0);
        if(s.clock.loaded)s.clock.root=get(s.clock.loaded,8);
    }
    if(pace){
        captureGameplay(s,p,list);
        // An airborne capture has no gameplay speed grant. Read the *live*
        // identity only, so a jump can still retire its own private mask
        // after landing. Never borrow the last ground sample.
        if(!s.clock.loaded&&(cfg.slide.selected()==SlideMode::Diagnostic||
           (lowerGraphReady&&cfg.slide.selected()>=SlideMode::LowerBody&&!s.ground))){
            s.clock.loaded=get(p,0xf0);
            if(s.clock.loaded)s.clock.root=get(s.clock.loaded,8);
        }
    }
    // On release MOVT still participates in the engine's deceleration
    // vector, including when both the raw axes and Shift are zero. Ordinary
    // running can also leave a measurable post-write residual. Read live
    // MOVT here for both ends of the pair, never derive it from the residual.
    if(pace&&std::isfinite(s.clock.dampen)&&s.clock.root&&s.ground==1&&
       (slideMotion||((s.gun==6||s.sprint||s.run)&&s.move.dir!=None)))
        sampleMovementType(s,p);
    if(cfg.mode==Backend::E2)s.godMode=playerGodMode(p);
    // A stationary camera proof does not depend on an active slide layer.
    // Keep this fallback out of the speed and AP binding evidence.
    if(cfg.cam7.cameraOn()&&s.frame&&s.camera==8&&!s.clock.loaded){
        s.camSample.loaded=get(p,0xf0);
        if(s.camSample.loaded)s.camSample.root=get(s.camSample.loaded,8);
    }
    const auto gate=actorGate(s.flags,s.actions);
    // Separate receipt for a masked lower layer. This never sets permission
    // for sprint, inertia or ordinary ADS speed in an attack.
    if(pace&&lowerGraphReady&&cfg.slide.selected()>=SlideMode::LowerBody&&
       s.ground==1&&s.weapon==3&&waterReady&&
       (gate.stop==Stop::ok||(gate.stop==Stop::combat&&s.gun>=4&&s.gun<=8))&&
       !(get<U>(p,0x43c)&0x8a004000)&&!invoke<2219437,bool>(p)&&invoke<2201189,float>(p)<=s.pos.z)
        s.slide.safeGround=true;
    // Independent eligibility only. The sprint/animation guard below
    // continues to see the original stance and scope restrictions.
    // Zoom tail (including reload) may sample identity, never grant a new speed path.
    if(pace&&(!adsZoom||s.gun==6||s.gun==8)&&s.ground==1&&s.move.dir!=None&&waterReady&&
       (adsZoom||gate.stop!=Stop::ok||apBlocked(s,cfg.mode))&&
       paceActor(s.flags,s.actions)&&!(get<U>(p,0x43c)&0x8a004000)&&
       !invoke<2219437,bool>(p)&&invoke<2201189,float>(p)<=s.pos.z)s.speed.ready=true;
    // A combat-only stop can occur before armor and water checks. Use the
    // existing ground receipt or independently confirm them for presentation.
    if(cfg.cam7.cameraOn()&&!cfg.cam7.legacy&&s.weapon==3&&s.ground==1&&
       (s.gun>=4&&s.gun<=8)&&waterReady&&(gate.stop==Stop::ok||gate.stop==Stop::combat))
        s.camSample.safeWeapon=s.slide.safeGround||(!(get<U>(p,0x43c)&0x8a004000)&&
            !invoke<2219437,bool>(p)&&invoke<2201189,float>(p)<=s.pos.z);
    if(adsZoom&&s.camSample.safeWeapon)s.camSample.manager=managerIdentity(s);
    if(adsZoom){s.guard=cameraReason;s.stop=Stop::otherCamera;return;}
    if(cfg.procedural.directBoneWrite&&cfg.procedural.stage>0&&!cfg.procedural.singleTest&&
       gate.stop==Stop::combat&&s.gun>=6&&s.gun<=8&&s.weapon==3&&s.ground==1&&
       !(get<U>(p,0x43c)&0x8a004000)&&!invoke<2219437,bool>(p))s.isolatedPelvis=true;
    if(gate.stop!=Stop::ok){s.guard=gate.reason;s.stop=gate.stop;return;}
    if(get<U>(p,0x43c)&0x8a004000){s.guard="actorFlags";s.stop=Stop::actor;return;}
    if(invoke<2219437,bool>(p)){s.stop=Stop::armor;s.guard="powerArmor";return;}
    if(!s.ground){s.stop=Stop::air;s.guard="offGround";return;}
    if(b.combat){s.stop=Stop::combat;s.guard="combatInput";return;}
    if(apBlocked(s,cfg.mode)){
        s.stop=Stop::exhausted;s.guard=std::isfinite(s.ap)?"apEmpty":"apUnavailable";return;
    }
    if((b.opposedX||b.opposedY)&&(cfg.mode!=Backend::E2||s.move.dir==None)){
        s.stop=Stop::opposed;return;
    }
    if(waterReady&&(s.move.dir!=None||lowerGraphReady)){
        const float water=invoke<2201189,float>(p);
        if(water>s.pos.z){s.guard="inWater";s.stop=Stop::external;return;}
        if(pace&&water<=s.pos.z)s.speed.ready=true;
    }
    if(useEarly(cfg.mode)||cfg.mode==Backend::Observe)return;
    if(!(s.sprint||s.vanilla||s.toggled||(probe(cfg.mode)&&s.move.dir==B))||s.move.dir==None)return;
    alignas(16) float speeds[7][4]{};
    if(originalTable&&originalTable(p+0x128,P(&speeds))){
        s.cap=speeds[2][3];s.backCap=speeds[3][2];
    }
    if(probe(cfg.mode))return;
    if(!s.vanilla&&s.sprint&&cfg.mode!=Backend::Observe){
        if(!invoke<2229630,bool>(p)){s.stop=Stop::limited;return;}
        if(cfg.mode==Backend::Hybrid&&s.move.extended(cfg.backOnly))s.charge=cost(p,list,s.gameDt);
    }
}
#include "SlideIdle.inl"
// An unavailable legacy string binding is distinct from an attempted lookup
// with no observation. Keep the raw -1 in telemetry in both cases.
bool legacyGraphUnavailable(){return !graphReady;}
bool verifiedSlideProvider(){
    return slide_idle::ready && slide_idle::provider &&
        GetModuleHandleW(L"ZKFluidMovement.dll")==slide_idle::provider && lowerGraphReady;
}
static const char* slideContextBlock(const Snapshot& s,int* flags=nullptr){
    if(!lowerGraphReady||!s.slide.id||s.slide.mask!=1)return "noLowerLayer";
    if(!s.slide.providerVerified||!verifiedSlideProvider())return "slideProviderChanged";
    if(!s.slide.safeGround||s.ground!=1||s.camera!=8)return "unsafeGroundOrView";
    if(!s.clock.manager||managerIdentity(s)!=s.clock.manager||
       !s.player||get(addr<4798212>())!=s.player||!s.clock.root||get(s.player,0xf0)!=s.clock.loaded||
       get(s.clock.loaded,8)!=s.clock.root||s.cell!=get(s.player,0xb8)||!s.cell)return "slideIdentityChanged";
    if(cameraBlock(s.player,s.gun==6||s.gun==8||s.slide.adsTail))return "slideCameraChanged";
    // Read the same typed boolean from the live holder at the point of
    // ownership. Neither a missing key nor stale evidence grants a write.
    P drivenKey=graphNames.driven, maskKey=graphNames.slideState;
    bool driven=true,lower=false;
    if(!drivenKey||!maskKey||!invoke<2230539,bool>(s.player+0x48,&drivenKey,&driven)||
       !invoke<2230539,bool>(s.player+0x48,&maskKey,&lower))return "slideGraphUnknown";
    if(driven||!lower)return driven?"slideDrivenNow":"slideMaskChanged";
    if(invoke<2230520,int>(s.player+0x128)!=0)return "slideLeftGround";
    if(get<U>(s.player,0x134)!=s.actions||get<U>(s.player,0x130)!=s.flags)return "slideActionChanged";
    // Capture all checks at filter time, not the potentially stale input snapshot.
    const int blocked=(get<U>(s.player,0x43c)&0x8a004000?1:0)|(bit(s.player,0x131,1)?2:0)|
        (bit(s.player,0xe00,8)?4:0)|(bit(s.player,0xe00,32)?8:0)|(bit(s.player,0xe01,4)?16:0)|
        (bit(s.player,0xdfe,3)?32:0)|(bit(s.player,0xdfd,128)?64:0);
    if(flags)*flags=blocked;
    if(blocked)return "slideActorBlocked";
    const auto process=get(s.player,0x300),mid=process?get(process,8):0,high=process?get(process,0x10):0;
    if(!mid||!high||!get(mid,0x3e0))return "slideProcessMissing";
    if(get(mid,0x3b0)||get(mid,0x3c0))return "slideIdleOccupied";
    const P file=get(high,0x420);
    const auto kind=slide_idle::dynamicName(file);
    if(SlideStepWitness::matches(s.slide,file,kind,
         kind==SlideStepWitness::residual?slide_idle::clipFingerprint75(file):0)&&
       s.e4.driven==0&&!externalAnimation(s))return nullptr;
    return kind?"slideDynamicOccupied":nullptr;
}
// A previous exclusive write can be followed by a live attack. Re-check
// movement ownership, not the eligibility to start another sprint.
float settleSlide(Snapshot& s,float amount){
    if(!apReady||s.godMode!=0||!s.slide.reserve||!s.slide.lower||externalAnimation(s)||
        s.e4.driven!=0||s.e4.sync!=0||s.e4.sprinting!=0||slideContextBlock(s)||
        playerGodMode(s.player)!=0||invoke<2230520,int>(s.player+0x128)!=0)return 0;
    const auto list=invoke<2189587,P>();
    if(!list||!get(list,8)||get(s.player,0x58)!=addr<385483>()||
       !(value(s.player,get(list,8))>=s.ap&&s.ap>=amount))return 0;
    return spendChecked(s.player,amount,&s.e4,s.gun==6||s.gun==8);
}
const char* slideMovementBlock(Snapshot& s){
    __try{
        if(!s.slide.authorized)return "slideUnauthorized";
        if(auto reason=slideContextBlock(s,&s.slide.actorBlockFlags))return reason;
        if(s.slide.policy67>=1){
            const auto yaw=get<float>(s.player,0xc8);
            if(!std::isfinite(yaw))return s.slide.policy67>=2?"slideFilterYawUnknown":nullptr;
            s.slide.filterActor67a=yaw;
            if(s.slide.trace){
                s.slide.filterX67a=get<float>(s.player,0xd0);
                s.slide.filterY67a=get<float>(s.player,0xd4);
            }
        }
        return nullptr;
    }
    __except(EXCEPTION_EXECUTE_HANDLER){return "slideContextFault";}
}
#include "SlideAmmo.inl"
#include "WeaponDynamics.inl"
#include "PoseProbe.inl"
#include "BoneAccess.inl"
#include "MultiBone.inl"
}
