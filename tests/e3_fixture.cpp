// Synthetic path with an independent 0.84x distance scale. Never open live game files.
#include "Recorder.h"
#include "Inertia.h"
#include <windows.h>
#include <filesystem>
namespace wof {
struct RecorderFixture {
    static bool start(Recorder& rec,const Settings& cfg,const wchar_t* path){
        return rec.openFiles(cfg,path);
    }
};
}
int wmain(int argc,wchar_t** argv){
    using namespace wof;
    if((argc!=2&&argc!=3)||!std::filesystem::is_empty(argv[1]))return 2;
    Settings cfg;cfg.csv=true;cfg.transitions=true;cfg.mode=Backend::E2;cfg.interval=50;
    if(argc==3){
        cfg=readSettings(argv[2]);
        if(cfg.mode!=Backend::E2||cfg.errors||!cfg.transitions||!cfg.csv)return 4;
    }
    const bool full=cfg.forwardMode==ForwardMode::FullWOFForward;
    Recorder rec;
    if(!RecorderFixture::start(rec,cfg,argv[1]))return 3;
    Inertia inertia;Controller ctrl;Snapshot old;Result last;Counts counts;
    Position pos{0,0,0};
    FILETIME ft;GetSystemTimeAsFileTime(&ft);
    const uint64_t t0=(uint64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
    auto emit=[&](Dir dir,bool shift,unsigned n,bool combat=false){
        for(unsigned i=0;i<n;++i){
            Snapshot s;
            s.player=s.cell=1;s.weapon=3;s.form=0xA1;s.gun=5;s.ground=1;s.camera=8;
            s.yaw=s.actor=0;s.run=true;s.ap=100;s.sprint=shift;s.vanilla=dir==F&&shift&&!full;
            s.stop=combat?Stop::combat:Stop::ok;
            s.frame=++counts.input;s.time=s.frame*.01;s.dt=.01f;
            s.capturedAt=t0+100000*s.frame;
            s.forward=float((dir==F||dir==FL||dir==FR)-(dir==B||dir==BR||dir==BL));
            s.right=float((dir==R||dir==FR||dir==BR)-(dir==L||dir==FL||dir==BL));
            s.buttons=(s.forward>0?1:0)|(s.forward<0?2:0)|(s.right<0?4:0)|(s.right>0?8:0)|
                (shift?16:0)|(combat?256:0);
            s.move=resolve(s.right,s.forward,0);s.pos=pos;s.referenceCap=full?nanf32:420;
            s.forwardMode=cfg.forwardMode;
            if(shift&&!old.sprint&&dir==F&&full){
                s.buttons|=32;s.toggled=true;
                // Simulate a pre-dispatch request seen on this mapped press.
                PressCheck pre{1,1,"wrappedEntry",true};
                s.previousRequest=old.toggled;s.beforeRequest=pre.pending;s.afterRequest=s.toggled;
                s.pressCheck=pre.state;
                if(!pressBlock(s,old,pre,true,last.seen)){
                    s.toggled=false;s.suppressed=true;s.admission="withdrawnEarly";
                }
            }
            s.camSample.x=pos.x;s.camSample.y=pos.y-150;s.camSample.z=pos.z+50;
            s.camSample.status="fixture";s.camSample.worldFOV=s.vanilla?105.f:100.f;
            inertia.update(s,old,last,true,cfg);
            auto d=ctrl.update(s,cfg,false);Result r;
            float speed=dir==None?0.f:s.vanilla?420.f:300.f,angle=s.move.angle;
            observeE2Request(s,d,r,speed,cfg);adjust(s,d,r,speed,angle,cfg.mode);
            ++counts.filter;++counts.player;
            if(r.applied){++counts.write;r.writtenAt=s.capturedAt+1000;}
            rec.sample(s,d,r,0,counts);
            pos.x+=s.move.unit.x*speed*.0084f;pos.y+=s.move.unit.y*speed*.0084f;
            old=s;last=r;
        }
    };
    emit(None,false,30);emit(F,false,310);emit(F,true,360);
    if(argc==3)emit(F,false,320);
    emit(None,false,40);
    emit(B,false,320);emit(B,true,320);emit(B,false,345);
    emit(L,true,140);emit(None,true,4);emit(R,true,140);emit(BR,true,140);
    emit(BL,true,140);emit(R,true,140);emit(R,true,25,true);emit(None,false,60);
    rec.flush();return 0;
}
