#pragma once
#include "Recorder.h"

namespace wof {
// A poll edge, not a hardware interrupt. Session IDs in SlideController are
// input frame IDs. A second press during a glide is a separate transaction.
struct RequestTrace66 {
    std::uint64_t current=0,input75=0;
    bool authorized=false,started=false,ending=false;
    const char* dir="none";
    void update(Recorder& log,const Snapshot& s,const Snapshot& old){
        const auto& x=s.slide;
        const auto& prev=old.slide;
        auto emit=[&](const Snapshot& a,std::uint64_t req,const char* stage,const char* reason,
                      bool qualified,const char* direction){
            log.log("E66Request frame=%llu request=%llu stage=%s wall=%.6f sim=%.6f reason=%s qualified=%d owner=%s session=%llu dir=%s combatButtons=%u adsTail=%d handoff=%d shift=%d actorSprint=%d graphSprint=%d primary=%d secondary=%d gun=%d",
                a.frame,req,stage,a.time,a.clock.simTime,reason,int(qualified),a.slide.owner,
                a.slide.id,direction,a.combatButtons,int(a.slide.adsTail),int(a.slide.nativeHandoff),
                int(a.sprint),int(a.vanilla),a.e4.sprinting,int(a.e4.primary),int(a.secondaryHeld),a.gun);
        };
        // A grant at input time isn't a write. Wait for the filter receipt.
        if(current&&prev.id==current&&prev.write&&!started){
            emit(old,input75,"PropulsionStarted","filterWrite",true,dir);
            started=true;
            emit(old,input75,"Active","filterWrite",true,dir);
        }
        if(current&&x.id!=current){
            const char* why=std::strcmp(prev.exit,"none")?prev.exit:
                std::strcmp(prev.cancel,"none")?prev.cancel:"sessionChanged";
            emit(s,input75,started&&!std::strcmp(why,"duration")?"Completed":"Cancelled",why,true,dir);
            *this={};
        }
        if(x.physicalEdge){
            const char* direction=labels[s.move.dir];
            const bool accepted=x.keyEdge&&x.id==s.frame&&x.eligible==1&&x.reserve;
            const char* reason=std::strcmp(x.reject,"none")?x.reject:x.input;
            emit(s,s.frame,"PhysicalInput","keyPoll",false,direction);
            emit(s,s.frame,"InputReceived",x.input,false,direction);
            emit(s,s.frame,"EligibilityCheck",reason,accepted,direction);
            emit(s,s.frame,"SprintOwnership",s.unifiedGraph?"unified":"legacy",accepted,direction);
            if(x.buffered75)emit(s,s.frame,"Buffered",x.waiting,true,direction);
            else if(!accepted)emit(s,s.frame,"Rejected",reason,false,direction);
            else{
                current=input75=s.frame;dir=direction;
                emit(s,input75,"SlideRequested",x.gate,true,dir);
                emit(s,input75,"PosePending",x.waiting,true,dir);
            }
        }
        if(!x.physicalEdge&&x.buffered75&&x.reserve&&x.eligible==1&&x.id==s.frame){
            current=x.id;input75=x.buffered75;dir=labels[s.move.dir];
            emit(s,input75,"SlideRequested","readmitted",true,dir);
            emit(s,input75,"PosePending",x.waiting,true,dir);
        }
        if(!current||current!=x.id)return;
        if(x.authorized&&!authorized){
            authorized=true;
            emit(s,input75,"MovementAuthorized",x.drivePath,true,dir);
        }
        if(x.adsTail!=prev.adsTail||s.sprint!=old.sprint||s.combatButtons!=old.combatButtons)
            emit(s,input75,"InputChange",x.adsTail?"adsTail":"control",true,dir);
        if(!ending&&(x.rising||std::strcmp(x.cancel,"none"))){
            ending=true;emit(s,input75,"Recovering",x.cancel,true,dir);
        }
        if(std::strcmp(x.exit,"none")){
            emit(s,input75,started&&!std::strcmp(x.exit,"duration")?"Completed":"Cancelled",x.exit,true,dir);
            *this={};
        }
    }
};
}

