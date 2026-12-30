#pragma once
#include "BoneAccess.h"
#include "VisualTransition.h"
#include "ComparePulse.h"

namespace wof {
// E6.2 batch. Track numbers are fixed ONLY in the separately verified
// private graph. All C++ lookups use the named PoseProbe inventory.
class MultiBone {
public:
    using Fresh=BoneAccess::Fresh;
    static constexpr int joints[6]={2,3,4,6,7,8};
    static constexpr int threshold(int j) noexcept {
        return j==2||j==3?2:j==4?3:j==8?4:j==6||j==7?5:99;
    }
    static constexpr U stageMask(int stage) noexcept {
        U bits=0;
        if(stage>=2&&stage<=5)
            for(int j:joints)if(threshold(j)<=stage)bits|=1u<<j;
        return bits;
    }
    static constexpr float limit(int j) noexcept {
        return j==2||j==4?2.5f:j==3?3.f:1.5f;
    }
    struct Targets {
        float degrees[9][3]{};
        bool fullBody=false;
        float torsoDegrees=5.45f;
        bool beforeMask=false,proofOnly=false;
        bool expanded=false,extreme=false;
        double factor=1.;
    };
    struct Budget {
        U jointClamp=0;
        bool torsoClamp=false,stepClamp=false;
        double pre=0,post=0,limit=0;
        double before[9]{};
        const char* reason()const noexcept{
            return stepClamp?"step":torsoClamp?(jointClamp?"jointAndTorso":"torso"):jointClamp?"joint":"none";
        }
    };
    struct Mail {
        float slot=nanf32,single=nanf32;
        U gates=0;
        Targets input{},latch{};
    };
    struct Batch {
        BoneSample samples[9][3]{};
        U mask=0;
        int active=0,stage=0,level=0;
        const char* status="disabled";
        bool sent=false,accepted=false,consumed=false;
        Budget budget{};
    };
private:
    using Geometry=BoneAccess::Geometry;
    BoneAccess::Keys key{};
    Geometry prev[9]{};
    Targets last{},step{};
    uint64_t frame=0;
    double stamp=0,issueTime=0;
    bool pending=false,armed=false,blocked=false;
    unsigned misses=0;

    static bool same(const Targets& a,const Targets& b,U mask,float epsilon=0) noexcept {
        for(int j:joints)if(mask&(1u<<j))
            for(int k=0;k<3;++k)
                if(!(std::abs(a.degrees[j][k]-b.degrees[j][k])<=epsilon))return false;
        return true;
    }
    static void measure(BoneSample (&row)[3],const Geometry& a,const Geometry& b,bool linked) noexcept {
        row[1]=row[2]=row[0];
        if(!linked)return;
        const auto local=(a.local.inverse()*b.local).log();
        const auto world=(a.world.inverse()*b.world).log();
        const auto child=(a.local.inverse()*b.child*a.child.inverse()*a.local).log();
        const auto shift=float((b.childOffset-a.childOffset).length());
        for(int k=0;k<3;++k){
            row[k].localDeltaDeg=BoneAccess::component(local,k);
            row[k].worldDeltaDeg=BoneAccess::component(world,k);
            row[k].childDeltaDeg=BoneAccess::component(child,k);
            row[k].childShift=shift;
        }
    }
    static void record(Batch& out,const char* state) noexcept {
        out.status=state;
        for(int j:joints)if(out.mask&(1u<<j))
            for(auto& v:out.samples[j]){
                v.status=state;
                v.sent=out.sent;
                v.accepted=out.accepted;
                v.consumed=out.consumed;
                out.level=std::max(v.level,out.level);
            }
    }
public:
    void reset() noexcept {*this={};}
    bool outstanding()const noexcept {return pending;}
    // The maximum possible local arc is bounded by the sum of the XYZ
    // angles even though they are sequential rotations. Bound the full
    // Spine1->Spine2->(Neck OR collar) branch too. Pelvis is a COM sibling.
    static bool constrain(const Targets& raw,U mask,Targets& result,Budget* stats=nullptr) noexcept {
        result={};
        // With a verified C/D/E chain, bound the actual local arc. The
        // earlier L1 sum of XYZ angles attenuated diagonal demands even
        // when calibration only changed the basis. The bound on a series
        // of these arcs is independent of the incoming animation pose.
        const bool extended=raw.fullBody&&(mask&stageMask(3))==stageMask(3);
        if(!(raw.factor>=1.&&raw.factor<=(raw.extreme?5.:2.)))return false;
        if(raw.factor>1.&&(!raw.expanded||!extended||mask!=stageMask(5)||raw.beforeMask))return false;
        if(raw.beforeMask&&!extended)return false;
        if(raw.proofOnly&&(!extended||raw.beforeMask))return false;
        double branch[9]{};
        for(int j:joints)if(mask&(1u<<j)){
            double length=0;
            for(float a:raw.degrees[j]){
                if(!std::isfinite(a)||std::abs(a)>180)return false;
                length+=std::abs(a);
            }
            if(extended){
                const auto& xyz=raw.degrees[j];
                motion::V angles{xyz[0],xyz[1],xyz[2]};
                const double cap=raw.expanded&&raw.factor>1.?
                    std::min(motion::labLimit(j,raw.factor),motion::fullBodyLimit(j)*raw.factor):
                    raw.proofOnly?motion::proofLimit(j):motion::fullBodyLimit(j);
                angles=angles*motion::radian;
                if(stats){
                    stats->before[j]=motion::JointAxes::compose(angles).log().length()/motion::radian;
                    if(j==3||j==4)stats->pre+=stats->before[j];
                    if(angles.length()>cap+1.e-7)stats->jointClamp|=1u<<j;
                }
                angles=angles.cap(cap);
                auto arc=motion::JointAxes::compose(angles).log().length();
                if(arc>cap){
                    if(stats&&arc>cap+1.e-7)stats->jointClamp|=1u<<j;
                    // Reproject rather than clipping an individual axis.
                    angles=motion::JointAxes::decompose(motion::JointAxes::compose(angles).log().cap(cap*.999),raw.extreme);
                    angles=angles.cap(cap);
                    arc=motion::JointAxes::compose(angles).log().length();
                }
                if(!(arc<=cap+1e-7))return false;
                branch[j]=arc;
                int k=0;
                for(double a:{angles.x,angles.y,angles.z})
                    result.degrees[j][k++]=std::abs(a)<.0001*motion::radian?0.f:float(a/motion::radian);
                continue;
            }
            const double scale=length>limit(j)?limit(j)/length:1.;
            branch[j]=length*scale;
            for(int k=0;k<3;++k){
                const float a=float(raw.degrees[j][k]*scale);
                result.degrees[j][k]=std::abs(a)<.0001f?0.f:a;
            }
        }
        if(extended){
            const double torso=branch[3]+branch[4];
            const double ceiling=motion::torsoCap(raw.torsoDegrees)*raw.factor;
            if(!(ceiling>0))return false;
            if(stats){
                stats->limit=ceiling/motion::radian;
                stats->post=std::min(torso,ceiling)/motion::radian;
                stats->torsoClamp=torso>ceiling+1.e-7;
            }
            if(raw.beforeMask){
                // This narrow exception may request a small spinal pitch
                // only. Never let a stale normal-play target use this path.
                if(torso>.9501*motion::radian)return false;
                for(int j:{2,6,7,8})if(branch[j]>0)return false;
            }
            if(torso>ceiling){
                for(int j:{3,4}){
                    auto& xyz=result.degrees[j];
                    const auto local=motion::JointAxes::compose(
                        motion::V{xyz[0],xyz[1],xyz[2]}*motion::radian).log();
                    const auto limited=motion::JointAxes::decompose(local*(ceiling/torso),raw.extreme);
                    // The post-multiply order is nonlinear. Limit the actual
                    // arc, then convert back to graph angles for publication.
                    int k=0;
                    for(double a:{limited.x,limited.y,limited.z})
                        xyz[k++]=std::abs(a)<.0001*motion::radian?0.f:float(a/motion::radian);
                }
            }
            return true;
        }
        const double total=branch[3]+branch[4]+std::max({branch[6],branch[7],branch[8]});
        if(total>4.)for(int j:joints)if(j!=2)
            for(float& v:result.degrees[j])v=float(v*(4./total));
        return true;
    }
    Batch update(const Snapshot&,P,U,double,Fresh,const PoseProbeSample&,bool,bool,int,const Targets&) noexcept;

    // Only for expanded trials. Limit the path length of a simultaneous
    // XYZ change relative to the last *consumed* batch. A return to zero
    // always wins, including safety cancellation and isolation boundaries.
    static bool limitStep(Targets& next,const Targets& previous,U mask,double dt){
        if(!(dt>0&&dt<=.12))return false;
        const double limit=std::min(6.,220.*dt);
        bool limited=false;
        for(int j:joints)if(mask&(1u<<j)){
            double delta=0,extent=0;
            for(int k=0;k<3;++k){
                extent+=std::abs(next.degrees[j][k]);
                delta+=std::abs(double(next.degrees[j][k])-previous.degrees[j][k]);
            }
            if(extent<.0001||delta<=limit)continue;
            for(int k=0;k<3;++k)next.degrees[j][k]=float(std::lerp(
                double(previous.degrees[j][k]),double(next.degrees[j][k]),limit/delta));
            limited=true;
        }
        return limited;
    }

    // Read the previous complete evaluation, stage angles with all gates
    // closed, verify each value, and publish exactly one selector last.
    template<class Read,class Put>
    Batch cycle(const Snapshot& s,P manager,U generation,double now,Fresh fresh,const PoseProbeSample& pose,
                bool enabled,bool owned,int stage,const Targets& angles,Read receive,Put put) noexcept {
        Batch out{};
        if(!enabled&&!pending){reset();return out;}
        if(!stageMask(stage)||!manager||s.clock.manager!=manager||!generation||!s.frame||!fresh||
           !fresh(generation,s.frame)||!BoneAccess::actor(s,true,angles.beforeMask,generation)||
           pose.poseLevel!=3||!pose.rigSerial||
           !(now>=s.time&&now-s.time<.075)){
            reset();out.status="blocked";return out;
        }
        Geometry g[9]{};
        const bool protectedGun=combatPelvis(s);
        if(angles.proofOnly&&(!owned||protectedGun||s.stop!=Stop::ok||(s.gun!=5&&s.gun!=1)||s.secondaryHeld||
           s.e4.primary||s.otherCombatHeld||s.intent()||s.move.dir!=None||s.jumpEdge||s.sneakEdge||
           s.vanilla||s.slide.reserve||s.slide.mask==1)){
            reset();out.status="proofGuard";return out;
        }
        int available=protectedGun?2:stage;
        for(int j:joints)if(available>=threshold(j)&&
            !BoneAccess::geometry(j,pose,g[j],out.samples[j][0]))
            available=threshold(j)-1;
        if(available<2){reset();out.status="noGeometry";return out;}
        const U mask=stageMask(available);
        out.stage=available;out.mask=mask;
        const int selector=100+available;
        const BoneAccess::Keys live{s.player,s.cell,s.clock.loaded,s.clock.root,manager,generation,
                                    s.form,s.revision,pose.rigSerial,protectedGun?-selector:selector};
        if(key!=live||now<stamp||s.frame<frame){reset();key=live;}
        if(blocked){if(!enabled||!owned)reset();out.status="suspended";return out;}
        if(frame==s.frame){out.status="duplicate";return out;}
        Targets desired;
        if(!constrain(angles,mask,desired,&out.budget)){reset();out.status="invalidAngle";return out;}
        if(protectedGun){
            // Restrict ALL weapon-state commands to the pelvis branch. No
            // upper chain contribution, even if a previous spring was large.
            for(int j:joints)if(j!=2)for(float& angle:desired.degrees[j])angle=0;
            float arc=0;
            for(float angle:desired.degrees[2])arc+=std::abs(angle);
            if(arc>.15f)for(float& angle:desired.degrees[2])angle*=.15f/arc;
        }
        if(frame&&now-stamp>.12)armed=false;
        const bool linked=frame&&now>stamp&&now-stamp<=.12;
        for(int j:joints)if(mask&(1u<<j)){
            ++out.active;
            measure(out.samples[j],prev[j],g[j],linked);
            prev[j]=g[j];
            for(int k=0;k<3;++k){
                auto& v=out.samples[j][k];
                v.slot=BoneAccess::channel(j,k);
                v.level=1;
            }
        }
        frame=s.frame;stamp=now;
        // An idle frame needs no persistent command. The graph auto-clears
        // the last pulse. Re-arm from a witnessed zero on the next motion.
        // A manual proof requires acknowledged zero commands for its
        // baseline and return controls. Ordinary idle still retires.
        const bool retire=!enabled||!owned||(!angles.proofOnly&&same(desired,{},mask));
        if(retire&&!pending){reset();record(out,"idle");return out;}
        Mail m;
        if(auto why=receive(mask,m)){reset();record(out,why);return out;}
        const bool empty=m.slot==0&&m.single==0&&same(m.input,{},mask);
        if(pending){
            if(m.slot==selector&&m.single==0&&same(m.input,last,mask)){
                if(retire||!linked||now-issueTime>.12){
                    const auto why=put(0,mask,Targets{},out);
                    reset();record(out,why?why:"retired");return out;
                }
                record(out,"awaitGraph");return out;
            }
            pending=false;
            out.consumed=empty&&linked&&now-issueTime<=.12&&m.gates==mask&&same(m.latch,last,mask,.0001f);
            if(out.consumed){armed=true;misses=0;}
            else armed=false;
            for(int j:joints)if(mask&(1u<<j))for(int k=0;k<3;++k){
                auto& v=out.samples[j][k];
                v.priorCommand=last.degrees[j][k];
                v.latch=m.latch.degrees[j][k];
                v.gate=(m.gates&(1u<<j))!=0;
                if(!out.consumed)continue;
                v.level=v.priorCommand!=0?4:2;
                const float change=step.degrees[j][k];
                // Child corroboration is invalid when the child is itself
                // receiving an independent correction in the same batch.
                if(v.level==4&&!(mask&(1u<<BoneAccess::childOf(j)))&&std::abs(change)>.03f&&
                   std::abs(v.localDeltaDeg-change)<.50f*std::abs(change)&&
                   std::abs(v.childDeltaDeg-change)<.65f*std::abs(change)&&v.childShift>.001f)
                    v.level=5;
            }
            if(!out.consumed&&++misses>=3){blocked=true;record(out,"unconfirmed");return out;}
        }
        if(retire){reset();record(out,"retired");return out;}
        if(!empty){armed=false;record(out,"occupied");return out;}
        if(angles.extreme&&angles.factor>2.&&armed&&out.consumed&&!protectedGun&&
           limitStep(desired,last,mask,now-issueTime)){
            // A decreasing gain must not keep a previous, larger budget.
            Targets bounded=angles;
            for(int j:joints)for(int k=0;k<3;++k)bounded.degrees[j][k]=desired.degrees[j][k];
            if(!constrain(bounded,mask,desired)){reset();out.status="stepLimit";return out;}
            out.budget.stepClamp=true;
            out.budget.post=0;
            for(int j:{3,4}){
                auto& v=desired.degrees[j];
                out.budget.post+=motion::JointAxes::compose(motion::V{v[0],v[1],v[2]}*motion::radian).log().length()/motion::radian;
            }
        }
        const Targets target=armed?desired:Targets{};
        for(int j:joints)if(mask&(1u<<j))for(int k=0;k<3;++k)
            out.samples[j][k].command=target.degrees[j][k];
        if(auto why=put(selector,mask,target,out)){
            blocked=true;record(out,why);return out;
        }
        for(int j:joints)if(mask&(1u<<j))for(int k=0;k<3;++k){
            auto& v=out.samples[j][k];
            if(v.command!=0)v.level=std::max(v.level,3);
            step.degrees[j][k]=v.command-(out.consumed?v.priorCommand:0.f);
        }
        pending=true;issueTime=now;last=target;
        record(out,!armed?"probeZero":out.consumed?"evaluated":"queued");
        return out;
    }
};
}
