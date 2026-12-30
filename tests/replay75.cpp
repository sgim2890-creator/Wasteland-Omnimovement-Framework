// Pure CPU fixture for the logged E7.4 ADS placement path.
// Reads one row per recorded camera sample. No Windows or game hooks.
#include "Gunplay75.h"
#include "CameraComposition73.h"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace gun=wof::camera7::gun75;
namespace comp=wof::camera7::composition;
using wof::camera7::Options;

struct Sample {
    bool drawn=true, reload=false, ads=true, shooting{}, sliding{};
    double pitch{},mass{};
    unsigned weaponForm{},spent{};
    int weaponClass{};
    std::uint64_t stack{};
};

struct Input {
    unsigned group{},frame{};
    int setting{},pct{};
    Sample s;
    double t{},aspect{},alpha{},gx{},gy{},gz{},native{},bx{},by{},bz{},fov{};
    double sinPitch{},cosPitch{},gain{};
    bool read(std::istream& stream) {
        return bool(stream>>group>>frame>>t>>s.weaponForm>>s.weaponClass>>s.mass>>s.pitch
            >>s.shooting>>s.sliding>>s.spent>>setting>>pct>>aspect>>alpha>>gx>>gy>>gz
            >>native>>bx>>by>>bz>>fov>>sinPitch>>cosPitch>>gain);
    }
};

int main(int argc,char** argv) {
    if(argc!=3)return 1;
    const int preset=std::stoi(argv[1]);
    const int overrideGain=std::stoi(argv[2]);
    if(preset<0||preset>7||overrideGain< -1||overrideGain>200)return 2;
    Options opt{};
    opt.gunPreset=preset;
    gun::History h;
    unsigned group=0,previous=0;
    double wall=0;
    std::cout<<std::setprecision(10)<<"group,frame,gain,active,count,envelope,anchor,back,rise,side,lift,"
        "neutral_x,neutral_y,neutral_z,applied_x,applied_y,applied_z,extra_x,extra_y,extra_z,"
        "neutral_world_z,extra_world_z,output_world_z,secondary_limit\n";
    std::string line;
    while(std::getline(std::cin,line)){
        std::istringstream ss(line);
        Input row{};
        if(!row.read(ss))return 3;
        if(row.group!=group){group=row.group;h={};previous=0;}
        if(!group||(!previous&&row.s.spent))return 4;
        const double dt=previous?row.t-wall:0.;
        if(previous&&(row.frame!=previous+1||dt<=0||dt>.10))return 5;
        wall=row.t;previous=row.frame;
        auto& s=row.s;
        // No stack ID in E7.4. Each group is limited to one measured weapon.
        s.stack=s.weaponForm;
        opt.shotImpulse=overrideGain>=0?overrideGain:row.setting;
        const double amount=row.pct*.01;
        const double amp=std::sqrt(std::clamp(amount<1?amount:1.+.69*(amount-1.),0.,6.3));
        const auto pulse=h.step(opt,s,dt,amp);
        comp::Goal goal{};
        goal.valid=goal.aim=true;
        goal.guard=opt.framingGuard;
        goal.continuous=opt.preventCenter;
        goal.aspect=row.aspect;goal.alpha=row.alpha;goal.minimum=opt.adsMin;
        // Supply the observed lateral target including the E7.4 slide reserve.
        goal.slideReserve=0;goal.right=row.gx;goal.depth=row.gy;goal.up=row.gz;
        const float arm=float(row.native),baseX=float(row.bx),baseZ=float(row.bz);
        const auto neutral=comp::resolve(goal,arm,baseX,baseZ,row.fov);
        if(!neutral.valid||!(row.gain>=0&&row.gain<=1))return 6;
        const float x0=float(neutral.x),y0=float(neutral.y),z0=float(neutral.z);
        float x=x0,y=y0,z=z0;
        bool limited=false;
        const auto shot=gun::project(pulse,y,float(row.sinPitch),float(row.cosPitch));
        if(pulse.active) {
            // CameraOutput.cpp Cycle::prepare, guarded ADS branch.
            const float wx=x+float(shot.x),wy=y+float(shot.y),wz=z+float(shot.z);
            auto guarded=goal;
            guarded.slideReserve=0;
            guarded.depth=arm-wy;guarded.right=baseX+wx;guarded.up=baseZ+wz;
            const auto result=comp::resolve(guarded,arm,baseX,baseZ,row.fov);
            if(result.valid){x=float(result.x);y=float(result.y);z=float(result.z);}
            limited=x!=wx||y!=wy||z!=wz;
        }
        const float gain=float(row.gain);
        x*=gain;z*=gain;
        if(!(std::sqrt(x*x+y*y+z*z)>=.001f&&arm-y>=20.f&&std::abs(float(row.by)+y)<=1100&&
             std::abs(baseX+x)<=140&&std::abs(baseZ+z)<=140))return 7;
        const float ex=x-x0*gain,ey=y-y0,ez=z-z0*gain;
        const auto world=y0*row.sinPitch+z0*gain*row.cosPitch;
        const auto extra=ey*row.sinPitch+ez*row.cosPitch;
        std::cout<<row.group<<','<<row.frame<<','<<gain<<','<<pulse.active<<','<<pulse.count<<','
            <<pulse.envelope<<','<<pulse.anchor<<','<<pulse.back<<','<<pulse.rise<<','<<pulse.side<<','
            <<shot.lift<<','<<x0<<','<<y0<<','<<z0<<','<<x<<','<<y<<','<<z<<','<<ex<<','<<ey<<','
            <<ez<<','<<world<<','<<extra<<','<<world+extra<<','<<limited<<'\n';
    }
    return group?0:8;
}
