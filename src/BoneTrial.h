#pragma once
#include "Core.h"

namespace wof {
// A returned pulse belongs only to this epoch, binding and equipment. On
// retirement the native graph generates a fresh pose, never a saved matrix.
struct BoneTrial {
    struct Command {const char* phase="idle";float degrees=0,gain=0;bool enable=false;};
    struct Binding {
        U generation,rig,weapon,revision;
        P player,cell,root,manager;
        int joint,axis;
        bool operator==(const Binding&)const=default;
    } id{};
    bool latched=false,running=false,waiting=false,requested=false,resuming=false;
    unsigned pulse=0,retries=0;
    int joint=-1,axis=-1;
    double degrees=0,elapsed=0,stable=0,previous=0,settle=0;
    void interrupt(){
        if(running){
            if(++retries>2)latched=true;
            elapsed=0;resuming=false;
        }
        running=waiting=false;
    }
    Command plan(const Snapshot& s,U epoch,U rig,const MotionOptions& o,bool ready,
                 float bodyAngle,double strength){
        if(!o.singleTest){
            *this={};
            if(!o.directBoneAllowed||o.emergency||!ready||!rig||!s.settingsEnabled||s.camera!=8||
               s.ground!=1||(s.stop!=Stop::ok&&!(o.stage>0&&combatPelvis(s))&&
                   !(o.slideAnticipation&&o.stage>=2&&s.slide.reserve&&s.slide.mask==0&&s.stop==Stop::limited))||!std::isfinite(s.clock.simTime)||!o.enabled||
               !o.directBoneWrite||!(strength>0&&strength<=1.5)||!std::isfinite(bodyAngle))return {};
            return {"body",std::clamp(bodyAngle,-3.f,3.f),float(strength),true};
        }
        const double stamp=s.clock.simTime;
        if(!requested||pulse!=o.trialSerial||joint!=o.boneJoint||axis!=o.boneAxis||degrees!=o.boneDegrees){
            *this={};requested=true;pulse=o.trialSerial;joint=o.boneJoint;axis=o.boneAxis;degrees=o.boneDegrees;
        }
        if(o.emergency||!o.directBoneAllowed||!(std::abs(degrees)<=10)){
            interrupt();latched=true;return {"cancel"};
        }
        if(latched)return {"finished"};
        if(o.paused){
            resuming=true;running=waiting=false;return {"paused"};
        }
        if(!ready||!rig||!std::isfinite(stamp)||!s.settingsEnabled||s.camera!=8||s.ground!=1||s.stop!=Stop::ok){
            interrupt();return {"waiting"};
        }
        const Binding current{epoch,rig,s.form,s.revision,s.player,s.cell,s.clock.root,
                              s.clock.manager,o.boneJoint,o.boneAxis};
        const auto dt=stamp-previous;
        if((running||waiting)&&(id!=current||dt<0||dt>.12)){
            interrupt();return {"interrupted"};
        }
        if(!running&&!waiting){
            // Wait through load, graph rebinding and long initial ticks. Paused
            // time never advances the six-second test.
            if(resuming&&(id.generation!=epoch||id.rig!=rig||id.cell!=s.cell||id.weapon!=s.form||
               id.root!=s.clock.root||id.manager!=s.clock.manager)){elapsed=0;resuming=false;}
            waiting=true;previous=stamp;stable=0;id=current;return {"waiting"};
        }
        previous=stamp;
        if(waiting){
            stable+=dt;
            if(stable<.40)return {"waiting"};
            running=true;waiting=false;settle=0;
        }else {elapsed+=dt;settle+=dt;}
        if(elapsed>=6.){running=false;latched=true;return {"finished"};}
        const float u=float(std::clamp(std::min(elapsed-2.,6.-elapsed),0.,1.));
        const float v=resuming?float(std::clamp(settle/.16,0.,1.)):1.f;
        const float gain=u*u*(3-2*u)*v*v*(3-2*v);
        return {elapsed<2?"baseline":elapsed<3?"ramp":elapsed<5?"hold":"return",o.boneDegrees*gain,gain,true};
    }
};
}
