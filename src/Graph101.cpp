#include <windows.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>
#include "Graph101.h"

#ifdef WOF_GRAPH_FIXTURE
HANDLE fixtureOpen(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
#else
#define fixtureOpen CreateFileW
#endif
namespace wof::graph101 {
namespace fs=std::filesystem;
namespace {
#include "Graph101.inc"
using Bytes=std::vector<unsigned char>;
bool match(const Bytes& b,const char* hash){
    unsigned char h[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<PUCHAR>(b.data()),ULONG(b.size()),h,32))return false;
    constexpr char hex[]="0123456789abcdef";
    for(auto x:h)if(*hash++!=hex[x>>4]||*hash++!=hex[x&15])return false;
    return !*hash;
}
void ensure(bool ok,const wchar_t* msg){if(!ok)throw msg;}
Bytes read(const fs::path& p){
    std::ifstream in(p,std::ios::binary|std::ios::ate);
    auto n=in.tellg();
    if(n<=0||n>16000000)return {};
    Bytes b(static_cast<size_t>(n));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),n))return {};
    return b;
}
void checkSkeleton(const fs::path& data){
    constexpr auto bad=L"Fallout4 - Animations.ba2 또는 3인칭 스켈레톤이 지원 버전과 다릅니다.";
    ensure(!fs::exists(data/L"Meshes/Actors/Character/CharacterAssets/skeleton.hkx"),bad);
    std::ifstream f(data/L"Fallout4 - Animations.ba2",std::ios::binary);
    auto take=[&]<class T>(T& x){ensure(bool(f.read(reinterpret_cast<char*>(&x),sizeof x)),bad);};
    unsigned magic,v,type,n;
    uint64_t idx;
    take(magic);take(v);take(type);take(n);take(idx);
    ensure(magic==0x58445442&&v==1&&type==0x4c524e47&&n<2000000&&idx<INT64_MAX,bad);
    f.seekg(idx);
    for(unsigned i=0;i<n;++i){
        unsigned short len;take(len);
        char name[512]{};
        if(len>=sizeof name){f.seekg(len,std::ios::cur);continue;}
        ensure(bool(f.read(name,len)),bad);
        std::replace(name,name+len,'\\','/');
        if(_stricmp(name,"meshes/actors/character/characterassets/skeleton.hkx"))continue;
        f.seekg(40+36*i);
        uint64_t off;unsigned packed,size;take(off);take(packed);take(size);
        ensure(size==43296&&packed<=2*size&&off<INT64_MAX,bad);
        f.seekg(off);
        Bytes blob(packed?packed:size);
        ensure(bool(f.read(reinterpret_cast<char*>(blob.data()),blob.size()))&&match(blob,skeletonHash),bad);
        return;
    }
    throw bad;
}
struct Recipe{
    const wchar_t* name;const char* from;const char* to;
    const unsigned* code;size_t length,size;
};
constexpr Recipe recipes[]={
    {L"RaiderRootBehavior.hkx","893d2261dae7126fbf122b529757af53256ef2e73be35029f541ade7ea130729",
    "5c481ddcbca4bf3b30778df49cf11de8f0792f239905f2809168f3462a577d55",rootDelta,std::size(rootDelta),262336},
    {L"WeaponBehavior.hkx","7e1754a723cfe48f642e491dd0f26e2c997deae2ddf55170eadb1d9e0b1ea35e",
    "545e4ed9cb46f7b9f52841ba9cda3e66ca119e37fff33dc73ed0c4c7e0b19383",weaponDelta,std::size(weaponDelta),1210560}
};
void build(const Recipe& r,const Bytes& src,const fs::path& path){
    constexpr auto bad=L"WOF 그래프 생성 또는 캐시 검증 실패. HF2 폴더 쓰기 권한과 디스크 공간을 확인하세요.";
    Bytes out;
    out.reserve(r.size);
    for(size_t i=0;i<r.length;i+=2){
        size_t bytes=size_t(r.code[i])*4,offset=size_t(r.code[i+1])*4;
        if(bytes){
            ensure(offset+bytes<=src.size(),bad);
            out.insert(out.end(),src.data()+offset,src.data()+offset+bytes);
        }else{
            auto ptr=reinterpret_cast<const unsigned char*>(r.code+i+1);
            out.insert(out.end(),ptr,ptr+4);
        }
    }
    ensure(out.size()==r.size&&match(out,r.to),bad);
    auto temp=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    ensure(h!=INVALID_HANDLE_VALUE,bad);
    DWORD wrote{};
    bool ok=WriteFile(h,out.data(),DWORD(out.size()),&wrote,nullptr)&&wrote==out.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(!ok||!match(read(temp),r.to)||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.c_str());throw bad;
    }
}
}
const wchar_t* prepare(const fs::path& data,unsigned& built)noexcept{
    built=0;
    try{
        const auto plugins=data/L"F4SE/Plugins";
        ensure(match(read(plugins/L"MWB.dll"),"0af5d001731502b2b39b7fa0cb1952143d8e96502e6b5ddb32f0bcfcaf96340a"),
            L"Modern Weapon Behavior 3.1.0 DLL이 없거나 버전이 다릅니다.");
        ensure(match(read(plugins/L"ZKFluidMovement.dll"),"f5dcb21a7270f277e95d63f0a5489fe028296b10cc9d204857a0967692555e9a")&&
            match(read(data/L"Meshes/Actors/Character/Animations/ZKFluidMovement/Slide.hkx"),"2ea316b0280acbb69773f0de1607f2d6c549e7d2e45303821d5b99847fb50938"),
            L"ZK's Fluid Movement 1.4.0 DLL 또는 Slide.hkx가 없거나 버전이 다릅니다.");
        ensure(match(read(plugins/L"MWB/WOF5Slide.json"),"c74c81f7bca153683ad9d178c4b7d3f01a645fa99245127eff56b668500e80c2"),
            L"WOF5Slide.json을 찾지 못했거나 파일이 다릅니다. WOF 설치를 확인하세요.");
        const fs::path key=LR"(Meshes\Actors\Character\Behaviors)";
        constexpr auto layout=L"MO2에서 WOF HF2와 MWB를 별도 모드로 설치하고 WOF가 우선하도록 배치하세요.";
        auto physical=[&](const fs::path& path){
            HANDLE h=fixtureOpen(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                 nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            ensure(h!=INVALID_HANDLE_VALUE,layout);
            wchar_t buf[2048];
            DWORD size=GetFinalPathNameByHandleW(h,buf,2048,FILE_NAME_NORMALIZED);
            CloseHandle(h);
            ensure(size&&size<2048,layout);
            return fs::path(buf);
        };
        auto root=[&](const wchar_t* file){
            auto dir=physical(plugins/file).parent_path();
            ensure(!_wcsicmp(dir.filename().c_str(),L"Plugins")&&
                   !_wcsicmp(dir.parent_path().filename().c_str(),L"F4SE"),layout);
            return dir.parent_path().parent_path();
        };
        auto home=root(L"WOF-HF2.txt"),mwb=root(L"MWB.dll");
        ensure(!fs::equivalent(home,data)&&!fs::equivalent(home,mwb)&&
               fs::equivalent(home,root(L"WastelandOmnimovement.dll"))&&
               read(home/LR"(F4SE\Plugins\WOF-HF2.txt)")==Bytes{'W','O','F','-','H','F','2'},layout);
        auto out=home/key;
        Bytes original[2];
        bool exists[2]{};
        constexpr auto broken=L"HF2 그래프가 손상됐습니다. 게임 종료 후 HF2 모드만 새 폴더에 다시 설치하세요.";
        constexpr auto conflict=L"그래프 충돌입니다. 이전 Local Graph를 끄고 WOF가 MWB보다 우선하도록 배치한 뒤 MO2를 재시작하세요.";
        auto dir=home;
        for(auto& part:key){
            dir/=part;
            if(!fs::exists(dir))fs::create_directory(dir);
            auto flags=GetFileAttributesW(dir.c_str());
            ensure(flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&!(flags&FILE_ATTRIBUTE_REPARSE_POINT),layout);
        }
        for(int i=0;i<2;i++){
            const auto& r=recipes[i];
            auto path=out/r.name;
            original[i]=read(mwb/key/r.name);
            ensure(match(original[i],r.from),L"MWB 3.1.0 원본 그래프 버전을 확인하세요.");
            exists[i]=fs::exists(path);
            if(exists[i])ensure(match(read(path),r.to),broken);
            auto visible=data/key/r.name;
            ensure(match(read(visible),exists[i]?r.to:r.from)&&
                   fs::equivalent(physical(visible),exists[i]?path:mwb/key/r.name),conflict);
        }
        checkSkeleton(data);
        for(int i=0;i<2;i++)if(!exists[i]){
            const auto& r=recipes[i];
            build(r,original[i],out/r.name);
            ++built;
        }
        return nullptr;
    }catch(const wchar_t* e){return e;}catch(...){return L"그래프 준비 실패. HF2 설치 경로와 쓰기 권한을 확인하세요.";}
}
bool start(unsigned& built)noexcept{
    const wchar_t* error=L"Fallout 4 설치 폴더를 확인하세요.";
    try{
        wchar_t exe[2048];
        auto n=GetModuleFileNameW(nullptr,exe,2048);
        if(n&&n<2048)error=prepare(fs::path(exe).parent_path()/L"Data",built);
    }catch(...){}
    if(error||built)MessageBoxW(nullptr,error?error:
        L"WOF 그래프 생성 완료. 세이브를 열지 말고 게임을 종료한 뒤 MO2를 다시 시작하고 F4SE를 실행하세요.",
        L"WOF 1.0.1 HF2",MB_OK|(error?MB_ICONWARNING:MB_ICONINFORMATION));
    return !error;
}
}
