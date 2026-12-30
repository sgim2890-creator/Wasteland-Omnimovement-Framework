#pragma once
#include "MotionMath.h"
#include <cstring>
#include "PoseProbe.h"

namespace wof {
// A pulse targets one local hkbTwistModifier on one active player's graph.
// Neither a NiNode nor the observed BSFlattenedBoneTree is writable here.
struct BoneSample {
    int level=0,slot=0;
    bool sent=false,accepted=false,consumed=false,gate=false;
    float command=nanf32,readback=nanf32,priorCommand=nanf32,latch=nanf32;
    float localDeltaDeg=nanf32,worldDeltaDeg=nanf32,childDeltaDeg=nanf32,childShift=nanf32;
    float rawLocal[4]{nanf32,nanf32,nanf32,nanf32};
    float rawWorld[4]{nanf32,nanf32,nanf32,nanf32};
    float childWorld[4]{nanf32,nanf32,nanf32,nanf32};
    const char* status="disabled";
};
class BoneAccess {
    friend class MultiBone; // Reuse the single-channel safety gates and geometry.
    using Q=motion::Q;
    using V=motion::V;
    struct Keys {
        P player{},cell{},loaded{},top{},graph{};
        U epoch{},form{},revision{},rig{};
        int slot{};
        bool operator==(const Keys&)const=default;
    } key{};
    struct Geometry {
        Q local{},world{},child{},childWorld{};
        V childOffset{};
    } previous{};
    uint64_t frame{};
    double stamp{},issued{};
    float pendingAngle{},step{};
    unsigned misses{};
    bool pending{},armed{},blocked{};
    static Q rotation(const ProbeTransform& v) noexcept {
        return Q{{v.qx,v.qy,v.qz},v.qw}.shortest();
    }
    static void storeQ(float (&v)[4],Q q) noexcept {
        v[0]=float(q.v.x);v[1]=float(q.v.y);v[2]=float(q.v.z);v[3]=float(q.w);
    }
    static float component(V v,int axis) noexcept {
        return float((axis==0?v.x:axis==1?v.y:v.z)*(180./3.14159265358979323846));
    }
    static bool geometry(int joint,const PoseProbeSample& pose,Geometry& g,BoneSample& sample) noexcept {
        const int parent=PoseProbe::parents[joint],child=childOf(joint);
        for(const int i:{parent,joint,child}){
            const auto& t=pose.world[i];
            if(!(pose.bones&(1u<<i))||!t.valid||
               !(std::abs(t.qw*t.qw+t.qx*t.qx+t.qy*t.qy+t.qz*t.qz-1.f)<.001f))return false;
        }
        const auto& a=pose.world[parent];
        const auto& b=pose.world[joint];
        const auto& c=pose.world[child];
        const auto inv=rotation(a).inverse();
        g.world=rotation(b);g.childWorld=rotation(c);
        g.local=(inv*g.world).shortest();
        g.child=(inv*g.childWorld).shortest();
        // Express both the child and joint in the same parent basis so
        // translation/rotation of the actor in the world does not fake slip.
        g.childOffset=inv.rotate({c.x-b.x,c.y-b.y,c.z-b.z});
        if(!g.childOffset.ok()||g.childOffset.length()<.01||g.childOffset.length()>200)return false;
        storeQ(sample.rawLocal,g.local);storeQ(sample.rawWorld,g.world);storeQ(sample.childWorld,g.childWorld);
        return true;
    }
    static bool actor(const Snapshot& s,bool isolated=false,bool prepare=false,U generation=0) noexcept {
        // Receipt for the *current* WOF sprint STOP, during its pending
        // animation blend only. It cannot authorize a slide or a speed write.
        const auto& t=s.e4.token;
        const bool beforeMask=isolated&&prepare&&generation&&t.generation==generation&&
            t.id&&s.slide.prepTicket==t.id&&t.pending&&t.watchArmed&&t.proof&&
            ownsEvents(s.e4.mode)&&t.owner&&!std::strcmp(t.owner,"WOF")&&
            !t.stopCancelled&&!t.extraStops&&!s.e4.queued&&std::isfinite(t.firstStop)&&
            s.vanilla&&s.e4.sprinting==1&&s.pose.graph==0&&(s.gun==0||s.gun==5)&&
            s.slide.id&&s.slide.lower&&s.slide.reserve&&s.slide.eligible==1&&
            !s.slide.authorized&&!s.slide.dispatch&&!s.slide.sent&&!s.slide.write&&!s.slide.off&&
            s.slide.state&&!std::strcmp(s.slide.state,"Requested")&&s.stop==Stop::limited&&
            s.guard&&!std::strcmp(s.guard,"slideExclusive")&&!combatPelvis(s);
        if(prepare&&!beforeMask)return false;
        const bool lower=isolated&&combatPelvis(s);
        return s.settingsEnabled&&s.player&&s.cell&&s.form&&s.clock.loaded&&s.clock.root&&
            s.camera==8&&s.ground==1&&s.weapon==3&&s.e4.weaponType==9&&
            (lower||((s.stop==Stop::ok||beforeMask)&&actorGate(s.flags,s.actions).stop==Stop::ok))&&!s.sneakEdge&&!s.jumpEdge&&
            s.e4.driven==0&&s.e4.graphAvailable==1&&!externalAnimation(s)&&
            (lower||(!s.e4.primary&&!s.secondaryHeld))&&!s.otherCombatHeld&&(!s.slide.reserve||beforeMask)&&
            s.slide.mask==0&&!s.pose.pending&&!s.pose.transient&&!s.pose.leaving&&
            (!s.e4.token.pending||beforeMask)&&!s.toggled&&!s.requested&&
            (s.pose.graph==0||(s.pose.graph==48&&s.pose.held))&&
            (!s.vanilla||s.e4.token.proof);
    }
public:
    using Fresh=bool(*)(U,uint64_t);
    struct Mail {
        float slot=nanf32,input=nanf32,latch=nanf32;
        bool gate=false;
    };
    static constexpr int channel(int joint,int axis) noexcept {
        const int offset=joint==2?0:joint==3?3:joint==4?6:joint==6?9:joint==7?12:joint==8?15:-1;
        return offset>=0&&axis>=0&&axis<3?offset+axis+1:0;
    }
    static constexpr int childOf(int joint) noexcept {
        return joint==2?16:joint==3?4:joint==4?5:joint==6?22:joint==7?10:joint==8?9:-1;
    }
    // Passive OFF reference from an already captured, parent-checked pose.
    // Never call the transport or claim a Graph receipt.
    static BoneSample reference(const PoseProbeSample& p,int joint) noexcept {
        BoneSample sample;
        Geometry g{};
        if(channel(joint,0)&&p.poseLevel==3&&geometry(joint,p,g,sample))sample.status="reference";
        return sample;
    }
    void reset() noexcept {*this={};}
    bool outstanding()const noexcept {return pending;}
    BoneSample update(const Snapshot&,P,U,double,Fresh,const PoseProbeSample&,bool enabled,bool owned,
                      int joint,int axis,float degrees) noexcept;

    // receive() reads the engine's consumed copy. put() commits the slot
    // LAST; until then the pulse cannot enable any bone. The preflight uses
    // a real zero angle and must be observed before admitting a nonzero.
    template<class Read,class Put>
    BoneSample cycle(const Snapshot& s,P manager,U generation,double now,Fresh fresh,const PoseProbeSample& pose,
                     bool enabled,bool owned,int joint,int axis,float degrees,Read receive,Put put) noexcept {
        BoneSample out;
        out.slot=channel(joint,axis);
        if(!enabled&&!pending){reset();return out;}
        const Keys live{s.player,s.cell,s.clock.loaded,s.clock.root,manager,generation,s.form,s.revision,
                        pose.rigSerial,out.slot};
        if(!out.slot||!manager||s.clock.manager!=manager||!generation||!s.frame||!fresh||
           !fresh(generation,s.frame)||!actor(s)||!std::isfinite(degrees)||std::abs(degrees)>10.f||
           !pose.rigSerial||pose.poseLevel!=3||!(now>=s.time&&now-s.time<.075)){
            reset();out.status="blocked";return out;
        }
        Geometry current;
        if(!geometry(joint,pose,current,out)){reset();out.status="noGeometry";return out;}
        out.level=1;
        if(key!=live||now<stamp||s.frame<frame){reset();key=live;}
        if(blocked){if(!enabled||!owned)reset();out.status="suspended";return out;}
        if(frame==s.frame){out.status="duplicate";return out;}
        if(frame&&now-stamp>.12)armed=false;
        if(frame&&now-stamp>0&&now-stamp<=.12){
            out.localDeltaDeg=component((previous.local.inverse()*current.local).log(),axis);
            out.worldDeltaDeg=component((previous.world.inverse()*current.world).log(),axis);
            const auto change=previous.local.inverse()*current.child*previous.child.inverse()*previous.local;
            out.childDeltaDeg=component(change.log(),axis);
            out.childShift=float((current.childOffset-previous.childOffset).length());
        }
        frame=s.frame;stamp=now;previous=current;
        Mail m;
        if(const auto why=receive(out.slot,m)){reset();out.status=why;return out;}
        out.latch=m.latch;out.gate=m.gate;
        const bool retire=!enabled||!owned;
        if(pending){
            out.priorCommand=pendingAngle;
            if(m.slot==float(out.slot)&&m.input==pendingAngle){
                if(retire||now-issued>.12){
                    const auto why=put(0,0,out);
                    reset();out.status=why?why:"retired";
                }else out.status="awaitGraph";
                return out;
            }
            pending=false;
            if(m.slot==0&&m.input==0&&m.gate&&std::abs(m.latch-pendingAngle)<.0001f&&now-issued<=.12){
                out.consumed=true;armed=true;misses=0;
                out.level=pendingAngle!=0?4:2;
                // A matching measured response is still not a render receipt.
                if(out.level==4&&std::abs(step)>.03f&&std::abs(out.localDeltaDeg-step)<.5f*std::abs(step)&&
                   std::abs(out.childDeltaDeg-step)<.65f*std::abs(step)&&out.childShift>.001f)
                    out.level=5;
            }else{
                armed=false;
                if(++misses>=3){blocked=true;out.status="unconfirmed";return out;}
            }
        }
        // Do not clear an unrecognized publication after ownership change.
        if(retire){reset();out.status="retired";return out;}
        if(m.slot!=0||m.input!=0){armed=false;out.status="occupied";return out;}
        const float target=armed?degrees:0;
        out.command=target;
        if(const auto why=put(out.slot,target,out)){
            blocked=true;out.status=why;return out;
        }
        pending=true;issued=now;step=target-(out.consumed?pendingAngle:0);pendingAngle=target;
        if(target!=0)out.level=std::max(out.level,3);
        out.status=out.level==5?"motionObserved":out.level==4?"evaluated":armed?"queued":"probeZero";
        return out;
    }
};
}
