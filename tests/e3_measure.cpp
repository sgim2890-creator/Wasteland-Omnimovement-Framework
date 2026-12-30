#include "Telemetry.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace wof;
#define REQUIRE(x) do { if(!(x)){ std::printf("E3 measurement line %d: %s\n",__LINE__,#x);return 1;} }while(0)

namespace {
struct Run {
    Snapshot s{};
    Result r{};
    Telemetry telemetry{};
    Run(){
        s.player=1;s.cell=2;s.form=0xAB;s.weapon=3;s.camera=8;
        s.sprint=s.run=s.vanilla=true;s.ground=1;s.forward=1;s.yaw=0;
        s.move=resolve(0,1,0);s.pos={0,0,0};s.stop=Stop::ok;
        r.seen=true;r.controllerSpeed=400;
    }
    void step(double dt=.05,float speed=310,float grade=0,float turn=0,bool collect=true){
        s.time+=dt;
        s.pos.x+=float(dt*speed*std::sin(s.yaw));
        s.pos.y+=float(dt*speed*std::cos(s.yaw));
        s.pos.z+=float(dt*speed*grade);
        s.yaw=wrap(s.yaw+float(turn*dt*pi/180));
        s.move=resolve(0,s.forward,s.yaw);
        telemetry.input(s,r);telemetry.sample(s,r,1,true,collect);
    }
};

std::vector<std::string> split(const std::string& line){
    std::istringstream stream(line);
    std::vector<std::string> values;
    for(std::string value;std::getline(stream,value,',');)values.push_back(value);
    return values;
}

// Re-evaluate only observations actually stored by 0.1.6. The epoch is the
// recorded context equivalence class; object addresses are never reconstructed.
int replay(const std::filesystem::path& path){
    std::ifstream input(path);
    std::string line;
    REQUIRE(std::getline(input,line));
    const auto header=split(line);
    std::map<std::string,size_t> columns;
    for(size_t i=0;i<header.size();++i)columns.emplace(header[i],i);
    std::map<std::string,int> reasons;
    Telemetry m{};
    unsigned rows=0,epochs=0,estimates=0,strict=0;
    uint64_t lastEpoch=0,frame=0,lastSegment=0;
    while(std::getline(input,line)){
        if(input.eof()){std::puts("Unterminated CSV tail skipped.");break;}
        const auto fields=split(line);
        REQUIRE(fields.size()==header.size());
        auto col=[&](const char* name)->const std::string&{return fields.at(columns.at(name));};
        auto flag=[&](const char* name){return col(name)=="1";};
        REQUIRE(col("session")=="20261229-034252-670-31668"&&col("pluginVersion")=="0.1.6");
        const uint64_t epoch=std::stoull(col("epochId"));
        const uint64_t segment=std::stoull(col("segment"));
        const uint64_t prev=std::stoull(col("prevFrame"));
        REQUIRE(epoch&&segment&&(!prev||prev==frame));
        if(epoch!=lastEpoch||!prev)m={};
        Snapshot s;
        s.player=s.cell=epoch;
        frame=s.frame=std::stoull(col("frame"));
        s.time=std::stod(col("ms"))/1000;
        s.form=U(std::stoul(col("weaponForm"),nullptr,16));
        s.inCombat=flag("inCombat");s.ground=std::stoi(col("ground"));s.weapon=std::stoi(col("weapon"));
        s.camera=std::stoi(col("cameraId"));s.stop=col("reason")=="none"?Stop::ok:Stop::invalid;
        s.graphDriven=std::stoi(col("graphDriven"));
        s.sneakEdge=flag("sneakEdge");s.jumpEdge=flag("jumpEdge");
        s.external=flag("external")?Yield::traversal:Yield::none;
        s.buttons=U(std::stoul(col("buttons")));
        s.yaw=std::stof(col("yaw"));s.right=std::stof(col("right"));s.forward=std::stof(col("forward"));
        s.move=resolve(s.right,s.forward,s.yaw);
        s.vanilla=flag("vanilla");s.run=flag("run");s.sprint=flag("sprint");
        s.pos={std::stof(col("x")),std::stof(col("y")),std::stof(col("z"))};
        Result r;
        r.seen=flag("callback");r.applied=flag("wofAccelerationApplied");
        r.controllerSpeed=std::stof(col("controllerSpeed"));
        const auto& rt=m.runtime;
        bool prior=rt.valid();
        double stamp=rt.acceptedAt;
        // A recorder segment change may mask a suspension between CSV rows.
        // Do not join data across omitted input contexts in offline evidence.
        if(segment!=lastSegment)m.runtime.invalidate("newSegment");
        m.input(s,r);m.sample(s,r,segment,col("failure")=="none",true);
        ++rows;
        if(rt.valid()&&(!prior||stamp!=rt.acceptedAt)){
            if(!prior)++epochs;
            ++estimates;
            std::printf("epoch %llu f%llu %s form %08X median %.2f inliers %u/%u %.2fs %s\n",
                epoch,frame,col("timestamp").c_str(),s.form,rt.speed,rt.count,rt.used,rt.duration,rt.confidence);
        }
        if(m.reference.valid())++strict;
        if(s.vanilla&&s.move.dir==F)++reasons[rt.reason];
        lastEpoch=epoch;lastSegment=segment;
    }
    REQUIRE(!input.bad()&&rows>0);
    std::printf("0.1.6 offline rows=%u estimate runs=%u updates=%u strict valid samples=%u\n",
                rows,epochs,estimates,strict);
    for(const auto& [reason,count]:reasons)std::printf("%s %d ",reason.c_str(),count);
    std::puts("\nContext changes inside saved intervals are unknown. No in-game validation.");
    return 0;
}
}

int wmain(int argc,wchar_t** argv){
    if(argc==2)return replay(argv[1]);
    REQUIRE(argc==1);
    for(int fps:{30,60,90,120,144,165,0}){
        Run t;
        for(int i=0;t.s.time<3.5;++i){
            double dt=fps?1./fps:i%3==0?.008:i%3==1?.016:.035;
            t.step(dt,310,.01f,10);
            if(t.s.time<1.75)REQUIRE(!t.telemetry.runtime.valid());
        }
        const auto& rt=t.telemetry.runtime;
        REQUIRE(!t.telemetry.reference.valid()&&rt.valid());
        REQUIRE(std::abs(rt.speed-310)<.05&&rt.count>=8);
        REQUIRE(std::abs(rt.yawRate-10)<.01&&std::abs(rt.slope-.01)<.0001);
        REQUIRE(std::isfinite(t.telemetry.motion.acceleration));
    }
    for(int i=0;i<12;++i){
        Run t;
        if(i==0)t.s.camera=0;
        if(i==1)t.s.ground=0;
        if(i==2)t.s.external=Yield::slide;
        if(i==3)t.s.stop=Stop::combat;
        if(i==4)t.r.applied=true;
        if(i==5)t.s.vanilla=false;
        if(i==6)t.s.form=0;
        if(i==7)t.r.controllerSpeed=nanf32;
        for(int k=0;k<80;++k)t.step(.05,i==8?0.f:310.f,i==9?.05f:0.f,i==10?40.f:0.f,i!=11);
        REQUIRE(!t.telemetry.runtime.valid());
    }
    for(int i=0;i<10;++i){
        Run t;
        for(int k=0;k<70;++k)t.step();
        REQUIRE(t.telemetry.reference.valid()&&t.telemetry.runtime.valid());
        if(i==0)t.s.weapon=0;
        if(i==1)t.s.form++;
        if(i==2)t.s.cell++;
        if(i==3)t.s.inCombat=true;
        if(i==4)t.s.player++;
        if(i==5)t.s.stop=Stop::menu;
        if(i==6)t.r.controllerSpeed*=.9f;
        if(i==7)t.s.external=Yield::traversal;
        t.step(i==8?.5:i==9?-.05:.05);
        REQUIRE(!t.telemetry.runtime.valid());
    }
    Run t;
    for(int i=0;i<70;++i)t.step();
    for(int i=0;i<5;++i)t.step(.05,600);
    REQUIRE(t.telemetry.runtime.valid()&&std::abs(t.telemetry.runtime.speed-310)<.02);
    t.s.vanilla=false;
    for(int i=0;i<410;++i)t.step();
    REQUIRE(!t.telemetry.runtime.valid());
    MeasuredMotion m;
    for(int j=0;j<4;++j)m.add(.05,0,10.+j,0);
    REQUIRE(std::abs(m.forward-400)<.01&&std::abs(m.right)<.01&&m.turn==0);
    for(int j=0;j<2;++j)m.add(.05,12.5,0,0);
    REQUIRE(std::abs(m.turn-90)<.01&&m.right>0&&m.forward<0);
    m.add(.05,1e6,1e6,0);
    REQUIRE(!std::isfinite(m.acceleration)&&!std::strcmp(m.reason,"isolatedImpulse"));
    m.add(.05,-1e6,-1e6,0);
    REQUIRE(!std::isfinite(m.acceleration)&&!std::strcmp(m.reason,"returnImpulse"));
    for(double dt:{0.,.0001,-1.,.2,double(nanf32)}){
        m.add(dt,1,0,0);REQUIRE(!std::isfinite(m.acceleration)&&m.count==0);
    }
    return 0;
}
