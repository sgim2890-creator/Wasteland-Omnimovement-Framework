// Offline CSV integration fixture only. Identity XY response, no engine,
// animation dispatch, AP settlement or live game directory access.
#include "Recorder.h"
#include "SettingsManager.h"
#include "Inertia.h"
#include "MovementSpeed.h"
#include "ForwardSector.h"
#include <windows.h>
#include <filesystem>
#include <memory>

namespace wof {
struct RecorderFixture {
    static bool start(Recorder& recorder,const Settings& cfg,const wchar_t* dir){
        return recorder.openFiles(cfg,dir);
    }
};
}

int wmain(int argc,wchar_t** argv){
    using namespace wof;
    namespace fs=std::filesystem;
    if((argc!=3&&argc!=4)||!fs::is_directory(argv[1])||!fs::is_empty(argv[1])||
       !fs::is_regular_file(argv[2]))return 2;
    const auto ini=fs::absolute(argv[2]);
    SettingsManager settings;
    const auto overrides=argc==4?fs::absolute(argv[3]):fs::path();
    if(argc==4&&!fs::is_regular_file(overrides))return 5;
    const auto cfg=settings.initial(ini.c_str(),overrides.c_str(),argc==4);
    if(argc==4&&(!cfg.enabled||cfg.tactical.enabled||cfg.speed.preset!=2||
        !cfg.zkGate||!cfg.poseMaster||!cfg.omnidirectional||!cfg.dynamics.active()||
        !cfg.omni.parentCompensation||!cfg.apEnabled||!cfg.poseOptions.retry))return 6;
    if(cfg.errors||!cfg.iniFound||!unifiedSpeed(cfg)||!cfg.csv||!cfg.transitions||
       !cfg.speed.diagnostics||cfg.animation!=AnimationMode::OwnedSprintDirectional){
        std::puts("Expected a Full unified-speed trial INI with diagnostics enabled.");
        return 3;
    }
    // Keep Recorder's full transition buffers off the Windows thread stack.
    auto rec=std::make_unique<Recorder>();
    if(!RecorderFixture::start(*rec,cfg,argv[1]))return 4;
    rec->log("SYNTHETIC speed fixture. No game, no actual pose or AP observations.");
    constexpr unsigned fps=60,hold=216,rest=15;
    constexpr U keys[]{1,9,8,10,2,6,4,5};
    FILETIME stamp{};GetSystemTimeAsFileTime(&stamp);
    const uint64_t start=(uint64_t(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime;
    Inertia inertia;
    MovementSpeedController controller;
    ForwardSector sector;
    Counts counts;
    Snapshot old;
    Result last;
    double x=0,y=0;
    auto emit=[&](Pace pace,Dir dir,unsigned frames){
        const bool moving=dir!=None,shift=pace==Pace::Sprint;
        const bool native=shift&&dir==F;
        const uint64_t id=counts.input+1;
        for(unsigned i=0;i<frames;++i){
            Snapshot s;
            s.movementPreset=cfg.speed.preset;s.revision=cfg.revision;
            s.frame=++counts.input;s.time=double(s.frame)/fps;
            s.dt=s.gameDt=1.f/fps;s.capturedAt=start+s.frame*10000000ull/fps;
            s.clock.loaded=4;s.clock.root=5;s.clock.manager=6;
            s.clock.scale=1;s.clock.realEngineDt=s.dt;s.clock.dampen=.05f;s.clock.binding="synthetic";
            s.clock.ownershipTrace=cfg.ownershipTrace;s.clock.timeTrace=cfg.timeTrace;
            s.clock.simTime=s.time;s.clock.qpcMs=1000.*s.dt;
            s.player=1;s.cell=2;s.form=0xA1;s.weapon=3;s.gun=pace==Pace::ADS?6:5;
            s.actions=(3u<<1)|(U(s.gun)<<14);s.ground=1;s.camera=8;s.stop=Stop::ok;
            s.pos={float(x),float(y),0};s.yaw=s.actor=0;s.pitch=s.cameraPitch=0;
            s.camSample.x=s.pos.x;s.camSample.y=s.pos.y-150;s.camSample.z=50;
            s.camSample.status="Synthetic";s.camSample.worldFOV=100;
            s.godMode=0;s.ap=100;s.e4.apOwner="fixture";
            s.speed.gameplay="ok";s.speed.ready=true;s.speed.modifier=1;
            s.speed.injured=s.speed.encumbered=0;
            s.forwardMode=cfg.forwardMode;s.run=moving&&pace!=Pace::Walk;
            s.sprint=shift;s.vanilla=native;
            s.buttons=(moving?keys[dir]:0u)|(shift?16u:0u);
            if(pace==Pace::ADS){
                s.secondaryHeld=true;s.buttons|=256u;
                s.stop=Stop::combat;s.guard="aim";
            }else if(pace==Pace::Crouch){
                s.actions|=0x800u;s.stop=Stop::stance;s.guard="actorStance";
            }
            const Vec axes=mappedAxes(s.buttons);
            s.right=axes.x;s.forward=axes.y;s.move=resolve(s.right,s.forward,s.yaw);
            s.e4.mode=cfg.animation;s.e4.weaponType=9;
            s.e4.sync=s.e4.camera=s.e4.driven=s.graphDriven=0;
            s.e4.sprinting=s.graphSprint=native?1:0;s.e4.token.generation=1;
            s.pose.names=true;s.pose.graphKey=s.pose.cellId=s.pose.actorId=1;
            s.pose.previousGraph=old.pose.graph;s.pose.graph=0;
            selectPosePolicy(s,old,cfg);
            const bool same=old.frame!=0;
            sector.update(s,old,same,cfg.nativeDiagonalProbe);
            if(native){
                auto& token=s.e4.token;
                token.id=id;token.owner="WOF";token.proof=true;token.lifecycle="Active";
                token.intentSession=s.sector.session;
            }else if(shift&&s.sector.virtualPose){
                s.pose.held=true;s.pose.request=s.pose.generation=id;
                s.pose.graph=48;s.pose.phase="Active";s.pose.route="held";
            }
            inertia.update(s,old,last,same,cfg);
            controller.update(s,old,last,same,cfg);
            if(moving&&argc==4){
                const bool fast=shift||pace==Pace::Run;
                const float scale=!fast||cfg.speed.rearMode!=1?1.f:dir==B?.8f:rearDiagonal(dir)?.9f:1.f;
                const float goal=cfg.speed.target[int(pace)]*scale;
                if(!(std::abs(s.speed.target-goal)<.001f&&std::abs(s.speed.dir-scale)<.0001f)){
                    std::printf("Unexpected synthetic profile %s %s: expected %.2f, got %.2f\n",
                                paceNames[int(pace)],labels[dir],goal,s.speed.target);
                    return false;
                }
            }
            Decision d;Result r;
            if(s.speed.permitted){d.target=s.speed.target;d.blend=s.motion.amount;}
            // The delivered scalar alone drives the *next* sample. Raw
            // requests differ by pace/direction independently of INI targets.
            float speed=!moving?0.f:pace==Pace::Walk?100.f:pace==Pace::Crouch?135.f:
                pace==Pace::ADS?170.f:native?433.f:dir==B?242.25f:
                rearDiagonal(dir)?293.6176f:337.25f;
            r.controllerSpeed=speed;
            SpeedOwnership::prepare(s,old,last,r,cfg);
            SpeedOwnership::begin(r,s.frame,s.gameDt);
            SpeedOwnership::arrive(r,s.frame,s.time+.001,last.evidence.at);
            r.previousSpeed=last.after;r.evidence.previousAngle=last.local;
            if(shift&&!native&&old.move.dir==s.move.dir&&last.unifiedWrite)
                speed=std::max(speed,last.after*(1-s.gameDt/s.clock.dampen));
            applyUnified(s,r,speed,wrap(s.move.angle-s.actor));
            ++counts.filter;++counts.player;
            if(r.unifiedWrite){++counts.write;r.writtenAt=s.capturedAt+1000;}
            rec->sample(s,d,r,0,counts);
            if((moving&&(!s.speed.permitted||s.speed.state!=pace||!std::isfinite(speed)||
               speed<=0||s.speed.native!=native||s.speed.virtualRun!=(shift&&!native)||
               std::strcmp(r.speedSkip,"none")))||(!moving&&(speed!=0||r.unifiedWrite))){
                std::printf("Synthetic frame %llu %s %s rejected: %s / %s\n",s.frame,
                            paceNames[int(pace)],labels[dir],s.speed.reject,r.speedSkip);
                return false;
            }
            x+=double(s.move.unit.x)*speed/fps;
            y+=double(s.move.unit.y)*speed/fps;
            old=s;last=r;
        }
        return true;
    };
    if(!emit(Pace::Idle,None,rest))return 5;
    for(Pace pace:{Pace::Walk,Pace::Crouch,Pace::ADS,Pace::Run,Pace::Sprint})
        for(int pass=0;pass<3;++pass)
            for(Dir dir:{F,FR,R,BR,B,BL,L,FL})
                if(!emit(pace,dir,hold)||!emit(Pace::Idle,None,rest))return 6;
    rec->flush();
    std::printf("SYNTHETIC 60 Hz, 120 bouts, %llu frames, %llu scalar writes. No engine calls.\n",
                counts.input,counts.write);
    return 0;
}
