#include <windows.h>
#include "Graph101.h"
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
#define CHECK(x) if(!(x)){std::cerr<<"failed line "<<__LINE__<<"\n";return 1;}
static fs::path data,home,base,behavior;
static bool remounted;
// Emulate MO2 routing for read handles only. All output uses real filesystem calls.
HANDLE fixtureOpen(LPCWSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE tpl){
    fs::path key=fs::path(path).lexically_relative(data);
    auto root=key.filename()=="MWB.dll"||(key.parent_path()==behavior&&!remounted)?base:home;
    return CreateFileW((root/key).c_str(),access,share,sa,disp,flags,tpl);
}
int wmain(int argc,wchar_t** argv){
    if(argc!=5)return 2;
    auto temp=fs::temp_directory_path()/(L"WOF-HF2-"+std::to_wstring(GetCurrentProcessId()));
    CHECK(fs::create_directory(temp))
    struct Cleanup{fs::path p;~Cleanup(){fs::remove_all(p);}} cleanup{temp};
    data=temp/"Data";home=temp/"HF2";base=temp/"MWB";fs::path mwb=argv[1],zk=argv[2],game=argv[3],expected=argv[4];
    behavior=fs::path("Meshes/Actors/Character/Behaviors");
    auto plugins=fs::path("F4SE/Plugins");
    auto names={"RaiderRootBehavior.hkx","WeaponBehavior.hkx"};
    auto mount=[&](fs::path from,fs::path key){
        fs::create_directories((data/key).parent_path());
        fs::copy_file(from/key,data/key,fs::copy_options::overwrite_existing);
    };
    unsigned built;
    auto check=[&](){return wof::graph101::prepare(data,built);};
    CHECK(check())
    fs::create_directories(base/plugins);
    fs::create_directories(base/behavior);
    fs::copy_file(mwb/plugins/"MWB.dll",base/plugins/"MWB.dll");
    mount(base,plugins/"MWB.dll");
    CHECK(check())
    mount(zk,plugins/"ZKFluidMovement.dll");
    mount(zk,"Meshes/Actors/Character/Animations/ZKFluidMovement/Slide.hkx");
    fs::create_directories(home/plugins/"MWB");
    fs::copy_file("config/WOF5Slide.json",home/plugins/"MWB/WOF5Slide.json");
    fs::copy_file("build/Release/WastelandOmnimovement.dll",home/plugins/"WastelandOmnimovement.dll");
    std::ofstream(home/plugins/"WOF-HF2.txt")<<"WOF-HF2";
    for(auto n:{"WastelandOmnimovement.dll","WOF-HF2.txt","MWB/WOF5Slide.json"})mount(home,plugins/n);
    for(auto n:names){
        fs::copy_file(mwb/behavior/n,base/behavior/n);
        mount(base,behavior/n);
    }
    CHECK(check()&&!built)
    mount(game/"Data","Fallout4 - Animations.ba2");
    auto error=check();
    if(error)std::wcerr<<error<<"\n";
    CHECK(!error&&built==2)
    CHECK(check()&&!built) // stale view before remount
    for(auto n:names){
        const auto key=behavior/n;
        std::ifstream a(home/key,std::ios::binary),b(expected/key,std::ios::binary);
        CHECK(a&&b&&std::equal(std::istreambuf_iterator<char>(a),{},std::istreambuf_iterator<char>(b),{}))
        mount(home,key);
    }
    remounted=true;
    CHECK(!check()&&!built)
    std::ofstream(base/behavior/"WeaponBehavior.hkx")<<"bad";
    CHECK(check()&&!built)
    fs::copy_file(mwb/behavior/"WeaponBehavior.hkx",base/behavior/"WeaponBehavior.hkx",fs::copy_options::overwrite_existing);
    std::ofstream(home/behavior/"WeaponBehavior.hkx")<<"bad";
    CHECK(check()&&!built&&fs::file_size(home/behavior/"WeaponBehavior.hkx")==3)
    std::ofstream(base/plugins/"MWB.dll")<<"bad";
    mount(base,plugins/"MWB.dll");
    CHECK(check()&&!built)
    std::cout<<"PASS cold 2, hashes, stale view, remount 0, damaged inputs and output\n";
}
