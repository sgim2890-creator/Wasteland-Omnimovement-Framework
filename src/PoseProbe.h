#pragma once
#include "DiagonalPose.h"

namespace wof {
// The observed world basis is stored as three padded vectors, not three
// matrix rows. No output from this probe is a writable engine transform.
struct ProbeBasis {
    float axis[3][4];
    float x,y,z,scale;
};
static_assert(sizeof(ProbeBasis)==64);
struct ProbeTransform {
    bool valid=false;
    float x=nanf32,y=nanf32,z=nanf32,qx=nanf32,qy=nanf32,qz=nanf32,qw=nanf32;
    static ProbeTransform decode(const ProbeBasis& b) noexcept {
        if(!(b.scale>.01f&&b.scale<100&&std::abs(b.x)<1e7f&&std::abs(b.y)<1e7f&&
             std::abs(b.z)<1e7f))return {};
        const auto& m=b.axis;
        for(int i=0;i<3;++i){
            const auto &u=m[i],&v=m[(i+1)%3];
            const float length=u[0]*u[0]+u[1]*u[1]+u[2]*u[2];
            if(!(std::abs(length-1)<.03f&&std::abs(u[0]*v[0]+u[1]*v[1]+u[2]*v[2])<.03f))return {};
        }
        const float determinant=m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1])
            +m[0][1]*(m[1][2]*m[2][0]-m[1][0]*m[2][2])
            +m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0]);
        if(!(std::abs(determinant-1)<.04f))return {};
        const float trace=m[0][0]+m[1][1]+m[2][2];
        float q[4];
        if(trace>0){
            q[0]=m[1][2]-m[2][1];q[1]=m[2][0]-m[0][2];q[2]=m[0][1]-m[1][0];
            q[3]=trace+1;
        }else{
            int i=m[1][1]>m[0][0]?1:0;
            if(m[2][2]>m[i][i])i=2;
            const int j=(i+1)%3,k=(i+2)%3;
            q[i]=1+m[i][i]-m[j][j]-m[k][k];
            q[j]=m[i][j]+m[j][i];q[k]=m[i][k]+m[k][i];q[3]=m[j][k]-m[k][j];
        }
        const float norm=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
        if(!(norm>.001f))return {};
        const float inv=(q[3]<0?-1.f:1.f)/norm;
        return {true,b.x,b.y,b.z,q[0]*inv,q[1]*inv,q[2]*inv,q[3]*inv};
    }
    float yaw()const noexcept {
        // Same convention as UpperBodyProbe (+Y forward, +X right).
        const float dx=2*(qx*qy-qz*qw),dy=1-2*(qx*qx+qz*qz);
        return valid&&dx*dx+dy*dy>.01f?std::atan2(dx,dy):nanf32;
    }
};
struct PoseProbeSample {
    static constexpr int count=27;
    int level=0,poseLevel=0;  // graph evidence vs read-only skeleton evidence
    U bones=0,rigSerial=0;    // verified parent edges, not HKX track numbers
    bool overrideCommand=false;
    float baseline=nanf32,delta=0,submitted=nanf32,readback=nanf32,spineYawDelta=nanf32;
    const char* status="disabled";
    ProbeTransform world[count]{},root{},com{},pelvis{},leftThigh{},rightThigh{},spine{};
    void classify() noexcept {
        root=world[0];com=world[1];pelvis=world[2];spine=world[3];
        leftThigh=world[16];rightThigh=world[19];
        constexpr U required=0x3fu|(1u<<16)|(1u<<19);
        poseLevel=(bones&1u)?1:0;
        if((bones&required)==required){
            poseLevel=2;
            if(root.valid&&com.valid&&pelvis.valid&&spine.valid&&world[4].valid&&
               world[5].valid&&leftThigh.valid&&rightThigh.valid)poseLevel=3;
        }
    }
};

class PoseProbe {
    struct Identity {
        P player{},cell{},loaded{},top{},manager{};
        U epoch{},form{},revision{},rig{};
        uint64_t pose{},request{},session{};
        bool operator==(const Identity&)const=default;
    };
    struct History {
        Identity id{};
        uint64_t frame=0;
        double stamp=0;
        float prior=nanf32,relative=nanf32;
    } previous_{};
    static Identity identity(const Snapshot& s,P manager,U generation,U rig) noexcept {
        return {s.player,s.cell,s.clock.loaded,s.clock.root,manager,generation,s.form,
                s.revision,rig,s.pose.generation,s.pose.request,s.sector.session};
    }
    static bool context(const Snapshot& s,P manager,U generation,double stamp) noexcept {
        return generation&&s.frame&&s.player&&s.cell&&s.form&&manager&&s.clock.manager==manager&&
            s.clock.loaded&&s.clock.root&&s.settingsEnabled&&s.camera==8&&s.ground==1&&
            s.weapon==3&&s.e4.weaponType==9&&s.e4.graphAvailable==1&&!externalAnimation(s)&&
            (s.stop==Stop::ok||s.stop==Stop::combat||s.stop==Stop::limited)&&
            std::isfinite(stamp)&&stamp>=s.time&&stamp-s.time<.075;
    }
    static bool active(const Snapshot& s,const Snapshot::PostureSample& sample) noexcept {
        return s.pose.held&&s.pose.generation&&s.pose.request&&s.pose.graph==48&&
            !s.pose.pending&&!s.pose.leaving&&!s.pose.transient&&!s.e4.token.pending&&
            !s.slide.reserve&&s.slide.mask!=1&&s.sector.virtualPose&&
            !inFrontSector(s.move.dir)&&wantArms(s)&&
            std::isfinite(sample.turnGoal)&&std::abs(sample.parentCommand)<=25&&
            std::abs(sample.parentRead)<=25;
    }
    static float readParent(const Snapshot&,P,U,bool(*)(U,uint64_t)) noexcept;
public:
    static constexpr int count=PoseProbeSample::count;
    static constexpr const char* names[count]={
        "Root","COM","Pelvis","SPINE1","SPINE2","Chest","LArm_Collarbone","RArm_Collarbone",
        "Neck","HEAD","RArm_UpperArm","RArm_ForeArm1","RArm_ForeArm2","RArm_ForeArm3",
        "RArm_Hand","WEAPON","LLeg_Thigh","LLeg_Calf","LLeg_Foot","RLeg_Thigh","RLeg_Calf",
        "RLeg_Foot","LArm_UpperArm","LArm_ForeArm1","LArm_ForeArm2","LArm_ForeArm3","LArm_Hand"};
    static constexpr int parents[count]={-1,0,1,1,3,4,5,5,5,8,7,10,11,12,13,14,2,16,17,2,19,20,6,22,23,24,25};
    static PoseProbeSample capture(const Snapshot&,P,U,double) noexcept;
    static bool currentRig(const Snapshot&,P manager,bool pelvisOnly=false,U stopEpoch=0) noexcept;
    // Use the same pure admission and readback functions in offline tests.
    // The process-memory implementation calls these only on the main loop.
    void plan(const Snapshot& s,P manager,U generation,double stamp,bool enabled,bool writeEnabled,
              float offsetDeg,Snapshot::PostureSample& sample,PoseProbeSample& p) noexcept {
        if(!enabled){previous_={};p={};return;}
        if(!context(s,manager,generation,stamp)||p.poseLevel!=3){
            previous_={};return;
        }
        if(!active(s,sample)){previous_={};p.status="observe";return;}
        p.level=1;
        const auto key=identity(s,manager,generation,p.rigSerial);
        const float relative=wrap(p.spine.yaw()-p.com.yaw());
        if(!std::isfinite(relative)){previous_={};p.status="axis";return;}
        p.level=2;p.baseline=sample.parentCommand;
        const auto prev=previous_;
        if(prev.id==key&&(prev.frame>=s.frame||stamp<=prev.stamp)){p.status="duplicate";return;}
        const bool continuous=prev.id==key&&stamp-prev.stamp<=.12;
        previous_={key,s.frame,stamp,nanf32,relative};
        if(!continuous){p.status="warmup";return;}
        p.spineYawDelta=wrap(relative-prev.relative)*180.f/pi;
        if(std::isfinite(prev.prior)){
            if(std::abs(prev.prior-sample.parentRead)>.0001f){
                p.status="graphChanged";return;
            }
            // The previous command survived to a subsequent sample. The
            // measured angle is not proof of causality or rendered output.
            p.level=5;
        }
        if(!writeEnabled||!std::isfinite(offsetDeg)){p.status="observe";return;}
        // Rebase on the current upstream estimate, never last frame's REAL.
        // The caller enables this only for the non-feedback E4 setting.
        const float next=std::clamp(p.baseline+std::clamp(offsetDeg,-2.f,2.f),-25.f,25.f);
        p.delta=next-p.baseline;
        p.overrideCommand=std::abs(p.delta)>.0001f||std::isfinite(prev.prior);
        if(p.overrideCommand)sample.parentCommand=next;
        p.status=p.overrideCommand?"candidate":"baseline";
    }
    void receipt(const Snapshot& s,P manager,U generation,const Snapshot::PostureSample& sample,
                 PoseProbeSample& p,float read) noexcept {
        if(!p.overrideCommand||previous_.frame!=s.frame||previous_.id!=identity(s,manager,generation,p.rigSerial))return;
        const bool accepted=!std::strcmp(sample.parentStatus,"submitted");
        if(!accepted&&std::strcmp(sample.parentStatus,"deadband")){p.status=sample.parentStatus;return;}
        if(accepted){
            p.level=std::max(p.level,3);
            p.submitted=sample.parentCommand;
        }
        p.readback=read;
        if(!(std::abs(read-sample.parentCommand)<=.0001f)){
            p.status="unconfirmed";return;
        }
        if(accepted)p.level=std::max(p.level,4);
        if(std::abs(p.delta)>.0001f&&(accepted||p.level==5))previous_.prior=read;
        p.status=accepted?"verifiedREAL":"retainedREAL";
    }
    PoseProbeSample prepare(const Snapshot& s,P manager,U generation,double stamp,bool enabled,
                            bool writeEnabled,float offsetDeg,Snapshot::PostureSample& sample) noexcept {
        auto p=enabled?capture(s,manager,generation,stamp):PoseProbeSample{};
        plan(s,manager,generation,stamp,enabled,writeEnabled,offsetDeg,sample,p);
        return p;
    }
    void finish(const Snapshot& s,P manager,U generation,bool(*fresh)(U,uint64_t),
                const Snapshot::PostureSample& sample,PoseProbeSample& p) noexcept {
        if(!p.overrideCommand)return;
        const bool read=!std::strcmp(sample.parentStatus,"submitted")||!std::strcmp(sample.parentStatus,"deadband");
        receipt(s,manager,generation,sample,p,read?readParent(s,manager,generation,fresh):nanf32);
    }
};
}
