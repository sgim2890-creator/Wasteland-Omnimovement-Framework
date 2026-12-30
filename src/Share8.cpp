#include "Share8.h"
#include "SettingsManager.h"
#include <shlobj.h>
#include <atomic>
#include <array>
#include <bitset>
#include <filesystem>
#include <mutex>
#include <set>
#include <fstream>
#include <charconv>
#include "../third_party/json.hpp"

namespace wof::share {
namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
struct Field {const char* key;int group;double min,max,author,stock;};
constexpr Field fields[]{
#include "ShareFields.inc"
};
constexpr const char* groups[]={"","movement","inertia","sliding","bodyMotion","cameraComposition","cameraDynamics","gunplayCamera","ads","weaponMass"};
constexpr size_t count=std::size(fields);
using Values=std::array<float,count>;
constexpr size_t limit=96*1024;
void require(bool ok){if(!ok)throw std::invalid_argument("preset");}
size_t index(std::string_view key){
    for(size_t i=0;i<count;++i)if(key==fields[i].key)return i;
    return count;
}
bool valid(size_t i,double x){
    if(i==count||!std::isfinite(x))return false;
    auto& f=fields[i];
    return (x>=f.min&&x<=f.max||x==double(float(f.min))||x==double(float(f.max)))&&
        (*f.key=='f'||x==std::trunc(x));
}
bool metadata(const std::string& s,size_t n,bool multiline=false){
    if(s.size()>n||s.find_first_of("\\/:<>")!=s.npos)return false;
    for(unsigned char c:s)if((c<32&&!(multiline&&c==10))||c==127)return false;
    return s.empty()||MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)>0;
}
std::string number(float v){
    char out[64];auto r=std::to_chars(out,out+64,v,std::chars_format::general);
    require(r.ec==std::errc{});return {out,r.ptr};
}
std::string slotName(int n){return "Slot"+std::to_string(n);}
struct Preset {
    std::string title,desc,author;
    Values values{};
    std::bitset<count> known{};
    void validate() const {
        require(!title.empty()&&metadata(title,96)&&metadata(desc,320,true)&&metadata(author,96));
        require(known.any());
        for(size_t i=0;i<count;++i)if(known[i])require(valid(i,values[i]));
    }
    std::string dump()const{
        validate();
        J j={{"schemaVersion",1},{"modVersion","1.0.0"},{"presetName",title},{"author",author},{"description",desc}};
        for(size_t i=0;i<count;++i)if(known[i]){
            const auto& f=fields[i];
            j[groups[f.group]][f.key]=J::parse(number(values[i]));
        }
        return j.dump(2)+"\n";
    }
};
Preset parse(const std::string& str){
    require(str.size()<=limit);
    std::array<std::set<std::string>,5> keys;
    auto root=J::parse(str,[&](int d,J::parse_event_t e,J& x){
        require(d>=0&&d<4&&e!=J::parse_event_t::array_start);
        if(e==J::parse_event_t::object_start)keys[size_t(d+1)].clear();
        if(e==J::parse_event_t::key)require(keys[size_t(d)].insert(x.get<std::string>()).second);
        return true;
    });
    const auto& ver=root.at("schemaVersion");
    require(ver.is_number_integer()&&(ver==1||ver==0));
    Preset r;
    r.title=root.at("presetName").get<std::string>();
    r.author=root.value("author","");r.desc=root.value("description","");
    require(metadata(root.value("modVersion",""),32));
    for(auto& [g,map]:root.items()){
        if(g=="schemaVersion"||g=="modVersion"||g=="presetName"||g=="author"||g=="description")continue;
        require(map.is_object());
        const bool legacy=ver==0&&g=="settings";
        for(auto& [key,x]:map.items()){
            auto i=index(key);
            require(i<count&&(legacy||g==groups[fields[i].group])&&!r.known[i]&&x.is_number());
            const auto v=x.get<double>();require(valid(i,v));
            r.values[i]=float(v);r.known.set(i);
        }
    }
    r.validate();return r;
}
struct State {
    int id{},op{},slot{},cat{};
    bool en{},ready{},failed{};
    Preset old;
    Values next{};
    std::bitset<count> verified{};
    std::string text;
};
std::mutex guard;
State state;
std::atomic<ULONGLONG> until{};
int serial{};
fs::path docs,data,plugin,user;
thread_local std::string reply;
void directory(const fs::path& dir){
    if(!fs::exists(dir))fs::create_directories(dir);
    require(fs::is_directory(dir)&&!(GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT));
}
void verifyPath(const fs::path& path){
    auto a=GetFileAttributesW(path.c_str());
    require(a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)));
}
std::string bytes(const fs::path& p){
    verifyPath(p);
    std::ifstream in(p,std::ios::binary);
    require(in.good());
    std::string buf(limit+1,'\0');in.read(buf.data(),buf.size());
    require(in.eof()&&!in.bad()&&in.gcount()>0&&in.gcount()<=limit);
    buf.resize(size_t(in.gcount()));return buf;
}
// Only internally generated names reach the writer, never a JSON value.
void atomicFile(const fs::path& p,const std::string& contents,bool replace=true){
    directory(p.parent_path());
    const auto tmp=p.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(serial)+L".tmp";
    HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(h!=INVALID_HANDLE_VALUE);
    DWORD wrote=0;
    const bool ok=WriteFile(h,contents.data(),DWORD(contents.size()),&wrote,nullptr)&&wrote==contents.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    try{
        require(ok&&bytes(tmp)==contents);
        if(fs::exists(p))verifyPath(p);
        require(MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0)));
    }catch(...){DeleteFileW(tmp.c_str());throw;}
}
void save(const fs::path& p,const Preset& r,bool replace=true){
    auto encoded=r.dump();
    auto again=parse(encoded);
    require(again.known==r.known&&again.values==r.values&&again.title==r.title);
    atomicFile(p,encoded,replace);
}
fs::path personal(int n){return docs/L"User"/(slotName(n)+".json");}
fs::path backup(){return docs/L"Backup"/"Previous.json";}
std::vector<fs::path> scan(){
    std::vector<fs::path> files;
    for(auto dir:{docs/L"Community",data/L"Community"}){
        if(!fs::exists(dir))continue;
        require(!(GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT));
        for(auto& x:fs::directory_iterator(dir)){
            if(_wcsicmp(x.path().extension().c_str(),L".json")||!x.is_regular_file())continue;
            require(files.size()<512);files.push_back(x.path());
        }
    }
    std::sort(files.begin(),files.end(),[](auto& a,auto& b){
        if(a.filename()==b.filename())return a<b;
        return a.filename()<b.filename();
    });
    return files;
}
// Validate cross-setting constraints with the actual DLL reader before any MCM setter.
void validateOverlay(const Values& vs){
    std::string ini="[WOF]\r\n";
    for(size_t i=0;i<count;++i){
        require(valid(i,vs[i]));
        ini+=fields[i].key;ini+="=";ini+=number(vs[i]);ini+="\r\n";
    }
    auto path=docs/L"Backup"/(L".validate-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(serial)+L".ini");
    atomicFile(path,ini,false);
    auto candidate=readSettings(plugin.c_str());
    candidate.mcm=true;
    SettingsManager::overlay(candidate,plugin.c_str(),path.c_str());
    DeleteFileW(path.c_str());
    require(candidate.iniFound&&!candidate.errors);
}
Preset builtIn(bool original){
    Preset r;r.title=original?"Defaults":"Author's Preset";r.author="rtg";
    for(size_t i=0;i<count;++i)r.values[i]=float(original?fields[i].stock:fields[i].author);
    r.known.set();return r;
}
bool live(int id){
    if(id<=0||state.id!=id)return false;
    const auto now=GetTickCount64();
    if(now>=until.load())return false;
    until=now+120000; // inactivity, not total duration of a 312-setting VM batch
    return true;
}
std::string msg(const char* kr,const char* en){return state.en?en:kr;}
std::string preview(const State& t){
    std::string text;
    unsigned changes=0;
    auto line=[&](size_t i){
        if(t.old.values[i]==t.next[i])return;
        if(++changes<=9)text+=std::string(fields[i].key)+"  "+number(t.old.values[i])+" -> "+number(t.next[i])+"\n";
    };
    std::bitset<count> shown;
    for(auto k:{"iSprint","iBodyMode63","iLabGlobal","iSlidePreset","fSlideTargetMeters","iCam7Composition","iCam7Look74","iCam7ShotImpulse","iCam7GunPreset","iCam7ADSIn"}){
        const auto i=index(k);if(i<count){line(i);shown.set(i);}
    }
    for(size_t i=0;i<count;++i)if(!shown[i])line(i);
    return msg("변경 항목 ","Changed settings ")+std::to_string(changes)+"\n"+text;
}
}

void setup(const wchar_t* p,const wchar_t* profile,const wchar_t* d){
    std::lock_guard lock(guard);
    wchar_t home[MAX_PATH]{};
    if(!d&&SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,home)!=S_OK)return;
    plugin=p;user=profile;data=plugin.parent_path()/L"WOF"/L"Presets";
    docs=d?fs::path(d):fs::path(home)/L"My Games/Fallout4/F4SE/WOF/Presets";
    try{directory(docs);directory(docs/L"Community");}catch(...){docs.clear();}
}
bool busy()noexcept{return GetTickCount64()<until.load();}
static std::atomic_bool awaitProfile{};
bool pendingApply()noexcept{return awaitProfile.load();}
void acceptProfile()noexcept{awaitProfile=false;}
void reset()noexcept{until=0;acceptProfile();}
int begin(int op,int slot,int cat)noexcept{
    std::lock_guard lock(guard);
    if(busy()||docs.empty())return 0;
    state={};state.en=op>=100;
    if(state.en)op-=100;
    if(op<1||op>13||cat<0||cat>9)return 0;
    if(slot<1||slot>10){
        if((op>=2&&op<=7)||op==11||op==12)return 0;
        slot=1;
    }
    if(serial>=2000000000)serial=0;
    state.id=++serial;state.slot=slot;state.cat=cat;state.op=op;
    until=GetTickCount64()+120000;
    return serial;
}
bool put(int id,const char* key,float value)noexcept{
    std::lock_guard lock(guard);
    if(!key||!live(id)||state.ready)return false;
    auto i=index(key);
    if(!valid(i,value)||state.old.known[i])return false;
    state.old.values[i]=value;state.old.known.set(i);
    return true;
}
bool name(int id,const char* n,const char* d,const char* a)noexcept{
    std::lock_guard lock(guard);
    if(!live(id)||state.ready)return false;
    try{
        auto& r=state.old;
        r.title=n?n:"";r.desc=d?d:"";r.author=a?a:"";
        return metadata(r.title,96)&&metadata(r.desc,320)&&metadata(r.author,96);
    }catch(...){return false;}
}
int prepare(int id)noexcept{
    std::lock_guard lock(guard);
    auto& t=state;
    if(!live(id)||t.ready||!t.text.empty()||t.failed)return 0;
    try{
        require(t.old.known.all());
        directory(docs);
        if(t.old.title.empty())t.old.title=slotName(t.slot);
        if(t.old.author.empty())t.old.author="Player";
        t.old.validate();
        auto path=personal(t.slot);
        const int op=t.op;
        if(op==13){
            bool same=t.old.values==builtIn(false).values;
            t.text=same?msg("제작자 설정 · rtg","Author's Preset · rtg"):msg("사용자 설정","Custom");
            return 0;
        }
        if(op==2||op==7){
            validateOverlay(t.old.values);
            if(op==7)path=docs/L"Export"/path.filename();
            save(path,t.old);
            t.text=(op==7?msg("내보내기 완료 ","Exported "):msg("저장 완료 ","Saved "))+path.filename().string();
            return 0;
        }
        if(op==5||op==6){
            auto r=parse(bytes(path));
            if(op==6){
                save(docs/L"Backup"/"Deleted.json",r);
                require(DeleteFileW(path.c_str())!=0);
                t.text=msg("삭제 완료. 백업은 Deleted.json에 있습니다.","Deleted. Backup in Deleted.json.");
            }else{
                int n=1;while(n<=10&&fs::exists(personal(n)))++n;
                require(n<=10);
                r.title=slotName(n)+" (copy)";save(personal(n),r,false);
                t.text=msg("복제 완료 ","Copied to ")+slotName(n);
            }
            return 0;
        }
        Preset r;
        switch(op){
        case 1:case 10:r=builtIn(false);break;
        case 9:r=builtIn(true);break;
        case 8:r=parse(bytes(backup()));break;
        case 3:case 11:r=parse(bytes(path));break;
        case 4:case 12:{
            auto files=scan();require(size_t(t.slot)<=files.size());
            r=parse(bytes(files[size_t(t.slot-1)]));break;
        }
        default:require(false);
        }
        t.next=t.old.values;
        const int cat=op==8?0:t.cat;
        for(size_t i=0;i<count;++i)
            if(r.known[i]&&(!cat||fields[i].group==cat))t.next[i]=r.values[i];
        validateOverlay(t.next);
        if(op>=10||t.old.values==t.next){
            t.text=r.title+"  "+r.author+"\n"+preview(t);
            if(!r.desc.empty())t.text+="\n"+r.desc;
            return 0;
        }
        save(backup(),t.old);
        t.ready=true;
        return 1;
    }catch(...){t.failed=true;return 0;}
}
float read(int id,const char* key)noexcept{
    std::lock_guard lock(guard);
    // Only the same unfinished writer may roll back after a long VM pause.
    if(key&&id!=INT_MIN&&state.ready&&
       (live(std::abs(id))||(id<0&&until.load()&&state.id==-id))){
        auto i=index(key);
        if(i<count)return id>0?state.next[i]:state.old.values[i];
    }
    return -999999.f;
}
bool check(int id,const char* key,float value)noexcept{
    std::lock_guard lock(guard);
    if(!key||!live(id)||!state.ready)return false;
    auto i=index(key);
    if(i>=count||!valid(i,value)||std::abs(value-state.next[i])>.000001f){
        state.failed=true;return false;
    }
    state.verified.set(i);return true;
}
const char* end(int id,bool ok)noexcept{
    std::lock_guard lock(guard);
    if(!live(id))return "WOF - Invalid transaction";
    if(ok&&state.ready&&!state.failed&&state.verified.all())awaitProfile=true;
    until=0;
    try{
        if(state.failed||!ok||(state.ready&&!state.verified.all()))
            reply=msg("적용 실패. 입력 범위, 파일, 여유 슬롯과 백업을 확인하세요.","Failed. Check values, file, available slots and backup.");
        else if(state.ready)reply=msg("MCM 확인 완료. 안전한 이동 전환 시 적용합니다.","MCM verified. Runtime updates at a safe transition.");
        else reply=state.text;
        return reply.c_str();
    }catch(...){return "WOF - Transaction ended";}
}
const char* list(int page)noexcept{
    std::lock_guard lock(guard);
    try{
        require(!docs.empty());
        const bool community=(page%100)==1;
        const bool en=page>=100;
        auto files=community?scan():std::vector<fs::path>{};
        reply=community?"Community\n":"User\n";
        for(int n=1;n<=10;++n){
            if(community&&size_t(n)>files.size())break;
            reply+=std::to_string(n)+". ";
            try{
                auto p=community?files[size_t(n-1)]:personal(n);
                if(!fs::exists(p))reply+=en?"Empty":"비어 있음";
                else{
                    auto r=parse(bytes(p));
                    reply+=r.title+" ("+r.author+")";
                }
            }catch(...){reply+=en?"Invalid file":"잘못된 파일";}
            reply+="\n";
        }
        if(files.size()>10)reply+=en?"First 10 files shown.":"앞 10개 파일만 표시됩니다.";
        return reply.c_str();
    }catch(...){return "WOF - Unavailable";}
}
}
