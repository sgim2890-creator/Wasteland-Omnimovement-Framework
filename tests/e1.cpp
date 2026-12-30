// Offline E1 decisions. No callbacks, game writes or position generation.
#include "Core.h"
#include <array>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace wof;
#define CHECK(expr) do{if(!(expr)){printf("E1 check failed line %d: %s\n",__LINE__,#expr);return 1;}}while(0)
namespace {
Result run(const Snapshot& s,float raw,float& speed,float& local,bool backOnly=false){
    Settings cfg;cfg.mode=Backend::E1;cfg.backOnly=backOnly;
    Controller ctrl;
    Decision d=ctrl.update(s,cfg,false);
    Result r;
    observeRequest(s,d,r,raw,!cfg.backOnly);
    adjust(s,d,r,speed,local,cfg.mode);
    return r;
}
int verify(){
    CHECK(useEarly(Backend::E1)&&probe(Backend::E1)&&!upstream(Backend::E1));
    Snapshot s;s.run=s.sprint=true;s.stop=Stop::ok;s.actor=s.yaw=1.2f;s.weapon=3;
    s.forward=1;s.vanilla=true;s.move=resolve(0,1,s.yaw);
    ForwardRequestLimit cap;
    for(int i=0;i<3;++i){
        auto old=s;s.time+=.01;
        cap.observe(s,old,true,433);
        CHECK(i==2?s.referenceCap==433:std::isnan(s.referenceCap));
    }
    auto cached=cap;
    auto before=s;
    s.time+=61;s.vanilla=false;before.vanilla=false;
    cap.observe(s,before,true,433);CHECK(std::isnan(s.referenceCap));
    cap=cached;cap.observe(s,before,false,433);CHECK(std::isnan(s.referenceCap));
    for(float sign:{-1.f,1.f}){
        s.forward=0;s.right=sign;s.move=resolve(sign,0,s.yaw);
        float angle=sign*pi/2,speed=344.35f;
        auto result=run(s,344.35f,speed,angle);
        CHECK(result.applied&&!result.virt&&speed==344.35f*1.25f&&angle==sign*pi/2);
        s.referenceCap=433;
        for(int i=0;i<500;++i){
            result=run(s,344.35f,speed,angle);
            CHECK(result.applied&&speed==433&&angle==sign*pi/2);
        }
        speed=344.35f;
        CHECK(!run(s,344.35f,speed,angle,true).applied);
        s.sprint=false;CHECK(!run(s,344.35f,speed,angle).applied&&speed==344.35f);
        s.sprint=true;s.vanilla=true;CHECK(!run(s,433,speed,angle).applied);
        s.vanilla=false;s.run=false;CHECK(!run(s,344,speed,angle).applied);
        s.run=true;angle=-angle;CHECK(!run(s,344,speed,angle).applied);
        s.actor=s.yaw+pi;
        CHECK(run(s,344,speed,angle).applied&&angle==-sign*pi/2);
        s.actor=s.yaw;angle=-angle;
        for(float invalid:{0.f,-1.f,INFINITY,NAN,433.f,512.f})
            CHECK(!run(s,invalid,speed,angle).applied);
        for(int i=int(Stop::loading);i<=int(Stop::stale);++i){
            s.stop=Stop(i);CHECK(!run(s,344,speed,angle).applied);
        }
        s.stop=Stop::ok;s.referenceCap=nanf32;
    }
    for(int i=0;i<8;++i){
        s.right=std::round(std::sin(i*pi/4));s.forward=std::round(std::cos(i*pi/4));
        s.move=resolve(s.right,s.forward,s.yaw);
        float speed=247.35f,angle=wrap(s.move.angle-s.actor);
        auto r=run(s,247.35f,speed,angle);
        CHECK(r.applied==(i==B||i==L||i==R));
        if(i==B)CHECK(speed==247.35f*1.5f);
        else if(i!=L&&i!=R)CHECK(speed==247.35f);
    }
    puts("E1 offline limits, direction, release and exclusions passed.");
    return 0;
}
std::vector<std::string> split(const std::string& line){
    std::istringstream in(line);std::vector<std::string> fields;
    for(std::string t;std::getline(in,t,',');)fields.push_back(t);
    return fields;
}
int replay(const wchar_t* path){
    std::ifstream input(path);std::string line;
    CHECK(std::getline(input,line));
    const auto header=split(line);
    std::map<std::string,size_t> columns;
    for(size_t i=0;i<header.size();i++)columns[header[i]]=i;
    unsigned matched=0,excluded=0;
    std::array<unsigned,9> applied{},waiting{};
    Snapshot old;float priorRaw=nanf32;
    ForwardRequestLimit cap;
    while(std::getline(input,line)){
        auto fields=split(line);CHECK(fields.size()==header.size());
        auto col=[&](const char* name)->const std::string&{return fields.at(columns.at(name));};
        CHECK(col("pluginVersion")=="0.1.3"&&col("backend")=="BackProbe");
        Snapshot s;
        s.time=std::stod(col("ms"))*.001;s.weapon=std::stoi(col("weapon"));
        s.inCombat=col("inCombat")=="1";s.run=col("run")=="1";
        s.form=std::stoul(col("weaponForm"),nullptr,16);
        s.sprint=col("sprint")=="1";s.vanilla=col("vanilla")=="1";
        s.actor=std::stof(col("actorYaw"));s.yaw=std::stof(col("yaw"));
        s.right=std::stof(col("right"));s.forward=std::stof(col("forward"));
        s.move=resolve(s.right,s.forward,s.yaw);
        if(col("camera")=="3P"&&col("reason")=="none"&&col("ground")=="1")s.stop=Stop::ok;
        const bool same=s.form==old.form&&s.time-old.time<.12&&col("prevFrame")!="0";
        cap.observe(s,old,same,priorRaw);
        old=s;priorRaw=std::stof(col("controllerSpeed"));
        if(col("callback")!="1")continue;
        float speed=std::stof(col("filterSpeed")),angle=std::stof(col("localRad"));
        const auto initial=angle;
        const auto result=run(s,priorRaw,speed,angle);
        if(col("state")=="BackProbe"){
            CHECK(result.applied&&s.move.dir==B&&std::abs(speed-std::stof(col("appliedSpeed")))<.001f);
            ++matched;
        }
        if(result.applied){
            CHECK(s.sprint&&!s.vanilla&&s.stop==Stop::ok&&!result.virt&&angle==initial);
            CHECK(s.move.dir==L||s.move.dir==R||s.move.dir==B);
            if(s.move.dir==B)CHECK(col("state")=="BackProbe");
            else if(s.referenceCap>0)CHECK(speed<=s.referenceCap);
            ++applied[s.move.dir];
        }else if(s.sprint&&sideRun(s))++waiting[s.move.dir];
        else ++excluded;
    }
    printf("Offline sample replay only: rear identical=%u L=%u R=%u pending L=%u R=%u excluded=%u\n",
        matched,applied[L],applied[R],waiting[L],waiting[R],excluded);
    CHECK(matched&&applied[L]&&applied[R]);
    return 0;
}
}
int wmain(int argc,wchar_t** argv){
    if(verify())return 1;
    return argc==2?replay(argv[1]):0;
}
