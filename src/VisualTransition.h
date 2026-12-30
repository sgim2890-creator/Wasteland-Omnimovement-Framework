#pragma once
#include "MotionMath.h"
namespace wof::motion {
// Seconds of *simulation*. No writes to controls, physics, Graph speed or camera.
// Continuous world-space heading change. An in-place look has no heading.
struct TurnResponse {
    V filtered{}, prior{}, heading{};
    double bend=0, turnMs=0;
    bool live=false;
    void advance(V world,double dt) {
        if(!clockOK(dt)||!world.ok()){*this={};return;}
        prior=filtered;
        // Low pass differentiated positions before calculating accelerations.
        const double alpha=-std::expm1(-dt/.032);
        filtered=filtered+(world-filtered)*alpha;
        const double n=world.length();
        bend*=std::exp(-dt/.070);
        if(n>35){
            const V u=world*(1/n);
            if(live){
                const double dot=std::clamp(heading.dot(u),-1.,1.);
                const double angle=std::atan2(std::abs(heading.cross(u).z),dot);
                bend=std::max(bend,angle);
                const double a=-std::expm1(-dt/.060);
                auto blend=heading*(1-a)+u*a;
                // The signed turn at exactly 180 degrees is unknowable.
                heading=dot<-.95||blend.length()<.01?u:blend*(1/blend.length());
            }else heading=u;
            live=true;
        }else if(filtered.length()<20)live=false;
        turnMs=std::clamp(35.+150.*bend/3.141592653589793,35.,185.);
    }
};
// One small transient per discrete gait transition. Use local increments,
// never a saved absolute pose and never a new target on sector boundaries.
// The measured local pose may also contain the previous graph pulse. The
// discontinuity term is therefore capped and cannot be added to an old one.
struct VisualResidual {
    Q local{};
    V rate{},rot{},velocity{};
    double elapsed=0;
    bool known=false;
    V sample(Q q,bool edge,double dt,double half,double limit) {
        if(!q.valid()||!clockOK(dt)||!(limit>0&&std::isfinite(limit))){
            *this={};return {};
        }
        q=q.shortest();
        elapsed+=dt;
        if(known){
            const V step=(local.inverse()*q).log();
            if(edge&&elapsed>=.080&&step.length()<.60){
                // Match only the unpredictable part of a pose change.
                // Preserve the incoming angular tangent, not locomotion speed.
                rot=(rate*dt-step).cap(limit);
                velocity=(rate-step*(1/dt)).cap(limit*4.);
                elapsed=0;
            }else decay(rot,velocity,half,dt);
            rate=step.cap(3.*dt)*(1/dt);
        }
        known=true;local=q;
        bound(rot,velocity,limit);
        return rot;
    }
};
constexpr int jointSetting(int j){
    return j==3?0:j==4?1:j==2?2:j==6?3:j==7?4:j==8?5:-1;
}
constexpr int stageFor(int j){
    return j==3?0:j==2?1:j==4?2:j==8?3:j==6||j==7?4:99;
}
constexpr bool isolatedJoint(int selection,int j){
    return !selection||(selection==1&&j==2)||(selection==2&&j==3)||
           (selection==3&&j==4)||(selection==4&&j==8)||
           (selection==5&&j==6)||(selection==6&&j==7);
}
constexpr double radian=3.141592653589793/180.;
constexpr double jointLimit(int j){
    return (j==3?3.:j==2||j==4?2.5:1.5)*radian;
}
// The E6.2 HKX clamps each axis independently. Keep the arc of each
// composed local rotation within the original *single-axis* clamp too.
// Both spine joints are in one chain. Pelvis is a separate COM child.
constexpr double fullBodyLimit(int j){
    return (j==2?1.70:j==3?3.:j==4?2.50:j==8?1.25:.90)*radian;
}
// Stationary manual trial only. The spine clamps in the verified graph are
// 3 + 2.5 degrees. A larger trunk demand cannot be delivered by this chain.
// Isolated shoulders stay below the verified 1.5 degree per-axis limit.
constexpr double proofLimit(int j){
    return j==2?2.00*radian:j==6||j==7?1.35*radian:fullBodyLimit(j);
}
constexpr double torsoLimit=5.45*radian;
inline double torsoCap(double degrees) noexcept {
    return std::isfinite(degrees)?std::clamp(degrees,1.,5.45)*radian:0.;
}
// Leave space for the release and the next turn. Constant clipping near
// 5.45 degrees made running, cornering and stopping almost indistinguishable.
inline V softenDemand(V pose,double limit) noexcept {
    if(!pose.ok()||!(limit>0))return {};
    const double length=pose.length(),knee=.56*limit;
    if(length<=knee)return pose;
    const double margin=limit-knee;
    return pose*((knee-margin*std::expm1(-(length-knee)/margin))/length);
}

// Manual stationary comparison only. Times are simulation seconds. There is
// a measured zero on both sides of every hold, including separate shoulders.
struct ProofPulse {
    int index=-1;
    double gain=0;
    const char* label="baseline";
    static constexpr double duration(int jointSet){return jointSet?12.:32.;}
    static ProofPulse at(double elapsed,int jointSet) noexcept {
        if(!(elapsed>=0&&elapsed<duration(jointSet)))return {-1,0,"complete"};
        if(elapsed<2.)return {};
        if(elapsed>=duration(jointSet)-2.)return {-1,0,"restored"};
        constexpr const char* group[]{"front","left","right","twistLeft","twistRight",
                                       "leftCollar","rightCollar"};
        const int pulse=int((elapsed-2.)/4.);
        const double t=elapsed-2.-4.*pulse;
        // .75 up, two seconds to observe, .75 down, .5 fully neutral.
        const double u=std::clamp(std::min(t,3.5-t)/.75,0.,1.);
        return {pulse,u*u*u*(10.+u*(6.*u-15.)),
                jointSet?(pulse?"negative":"positive"):group[pulse]};
    }
    static const char* message(double elapsed,int jointSet) noexcept {
        const auto pulse=at(elapsed,jointSet);
        if(pulse.index<0)return elapsed<2.?"VISUAL PROOF START":"RETURNING";
        const double t=elapsed-2.-4.*pulse.index;
        if(t>=2.75)return "RETURNING";
        if(jointSet)return pulse.index?"LOCAL AXIS -":"LOCAL AXIS +";
        constexpr const char* marks[]{"FORWARD LEAN","LEFT LEAN","RIGHT LEAN",
            "TORSO TWIST L","TORSO TWIST R","SHOULDER TEST L","SHOULDER TEST R"};
        return marks[pulse.index];
    }
    // For an isolated trial the vector is native *joint-local* XYZ. With
    // several joints use actor-space axes and each joint's own basis.
    V target(int j,int selected,double degrees,double strength,int axis=0)const noexcept {
        if(index<0||!isolatedJoint(selected,j))return {};
        V goal{};
        if(selected){
            if(axis<0||axis>2)return {};
            const double arc=j==2?2.:j==8?1.2:j==6||j==7?1.35:std::min(2.4,degrees);
            goal=axis==0?V{arc,0,0}:axis==1?V{0,arc,0}:V{0,0,arc};
            if(index)goal=goal*(-1.);
        }else if(index>=5){
            if(index==5&&j==6)goal={0,1.35,0};
            if(index==6&&j==7)goal={0,-1.35,0};
        }else{
            const double arc=std::min(degrees,index==0?5.40:index<=2?5.20:5.00);
            V actorAxis=index==0?V{-1,0,0}:index<=2?V{0,index==1?-1.:1.,0}:V{0,0,index==3?1.:-1.};
            // Pelvis and Spine1 are COM siblings. Only the two spines sum.
            const double share=j==2?std::min(2.,arc*.38):j==3?.55*arc:
                j==4?.45*arc:j==8?-std::min(1.20,.23*arc):0.;
            goal=actorAxis*share;
        }
        return (goal*(radian*gain*strength)).cap(proofLimit(j));
    }
};
// hkbTwistModifier nodes are laid out X then Y then Z per track.
// Their predicted composition is bone-local post-multiplication, Q * X * Y * Z.
// Test this model independently against graph receipts and +/- trials. The
// inverse exists well inside the 3 degree limit; never extrapolate near poles.
struct JointAxes {
    static Q compose(V xyz) noexcept {
        return (Q::exp({xyz.x,0,0})*Q::exp({0,xyz.y,0})*Q::exp({0,0,xyz.z})).shortest();
    }
    static V project(Q toActor,V xyz) noexcept {
        return toActor.rotate(compose(xyz).log());
    }
    static V decompose(V local,bool extreme=false) noexcept {
        // The pre-clamp controller can request up to 3 x 5 degrees.
        // Keep the original 0.20 rad guard on every other graph path.
        if(!local.ok()||local.length()>(extreme?.27:.20))return {};
        const auto q=Q::exp(local);
        const auto [x,y,z]=q.v;
        return {std::atan2(2*(q.w*x-y*z),1-2*(x*x+y*y)),
                std::asin(std::clamp(2*(x*z+q.w*y),-1.,1.)),
                std::atan2(2*(q.w*z-x*y),1-2*(y*y+z*z))};
    }
};

// Compare two time scales of the *same measured world velocity*. New thrust
// points along the current path, braking keeps the previous path. The lateral
// component comes from the curved path, not input sectors or view rotation.
struct TravelReaction {
    V momentum{};
    double speedMemory=0,signedChange=0;
    bool primed=false;
    struct Response{
        V force{},direction{},retained{},lateral{};
        double bend=0,acceleration=0,braking=0;
    };
    Response sample(V v,double dt,Q toActor) noexcept {
        if(!clockOK(dt)||!v.ok()||!toActor.valid()){*this={};return {};}
        if(!primed){momentum=v;speedMemory=v.length();primed=true;return {};}
        const double speed=v.length(),oldSpeed=momentum.length();
        const V u=v*(1/std::max(80.,speed)),old=momentum*(1/std::max(80.,oldSpeed));
        const V change=v-momentum;
        // 105 ms velocity memory. Vertical motion has no input here.
        const double a=-std::expm1(-dt/.105);
        Response r;
        r.force=toActor.rotate(change*(1./210.)).cap(1.);
        // Preserve signed changes until the last step. Alternating XY
        // increments at constant speed otherwise drive both thrust *and*
        // braking in the same direction. Average magnitudes separately to
        // avoid interpreting a uniformly turning velocity as acceleration.
        signedChange+=(speed-speedMemory-signedChange)*(-std::expm1(-dt/.024));
        speedMemory+=(speed-speedMemory)*a;
        const double dv=signedChange/190.;
        const auto envelope=[](double x){return std::clamp((x-.16)/.84,0.,1.);};
        r.acceleration=envelope(dv);
        r.braking=envelope(-dv);
        r.direction=toActor.rotate(u)*r.acceleration;
        r.retained=toActor.rotate(old)*r.braking;
        const double cross=u.cross(old).z;
        const double confidence=std::clamp((u.dot(old)+.98)*3.,0.,1.);
        r.bend=std::clamp(std::min(speed,oldSpeed)*cross/150.,-1.,1.)*confidence;
        r.lateral=toActor.rotate({u.y,-u.x,0})*r.bend;
        momentum=momentum+change*a;
        return r;
    }
};

// Direction edges are measured in world space. Hysteresis admits one
// residual for a sustained turn. Neither view yaw nor crossing an octant
// on a circular path retriggers the spring.
struct DirectionEdge {
    bool turning=false;
    bool advance(const TurnResponse& h){
        // A physical reversal can drive the filtered speed through zero
        // for one tick while both adjacent speed samples remain large.
        if(!h.live){turning=false;return false;}
        if(h.bend<16*radian)turning=false;
        if(turning||h.bend<32*radian)return false;
        turning=true;return true;
    }
};

// Extend a brief acceleration pulse over the torso's response window.
// The channels are vectors in world space; a new pulse replaces the
// existing envelope. It never adds energy to repeated reversals.
struct DriveEnvelope {
    V stored{};
    V step(V force,Q toActor,double dt,double release){
        if(!clockOK(dt)||!force.ok()||!toActor.valid()||!(release>0)){
            stored={};return {};
        }
        stored=stored*std::exp(-dt/release);
        V current=toActor.rotate(stored);
        if(force.dot(current)<0||force.length()>current.length()){
            stored=toActor.inverse().rotate(force);
            return force;
        }
        return current;
    }
};
}
