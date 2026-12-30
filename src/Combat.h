#pragma once
#include "Core.h"

namespace wof {
// Full has no sprint input replay. A resume is the first eligible output
// attempt following actual WOF control interrupted by a combat action.
struct Combat {
    bool waiting=false,manual=false;
    U form=0;
    void update(Snapshot& s,const Snapshot& old,const Result& last,bool recent,const Settings& cfg){
        auto& a=s.e4;
        const bool zoom=s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS");
        const bool interrupted=s.stop==Stop::combat||s.secondaryHeld||s.otherCombatHeld||
            (zoom&&(s.gun==6||s.gun==8));
        if(s.gun==4)a.combat="reload";
        else if(a.primary||s.gun==7||s.gun==8)a.combat="fire";
        else if(s.secondaryHeld||s.gun==6)a.combat="aim";
        else if(s.weapon==1||s.weapon==2||s.weapon>3)a.combat="weapon";
        else if(interrupted)a.combat="other";
        auto clear=[&](){
            if(waiting)a.resume="cancelled";
            *this={};
        };
        if(!s.sprint||!s.player||s.player!=old.player||s.cell!=old.cell||s.camera!=8||
           s.stop==Stop::loading||s.stop==Stop::menu||s.stop==Stop::controls||s.vanilla){
            clear();return;
        }
        if(!cfg.autoResume&&interrupted)manual=true;
        if(manual){
            if(s.stop==Stop::ok){s.stop=Stop::combat;s.guard="releaseSprintToResume";}
            a.resume="cancelled";return;
        }
        if(!recent||!old.sprint||s.external!=Yield::none||s.stop==Stop::external||
           s.stop==Stop::actor||s.stop==Stop::air||s.stop==Stop::exhausted||
           s.stop==Stop::stance||(s.stop==Stop::otherCamera&&!zoom)){
            clear();return;
        }
        if(interrupted&&!waiting&&last.applied&&!old.motion.tail()&&old.intent()){
            waiting=true;form=old.form;
        }
        if(!waiting)return;
        if(!zoom&&s.form!=form){clear();return;}
        if(!zoom&&s.move.dir==None){clear();return;}
        a.resume="waiting";
        if(!interrupted&&s.intent()&&!s.toggled&&e2Direction(s,cfg)){
            a.resumeRequest=true;waiting=false;
        }
    }
};
}
