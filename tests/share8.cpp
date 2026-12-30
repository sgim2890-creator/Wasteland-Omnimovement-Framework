#include "Share8.h"
#include "ExternalCamera8.h"
#include <fstream>
#include <iostream>
#include <string>
#include <array>
#include <filesystem>
#include <windows.h>

namespace fs=std::filesystem;
using namespace wof::share;
struct F { const char* key;int group;double min,max,author,stock; };
constexpr F table[]{
#include "ShareFields.inc"
};
#define TEST(x) do{if(!(x)){std::cerr<<"test "<<__LINE__<<" "<<#x<<"\n";return 1;}}while(0)
int wmain(int argc,wchar_t** argv){
    TEST(argc==3);
    auto root=fs::temp_directory_path()/(L"WOF-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    auto ini=fs::absolute(argv[1]);
    setup(ini.c_str(),L"",root.c_str());
    using Bank=std::array<float,std::size(table)>;
    Bank a{},b{},now{};
    for(size_t i=0;i<a.size();++i){
        a[i]=float(table[i].author);b[i]=float(table[i].stock);
    }
    now=b;
    auto start=[&](int op,int group=0,int slot=1){
        int tx=begin(op+100,slot,group);
        if(!tx)return 0;
        for(size_t i=0;i<now.size();++i)
            if(!put(tx,table[i].key,now[i]))return 0;
        return tx;
    };
    auto apply=[&](int tx){
        for(size_t i=0;i<now.size();++i){
            if(read(-tx,table[i].key)!=now[i])return false;
            now[i]=read(tx,table[i].key);
            if(!check(tx,table[i].key,now[i]))return false;
        }
        return std::string(end(tx,true)).starts_with("MCM verified");
    };
    auto t=start(1);
    TEST(t&&busy()&&!begin(2,1,0));
    TEST(prepare(t)==1&&apply(t)&&now==a&&!busy());
    TEST(std::string(end(start(0),true)).find("Invalid")!=std::string::npos);
    t=start(13);TEST(!prepare(t)&&std::string(end(t,true)).find("rtg")!=std::string::npos);
    t=start(8);TEST(prepare(t)==1&&apply(t)&&now==b);
    t=start(2);TEST(name(t,"여행자의 설정","설명","테스터"));
    TEST(!prepare(t)&&std::string(end(t,true)).starts_with("Saved"));
    TEST(std::string(list(100)).find("여행자의")!=std::string::npos);
    t=start(7);TEST(!prepare(t)&&std::string(end(t,true)).starts_with("Exported"));
    t=start(5);TEST(!prepare(t)&&std::string(end(t,true)).starts_with("Copied"));
    t=start(6,0,2);TEST(!prepare(t)&&std::string(end(t,true)).starts_with("Deleted"));
    TEST(!fs::exists(root/L"User/Slot2.json")&&fs::exists(root/L"Backup/Deleted.json"));
    for(int cat=1;cat<=9;++cat){
        now=b;
        // Change one ordinary control in otherwise identical groups.
        for(size_t i=0;i<now.size();++i){
            std::string k=table[i].key;
            if(k=="iAccelerationMs"||k=="fStartGain"||k=="iCam7BaseHeight"||k=="iCam7MassTurn"||k=="iCam7ADSIn")
                now[i]=float(table[i].max);
        }
        const auto before=now;t=start(1,cat);TEST(t);
        if(prepare(t)){TEST(apply(t));}else TEST(std::string(end(t,true)).find("Changed settings 0")!=std::string::npos);
        for(size_t i=0;i<now.size();++i)TEST(now[i]==(cat==table[i].group?a[i]:before[i]));
    }
    now=a;t=start(3);TEST(prepare(t)&&apply(t)&&now==b);
    t=start(1);TEST(prepare(t)&&!check(t,table[0].key,900));
    for(size_t i=0;i<now.size();++i)TEST(read(-t,table[i].key)==now[i]);
    TEST(std::string(end(t,false)).starts_with("Failed"));
    auto foreign=root/L"Community/한글.json";
    fs::copy_file(argv[2],foreign);
    t=start(12);TEST(!prepare(t)&&std::string(end(t,true)).find("rtg")!=std::string::npos);
    t=start(4);TEST(prepare(t)&&apply(t)&&now==a);
    for(std::string s:{"{","[]",R"({"schemaVersion":1,"presetName":"bad","ads":{"iCam7ADSIn":10000}})",
            R"({"schemaVersion":1,"presetName":"x","gunplayCamera":{"iCam7GunBack":1,"iCam7GunBack":2}})",
            R"({"schemaVersion":1,"presetName":"bad","movement":{"iSlideKey":32}})",
            R"({"schemaVersion":9,"presetName":"x","movement":{"iSprint":600}})",
            R"({"schemaVersion":1,"presetName":"x","movement":{"iSprintBufferMs":157}})",
            R"({"schemaVersion":1,"presetName":"x","ads":{"iSprint":520}})"}){
        std::ofstream(foreign)<<s;
        t=start(4);TEST(!prepare(t)&&std::string(end(t,true)).starts_with("Failed"));
    }
    std::ofstream(foreign)<<R"({"schemaVersion":0,"presetName":"테스트","settings":{"iCam7ShotImpulse":135}})";
    t=start(4);TEST(prepare(t)&&apply(t));
    for(size_t i=0;i<now.size();++i)TEST(now[i]==(!strcmp(table[i].key,"iCam7ShotImpulse")?135.f:a[i]));
    t=start(2);TEST(!name(t,"..\\file","",""));end(t,false);
    for(int i=0;i<100;++i){
        t=start(i%2?9:1);TEST(t&&prepare(t)&&apply(t)&&now==(i%2?b:a));
    }
    wof::CameraYield8 y;
    TEST(!y.request(0,0)&&!y.request(0,5001));
    auto k=y.request(1.,250);TEST(k&&!y.confirmed&&!y.request(1.1,200));
    y.publish(k,true);TEST(!y.confirmed);
    y.publish(k,false);TEST(y.confirmed==k);
    TEST(!y.sample(1.25)&&!y.confirmed);
    auto v=y.request(2.,400);TEST(v!=k&&!y.release(k,2.1));
    y.invalidate();TEST(!y.release(v,2.2));
    for(auto& dir:fs::directory_iterator(root)){
        for(auto& f:fs::directory_iterator(dir))fs::remove(f.path());
        fs::remove(dir.path());
    }
    fs::remove(root);
    std::cout<<"PASS RC1 MCM shared fields "<<now.size()<<", all 9 groups, rollback, migration, Unicode, 100 switches, camera TTL\n";
}
