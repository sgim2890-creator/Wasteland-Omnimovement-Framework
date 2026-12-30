#pragma once
#include "MultiBone.h"
#include <cstring>
namespace wof {
// A failed batch never initiates a single pulse in the same publication.
// Only the original verified channel, with its own zero probe, may take over.
struct BodyRoute {
    U epoch{},revision{},rig{};
    const char* fallback=nullptr;
    int ceiling=4,lastStage=0;
    const char* select(MotionOptions& o,U generation,U rev,const PoseProbeSample& p,
                       bool singleReady,bool batchReady) noexcept {
        if(epoch!=generation||revision!=rev||rig!=p.rigSerial){
            epoch=generation;revision=rev;rig=p.rigSerial;fallback=nullptr;ceiling=4;
        }
        if(o.singleTest)return "none";
        if(o.stage==0){
            if(o.jointSet&&o.jointSet!=2){o.directBoneWrite=false;return "jointOutsideStage";}
            return "none";
        }
        if(!singleReady)return "noOverlay";
        if(!batchReady||!o.batchAllowed){fallback="batchUnavailable";ceiling=0;}
        if(ceiling&&p.poseLevel==3){
            for(int j:MultiBone::joints){
                if(MultiBone::threshold(j)>std::min(o.stage,ceiling)+1)continue;
                BoneSample v=BoneAccess::reference(p,j);
                if(std::strcmp(v.status,"reference")){
                    fallback="missingGeometry";
                    ceiling=std::min(ceiling,MultiBone::threshold(j)-2);
                }
            }
        }
        o.stage=lastStage=std::min(o.stage,ceiling);
        // Never substitute another bone for an isolation request.
        if(o.jointSet){
            bool found=false;
            for(int j:MultiBone::joints)if(selected(o.jointSet,j))
                found=o.stage?MultiBone::threshold(j)<=o.stage+1:j==3;
            if(!found){o.directBoneWrite=false;return fallback?fallback:"jointOutsideStage";}
        }
        return fallback?fallback:"none";
    }
    void observe(const char* state) noexcept {
        for(auto reason:{"noBatchGate","noBatchAngle","noBindings","noGeometry","unconfirmed"})
            if(!std::strcmp(state,reason)){
                fallback=reason;
                ceiling=lastStage>1?1:0;
            }
    }
    static constexpr int track(int j) noexcept {
        // Only the allowlisted HKX; never an index into engine object memory.
        return j==2?2:j==3?9:j==4?10:j==6?14:j==7?20:j==8?12:-1;
    }
    static bool selected(int jointSet,int j) noexcept {
        return !jointSet||(jointSet==1&&j==2)||(jointSet==2&&j==3)||
               (jointSet==3&&j==4)||(jointSet==4&&j==8)||(jointSet==5&&j==6)||(jointSet==6&&j==7);
    }
};
}
