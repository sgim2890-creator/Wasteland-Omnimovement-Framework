#pragma once
#include "SlideWitness.h"
#include <cstdio>

namespace wof {
// UI is read only. Report the prior completed filter update as the receipt,
// and the current input as a request. Never label an authorization a write.
struct SlidePanel66a {
    double next=0,until=0;
    U epoch=0;
    const char* last="none";
    bool format(char (&msg)[480],const Snapshot& s,const Snapshot& old,U gen,
                bool korean,bool display,const char* preset,bool rich){
        const auto& x=s.slide;
        if(!gen||epoch!=gen){*this={};epoch=gen;}
        const bool prior=old.frame+1==s.frame&&old.e4.token.generation==gen&&
            s.time>old.time&&s.time-old.time<.12&&s.player==old.player;
        const bool powered=prior&&x.id&&old.slide.id==x.id&&old.slide.write&&x.authorized;
        const char* reason=x.physicalEdge&&std::strcmp(x.reject,"none")?x.reject:
            prior&&old.slide.authorized&&!old.slide.write&&std::strcmp(old.slide.reject,"none")?
            old.slide.reject:std::strcmp(x.cancel,"none")&&std::strcmp(x.cancel,"duration")?x.cancel:nullptr;
        if(reason){last=reason;until=s.time+2.5;}
        if(!display||s.camera!=8||s.time<next)return false;
        next=s.time+(rich?(x.id?.2:.65):2.5);
        const auto drive=SlideDrive::read(s);
        const char* other=drive.external()||externalAnimation(s)?"ACTIVE":
            drive.clear()&&x.providerVerified&&x.idle==0?"CLEAR":"?";
        const char* phase=powered?"ACTIVE":x.cleanupID?"CLEANUP":x.id?x.state:
            x.proof?"READY":x.gate;
        const char* owner=powered?"WOF":x.id&&x.authorized?"PENDING":x.id?x.owner:"-";
        char detail[168]{};
        if(powered){
            char heading[28]="-";
            if(x.actual>=40&&std::isfinite(x.error))std::snprintf(heading,sizeof(heading),"%.1f°",x.error);
            std::snprintf(detail,sizeof(detail),"%s %.0f%% · %.2f m · %s %s | ADS %s · %s",
                korean?"진행":"Progress",100.*x.progress,x.distance/SlideOptions::unitsPerMeter,
                korean?"방향 오차":"Error",heading,(s.secondaryHeld||s.gun==6||s.gun==8)?"ON":"OFF",
                s.gun==4?"RELOAD":s.e4.primary?"FIRE":x.poseStage);
        }else if(s.time<until||!x.proof){
            std::snprintf(detail,sizeof(detail),"%s %s · %s",korean?"최근 제한":"Last guard",
                s.time<until?last:x.gateCause,x.gate);
        }
        std::snprintf(msg,sizeof(msg),"%s · %s | %s %s · %s %s | Graph %s · %s %s | %s | %s",
            s.unifiedGraph?"UnifiedGraph":"LegacyForward",preset,
            korean?"활주":"Slide",phase,korean?"담당":"Owner",owner,
            s.e4.graphAvailable==1&&s.e4.driven>=0?"OK":"?",korean?"외부":"External",other,
            x.drivePath,detail);
        return true;
    }
};
}

