// Synthetic, isolated output only. Never invoke Recorder::open() on a real game directory.
#include "Recorder.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace wof {
struct RecorderFixture {
    static bool start(Recorder& recorder, const fs::path& directory,Backend mode=Backend::Hybrid) {
        Settings cfg;
        cfg.csv = true;cfg.mode=mode;cfg.hud=probe(mode);
        return recorder.openFiles(cfg, directory.c_str());
    }
};
}

namespace {
std::string hudText;
void hudSample(const char* text){hudText=text;}
std::vector<std::string> fields(const std::string& row) {
    std::istringstream stream(row);
    std::vector<std::string> out;
    for (std::string value; std::getline(stream,value,',');) out.push_back(value);
    return out;
}

int test(const fs::path& directory) {
    using namespace wof;
    {
        Recorder recorder;
        if (!RecorderFixture::start(recorder,directory)) return 1;
        auto& batch=recorder.beginPose();
        for(int j=0;j<18;++j)batch.log("E62Channel test=%d value=%.5f",j,1.25);
        if(batch.dropped||!batch.used)return 80;
        const auto start=batch.used+batch.prefixSize;
        batch.log("frame=%llu gen=%u signed=%d id=%08X name=%s x=%.5f y=%.7f",4294967399ull,25u,-2,0xFF0E1u,"Neck",-2.5,0.125);
        if(std::string(batch.data+start,batch.data+batch.used)!="frame=4294967399 gen=25 signed=-2 id=000FF0E1 name=Neck x=-2.50000 y=0.1250000\n")return 84;
        const auto fallback=batch.used+batch.prefixSize;
        batch.log("a=%d custom=%04d%%",3,42);
        if(std::string(batch.data+fallback,batch.data+batch.used)!="a=3 custom=0042%\n")return 85;
        std::string oversized(sizeof(batch.data),'x');
        batch.log("%s",oversized.c_str());
        if(batch.dropped!=1)return 81;
        recorder.endPose();
        for(int i=0;i<65;++i)recorder.poseCost(5,1,i<4,33.,i<4?123.:0.,i+10,4);
        recorder.log("long=%s end",oversized.c_str());
        recorder.poseCost(3,0,false,25.,0.);
        recorder.flush();
        Snapshot s;
        s.pos = {0,0,0};
        s.actor = s.yaw = 0;
        s.sprint = s.vanilla = s.run = true;
        s.forward = 1;
        s.camera = 8;
        s.weapon = 3;
        s.gun = s.ground = 1;
        s.player = s.cell = 1;
        s.form = 0xFA;
        s.stop = Stop::ok;
        s.ap = 90;
        s.move = resolve(0,1,0);
        for (unsigned i = 0; i <= 24; ++i) {
            s.time = i * .125;
            s.frame = i+1;
            s.pos.y = i * 12.5f;
            recorder.sample(s,{}, {},0);
        }
        s.vanilla = false;
        s.forward = -1;
        s.move = resolve(0,-1,0);
        Decision d{true,true,100,1,"none"};
        Result result;
        float speed = 40, angle = 0;
        adjust(s,d,result,speed,angle);
        auto emit = [&](float y) {
            ++s.frame;
            s.time += .125;
            s.pos.y = y;
            recorder.sample(s,d,result,2);
        };
        emit(300); // First application
        s.slide.monitored=true;s.slide.mask=0;s.slide.foreground=true;s.slide.vk=119;
        emit(300); // A wall must not get L5
        s.slide.down=true;s.slide.keyEdge=true;s.slide.input="probe";
        s.slide.id=28;s.slide.trace=true;s.slide.ammoBefore=6;s.slide.ammoAfter=5;
        s.slide.fire=true;s.slide.mask=1;s.slide.proof=true;
        s.slide.lower=true;s.slide.entryMs=180;s.slide.anticipationMs=60;s.slide.entryCurve=1;
        s.slide.entryCommand=.5f;s.slide.entryRead=.5f;s.slide.entryWrite=s.slide.entryArmed=true;
        s.slide.entryResult="entryApplied";s.upper.spineZ=24;s.upper.chestZ=38;
        s.slide.ammoForm=0xabc;s.slide.ammoReserve=23;
        s.slide.feedbackTrace=true;s.slide.audioSession=28;s.slide.audioStarted=3;
        s.slide.audioActive=2;s.slide.created=2;s.slide.released=1;
        emit(290); // Measured 80 units/s, distinct from 100 applied
        s.slide={};
        recorder.reset();
        emit(10); // No observed movement across resets
    }
    fs::path csv;
    int rows=0,blocks=0,perf=0,full=0;
    for (const auto& file : fs::directory_iterator(directory)){
        if (file.path().extension() == L".csv") csv = file;
        if(file.path().extension()==L".log"){
            std::ifstream stream(file.path());
            for(std::string l;std::getline(stream,l);){
                rows+=l.find("E62Channel test=")!=std::string::npos;
                perf+=l.find("E62Perf frame=")!=std::string::npos&&l.ends_with("diagUs=123.000 stage=4 engineUs=33.000");
                full+=l.find("long=")!=std::string::npos&&l.size()>32768&&l.ends_with(" end");
                if(l.find("E63Cost stage=")!=std::string::npos){
                    if(l.find("dropped=1 data=")==std::string::npos)return 82;
                    ++blocks;
                }
            }
        }
    }
    if(rows!=18||blocks!=3||perf!=4||full!=1)return 83;
    std::ifstream file(csv);
    std::string line;
    if (!std::getline(file,line)) return 2;
    const auto keys = fields(line);
    unsigned number = 0;
    while (std::getline(file,line)) {
        const auto values = fields(line);
        if (values.size() != keys.size()) {std::fprintf(stderr,"CSV values %zu expected %zu\n",values.size(),keys.size());return 3;}
        auto get = [&](const char* key) -> std::string {
            auto it = std::find(keys.begin(),keys.end(),key);
            return it == keys.end() ? "" : values[it-keys.begin()];
        };
        if (get("camera") != "3P" || get("weaponForm") != "000000FA") return 4;
        ++number;
        if(number==27&&(get("slideMaskActive")!="0"||get("slideForeground")!="1"||
            get("slideVK")!="119"||get("slideKeyEdge")!="0"))return 11;
        if(number==28&&(get("slideKeyEdge")!="1"||get("slideInputRoute")!="probe"))return 12;
        if(number==28&&(get("slideEntryRead")!="0.5"||get("slideEntryWeight")!="0.5"||
           get("slideEntryBlendMs")!="180"||get("slideAnticipationMs")!="60"||
           get("slideSpineZ")!="24"||get("slideChestZ")!="38"||
           get("slideEntryCurve")!="SmoothStep"||get("slideEntryResult")!="entryApplied"))return 14;
        if(number==28&&(get("entrySoundPlayed")!="1"||get("frictionSoundActive")!="1"||
            get("activeAudioHandles")!="1"||get("audioStartedMask")!="3"||
            get("ammoForm")!="2748"||get("ammoReserve")!="23"))return 13;
        if(number==28&&(get("slideSessionID")!="28"||get("fireInput")!="1"||
            get("ammoBefore")!="6"||get("ammoAfter")!="5"||get("actualShotDetected")!="NOT_AVAILABLE"||
            get("slideMotionProof")!="1"||get("slideMaskActive")!="1"))return 10;
        if (number == 25 && std::stod(get("baseline")) != 100) return 5;
        if ((number == 26 || number == 27) && get("level") != "4") return 6;
        if (number == 28 && (get("level") != "5" || std::stod(get("speed")) != 80 ||
            std::stod(get("appliedSpeed")) != 100 || get("zkPass") != "2" ||
            get("prevFrame") != "27" || get("state") != "VirtualSprint")) return 7;
        if (number == 29 && (get("level") != "4" || get("prevFrame") != "0" ||
                             !std::isnan(std::stod(get("speed"))))) return 8;
    }
    return number == 29 ? 0 : 9;
}
// Pipeline fixture only. Observed XY speeds intentionally differ from the
// command fields, with a constant height and heading to exercise the analyzer.
int movementFixture(const fs::path& directory,bool e2){
    using namespace wof;
    Recorder recorder;
    Settings cfg;cfg.mode=e2?Backend::E2:Backend::E1;
    if(!RecorderFixture::start(recorder,directory,cfg.mode))return 21;
    Snapshot s;s.stop=Stop::ok;s.player=s.cell=1;s.camera=8;s.ground=1;
    s.form=0xA1;s.weapon=3;s.gun=5;s.pos={0,0,0};s.actor=s.yaw=0;s.run=true;s.ap=100;
    Controller ctrl;
    Counts counts{};
    auto emit=[&](float x,float y,bool held,float raw,float measured){
        s.right=x;s.forward=y;s.sprint=held;s.vanilla=held&&y>0&&x==0;
        s.move=resolve(x,y,0);s.referenceCap=140;
        for(int n=0;n<28;n++){
            ++s.frame;s.time+=.125;
            auto d=ctrl.update(s,cfg,false);
            Result r;float speed=raw,angle=s.move.angle;
            if(e2)observeE2Request(s,d,r,raw,cfg);
            else observeRequest(s,d,r,raw,true);
            adjust(s,d,r,speed,angle,cfg.mode);
            ++counts.input;++counts.filter;++counts.player;
            if(r.applied)++counts.write;
            recorder.sample(s,d,r,0,counts);
            s.pos.x+=s.move.unit.x*measured*.125f;s.pos.y+=s.move.unit.y*measured*.125f;
        }
    };
    if(e2)emit(0,1,false,100,90);
    emit(0,1,true,140,132);
    if(e2)emit(0,1,false,100,90);
    for(float x:{-1.f,1.f,0.f}){
        const float y=x==0?-1.f:0.f;
        emit(x,y,false,100,90);emit(x,y,true,100,126);emit(x,y,false,100,90);
    }
    if(e2)for(float x:{-1.f,1.f})for(float y:{-1.f,1.f}){
        emit(x,y,false,100,90);emit(x,y,true,100,130);emit(x,y,false,100,90);
    }
    recorder.flush();
    return counts.write==(e2?196u:84u)?0:22;
}
int probeTest(const fs::path& directory){
    using namespace wof;
    auto probeDir=directory/"diagnostics";
    if(!fs::create_directory(probeDir))return 11;
    int result=0;
    {
        Recorder recorder;
        if(!RecorderFixture::start(recorder,probeDir,Backend::BackProbe))return 12;
        Snapshot s;s.stop=Stop::ok;s.player=s.cell=1;s.camera=8;s.ground=1;
        s.frame=1;s.time=1;s.sprint=true;s.forward=-1;s.move=resolve(0,-1,0);
        s.pos={0,0,0};s.actor=0;s.backCap=300;s.gun=5;
        Decision d{true,false,450,1,"none"};
        Result r;float speed=300,angle=pi;
        adjust(s,d,r,speed,angle,Backend::BackProbe);
        recorder.sample(s,d,r,0,{51,50,49,48},hudSample);
        if(hudText.find("BackProbe B Key1 V0 W0 G5")==std::string::npos||
           hudText.find("WR48 write")==std::string::npos)return 13;
        s.frame++;s.time+=3;s.stop=Stop::combat;s.guard="reload";s.gun=4;
        recorder.sample(s,{}, {},0,{52,51,50,48},hudSample);
        if(hudText.find("WR48 reload")==std::string::npos)return 16;
        for(const auto& item:fs::directory_iterator(probeDir)){
            std::ifstream stream(item.path());
            std::string line;
            if(!std::getline(stream,line))return 14; // readable during the test
            if(item.path().extension()==".csv"){
                if(!std::getline(stream,line)||line.find(",BackProbe,B,")==std::string::npos||
                    line.find(",1.0.0.1,")==std::string::npos||line.find(",51,50,49,48,")==std::string::npos)
                    result=15;
            }
        }
    }
    for(const auto& item:fs::directory_iterator(probeDir))fs::remove(item.path());
    fs::remove(probeDir);
    return result;
}
}

int main(int argc, char** argv) {
    const auto dir = fs::temp_directory_path() / (L"WOF-test-" + std::to_wstring(GetCurrentProcessId()));
    if (!fs::create_directory(dir)) return 10;
    const bool e1=argc==2&&std::string(argv[1])=="--e1";
    const bool e2=argc==2&&std::string(argv[1])=="--e2";
    int rc = e1||e2?movementFixture(dir,e2):test(dir);
    if(!rc)rc=probeTest(dir);
    for (const auto& file : fs::directory_iterator(dir)) {
        const auto& path = file.path();
        if (rc == 0 && (e1||e2||(argc == 2 && std::string(argv[1]) == "--stdout")) && path.extension() == L".csv") {
            std::ifstream csv(path);
            for (std::string line; std::getline(csv,line);) std::puts(line.c_str());
        }
        if (path.filename().wstring().starts_with(L"WOF-") &&
            (path.extension() == L".log" || path.extension() == L".csv")) fs::remove(path);
    }
    fs::remove(dir);
    return rc;
}
