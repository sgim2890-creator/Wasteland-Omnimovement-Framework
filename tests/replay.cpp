// Re-run only the code for which a 0.1.2 CSV contains inputs. No engine,
// movement, AP or external state is simulated. Never emit game telemetry here.
#include "Core.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {
std::vector<std::string> split(const std::string& line){
    std::istringstream in(line);
    std::vector<std::string> out;
    for(std::string value;std::getline(in,value,',');)out.push_back(value);
    return out;
}
}

int replayRear(const wchar_t* csv) try {
    using namespace wof;
    std::ifstream file(csv);
    std::string line;
    if(!std::getline(file,line))return 30;
    const auto header=split(line);
    std::map<std::string,size_t> index;
    for(size_t i=0;i<header.size();++i)index[header[i]]=i;
    Settings cfg;cfg.mode=Backend::BackProbe;
    unsigned held=0,admitted=0,vanilla=0,released=0,computed=0;
    std::map<std::pair<float,float>,unsigned> targets;
    std::string session;
    while(std::getline(file,line)){
        const auto fields=split(line);
        if(fields.size()!=header.size())return 31;
        auto get=[&](const char* key)->const std::string&{return fields.at(index.at(key));};
        if(session.empty())session=get("session");
        if(get("session")!=session||get("pluginVersion")!="0.1.2"||get("backend")!="BackProbe")return 32;
        if(get("dir")!="B"||get("camera")!="3P"||get("guard")!="actorState"||
           get("reason")!="combat"||get("ground")!="1"||get("callback")!="1")continue;
        Snapshot s;
        s.flags=std::stoul(get("flags"));s.actions=std::stoul(get("actions"));
        s.buttons=std::stoul(get("buttons"));s.sprint=get("sprint")=="1";
        s.vanilla=get("vanilla")=="1";s.forward=std::stof(get("forward"));
        s.right=std::stof(get("right"));s.yaw=std::stof(get("yaw"));s.actor=std::stof(get("actorYaw"));
        s.move=resolve(s.right,s.forward,s.yaw);
        if(s.vanilla!=bool(s.flags&0x100)||s.sprint!=bool(s.buttons&16)||s.move.dir!=B)return 33;
        if(s.sprint)++held;else ++released;
        s.stop=actorGate(s.flags,s.actions).stop;
        if(s.stop!=Stop::ok)continue;
        if(s.sprint)++admitted;
        if(s.sprint&&s.vanilla)++vanilla;
        if(s.buttons&(64|128|256))continue;
        Controller ctrl;
        Decision d=ctrl.update(s,cfg,false);
        Result r;
        const float raw=std::stof(get("controllerSpeed")),before=std::stof(get("filterSpeed"));
        const float local=std::stof(get("localRad"));
        float speed=before,angle=local;
        observeRequest(s,d,r,raw);
        adjust(s,d,r,speed,angle,cfg.mode);
        if(angle!=local||r.virt)return 34;
        if(!s.sprint||s.vanilla){
            if(r.applied||speed!=before)return 35;
        }else if(r.applied){
            if(!(raw>0&&std::abs(speed/raw-1.5f)<.00001f))return 36;
            ++computed;
            ++targets[{raw,speed}];
        }
    }
    printf("Offline 0.1.2 CSV session %s: held=%u actorGateAllowed=%u vanillaExcluded=%u "
           "computed=%u unheld=%u\n",session.c_str(),held,admitted,vanilla,computed,released);
    for(auto& [pair,n]:targets)printf("  %.3f -> %.3f (%u samples)\n",pair.first,pair.second,n);
    puts("Decision replay only. Later guards without inputs, live writes and positions untested.");
    return held&&computed?0:37;
} catch(const std::exception& e){
    fprintf(stderr,"CSV replay error: %s\n",e.what());return 38;
}
