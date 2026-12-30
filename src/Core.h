#pragma once
#include "InertiaTypes.h"
#include "CameraOptions.h"
#include "CameraProbe.h"
#include "WeaponDynamics.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <limits>
#include <cstring>
namespace wof {
using U = std::uint32_t;
using P = std::uintptr_t;
constexpr float pi = std::numbers::pi_v<float>;
constexpr float nanf32 = std::numeric_limits<float>::quiet_NaN();
enum class Backend { Hybrid, Native, Observe, BackProbe, BackTable, BackRequest, E1, E2 };
constexpr const char* names[]{"Hybrid","Native","Observe","BackProbe","BackTable","BackRequest","E1","E2"};
constexpr bool finalProbe(Backend mode){return mode==Backend::BackProbe||mode==Backend::E1||mode==Backend::E2;}
constexpr bool useEarly(Backend mode){return finalProbe(mode)||mode==Backend::BackRequest;}
constexpr bool probe(Backend mode){return useEarly(mode)||mode==Backend::BackTable;}
constexpr bool upstream(Backend mode){return mode==Backend::BackRequest||mode==Backend::BackTable;}
enum class ForwardMode { Legacy, UnifiedHybrid, FullWOFForward, Observation };
constexpr const char* forwardNames[]{"Legacy","UnifiedHybrid","FullWOFForward","Observation"};
enum class AnimationMode { Disabled, ObserveOnly, OwnedSprintForward, OwnedSprintDirectional };
constexpr const char* animationNames[]{"Disabled","ObserveOnly","OwnedSprintForward","OwnedSprintDirectional"};
constexpr bool ownsEvents(AnimationMode mode){
    return mode==AnimationMode::OwnedSprintForward||mode==AnimationMode::OwnedSprintDirectional;
}
// Per-input evidence, copied by value. Authority lives in Animation, never in the CSV.
struct Ownership {
    uint64_t id=0,intentSession=0;
    U generation=0;
    const char *owner="None",*previous="None",*reason="none",*lifecycle="Idle";
    const char *result="none",*recovery="none";
    double start=nanf32,stop=nanf32,released=nanf32,actorOff=nanf32,graphOff=nanf32;
    int actorBefore=-1,graphBefore=-1;
    bool startRequest=false,confirmed=false,stopRequest=false,stopped=false,pending=false;
    bool delayed=false,recover=false,proof=false;
    // A request may outlive the display owner and the cell it started in.
    bool cellHandoff=false,stopCancelled=false,watchArmed=false;
    unsigned extraStops=0;
    double firstRequest=nanf32,firstStop=nanf32,afterStopXY=0;
    bool partialXY=false;
    const char* watchResult="none";
};
struct Integration {
    bool waitingForValidWrite=false;
    const char *noCurrentWriteReason="none", *animationRetryResult="none";
    double retryDeadline=0;
    AnimationMode mode=AnimationMode::Disabled;
    const char* owner="Engine";
    const char* desired="Engine";
    const char* fallback="none";
    const char* failure="none";
    const char* combat="none";
    const char *stage="Idle",*cancel="none",*route="Unknown",*gateReason="none",*phase="none";
    U checked=0,failed=0,gateLine=0,thread=0,taskThread=0,attemptNo=0;
    int graphAvailable=-1,transition=-1;
    bool attempt=false,transient=false;
    float ageMs=0;
    Ownership token{};
    bool queued=false;
    uint64_t queueFrame=0,dispatchFrame=0;
    float queueAgeMs=nanf32;
    U retries=0;
    float debitBefore=nanf32,debitAfter=nanf32;
    const char *apResult="NotRequired", *apVerification="None", *apFailure="none", *apBlocked="none";
    float apNext=nanf32, apDelta=nanf32, apRecovery=nanf32, apBlockMs=0;
    bool apAutomatic=false, apDuplicatePrevented=false;
    uint64_t apVerifiedFrame=0;
    const char* apOwner="disabled";
    const char* resume="none";
    bool enter=false,exit=false,resumeRequest=false,primary=false;
    int weaponType=-1;
    int entered=-1,exited=-1,sync=-1,camera=-1,sprinting=-1,driven=-1;
};
inline const char* weaponLabel(int t){
    constexpr const char* namesByType[]={"HandToHand","OneHandSword","OneHandDagger","OneHandAxe",
        "OneHandMace","TwoHandSword","TwoHandAxe","Bow","Staff","Gun","Grenade","Mine"};
    return t>=0&&t<12?namesByType[t]:"Unknown";
}
struct PoseOptions {
    bool continuity=true,bridge=true,retry=true;
    unsigned graceMs=60,maxGraceMs=100,forwardMs=100;
    double handoff()const{return continuity?.001*std::min(forwardMs,100u):0.;}
    double grace()const{return continuity?.001*std::min({graceMs,maxGraceMs,100u}):0.;}
};
// Absent section keeps E4.3h semantics. New directions opt in as a group
// or independently. These gates never change the speed filter or AP policy.
struct OmniOptions {
    bool enabled=true,parentCompensation=false;
    bool direction[8]{true,true,false,false,false,false,false,true};
};
enum class Pace : unsigned char { Idle,Walk,Crouch,ADS,Run,Sprint,TacticalSprint,Suspended };
constexpr const char* paceNames[]{"Idle","Walk","Crouch","ADS","Run","Sprint","TacticalSprint","Suspended"};
struct SpeedOptions {
    // Presets select game-time targets. Custom values are stored separately by MCM.
    int preset=2;
    bool wideDirections=false;
    int rearMode=0; // 0 legacy, 1 per gait, 2 omni equal
    float rearRun=.8f,rearRunDiagonal=.9f,rearSprint=.8f,rearSprintDiagonal=.9f,
        rearTactical=.8f,rearTacticalDiagonal=.9f,side=1.f;
    bool smoothRear=true;
    bool enabled=false,adaptive=false,calibration=true,diagnostics=true;
    float target[8]{0,120,160,205,350,525,635,0};
    float direction[8]{1,1,1,1,1,1,1,1};
    enum class Combined { Lower, Crouch, ADS } combined=Combined::Lower;
};
struct SpeedSample {
    float ordinarySprint=nanf32;
    float envelopeFull=nanf32; // blended, direction-adjusted end of the live E3 ramp
    bool requestedReduction=false;
    float heightDelta=nanf32,pathAngle=nanf32,sim3d=nanf32,wall3d=nanf32;
    Pace state=Pace::Suspended;
    bool active=false,trace=false,permitted=false,virtualRun=false,native=false,
        tail=false,crouch=false,ads=false,ready=false,eligible=false;
    int encumbered=-1,injured=-1,collision=-1;
    float modifier=nanf32,legLeft=nanf32,legRight=nanf32;
    const char *gameplay="unverified",*reject="disabled",*calReject="disabled";
    float configured=nanf32,target=nanf32,command=nanf32,base=nanf32,dir=1,correction=1;
    float sim=nanf32,wall=nanf32,longitudinal=nanf32,lateral=nanf32,
        slope=nanf32,yawRate=nanf32,ratio=nanf32,error=nanf32,estimate=nanf32;
    float t90=nanf32,t95=nanf32,playback=nanf32,interval=nanf32;
    unsigned blocks=0;
};
inline constexpr const char* movementNames[]{"Vanilla","LightCOD","FullCOD","Custom"};
struct TacticalOptions {
    bool enabled=false;
    int activation=0,hotkey=0,windowMs=300;
    float duration=4,cooldown=5,ap=1.8f,inMs=120,outMs=150;
};
struct TacticalSample {
    bool active=false;
    float remaining=0,cooldown=0,blend=0,multiplier=1;
    const char* reason="inactive";
};
}
#include "SlideTypes.h"
namespace wof {
struct MotionOptions {
    bool extremeGraph=false, autoCycle=false, observeCamera=false, independentGain=false, syncCollars=true;
    int proofRepeats=1,cycleSeconds=20;
    float jointPercent[6]{200,200,200,200,200,200};
    float actionPercent[14]{100,100,100,100,100,100,100,100,100,100,100,100,100,100};
    float timingFactor=1.f,dampingFactor=1.f,globalPercent=200;
    bool labCustom=false,labBody=true,phaseEnabled=true,actionsEnabled=true,proofHUD=true;
    int labCommand=0,labLanguage=1,labRefresh=3,labCorner=1,labSize=100,labDuration=4;
    // MCM order is independent of diagnostic skeleton enumeration.
    int stage=0; // A..E
    int jointSet=0; // Stage B+: 0 selected chain, 1 pelvis, 2 Spine1
    bool xyzCalibration=true,batchAllowed=true;
    bool fullBody=false,showcaseTrial=false,bodyHud=false,detail=false;
    int maxStage=4;
    int bodyKey=0,proofKey=0;
    int cycleKey=2,emergencyKey=0,proofMode=0,proofJoint=1,proofAxis=0,countdownSec=3;
    float proofTimeScale=1.f;
    bool expandedGraph=false,slideStatus=false;
    bool slideAnticipation=false;
    float proofStrength=1.f,startGain=1.f,stopGain=1.f,sideGain=1.f,turnGain=1.f,curveGain=1.f,phaseGain=1.f;
    float fireStrength=.05f,reloadStrength=.04f,torsoDegrees=5.45f,slideBodyStrength=1.f;
    unsigned demoSerial=0,proofEpoch=0;
    double proofWall=0;
    bool paused=false,transitions=true,statusSignal=false;
    unsigned trialSerial=0;
    float jointStrength[6]{1,1,1,1,1,1};
    int jointHalfMs[6]{60,80,45,95,95,55};
    bool directBoneAllowed=false,directBoneWrite=false,singleTest=false,emergency=false;
    bool headStabilization=true,advanced=true;
    int boneAxis=0,boneJoint=3,bodyPreset=1;
    float boneDegrees=2,bodyStrength=1,adsStrength=.08f,slideStrength=1,recoveryStrength=1;
    bool enabled=false,diagnostics=false,graphWrite=false,mass=true,cameraModel=false;
    bool acceleration=true,braking=true,lateral=true,turning=true,shoulder=true;
    float testYaw=0;
    int bodyHalfMs=55,horizontalMs=91,verticalMs=70,probeJoint=3;
};
struct SprintReentryOptions {
    int bufferMs=200, tacticalMs=200;
    bool enabled=true, hold=true, rapid=true, afterSlide=true, trace=true, hud=false;
};
struct Settings {
    SprintReentryOptions reentry{};
    camera7::Options cam7{};
    int ownershipMode=3;
    bool ownershipHud=false,ownershipDiff=true,leaseTrace=true;
    MotionOptions procedural{};
    bool unifiedGraph=false;
    SlideOptions slide{};
    TacticalOptions tactical{};
    bool omnidirectional=true,poseMaster=true,recoverAP=false,zkTrace=true;
    float poseStrength=1;
    int smoothingMs=100;
    U revision=1;
    bool mcm=false;
    SpeedOptions speed{};
    bool retryOnValidWrite=true,recognizeSelfResidual=true;
    U maxAnimationRetries=2,animationRetryWindowMs=200;
    bool ownershipTrace=true,timeTrace=true,apTrace=true;
    OmniOptions omni{};
    PoseOptions poseOptions{};
    bool measuredCorrection=false,upperDiagnostics=false;
    float maxCommandRatio=1.28f;
    bool gateLogging=true,legacyAnimationRequested=false;
    Backend mode=Backend::Hybrid;
    bool enabled=true, backOnly=false, log=true, csv=false,zkGate=false,hud=false,iniFound=false;
    float accel=.12f, turn=.08f, yield=1.85f;
    int interval=100, experiment=6, errors=0;
    bool forwardDiagonals=true, nativeDiagonalProbe=false, diagonalPose=false;
    bool normalization=true,collectBaseline=true,returnAfterAim=true;
    DynamicsConfig dynamics{};
    bool transitions=false,parkourProtection=true;
    ForwardMode forwardMode=ForwardMode::Legacy;
    bool cameraDiagnostics=false;
    AnimationMode animation=AnimationMode::Disabled;
    bool autoResume=true,apEnabled=false;
    float drain=1;
    float multiplier[8]{1,1,1,1,1,1,1,1};
};
Settings readSettings(const wchar_t* path);
struct Vec { float x{},y{}; };
struct Position { float x=nanf32,y=nanf32,z=nanf32; };
enum Dir { F, FR, R, BR, B, BL, L, FL, None };
constexpr const char* labels[]{"F","FR","R","BR","B","BL","L","FL","None"};
struct Intent {
    Dir dir=None;
    float magnitude=0, angle=0;
    Vec unit{};
    bool extended(bool backOnly) const {return dir!=None && dir!=F && (!backOnly || dir==B);}
};
inline float wrap(float a){return std::remainder(a,2*pi);}
inline Vec axis(float yaw){return {std::sin(yaw),std::cos(yaw)};}
inline Intent resolve(float right,float forward,float yaw) {
    if(!std::isfinite(right)||!std::isfinite(forward)||!std::isfinite(yaw)||
       std::abs(right)>1.01f||std::abs(forward)>1.01f) return {};
    const float len=std::hypot(right,forward);
    if(len<.01f) return {};
    const float a=std::atan2(right,forward);
    return {Dir((int(std::round(a*4/pi))+8)%8),std::min(len,1.f),wrap(yaw+a),axis(yaw+a)};
}
enum class Stop { ok,loading,otherCamera,menu,controls,actor,armor,stance,combat,air,external,
                  cell,invalid,exhausted,limited,opposed,stale };
constexpr const char* stops[]{"none","loading","camera","menu","controls","actor","armor","stance",
    "combat","air","external","cell","invalid","exhausted","limited","opposed","stale"};
struct ActorGate {
    Stop stop=Stop::ok;
    const char* reason="none";
};
// 1.11.240 ReadyStateChangeHandler (ID 2235374) sends state 5 to
// 2231175 -> 2231461. It persists throughout normal drawn-weapon movement.
// Use exactly the same check at input capture and at the movement callback.
constexpr ActorGate actorGate(U movement,U actions){
    if(movement&0x7fffc400)return {Stop::actor,"actorMovement"};
    if(actions&0x2c0201)return {Stop::actor,"actorInteraction"};
    if(actions&0x3800)return {Stop::stance,"actorStance"};
    const U weapon=(actions>>1)&7;
    if(weapon!=0&&weapon!=3)return {Stop::combat,"weaponTransition"};
    switch((actions>>14)&15){
    case 0:case 1:case 3:return {};
    case 5:return weapon==3?ActorGate{}:ActorGate{Stop::combat,"readyWithoutDrawn"};
    case 2:return {Stop::combat,"gunDown"};
    case 4:return {Stop::combat,"reload"};
    case 6:return {Stop::combat,"aim"};
    case 7:case 8:return {Stop::combat,"fire"};
    default:return {Stop::combat,"unknownGunState"};
    }
}
enum class Yield { none, slide, traversal };
constexpr const char* yields[]{"none","slideCandidate","traversalCandidate"};
// Mapped digital actions before animation/controller processing. Opposite
// keys cancel on their own axis. Never synthesize or rewrite a game input.
inline Vec mappedAxes(U buttons){
    return {float(int(bool(buttons&8))-int(bool(buttons&4))),
            float(int(bool(buttons&1))-int(bool(buttons&2)))};
}
constexpr bool inFrontSector(Dir d){return d==F||d==FR||d==FL;}
inline Dir mappedDirection(U buttons){
    const auto v=mappedAxes(buttons);
    if(v.y>0)return v.x<0?FL:v.x>0?FR:F;
    if(v.y<0)return v.x<0?BL:v.x>0?BR:B;
    return v.x<0?L:v.x>0?R:None;
}
struct SectorSample {
    uint64_t session=0;
    const char* edge="none";
    const char* zk="none";
    bool fallback=false, virtualDiagonal=false;
    bool virtualPose=false, poseAllowed=true;
    uint64_t omniSession=0;
    float windowAngle=nanf32;
};
struct PoseSample {
    // Publication-local authority. The old native stop token is distinct
    // from the weapon state's request and pose generation.
    const char *retiringPose="none", *pendingPose="none", *handoffReason="none", *weaponBusyReason="none";
    bool handoffAuthorized=false;
    uint64_t retiringId=0;
    double bothOffSince=-1;
    float handoffDurationMs=nanf32;
    uint64_t request=0;
    const char *route="off",*reason="none";
    bool names=false,sent=false,held=false;
    int accepted=-1,graph=-1,previousGraph=-1;
    uint64_t generation=0;
    U actorId=0,cellId=0,graphKey=0,retries=0;
    bool entering=false,leaving=false,pending=false,transient=false,stopSafe=false;
    bool ticket=false,exhausted=false,blockNative=false;
    float heldMs=0,graceLeft=0,waitMs=0,stopAge=nanf32;
    double stopAt=-1;
    const char *phase="Idle",*gap="none",*cause="none",*delay="none",*boundary="none";
};
// A certificate contains only scalar measurements, never game pointers.
struct DirectionEvidence {
    float baseline=nanf32,forwardCommand=nanf32,raw=nanf32,goal=nanf32,ramp=0;
    float window=0,diagonalXY=nanf32;
    const char* state="disabled";
    const char* reset="none";
    bool carried=false;
};
struct CostTrace {
    float endurance=nanf32,baseEndurance=nanf32,apRate=nanf32,weight=nanf32,before=nanf32,after=nanf32,quote=nanf32,final=nanf32;
    float weightMult=nanf32,weightBase=nanf32,endMult=nanf32,endBase=nanf32,drain=nanf32;
    const char* reason="notQuoted";
};
struct SpeedClock {
    float damperReference=nanf32;
    U damperForm=0;
    // Compared by value only. No dereference of a retained game object.
    P loaded=0,root=0,manager=0;
    double qpc=0,qpcMs=nanf32,simTime=0;
    float dampen=nanf32,scale=nanf32,realEngineDt=nanf32;
    bool ownershipTrace=false,timeTrace=false,apTrace=false;
    const char* binding="unobserved";
};
struct Snapshot {
    bool unifiedGraph=false;
    bool isolatedPelvis=false; // verified ordinary third-person combat only
    WeaponDynamics dynamicsMass{};
    SlideSample slide{};
    TacticalSample tactical{};
    U revision=0;
    int movementPreset=2;
    bool settingsEnabled=true,zkTrace=true;
    const char* vanillaReference="notRequired";
    SpeedClock clock{};
    CostTrace cost{};
    SpeedSample speed{};
    DirectionEvidence alignment{};
    struct PostureSample {
        float root=nanf32,com=nanf32,pelvis=nanf32,spine1=nanf32,spine2=nanf32;
        float chest=nanf32,shoulders=nanf32,weapon=nanf32,age=nanf32;
        float neck=nanf32,head=nanf32,leftCollar=nanf32,rightCollar=nanf32;
        const char* status="unsampled";
        float pelvisLocal=nanf32,spineLocal=nanf32;
        float direction=nanf32,aimHeading=nanf32,leftTurn=nanf32,turnGoal=nanf32;
        float parentRead=nanf32,parentCommand=nanf32,runPlayback=nanf32;
        const char* parentStatus="unobserved";
        int aimEnabled=-1,aimActive=-1,syncDirection=-1,locomotionState=-1;
        float leftFootX=nanf32,leftFootY=nanf32,rightFootX=nanf32,rightFootY=nanf32;
        const char* legStatus="unsampled";
        float comZ=nanf32,pelvisZ=nanf32,leftFootZ=nanf32,rightFootZ=nanf32,comForward=nanf32;
        float upperArm=nanf32,forearm=nanf32,hand=nanf32;
        float spineZ=nanf32,chestZ=nanf32;
    } upper{};
    PoseSample pose{};
    SectorSample sector{};
    P player{},cell{};
    double time=0;
    uint64_t frame=0;
    U form=0, flags=0, actions=0;
    U buttons=0,context=0;
    const char* guard="none";
    float backCap=nanf32,backReference=nanf32;
    int camera=-1,ground=-1,weapon=-1,gun=-1;
    int graphSprint=-1,graphPosture=-1,graphLocomotion=-1,graphDriven=-1;
    float cameraPitch=nanf32;
    Position pos{};
    float yaw=nanf32,pitch=nanf32,actor=nanf32,right=0,forward=0,ap=nanf32,cap=nanf32,dt=0;
    float threshold=nanf32,charge=0,debit=0;
    // Sealed input deadline for delayed proposals only. No mutable queue
    // or engine object escapes the input producer.
    std::int64_t sprintDeadlineUs=0;
    bool sprintRenewed=false,sprintAgePause=false;
    bool sprintInhibited=false; // Suppress a retired intent, never the mapped key or normal gait.
    bool sprint=false,vanilla=false,toggled=false,zk=false,run=false,requested=false;
    bool sneakEdge=false,jumpEdge=false,inCombat=false;
    bool secondaryHeld=false,otherCombatHeld=false;
    unsigned combatButtons=0;
    bool resumeAttempt=false;
    bool aimReturn=false;
    float gameDt=0,referenceCap=nanf32,referenceDrain=nanf32;
    Yield external=Yield::none;
    Stop stop=Stop::loading;
    Intent move{};
    DynamicsFrame motion{};
    uint64_t capturedAt=0;
    CameraSample camSample{};
    Integration e4{};
    ForwardMode forwardMode=ForwardMode::Legacy;
    bool suppressed=false;
    // Evidence only. Never used to request movement or change the air gate.
    bool straightSample=false, confirmedRun=false, matchedPress=false;
    float leadZ=nanf32;
    U zoomForm=0;
    bool zoomExit=false,stanceGraphEdge=false;
    const char* admission="none";
    const char* pressCheck="none";
    int previousRequest=-1,beforeRequest=-1,afterRequest=-1;
    // Only the Full experiment owns a straight ordinary run. An active or
    // pending vanilla request has priority even in that experiment.
    bool fullForward()const{
        return forwardMode==ForwardMode::FullWOFForward && move.dir==F && !toggled &&
               !(buttons&12) && !(buttons&2) && forward>=.95f && std::abs(right)<=.05f;
    }
    bool managedRun()const{return move.extended(false)||fullForward();}
    bool unified()const{return forwardMode==ForwardMode::UnifiedHybrid||forwardMode==ForwardMode::FullWOFForward;}
    // Only E2 samples the player's native IsGodMode. Keep the real AV
    // intact, even at zero. Unknown mode never grants an AP exemption.
    int godMode=-1;
    bool canSprintAP(float used=0)const{
        return std::isfinite(ap)&&ap>=0&&std::isfinite(used)&&used>=0&&
            (ap>used||(godMode==1&&used==0));
    }
    bool intent()const{
        return settingsEnabled&&sprint&&!sprintInhibited&&move.dir!=None&&move.magnitude>=.95f&&run&&stop==Stop::ok&&
            camera==8&&ground==1&&external==Yield::none&&canSprintAP();
    }
};
// In E4.1c the animation flag led the actor by one frame. A native graph
// may already be in control, even when the actor flag is not set yet.
inline bool nativeGraph(const Snapshot& s){
    return ownsEvents(s.e4.mode)&&(s.e4.sprinting==1||s.e4.sync>0);
}
inline bool diagonalAxes(const Snapshot& s){
    // Both raw digital unit axes and an already normalized pair are valid.
    // Compare the direction itself, never multiply the engine's speed by length.
    if(s.e4.mode!=AnimationMode::OwnedSprintDirectional||
       !std::isfinite(s.forward)||!std::isfinite(s.right)||
       !(s.forward>.5f&&s.forward<=1.01f&&std::abs(s.right)<=1.01f)||
       std::abs(std::abs(s.right)-s.forward)>.05f||
       std::hypot(s.right,s.forward)<.95f)return false;
    const U mask=s.buttons&15;
    return (mask==5&&s.move.dir==FL&&s.right<0)||(mask==9&&s.move.dir==FR&&s.right>0);
}
// The pose consumes a mapped key and the matching live controller sample.
// A rollover (including W+A+D) never creates a new grant.
inline bool virtualPoseAxes(const Snapshot& s){
    if(s.e4.mode!=AnimationMode::OwnedSprintDirectional||
       !std::isfinite(s.forward)||!std::isfinite(s.right))return false;
    const auto dir=mappedDirection(s.buttons);
    const U mask=s.buttons&15u;
    if(dir==None||(dir==F&&!s.unifiedGraph)||dir!=s.move.dir||(mask&3u)==3u||(mask&12u)==12u)return false;
    if(dir==FL||dir==FR)return diagonalAxes(s);
    const Vec key=mappedAxes(mask);
    const float x=s.right*key.x,y=s.forward*key.y;
    if(key.y==0)return x>=.95f&&x<=1.01f&&std::abs(s.forward)<=.05f;
    if(key.x==0)return y>=.95f&&y<=1.01f&&std::abs(s.right)<=.05f;
    // Rear diagonals accept either normalized or full digital magnitudes.
    return x>.5f&&y>.5f&&x<=1.01f&&y<=1.01f&&std::abs(x-y)<=.05f&&std::hypot(x,y)>=.95f;
}
inline bool animationDirection(const Snapshot& s){
    if(s.forwardMode!=ForwardMode::FullWOFForward||!s.sprint||s.sector.fallback||!s.sector.poseAllowed)return false;
    if(s.move.dir==F)return (s.buttons&15u)==1&&s.forward>=.95f&&std::abs(s.right)<=.05f;
    return diagonalAxes(s);
}
// W+A+D momentarily cancels lateral input. Keep the existing ticket during
// an axis handoff but do not grant a new one from conflicting/stale axes.
inline bool continuingFront(const Snapshot& s){
    if(animationDirection(s))return true;
    return s.e4.mode==AnimationMode::OwnedSprintDirectional&&
        s.forwardMode==ForwardMode::FullWOFForward&&s.sector.poseAllowed&&!s.sector.fallback&&s.sprint&&
        inFrontSector(mappedDirection(s.buttons))&&inFrontSector(s.move.dir)&&
        s.forward>.5f&&s.forward<=1.01f&&std::abs(s.right)<=1.01f;
}
inline bool nativeTakeover(const Snapshot& s){
    return s.toggled||s.requested||s.resumeAttempt||s.e4.sync>0;
}
inline bool externalAnimation(const Snapshot& s){
    return s.stop==Stop::external||s.external!=Yield::none||s.sneakEdge||s.jumpEdge||
        s.e4.driven==1||s.graphDriven==1;
}
// Pelvis is a COM sibling of Spine1 in the verified rig. This receipt
// cannot authorize general Graph commands, a test pulse or physical movement.
inline bool combatPelvis(const Snapshot& s){
    return s.isolatedPelvis&&s.stop==Stop::combat&&s.gun>=6&&s.gun<=8&&
        s.gun==int((s.actions>>14)&15)&&((s.actions>>1)&7)==3&&
        actorGate(s.flags,s.actions).stop==Stop::combat&&s.weapon==3&&s.camera==8&&
        !s.vanilla&&!s.otherCombatHeld&&!s.slide.reserve&&!externalAnimation(s)&&
        s.e4.camera==0&&s.e4.sync==0&&s.e4.sprinting==0&&s.pose.graph==0&&!s.pose.held;
}
inline bool startEligible(const Snapshot& s){
    return ownsEvents(s.e4.mode)&&animationDirection(s)&&s.intent()&&s.canSprintAP(s.debit)&&
        s.player&&s.cell&&s.form&&s.weapon==3&&s.e4.weaponType==9&&
        (s.gun==5||s.gun==1||s.gun==3||s.gun==0)&&!s.vanilla&&!nativeTakeover(s)&&
        !externalAnimation(s)&&!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld&&!(s.buttons&256)&&
        s.e4.camera==0&&s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&
        actorGate(s.flags,s.actions).stop==Stop::ok;
}
// Permit a scoped stop of a graph we started. The ordinary movement gate
// still rejects an actor sprint. No external special action can be stopped.
inline bool stopEligible(const Snapshot& s,const Ownership& grant){
    return ownsEvents(s.e4.mode)&&grant.id&&grant.pending&&grant.proof&&
        s.camera==8&&s.player&&s.cell&&s.form&&s.weapon==3&&s.e4.weaponType==9&&
        !nativeTakeover(s)&&s.e4.sync==0&&s.e4.driven==0&&!externalAnimation(s)&&
        (s.e4.sprinting==1||(s.e4.sprinting==0&&s.vanilla))&&s.ground==1&&
        actorGate(s.flags,s.actions).stop==Stop::ok&&s.gun!=4&&s.gun!=6&&s.gun!=7&&s.gun!=8&&
        (s.stop==Stop::ok||s.stop==Stop::combat||s.stop==Stop::exhausted||
         s.stop==Stop::limited||s.stop==Stop::opposed);
}
// Full may only withdraw the fresh request from the current mapped button
// edge. No existing toggle, actor bit, key state or queued return is cleared.
inline bool newForwardRequest(const Snapshot& s,P eligibleBefore,bool same){
    return s.forwardMode==ForwardMode::FullWOFForward&&same&&eligibleBefore&&s.player==eligibleBefore&&
           (s.buttons&32)&&!(s.buttons&(2|64|128|256))&&(s.buttons&12)!=12&&
           s.intent()&&s.toggled&&!s.vanilla&&!s.sneakEdge&&!s.jumpEdge&&s.graphDriven!=1&&
           (s.move.dir==F||s.move.dir==FR||s.move.dir==FL)&&s.forward>.5f;
}
// Full records a request before and after dispatch. If a mapped press was
// handled upstream or the dispatcher has a verified entry wrapper, require
// two consecutive clean samples as well as a fresh WOF filter observation.
struct Buttons;
struct PressCheck {
    P player=0;
    int pending=-1;
    const char* state="notChecked";
    bool wrapped=false,zoomProbe=false,stanceProbe=false;
    // Stack-only identities captured on THIS side of originalInput. They
    // are comparison tokens, never pointers for a later callback.
    P freshCell=0,freshManager=0,freshWindow=0;
    U freshForm=0;
    double captured=0;
    bool adjacentExpired=false,postGap=false;
    // Stack-local proof of the previous mask-only lease. Never persists
    // into a subsequent dispatch or grants movement by itself.
    std::uint64_t releasedSession=0;
    bool orderedRenewal=false;
    void sampleFresh(P controls,P head,const Buttons&,const Settings&,double now);
};
// 0.3.1d 54 -> 55: the last controller observation was 1219ms old.
// Never promote it to a running sample. Both actual captures surrounding
// this one button dispatch must independently describe a clean forward run.
inline bool plainFrontHistory(const Snapshot& old,U mask){
    return old.buttons==1||((old.buttons==5||old.buttons==9)&&
        old.buttons==(mask&15u)&&diagonalAxes(old));
}
// A long update discards all old movement/animation grants and stamps
// Stop::cell, even in the same cell. On the NEXT button edge request a
// new pre/post dispatcher pair. Never convert the hitch into an OK sample.
inline bool postGapRun(const Snapshot& old,U mask){
    return old.stop==Stop::cell&&old.dt==0&&old.frame&&old.player&&old.cell&&old.form&&
        old.gameDt>0&&old.gameDt<=.2f&&old.camera==8&&old.ground==1&&old.run&&
        old.unifiedGraph&&plainFrontHistory(old,mask)&&old.move.dir==mappedDirection(old.buttons)&&
        old.move.magnitude>=.95f&&old.weapon==3&&old.gun==5&&old.canSprintAP()&&
        !old.sprint&&!old.vanilla&&!old.toggled&&!old.requested&&!old.resumeAttempt&&
        !old.jumpEdge&&!old.sneakEdge&&!old.combatButtons&&!old.secondaryHeld&&
        !old.otherCombatHeld&&!old.e4.primary&&old.external==Yield::none&&!externalAnimation(old)&&
        old.e4.graphAvailable==1&&old.e4.sprinting==0&&old.e4.sync==0&&old.e4.driven==0&&
        old.e4.camera==0&&!old.e4.token.pending&&!old.e4.queued&&old.slide.mask==0&&
        !old.slide.reserve&&!old.slide.cleanupID&&!std::strcmp(old.guard,"none");
}
inline bool freshRun(const Snapshot& s,Stop expected){
    return s.forwardMode==ForwardMode::FullWOFForward&&s.player&&s.cell&&s.form&&
        s.stop==expected&&!std::strcmp(s.guard,"none")&&s.camera==8&&s.ground==1&&
        s.sprint&&s.run&&s.move.magnitude>=.95f&&
        ((s.buttons==49&&s.move.dir==F&&s.forward>=.95f&&s.forward<=1.01f&&std::abs(s.right)<=.05f)||
         ((s.buttons==53||s.buttons==57)&&diagonalAxes(s)))&&
        s.weapon==3&&s.gun==5&&s.e4.weaponType==9&&actorGate(s.flags,s.actions).stop==Stop::ok&&
        !s.vanilla&&!s.suppressed&&!s.requested&&!s.resumeAttempt&&s.canSprintAP()&&
        !s.secondaryHeld&&!s.otherCombatHeld&&!s.e4.primary&&!s.jumpEdge&&!s.sneakEdge&&
        s.external==Yield::none&&s.graphDriven!=1&&s.e4.graphAvailable==1&&
        s.e4.driven==0&&s.e4.sprinting==0&&s.e4.sync==0&&s.e4.camera==0;
}
inline bool freshPress(const Snapshot& s,const PressCheck& pre){
    return pre.freshManager&&pre.freshWindow&&pre.wrapped&&!pre.zoomProbe&&!pre.stanceProbe&&
        pre.pending==0&&pre.player==s.player&&pre.freshCell==s.cell&&pre.freshForm==s.form&&
        pre.captured==s.time&&std::isfinite(s.time)&&s.toggled&&freshRun(s,pre.adjacentExpired?Stop::ok:Stop::cell);
}
inline bool freshDispatchCurrent(const PressCheck& pre,P manager,double now,bool active,U epoch,U generation){
    return active&&epoch==generation&&manager&&manager==pre.freshManager&&
        now>=pre.captured&&now-pre.captured<=.05;
}
// 0.2.6 capture 707 -> 708: W stayed down as A was released in the
// same dispatch as a fresh Sprint press. Accept only that digital edge
// (or its right-hand mirror) when the request was directly observed OFF.
inline bool releasedForwardSide(const Snapshot& old,const Snapshot& s){
    return s.move.dir==F&&(s.buttons&15)==1&&s.forward>=.95f&&std::abs(s.right)<=.05f&&
        old.gun==s.gun&&old.forward>.5f&&old.forward<=1.01f&&std::abs(old.right)<=1.01f&&
        ((old.move.dir==FL&&(old.buttons&15)==5&&old.right<-.5f)||
         (old.move.dir==FR&&(old.buttons&15)==9&&old.right>.5f));
}
// 0.2.7 frames 1443/1505/2189/2394. Allow a completed stance exit
// to serve as the previous running sample, never as a writable stance.
// Inspect copies only. Keep the actual actor gate intact for both callbacks.
inline bool exitedForwardStance(const Snapshot& old,const Snapshot& s,PressCheck pre){
    return pre.wrapped&&pre.pending==0&&old.stop==Stop::stance&&
        !std::strcmp(old.guard,"actorStance")&&(old.actions&0x3800u)==0x0800u&&
        actorGate(old.flags,old.actions&~0x0800u).stop==Stop::ok&&
        s.stop==Stop::ok&&actorGate(s.flags,s.actions).stop==Stop::ok&&
        (old.gun==s.gun||(old.gun==5&&s.gun==1&&s.weapon==3&&old.weapon==3&&
          old.form&&old.form==s.form))&&old.move.dir==F&&s.move.dir==F&&
        old.buttons==1&&s.buttons==(1|16|32);
}
// E4.1b 1377 -> 1378. The fresh press arrived on the first clear
// sample after reload, before either observed sprint signal changed.
// Only allow the prior sample as history for adjacentRun. The current
// sample must still pass newForwardRequest and the normal live recheck.
inline bool firstRunAfterReload(const Snapshot& old,const Snapshot& s,PressCheck pre){
    const auto clear=[](const Snapshot& a){
        return a.weapon==3&&a.form&&a.move.dir==F&&a.forward<=1.01f&&
            !a.secondaryHeld&&!a.otherCombatHeld&&!a.e4.primary&&
            a.e4.driven==0&&a.e4.sprinting==0&&a.e4.sync==0&&a.e4.camera==0;
    };
    return pre.wrapped&&!pre.stanceProbe&&!pre.zoomProbe&&pre.pending==0&&
        old.stop==Stop::combat&&old.buttons==1&&old.gun==4&&!std::strcmp(old.guard,"reload")&&
        !std::strcmp(actorGate(old.flags,old.actions).reason,"reload")&&
        s.stop==Stop::ok&&s.buttons==49&&s.gun==5&&!std::strcmp(s.guard,"none")&&
        actorGate(s.flags,s.actions).stop==Stop::ok&&clear(old)&&clear(s);
}
inline bool adjacentRun(const Snapshot& old,const Snapshot& s,bool previousFilter,PressCheck pre){
    if(!previousFilter||!old.frame||old.frame+1!=s.frame||!(s.time>old.time&&s.time-old.time<=.05)||
       old.forwardMode!=ForwardMode::FullWOFForward||!old.player||old.player!=s.player||
       !old.cell||old.cell!=s.cell||old.weapon!=s.weapon||old.form!=s.form||
       old.sprint||old.vanilla||old.toggled||old.requested||old.resumeAttempt||
       (old.stop!=Stop::ok&&!exitedForwardStance(old,s,pre)&&!firstRunAfterReload(old,s,pre))||
       old.camera!=8||old.ground!=1||old.external!=Yield::none||
       old.sneakEdge||old.jumpEdge||old.graphDriven==1||!old.run||
       !(old.canSprintAP())||
       !(old.move.magnitude>=.95f&&old.forward>.5f)||(old.buttons&(16|32|64|128|256)))return false;
    if(old.move.dir!=s.move.dir||(old.buttons&15)!=(s.buttons&15)){
        // Only intercept a verified 0 -> 1 request from this mapped press.
        // The old sample is a clean run, not an already active sprint.
        if(pre.wrapped&&pre.pending==0&&diagonalAxes(s)&&old.gun==s.gun&&
           !old.e4.primary&&!old.secondaryHeld&&!old.otherCombatHeld&&
           old.e4.sprinting==0&&old.e4.sync==0&&old.e4.driven==0&&
           s.e4.sprinting==0&&s.e4.sync==0&&s.e4.driven==0&&
           (diagonalAxes(old)||(old.move.dir==F&&(old.buttons&15)==1&&
              old.forward>=.95f&&std::abs(old.right)<=.05f)))return true;
        return pre.wrapped&&pre.pending==0&&releasedForwardSide(old,s);
    }
    return s.move.dir!=F||(old.forward>=.95f&&std::abs(old.right)<=.05f&&
                           s.forward>=.95f&&std::abs(s.right)<=.05f);
}
// 0.3.0 frame 11142: a simultaneous mapped Sneak + Sprint press can
// finish a crouch. This is only a pending-request check, never permission
// for a movement write, cost or event on the external tick.
inline bool completedCrouchEdge(const Snapshot& s,const Snapshot& old,PressCheck pre){
    auto straight=[](const Snapshot& a){
        return a.forwardMode==ForwardMode::FullWOFForward&&a.camera==8&&a.ground==1&&
            a.weapon==3&&a.gun==5&&a.form&&a.run&&a.move.dir==F&&
            a.forward>=.95f&&a.forward<=1.01f&&std::abs(a.right)<=.05f&&
            a.canSprintAP()&&!a.vanilla&&!a.requested&&!a.resumeAttempt&&
            !a.secondaryHeld&&!a.otherCombatHeld&&!a.jumpEdge&&a.graphDriven!=1&&
            a.e4.driven!=1&&a.external==Yield::none;
    };
    return pre.stanceProbe&&pre.wrapped&&pre.pending==0&&pre.player&&pre.player==s.player&&
        old.player==s.player&&old.cell&&old.cell==s.cell&&old.form==s.form&&
        old.frame&&old.frame+1==s.frame&&s.time>old.time&&s.time-old.time<=.100&&
        straight(old)&&straight(s)&&old.buttons==1&&!old.sprint&&!old.toggled&&!old.sneakEdge&&
        old.stop==Stop::stance&&!std::strcmp(old.guard,"actorStance")&&
        (old.actions&0x3800u)==0x0800u&&actorGate(old.flags,old.actions&~0x0800u).stop==Stop::ok&&
        s.buttons==113&&s.sneakEdge&&s.sprint&&s.toggled&&s.stop==Stop::external&&
        !std::strcmp(s.guard,"none")&&actorGate(s.flags,s.actions).stop==Stop::ok;
}
// Full only. Observe two adjacent unmodified W samples. On a new press
// distinguish a falling run from takeoff using the preceding Z history,
// not the final sample (the ground solver can already be lifting the actor).
inline void trackStraightRun(Snapshot& s,const Snapshot& old,bool same,bool quiet,bool filterOK){
    const bool ground=s.ground==1&&s.stop==Stop::ok;
    const bool air=s.ground==0&&s.stop==Stop::air&&!std::strcmp(s.guard,"offGround");
    s.straightSample=quiet&&(ground||air)&&s.forwardMode==ForwardMode::FullWOFForward&&
        s.player&&s.cell&&s.camera==8&&s.move.dir==F&&s.run&&
        s.forward>=.95f&&s.forward<=1.01f&&std::abs(s.right)<=.05f&&
        !s.vanilla&&!s.sneakEdge&&!s.jumpEdge&&!s.requested&&!s.resumeAttempt&&
        s.external==Yield::none&&s.graphDriven!=1&&s.canSprintAP()&&
        std::isfinite(s.pos.z)&&actorGate(s.flags,s.actions).stop==Stop::ok&&
        ((!s.sprint&&s.buttons==1&&!s.toggled)||(s.sprint&&s.buttons==49&&s.toggled));
    // 0.2.8 frame 2867: the drawn weapon's state changed 5 -> 0 on
    // the press itself. Keep the two preceding samples strictly matched.
    const bool fallingReadyExit=air&&s.sprint&&old.confirmedRun&&old.ground==0&&
        s.weapon==3&&s.form&&old.gun==5&&s.gun==0&&s.pos.z<old.pos.z;
    const bool pair=s.straightSample&&old.straightSample&&same&&filterOK&&
        old.frame&&old.frame+1==s.frame&&old.buttons==1&&!old.sprint&&!old.toggled&&
        old.cell==s.cell&&old.player==s.player&&s.weapon==old.weapon&&s.form==old.form&&
        (old.gun==s.gun||fallingReadyExit)&&s.time>old.time&&s.time-old.time<=.100;
    s.confirmedRun=pair&&!s.sprint&&old.ground==s.ground&&(ground||old.pos.z>s.pos.z);
    if(s.confirmedRun)s.leadZ=old.pos.z;
    s.matchedPress=pair&&s.sprint&&old.confirmedRun;
}
// While zoomAnimationADS is active capture() deliberately skips the
// equipment query. Remember the last observed form solely for comparison.
// Never fill s.form from history and never mark an ADS frame safe.
inline void trackZoomExit(Snapshot& s,const Snapshot& old,bool recent){
    s.zoomForm=0;s.zoomExit=false;
    // 0.3.0 frames 1550/1565. Preserve only evidence for a later
    // form comparison across ADS crouch edges. The edge and its immediate
    // successor can never satisfy zoomOverlapPress together.
    const bool adsCrouch=s.sneakEdge&&s.buttons==321&&s.secondaryHeld&&!s.otherCombatHeld&&
        old.secondaryHeld&&!old.otherCombatHeld&&old.buttons==257&&
        s.gun==6&&old.gun==6&&s.stop==Stop::otherCamera&&
        // Frame 1505: the first zoom tick already contained Sneak.
        // On that exact boundary only old.form was sampled, not zoomForm.
        ((old.stop==Stop::otherCamera&&old.zoomForm&&!std::strcmp(old.guard,"zoomAnimationADS"))||
         (old.stop==Stop::combat&&old.form&&!old.sprint&&!std::strcmp(old.guard,"aim")))&&
        !std::strcmp(s.guard,"zoomAnimationADS")&&
        !std::strcmp(actorGate(s.flags,s.actions&~0x0800u).reason,"aim");
    if(!recent||!old.frame||s.frame!=old.frame+1||!(s.time>old.time&&s.time-old.time<=.100)||
       s.forwardMode!=ForwardMode::FullWOFForward||old.forwardMode!=s.forwardMode||
       !s.player||s.player!=old.player||!s.cell||s.cell!=old.cell||
       s.weapon!=3||old.weapon!=3||s.camera!=8||old.camera!=8||
       s.vanilla||old.vanilla||old.toggled||old.requested||old.resumeAttempt||
       (s.sneakEdge&&!adsCrouch)||s.jumpEdge||s.graphDriven==1||old.graphDriven==1||
       s.external!=Yield::none||old.external!=Yield::none)return;
    if(s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")){
        if(s.toggled||s.sprint||(!adsCrouch&&(s.buttons&~(15u|256u)))||
           (s.gun!=5&&s.gun!=6&&s.gun!=7&&s.gun!=8))return;
        if(old.stop==Stop::combat&&old.gun==6&&!std::strcmp(old.guard,"aim"))
            s.zoomForm=old.form;
        else if(old.stop==Stop::otherCamera&&!std::strcmp(old.guard,"zoomAnimationADS"))
            s.zoomForm=old.zoomForm;
        return;
    }
    s.zoomExit=s.stop==Stop::ok&&s.form&&s.form==old.zoomForm&&!old.form&&
        old.stop==Stop::otherCamera&&!std::strcmp(old.guard,"zoomAnimationADS")&&
        old.gun==5&&old.buttons==1&&!old.sprint&&old.run&&old.forward>=.95f&&
        std::abs(old.right)<=.05f&&s.gun==5&&s.move.dir==F&&s.run&&
        (s.buttons==1||s.buttons==49)&&s.forward>=.95f&&std::abs(s.right)<=.05f&&
        s.ground==1&&s.canSprintAP();
}
// A third-person zoom capture deliberately has no move/form/AP. Never
// treat it as a normal run. Only inspect a digital W + fresh Sprint edge
// following a known ADS history. The live actor, form, AP, camera and
// controls must still pass the separate runtime check before withdrawal.
inline bool zoomOverlapPress(const Snapshot& s,const Snapshot& old,PressCheck pre){
    // 0.3.1 frames 4459 -> 4460. ADS still reported gun 8 on the
    // preceding tick with only Aim held. Accept that history only if the
    // current actor is ready and both attack buttons are now released.
    const bool releasedShot=old.gun==8&&old.secondaryHeld&&old.buttons==257&&
        !old.e4.primary&&!s.e4.primary&&!s.secondaryHeld&&s.buttons==49&&s.gun==5&&
        !std::strcmp(actorGate(old.flags,old.actions).reason,"fire")&&
        actorGate(s.flags,s.actions).stop==Stop::ok;
    auto zoom=[](const Snapshot& a,bool priorShot){
        return a.forwardMode==ForwardMode::FullWOFForward&&a.camera==8&&
            a.stop==Stop::otherCamera&&!std::strcmp(a.guard,"zoomAnimationADS")&&
            a.run&&a.forward>=.95f&&a.forward<=1.01f&&std::abs(a.right)<=.05f&&
            !a.vanilla&&!a.sneakEdge&&!a.jumpEdge&&!a.otherCombatHeld&&
            a.external==Yield::none&&a.graphDriven!=1&&a.weapon==3&&
            !a.requested&&!a.resumeAttempt&&!a.form&&
            a.e4.driven!=1&&(priorShot||((a.gun==5||a.gun==6)&&
            !std::strcmp(actorGate(a.flags,a.actions).reason,a.gun==6?"aim":"none")));
    };
    return pre.zoomProbe&&pre.wrapped&&pre.pending==0&&pre.player&&pre.player==s.player&&
        old.player==s.player&&old.cell&&old.cell==s.cell&&old.frame&&old.frame+1==s.frame&&
        s.time>old.time&&s.time-old.time<=.100&&old.zoomForm&&zoom(old,releasedShot)&&zoom(s,false)&&
        !old.sprint&&!old.toggled&&old.buttons==(old.secondaryHeld?257u:1u)&&
        s.sprint&&s.toggled&&s.buttons==(s.secondaryHeld?305u:49u)&&
        (!s.secondaryHeld||(s.gun==6&&old.secondaryHeld&&old.gun==6));
}
inline bool postZoomPress(const Snapshot& s,const Snapshot& old,PressCheck pre,bool same){
    if(!pre.wrapped||pre.pending!=0||s.forwardMode!=ForwardMode::FullWOFForward||
       !pre.player||pre.player!=s.player||!s.cell||s.cell!=old.cell||old.player!=s.player||
       old.frame+1!=s.frame||!(s.time>old.time&&s.time-old.time<=.100)||
       s.camera!=8||s.ground!=1||!s.run||s.buttons!=49||!s.sprint||!s.toggled||
       s.move.dir!=F||!(s.forward>=.95f&&std::abs(s.right)<=.05f)||
       s.weapon!=3||s.gun!=5||!s.form||!s.canSprintAP()||
       s.sneakEdge||s.jumpEdge||s.vanilla||s.graphDriven==1||s.external!=Yield::none||
       old.sprint||old.toggled||old.vanilla||old.buttons!=1)return false;
    // The first normal capture after zoom remains a context boundary for
    // movement. Only request ownership may cross this proven form match.
    return (!same&&s.zoomExit&&s.stop==Stop::cell&&s.form==old.zoomForm)||
           (same&&old.zoomExit&&old.stop==Stop::cell&&old.form==s.form&&s.stop==Stop::ok);
}
// Only the just-created request can be withdrawn, once. No stored input
// ticket, no retries on landing and no mutation of an existing sprint.
inline const char* specialForwardPress(const Snapshot& s,const Snapshot& old,PressCheck pre){
    if(!pre.wrapped||pre.pending!=0||!s.matchedPress||!old.confirmedRun||
       s.buttons!=49||!s.sprint||!s.toggled||s.vanilla||s.forwardMode!=ForwardMode::FullWOFForward)
        return nullptr;
    if(old.ground==0&&old.stop==Stop::air&&s.pos.z<old.leadZ){
        if(s.stop==Stop::air&&s.ground==0)return "withdrawnDescent";
        if(s.stop==Stop::ok&&s.ground==1)return "withdrawnTouchdown";
    }
    if(s.stop==Stop::ok&&old.stop==Stop::ok&&s.time-old.time>.050)
        return "withdrawnLongFrame";
    return nullptr;
}
// 0.3.1 frames 3770/4159/6336/6948/8697. A new mapped request reached
// the final reload tick, with vanilla still off on its immediate successor.
// A rejected reload edge is evidence for a second read only. Never withdraw
// during the reload or carry a ticket past this one adjacent dispatch.
inline bool boundaryRun(const Snapshot& a,int expectedDriven=0){
    return a.forwardMode==ForwardMode::FullWOFForward&&a.player&&a.cell&&a.form&&
        a.camera==8&&a.ground==1&&a.weapon==3&&a.sprint&&a.run&&a.toggled&&!a.vanilla&&
        !a.suppressed&&!a.requested&&!a.resumeAttempt&&!a.sneakEdge&&!a.jumpEdge&&
        !a.secondaryHeld&&!a.otherCombatHeld&&!a.e4.primary&&a.external==Yield::none&&
        a.graphDriven!=1&&(expectedDriven==1?a.e4.driven==1:a.e4.driven!=1)&&a.canSprintAP()&&
        a.move.dir==F&&a.move.magnitude>=.95f&&a.forward>=.95f&&a.forward<=1.01f&&std::abs(a.right)<=.05f;
}
inline bool reloadBoundaryCandidate(const Snapshot& old){
    return old.frame&&old.stop==Stop::combat&&old.gun==4&&old.buttons==49&&
        old.previousRequest==0&&old.beforeRequest==0&&old.afterRequest==1&&
        !std::strcmp(old.pressCheck,"wrappedEntry")&&!std::strcmp(old.admission,"combat")&&
        !std::strcmp(old.guard,"reload")&&!std::strcmp(actorGate(old.flags,old.actions).reason,"reload")&&
        boundaryRun(old);
}
// 14626-14628: the crouch ended one tick before the animation-driven
// flag cleared. This function only records history. It grants no access.
inline bool stanceGraphHistory(const Snapshot& old,const Snapshot& s,PressCheck pre,bool same){
    return same&&pre.wrapped&&pre.pending==0&&pre.player==s.player&&
        old.stop==Stop::stance&&!std::strcmp(old.guard,"actorStance")&&
        (old.actions&0x3800u)==0x800u&&old.buttons==1&&!old.sprint&&!old.toggled&&!old.vanilla&&
        old.ground==1&&old.gun==5&&old.e4.driven==1&&old.external==Yield::none&&
        old.move.dir==F&&old.frame+1==s.frame&&s.time>old.time&&s.time-old.time<=.05&&
        s.stop==Stop::external&&!std::strcmp(s.guard,"animationDriven")&&
        s.buttons==49&&s.gun==5&&s.e4.sprinting==0&&s.e4.sync==0&&boundaryRun(s,1);
}
inline bool stanceGraphCandidate(const Snapshot& old){
    return old.stanceGraphEdge&&old.stop==Stop::external&&old.previousRequest==0&&
        old.beforeRequest==0&&old.afterRequest==1&&!std::strcmp(old.admission,"external")&&
        !std::strcmp(old.pressCheck,"wrappedEntry")&&!std::strcmp(old.guard,"animationDriven")&&
        boundaryRun(old,1);
}
inline bool completedBoundaryRequest(const Snapshot& s,const Snapshot& old,PressCheck pre,
                                     bool same,bool previousFilter){
    return same&&previousFilter&&pre.wrapped&&!pre.zoomProbe&&!pre.stanceProbe&&
        pre.pending==1&&pre.player==s.player&&s.stop==Stop::ok&&s.gun==0&&s.buttons==17&&
        old.frame+1==s.frame&&s.time>old.time&&s.time-old.time<=.050&&
        old.cell==s.cell&&old.player==s.player&&old.form==s.form&&
        !std::strcmp(s.guard,"none")&&actorGate(s.flags,s.actions).stop==Stop::ok&&
        boundaryRun(s)&&(reloadBoundaryCandidate(old)||(s.e4.driven==0&&stanceGraphCandidate(old)));
}
// A missing pre-dispatch sample is never treated as an off request.
// Pressing Sprint during our own masked exit (4434, 5696) can raise a
// native request before the next graph evaluation. Withdraw only that
// evidenced 0->1 edge, never an already active actor, attack or native slide.
inline bool normalLowerRetirement(const char* cause){
    return cause&&(!std::strcmp(cause,"duration")||!std::strcmp(cause,"obstructionSuspected"));
}
inline bool slideResumePress(const Snapshot& s,const Snapshot& old,const PressCheck& pre,
                             bool same,bool priorFilter){
    const auto& x=old.slide;
    // A verified mask can outlive its original strafe direction. In 29924
    // F4310 was FR -> FR, F5372 FL -> F. Require a fresh, exclusive filter
    // receipt for anything beyond the original F -> F entry.
    const auto aligned=[](const Snapshot& v,U extra){
        if((v.buttons&~15u)!=extra||(v.buttons&3u)==3u||(v.buttons&12u)==12u)return false;
        const auto input=mappedAxes(v.buttons);
        return v.move.dir!=None&&v.move.dir==mappedDirection(v.buttons)&&
            std::abs(v.forward-input.y)<=.05f&&std::abs(v.right-input.x)<=.05f;
    };
    const bool adjacentForward=s.buttons==49&&old.buttons==1&&s.move.dir==F&&
        old.move.dir==F&&s.forward>=.95f;
    const bool powered=x.authorized&&x.write&&x.proof&&
        aligned(old,0)&&aligned(s,48u)&&!s.jumpEdge&&!s.sneakEdge;
    // F7327: ADS suspended the stop watcher after both sprint flags fell.
    // Keep that watchdog alive. The ONLY extra permission here is withdrawal
    // of a fresh 0->1 forward request on our own still-active lower marker.
    const auto& t=old.e4.token;
    const bool retiring=adjacentForward&&x.contact&&x.retiredStop&&x.retiredStop==t.id&&
        t.generation&&t.generation==s.e4.token.generation&&t.pending&&t.proof&&t.watchArmed&&
        !t.stopCancelled&&!t.extraStops&&!old.e4.queued&&!s.e4.token.pending&&
        t.firstStop>=x.stamp&&t.actorOff>=t.firstStop&&t.graphOff>=t.firstStop&&
        std::max(t.actorOff,t.graphOff)+100<=old.time*1000&&s.stop==Stop::combat&&
        old.stop==Stop::combat&&!std::strcmp(s.guard,"combatCooldown")&&
        !std::strcmp(old.guard,"combatCooldown");
    // 38996 F2466/F2783: relaxed gun, WOF braking, both before ExitBlend.
    // A fresh physical 0->1 press is still ours to withdraw in that window.
    // Require the actual private filter receipt, not just a visible contact.
    const bool privateReceipt=old.stop==Stop::limited&&!std::strcmp(old.guard,"slideExclusive")&&
        x.expectedIndex&&x.expectedUpdate&&!std::strcmp(x.owner,"WOF")&&
        x.requested>0&&x.requested<=900&&!x.off&&!x.dispatch&&!x.watchdog&&
        !old.e4.token.pending&&!old.e4.queued&&!s.e4.queued;
    const auto knownProvider=[](const Snapshot& v){
        return v.slide.providerVerified&&v.e4.driven==0&&
            (v.graphDriven==0||(v.graphDriven==-1&&v.slide.legacyUnavailable));
    };
    const bool verifiedPair=knownProvider(old)&&knownProvider(s);
    const bool relaxed=powered&&s.gun==1&&old.gun==1&&verifiedPair&&
        s.e4.token.generation&&s.e4.token.generation==old.e4.token.generation&&
        x.actorBlockFlags==0&&(x.rising||privateReceipt)&&old.e4.driven==0&&s.e4.driven==0;
    // A hitch retired movement at 11820 F635, but the private marker was
    // still ours at F638. Withdraw only a new front edge while *confirming*
    // our OFF. Never do this for native retirement or an unknown marker.
    const bool cleanupEdge=adjacentForward&&verifiedPair&&x.id&&x.id==x.cleanupID&&
        !x.write&&!x.authorized&&!x.dispatch&&old.stop==Stop::limited&&
        !std::strcmp(old.guard,"slideExclusive")&&!std::strcmp(x.state,"Cleanup")&&
        !std::strcmp(x.cleanup,"verifyMask")&&!std::strcmp(x.animation,"WOFLower")&&
        old.e4.token.generation&&old.e4.token.generation==s.e4.token.generation&&
        old.e4.camera==0&&s.e4.camera==0&&!s.jumpEdge&&!s.sneakEdge&&
        !old.e4.queued&&!s.e4.queued&&old.gun==5&&s.gun==5;
    // The first wrapped press after a confirmed mask-off is neither a
    // masked exit nor an ordinary running predecessor. Only a physically
    // new forward edge may bridge this single update. Keep every other
    // dispatcher, graph, ground, combat and identity check below.
    // A mapped press can coincide with the first observed mask OFF.
    // Controller::update publishes "released" later in this callback.
    // A collision retirement can also leave only our lower marker. A new
    // press can be identified in any matched direction, including both
    // normalized and digital diagonals. Only the lower-only lease proves
    // authorship. Never resume the retired impulse or force the actor off.
    const bool mappedExit=(old.buttons&~15u)==0&&(s.buttons&~15u)==48u&&
        s.move.dir==old.move.dir&&virtualPoseAxes(old)&&virtualPoseAxes(s);
    const bool fallingMask=x.mask==1&&(s.slide.mask==0||s.slide.mask==1)&&!std::strcmp(x.state,"Cancelling")&&
        !std::strcmp(x.recovery,"awaitExit")&&normalLowerRetirement(x.cancel);
    const bool timed=!std::strcmp(x.mask==1?x.cancel:x.exit,"duration");
    const bool released=pre.releasedSession&&pre.releasedSession==x.id&&((adjacentForward&&timed)||mappedExit)&&
        verifiedPair&&s.stop==Stop::ok&&old.stop==Stop::limited&&
        !std::strcmp(old.guard,"slideExclusive")&&
        (fallingMask||(x.mask==0&&!std::strcmp(x.state,"Recovering")&&
        !std::strcmp(x.recovery,"released")&&normalLowerRetirement(x.exit)))&&
        !std::strcmp(x.animation,"WOFLower")&&x.proof&&!x.cleanupID&&!x.dispatch&&
        !x.write&&!x.authorized&&s.canSprintAP()&&!s.jumpEdge&&!s.sneakEdge&&
        s.gun==old.gun&&!s.e4.queued&&!old.e4.queued&&old.e4.token.generation&&
        old.e4.token.generation==s.e4.token.generation&&old.e4.camera==0&&s.e4.camera==0;
    auto quiet=[&](const Snapshot& v,bool retired,int expectedMask){
        return v.camera==8&&v.ground==1&&v.slide.safeGround&&v.slide.mask==expectedMask&&
            v.weapon==3&&(v.gun==5||relaxed||(released&&v.gun==1))&&v.e4.weaponType==9&&v.e4.graphAvailable==1&&
            !v.vanilla&&!v.requested&&!v.pose.pending&&!v.pose.held&&v.pose.graph==0&&
            v.graphDriven!=1&&v.e4.sprinting==0&&v.e4.sync==0&&v.e4.driven==0&&
            !v.secondaryHeld&&!v.otherCombatHeld&&!v.e4.primary&&!externalAnimation(v)&&
            (!v.e4.token.pending||retired)&&actorGate(v.flags,v.actions).stop==Stop::ok;
    };
    const bool braking=!std::strcmp(x.state,"Braking");
    const bool moving=braking||!std::strcmp(x.state,"Sliding");
    const bool activeLayer=x.entryArmed&&((moving&&(powered||(x.contact&&x.elapsed>=.28f)))||
        (braking&&x.rising));
    return same&&priorFilter&&pre.wrapped&&!pre.pending&&!pre.freshManager&&!pre.zoomProbe&&
        !pre.stanceProbe&&pre.player==s.player&&s.player&&s.zk&&s.settingsEnabled&&
        s.forwardMode==ForwardMode::FullWOFForward&&(adjacentForward||powered||released)&&
        old.frame+1==s.frame&&s.time>old.time&&s.time-old.time<=.05&&s.revision==old.revision&&
        s.clock.manager&&s.clock.manager==old.clock.manager&&s.clock.root&&s.clock.root==old.clock.root&&
        s.clock.loaded&&s.clock.loaded==old.clock.loaded&&s.cell&&s.cell==old.cell&&
        s.player==old.player&&s.form&&s.form==old.form&&s.run&&s.sprint&&s.toggled&&
        !old.sprint&&!old.toggled&&
        (s.stop==Stop::ok||(s.stop==Stop::combat&&!std::strcmp(s.guard,"combatCooldown")))&&
        x.foreground&&x.id&&x.lower&&x.reserve&&x.idle==0&&!x.off&&!x.watchdog&&
        (released||cleanupEdge||activeLayer)&&quiet(old,retiring,released&&!fallingMask?0:1)&&
        quiet(s,false,released?s.slide.mask:1);
}
inline const char* pressBlock(const Snapshot& s,const Snapshot& old,PressCheck pre,
                              bool same,bool previousFilter){
    if(!pre.player||pre.pending<0)return pre.state;
    if(slideResumePress(s,old,pre,same,previousFilter))return nullptr;
    if(pre.stanceProbe)return same&&previousFilter&&completedCrouchEdge(s,old,pre)?nullptr:"stanceUnverified";
    if(pre.zoomProbe)return same&&previousFilter&&zoomOverlapPress(s,old,pre)?nullptr:"zoomUnverified";
    if(pre.freshManager){
        if(same!=pre.adjacentExpired)return "freshMismatch";
        if(pre.postGap){
            if(!same||!previousFilter||!postGapRun(old,s.buttons)||old.frame+1!=s.frame||
               !(s.time>old.time&&s.time-old.time<.12)||s.revision!=old.revision||!s.unifiedGraph||
               old.player!=s.player||old.cell!=s.cell||old.form!=s.form||s.slide.mask!=0||
               !old.clock.root||old.clock.root!=s.clock.root||!old.clock.loaded||
               old.clock.loaded!=s.clock.loaded||old.clock.manager!=pre.freshManager||
               s.clock.manager!=pre.freshManager||!old.e4.token.generation||
               old.e4.token.generation!=s.e4.token.generation)return "postGapHistory";
            return freshPress(s,pre)?nullptr:"freshMismatch";
        }
        if(same&&(!previousFilter||!old.frame||old.frame+1!=s.frame||
           old.stop!=Stop::ok||old.vanilla||old.toggled||old.sprint||!plainFrontHistory(old,s.buttons)||
           old.gun!=5||old.e4.sprinting!=0||old.e4.sync!=0||old.e4.driven!=0||
           !(s.time-old.time>.05&&s.time-old.time<.12)))return "freshHistory";
        return freshPress(s,pre)?nullptr:"freshMismatch";
    }
    if(completedBoundaryRequest(s,old,pre,same,previousFilter))return nullptr;
    if(previousFilter&&postZoomPress(s,old,pre,same))return nullptr;
    if(!same||pre.player!=s.player)return "contextChanged";
    if(s.vanilla)return "alreadyActive";
    if(!s.toggled)return "noPending";
    if(previousFilter&&specialForwardPress(s,old,pre))return nullptr;
    if(s.stop!=Stop::ok)return stops[int(s.stop)];
    if(!newForwardRequest(s,pre.player,same))return "ineligible";
    if((pre.pending||pre.wrapped)&&!adjacentRun(old,s,previousFilter,pre)){
        // Only a release followed by a new physical press in the same
        // dispatch may replace the previous key-up sample. The predecessor
        // must be a verified private WOF write, never a native sprint.
        if(!pre.orderedRenewal||!previousFilter||pre.pending||!pre.wrapped||
           !old.unifiedGraph||!s.unifiedGraph||!old.intent()||!old.sprint||
           !old.sector.session||!old.pose.held||old.pose.graph!=48||
           old.vanilla||old.toggled||old.requested||old.resumeAttempt||
           old.slide.reserve||s.slide.mask!=0||old.slide.mask!=0||
           s.frame!=old.frame+1||!(s.time>old.time&&s.time-old.time<=.05)||
           old.cell!=s.cell||old.player!=s.player||old.form!=s.form||
           old.e4.token.pending||s.e4.driven!=0||s.e4.sync!=0||s.e4.sprinting!=0||
           old.e4.driven!=0||old.e4.sprinting!=0||old.e4.sync!=0||
           s.e4.graphAvailable!=1||externalAnimation(s)||externalAnimation(old)||
           s.move.dir!=mappedDirection(s.buttons)||s.move.dir!=old.move.dir)
            return "noCleanEdge";
    }
    return nullptr;
}
struct Decision {
    bool extend=false,virt=false;
    float target=nanf32, blend=0;
    const char* failure="none";
};
inline bool rearRun(const Snapshot& s){
    return s.stop==Stop::ok&&!s.vanilla&&s.move.dir==B&&s.forward<=-.95f&&std::abs(s.right)<=.05f;
}
inline bool sideRun(const Snapshot& s){
    return s.stop==Stop::ok && !s.vanilla && s.run && std::abs(s.forward)<=.05f &&
        ((s.move.dir==L && s.right<=-.95f)||(s.move.dir==R && s.right>=.95f));
}
constexpr bool frontDiagonal(Dir dir){return dir==FL||dir==FR;}
constexpr bool rearDiagonal(Dir dir){return dir==BL||dir==BR;}
inline bool apBlocked(const Snapshot& s,Backend mode){
    return (!probe(mode)||(mode==Backend::E2&&s.sprint&&!s.vanilla))&&
           !(s.canSprintAP());
}
inline bool e2Direction(const Snapshot& s,const Settings& cfg){
    // PlayerControls may supply full digital axes or an already normalized pair.
    const bool allowF=cfg.forwardMode==ForwardMode::FullWOFForward&&!cfg.backOnly&&
        s.fullForward()&&s.canSprintAP();
    return cfg.enabled&&(cfg.omnidirectional||s.move.dir==F)&&cfg.forwardMode!=ForwardMode::Observation&&s.stop==Stop::ok&&s.camera==8&&
           s.ground==1&&s.external==Yield::none&&
           (s.sprint||s.motion.tail())&&s.run&&(allowF||s.move.extended(cfg.backOnly))&&s.move.magnitude>=.95f&&
           (cfg.forwardDiagonals||!frontDiagonal(s.move.dir));
}
// Request ordinary forward sprint once on a held return from an extended run.
// A neutral gap can retain intent but must never produce movement.
struct ForwardResume {
    double until=0;
    bool update(const Snapshot& s,const Snapshot& old,bool same,bool applied){
        if(!same||!old.sprint||!s.sprint||s.camera!=8||s.stop!=Stop::ok||
           s.external!=Yield::none||!s.run||s.ground!=1||!(s.canSprintAP())){
            until=0;return false;
        }
        if(old.stop==Stop::ok&&old.move.extended(false)&&(applied||old.vanilla))
            until=s.time+.15;
        // A+D can cancel and look like pure forward for one event during a turn.
        if(s.move.dir!=F||(s.buttons&12)==12||(s.buttons&3)==3)return false;
        // A direction cancellation can finish one tick after returning to F.
        // Retain the single opportunity until the bit actually clears, never
        // request while either vanilla bit is active or after expiry.
        if(s.vanilla&&!s.toggled&&s.time<=until)return false;
        const bool ask=until>0&&s.time<=until&&!s.vanilla&&!s.toggled&&
                       s.forward>=.95f&&std::abs(s.right)<=.05f;
        until=0;
        return ask;
    }
};
// Only resume a previously confirmed straight vanilla sprint after a held
// forward + aim interval. A zoom guard hides the form ID until capture resumes.
struct AimResume {
    U form=0;
    bool waiting=false;
    bool update(const Snapshot& s,const Snapshot& old,bool recent){
        if(!recent||!s.player||old.player!=s.player||!s.cell||old.cell!=s.cell||
           s.camera!=8||old.camera!=8||!old.sprint||!s.sprint||s.weapon!=3||
           s.sneakEdge||s.jumpEdge||s.external!=Yield::none||(s.buttons&15)!=1){
            *this={};return false;
        }
        if(s.gun==6&&s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")){
            if(!form&&old.stop==Stop::ok&&old.move.dir==F&&old.vanilla&&old.weapon==3)
                form=old.form;
            waiting=false;return false;
        }
        if(!form)return false;
        if(s.form==form&&s.move.dir==F&&s.run&&s.ground==1&&!(s.buttons&256)&&
           s.canSprintAP()&&s.forward>=.95f&&std::abs(s.right)<=.05f){
            if(!waiting&&s.stop==Stop::cell&&old.gun==6){waiting=true;return false;}
            if(s.stop==Stop::ok&&!s.toggled&&!s.vanilla){
                *this={};return true;
            }
        }
        *this={};return false;
    }
};
// Engine request units only. This cannot establish a coordinate-speed baseline.
struct ForwardRequestLimit {
    float candidate=0,limit=nanf32;
    unsigned count=0;
    double stamp=0;
    void observe(Snapshot& s,const Snapshot& old,bool same,float raw){
        s.referenceCap=nanf32;
        if(!same||s.weapon!=old.weapon||s.inCombat!=old.inCombat||s.run!=old.run||
           s.stop!=Stop::ok||old.stop!=Stop::ok){
            *this={};return;
        }
        if(s.time-stamp>60)limit=nanf32;
        if(old.vanilla&&old.move.dir==F&&old.forward>=.95f&&std::abs(old.right)<=.05f&&
           raw>0&&std::isfinite(raw)){
            if(!count||std::abs(candidate-raw)>.01f*candidate){
                candidate=raw;count=1;limit=nanf32;
            }else if(++count>=3){
                count=3;limit=std::min(candidate,raw);stamp=s.time;
            }
        }else count=0;
        s.referenceCap=limit;
    }
};
// Learn only before our first write. A simultaneous S+Sprint is allowed to
// calibrate while still unmodified. Never feed a boosted output back in.
// This is independent of Recorder's coordinate-based measurement.
struct BackReference {
    double start=0,duration=0,sum=0;
    bool sampling=false;
    float value=nanf32;
    float lo=INFINITY,hi=0;
    void observe(Snapshot& s,const Snapshot& old,bool same,bool applied,float original){
        s.backReference=nanf32;
        if(!same||!rearRun(s)||!rearRun(old)||s.weapon!=old.weapon||s.gun!=old.gun||
           s.run!=old.run||s.inCombat!=old.inCombat){
            *this={};return;
        }
        if(s.sprint&&value>0){
            sampling=false;s.backReference=value;return;
        }
        if(!sampling||(!s.sprint&&old.sprint)||applied||!(s.dt>0&&s.dt<.12f&&original>0&&std::isfinite(original))){
            *this={};sampling=true;start=s.time;return;
        }
        if(s.time-start<.5)return;
        lo=std::min(lo,original);hi=std::max(hi,original);
        duration+=s.dt;sum+=s.dt*original;
        if(duration>=.2){
            float average=float(sum/duration);
            if(hi<=lo*1.05f&&std::isfinite(average)&&average>0)value=average;
            else value=nanf32;
            duration=sum=0;lo=INFINITY;hi=0;
        }
        s.backReference=value;
    }
};
// World displacement (real seconds) is intentionally not fed back as a game-unit
// command. Learn the stock filter output and drain only during a moving trial.
struct Reference {
    double start=0, last=0, dt=0, sum=0;
    float heading=0, height=0, ap=0, limit=0, cap=nanf32, drain=nanf32;
    bool collecting=false;
    void observe(Snapshot& s,const Snapshot& before,float original,bool same){
        if(!same||s.inCombat!=before.inCombat||s.weapon!=before.weapon||
           (limit>0&&s.cap>0&&std::abs(s.cap-limit)>.01f*limit)||s.time-last>60)
            *this={};
        bool clean=s.vanilla&&s.stop==Stop::ok&&s.move.dir==F&&s.move.magnitude>.99f&&
                   before.vanilla&&before.move.dir==F&&s.cap>0&&original>0&&std::isfinite(original);
        if(!clean){collecting=false;}
        else if(!collecting||std::abs(wrap(heading-s.yaw))>pi/180||std::abs(height-s.pos.z)>.25f||
                s.ap>before.ap+.01f){
            start=s.time;heading=s.yaw;height=s.pos.z;collecting=true;
            ap=s.ap;dt=sum=0;limit=s.cap;last=s.time;
        }else if(s.time-start<.5){ap=s.ap;}
        else if(s.gameDt>0&&s.gameDt<.15f){
            float dx=s.pos.x-before.pos.x,dy=s.pos.y-before.pos.y;
            if(dx*dx+dy*dy<.0001f||std::abs(wrap(std::atan2(dx,dy)-heading))>5*pi/180){
                collecting=false;
            }else{
                dt+=s.gameDt;sum+=s.gameDt*original;
                if(s.time-start>=2.5&&dt>.1){
                    float sampled=float(sum/dt);
                    if(sampled>=.8f*limit&&sampled<=1.2f*limit)cap=sampled;
                    if(ap>s.ap)drain=float((ap-s.ap)/dt);
                    last=s.time;
                }
            }
        }
        s.referenceCap=cap;s.referenceDrain=drain;
        float measured=drain*s.gameDt;
        if(s.charge>0&&measured>=.35f*s.charge&&measured<=1.5f*s.charge)
            s.charge=measured;
    }
};
struct Controller {
    float blend=0, budget=0,previous=0;
    bool latched=false, turning=false;
    Decision update(const Snapshot& s,const Settings& cfg,bool lastVirtual) {
        Decision out;
        if(!s.sprint) {budget=0;latched=false;}
        if(s.stop!=Stop::ok||s.move.dir==None||cfg.mode==Backend::Observe){
            blend=0;turning=false;return out;
        }
        if(probe(cfg.mode)){
            if(cfg.mode==Backend::E2){
                if(s.vanilla||nativeGraph(s)||!e2Direction(s,cfg))return out;
                if(s.move.dir!=B)return {false,false,nanf32,0,"e2RequestMissing"};
            }
            // E1 sides need a fresh request. Never learn from a boosted output.
            if(cfg.mode==Backend::E1&&!cfg.backOnly&&s.sprint&&sideRun(s))
                return {false,false,nanf32,0,"sideRequestMissing"};
            if(!s.sprint||!rearRun(s))return out;
            if(cfg.mode==Backend::BackRequest)return {false,false,nanf32,0,"requestCallbackMissing"};
            const float base=finalProbe(cfg.mode)?s.backReference:s.backCap;
            float target=base*1.5f;
            if(cfg.mode==Backend::E2&&s.referenceCap>0){
                if(s.referenceCap<=base)return {false,false,nanf32,0,"alreadyAtLimit"};
                target=std::min(target,s.referenceCap);
            }
            if(!(target>0&&std::isfinite(target))){
                out.failure=finalProbe(cfg.mode)?"learningBackRun":"missingBackRunCap";return out;
            }
            return {true,false,target,1,"none"};
        }
        const bool off=s.move.extended(cfg.backOnly);
        const bool virt=cfg.mode==Backend::Hybrid && !s.vanilla && s.sprint && off && s.move.magnitude>.5f;
        const bool native=cfg.mode==Backend::Native && s.vanilla && off;
        if(!virt&&!native){blend=s.vanilla?1.f:0.f;turning=false;return out;}
        if(!(s.cap>0 && std::isfinite(s.cap))) {out.failure="missingMaxSpeed";return out;}
        if(virt){
            if(!latched){budget=s.ap;latched=true;}
            budget=std::min(budget,s.ap);
            if(!(budget>0 && s.charge>0 && std::isfinite(s.charge))){
                out.failure=budget<=0?"budgetExhausted":"unknownCost";return out;
            }
        }
        if(lastVirtual && std::abs(wrap(s.move.angle-previous))>pi*.75f){blend=0;turning=true;}
        previous=s.move.angle;
        const float t=turning?cfg.turn:cfg.accel;
        blend=t>0?std::min(1.f,blend+std::clamp(s.dt,0.f,.1f)/t):1.f;
        if(blend>=1)turning=false;
        const float maxSpeed=s.referenceCap>0?s.referenceCap:s.cap;
        return {true,virt,maxSpeed*s.move.magnitude,blend,"none"};
    }
};
struct Result {
    bool seen=false,applied=false,virt=false,gate=false;
    float before=nanf32,after=nanf32,local=nanf32;
    const char* failure="none";
    float filterSpeed=nanf32,previousSpeed=nanf32;
    bool tableSeen=false;
    float controllerSpeed=nanf32;
    const char* source="none";
    float speedMultiplier=1.f;
    uint64_t writtenAt=0;
    float planned=nanf32,fraction=0,fullTarget=nanf32;
    bool unifiedWrite=false;
    const char* speedSkip="notCalled";
    double meteredFilterUs{};
    unsigned meteredFilters{};
    struct Evidence {
        float rawLocal=nanf32,predictedX=nanf32,predictedY=nanf32,vectorError=nanf32;
        bool turn=false,sectorChanged=false;
        const char* confidence="unobserved";
        uint64_t update=0,index=0,write=0,priorWrite=0,priorFrame=0;
        U calls=0,earlyCalls=0;
        double at=0,priorAt=0,priorSim=0,intervalMs=nanf32,ageMs=nanf32;
        float priorSpeed=nanf32,priorAngle=nanf32,priorRaw=nanf32,priorMultiplier=nanf32;
        float movementDt=nanf32,previousAngle=nanf32;
        float predicted=nanf32,absolute=nanf32,relative=nanf32,degrees=nanf32;
        bool previous=false,matched=false,valid=false,detected=false,bypassed=false;
        const char *reason="noWrite",*kind="InvalidHistory";
    } evidence{};
    const char* cancel="none";
};
// Only for the user-enabled ZK 1.4 comparison. E2 never sets r.virt
// (that flag belongs to a different backend with its own AP accounting).
inline bool fullSlideSource(const Snapshot& s,const Result& last,U buttons){
    return buttons==(1u|16u|64u)&&s.zk&&s.player&&s.cell&&s.fullForward()&&
        s.intent()&&!s.vanilla&&!s.motion.tail()&&!s.sneakEdge&&!s.jumpEdge&&
        !s.secondaryHeld&&!s.otherCombatHeld&&s.graphDriven!=1&&s.e4.driven!=1&&
        s.canSprintAP(s.debit)&&last.seen&&last.applied&&!last.virt&&
        last.before>0&&(last.after>last.before||(last.unifiedWrite&&s.speed.requestedReduction&&last.after>0))&&std::isfinite(last.after);
}
// Crouch did not appear until +197 / +96 ms in the two observed Full
// attempts. Yield between the edge and stance without claiming a slide.
constexpr double fullCrouchWindow=.30;
inline bool awaitCrouch(const Snapshot& s,const Snapshot& old,double until){
    return s.time<until&&s.stop==Stop::ok&&old.stop!=Stop::stance&&s.buttons==17&&
        s.fullForward()&&s.intent()&&!s.vanilla&&!s.sneakEdge&&!s.jumpEdge;
}
// During an observed diagonal sneak edge, stance can lag several ticks.
// This is a local yield only. It never grants ZK a ticket or claims a slide.
struct DiagonalCrouchGuard {
    double until=0;
    void update(Snapshot& s,const Snapshot& old,const Result& r,bool enabled,bool same){
        if(!enabled||!same||!s.zk||!s.sprint||s.vanilla||nativeGraph(s)||
           !s.cell||!s.player||s.camera!=8||s.stop==Stop::stance||old.stop==Stop::stance||
           s.jumpEdge||s.secondaryHeld||s.otherCombatHeld||s.e4.primary||
           mappedDirection(s.buttons)==None){
            until=0;return;
        }
        if(s.sneakEdge){
            until=old.sector.virtualDiagonal&&diagonalAxes(old)&&old.intent()&&
                !old.vanilla&&!nativeGraph(old)&&r.applied&&!old.motion.tail()&&
                mappedDirection(s.buttons)==old.move.dir?s.time+fullCrouchWindow:0.;
            return;
        }
        if(s.time<until&&s.stop==Stop::ok&&!externalAnimation(s)){
            s.stop=Stop::limited;s.guard="awaitDiagonalCrouch";
        }
    }
};
// Slot 1 supplies one new scalar for the complete engine direction. Never
// recombine components, feed back previousSpeed or compensate for collisions.
inline void observeE2Request(const Snapshot& s,Decision& d,Result& r,float raw,const Settings& cfg){
    if(r.seen||r.applied)return;
    r.controllerSpeed=raw;
    d={};
    if(s.vanilla||nativeGraph(s)||!e2Direction(s,cfg))return;
    if(!(raw>0&&std::isfinite(raw))){d.failure="invalidE2Request";return;}
    const Dir dir=s.move.dir;
    const bool cap=s.referenceCap>0&&std::isfinite(s.referenceCap);
    const float fallback=dir==B?1.5f:rearDiagonal(dir)?1.4f:1.25f;
    const float maximum=raw*(cap?(dir==B?1.8f:1.5f):fallback);
    if(!std::isfinite(maximum)){d.failure="invalidE2Request";return;}
    const float base=cap?std::min(maximum,s.referenceCap):maximum;
    // Fixed, opt-in calibration of the current engine request. Never use
    // coordinate error as feedback. Keep the E2 fallback and stock motion intact.
    const float factor=cap&&cfg.normalization?cfg.multiplier[dir]:1.f;
    if(!(factor>=.95f&&factor<=1.05f)){d.failure="invalidMultiplier";return;}
    const float uncorrected=base*factor;
    float target=uncorrected;
    const auto& e=s.alignment;
    // Calibrated absolute controller-space request. The engine still owns
    // direction, collisions and Z. Never multiply the previous output.
    if(cfg.measuredCorrection&&cfg.normalization&&frontDiagonal(dir)&&s.unified()&&
       e.baseline>0&&e.forwardCommand>0&&e.goal>0&&e.raw>0&&e.ramp>0&&e.ramp<=1&&
       std::isfinite(e.goal)&&std::isfinite(e.baseline)&&std::isfinite(e.forwardCommand)&&
       std::isfinite(e.raw)&&std::abs(raw-e.raw)<=.015f*e.raw&&
       (!cap||std::abs(s.referenceCap-e.forwardCommand)<=.015f*e.forwardCommand)&&
       cfg.maxCommandRatio>=1&&cfg.maxCommandRatio<=1.30f&&
       cfg.multiplier[dir]==1.f&&
       ((!s.motion.tail()&&s.pose.graph==48&&s.pose.held&&!s.pose.pending)||
        (s.motion.tail()&&!s.sprint&&s.motion.priorFull==e.goal&&
         s.motion.priorOutput>raw&&!std::strcmp(e.state,"release")))&&
       !externalAnimation(s)&&!nativeTakeover(s)&&diagonalAxes(s)){
        const float bounded=std::min({e.goal,e.forwardCommand*cfg.maxCommandRatio,
                                       raw*1.70f,uncorrected*1.32f});
        if(bounded>uncorrected)target=std::lerp(uncorrected,bounded,e.ramp);
    }
    if(!std::isfinite(target)){d.failure="invalidE2Request";return;}
    if(base<=raw){d.failure="alreadyAtLimit";return;}
    if(target<=raw){d.failure="alreadyAtLimit";return;}
    r.speedMultiplier=target>uncorrected?target/base:factor;
    r.source=target>uncorrected?"measuredXY":cap&&base==s.referenceCap?"forwardLimit":dir==B?"rear":
             dir==F?"forward":dir==L||dir==R?"side":"diagonal";
    d={true,false,target,1.f,"none"};
    r.fullTarget=target;
    const auto& m=s.motion;
    if(!m.enabled){r.planned=target;r.fraction=1;return;}
    // Release requires uninterrupted movement with the same fresh command.
    // Never derive a new boost from a previously dampened or boosted value.
    if(m.phase==Phase::Cancelled||!(s.canSprintAP())||
       (m.tail()&&(!(m.priorBase>0)||std::abs(m.priorBase-raw)>.01f*m.priorBase||
                   std::abs(m.priorFull-target)>.01f*m.priorFull))){
        d.extend=false;r.cancel="contextChanged";return;
    }
    const float candidate=std::min(std::lerp(raw,target,m.amount),std::max(raw,target*m.limit));
    r.planned=m.tail()?std::min(m.priorOutput,candidate):candidate;
    if(!(std::isfinite(r.planned)&&r.planned>raw&&r.planned<=target)){
        d.extend=false;r.planned=raw;d.blend=0;return;
    }
    d.blend=r.fraction=(r.planned-raw)/(target-raw);
}
// ID 2196089 passes its new movement request to player slot 1 before damping.
// The previous output is a separate argument. Never multiply the previous speed.
inline void observeRequest(const Snapshot& s,Decision& d,Result& r,float raw,bool e1Sides=false){
    if(r.seen)return;
    r.controllerSpeed=raw;
    if(e1Sides&&s.sprint&&sideRun(s)){
        // L and R have the same policy. Before the first clean forward sprint,
        // use the smaller E0-derived ratio, never an absolute speed constant.
        const float target=s.referenceCap>0&&std::isfinite(s.referenceCap)?
            std::min(raw*1.5f,s.referenceCap):raw*1.25f;
        if(!(raw>0&&std::isfinite(target)&&std::isfinite(raw))){
            d={false,false,nanf32,0,"invalidSideRequest"};return;
        }
        if(target<=raw){d={false,false,nanf32,0,"sideAlreadyAtLimit"};return;}
        d={true,false,target,1.f,"none"};return;
    }
    if(!s.sprint||!rearRun(s))return;
    const float target=raw*1.5f;
    if(!(raw>0&&std::isfinite(target))){
        d={false,false,nanf32,0,"noRearRequest"};return;
    }
    d={true,false,target,1.f,"none"};
}
// Optional BackRequest experiment. Only the fresh slot 1 speed can change.
// Preserve any stop imposed by the original handler. Slot 7 observes the result.
inline bool writeRequest(const Decision& d,Result& r,float& speed,float local){
    if(r.applied||r.seen||!d.extend)return false;
    if(!(speed>0&&std::isfinite(speed)&&std::isfinite(local)&&
          d.target>0&&std::isfinite(d.target))){r.failure="invalidEarlyMotion";return false;}
    r.before=speed;r.local=local;
    speed=r.after=d.target;
    r.applied=true;
    return true;
}
struct Counts {
    uint64_t input=0,filter=0,player=0,write=0,table=0,wrong=0,stale=0;
};
// The engine fills a new MaxSpeeds instance on the controller's stack. Only
// touch its backward run cell and only for a verified, fresh query.
inline bool scaleTable(Result& r,float& backRun){
    const float next=backRun*1.5f;
    if(!(backRun>0&&std::isfinite(next))){r.failure="invalidBackRun";return false;}
    r.before=backRun;backRun=r.after=next;r.applied=true;
    return true;
}
// Called after the engine damper. Never generate motion from a stationary request.
inline void adjust(const Snapshot& s,const Decision& d,Result& r,float& speed,float& local,
                   Backend mode=Backend::Hybrid){
    if(mode==Backend::E2&&(r.seen||r.applied))return;
    r.filterSpeed=speed;
    if(upstream(mode)){
        r.seen=true;
        if(!r.applied)r.local=local;
        return;
    }
    r.seen=true;r.before=r.after=speed;r.local=local;r.failure=d.failure;
    if(!d.extend||s.stop!=Stop::ok)return;
    if(!(speed>0 && std::isfinite(speed) && std::isfinite(local) && std::isfinite(d.target) && d.target>0)){
        r.failure="noEngineMotion";return;
    }
    if(mode==Backend::E1&&s.move.dir!=B){
        // Wait through reversal while the engine still points the other way.
        if(!s.sprint||!sideRun(s)||!(std::abs(wrap(s.actor+local-s.move.angle))<=pi/4)){
            r.failure="sideDirectionPending";return;
        }
    }
    if(mode==Backend::E2){
        const Dir dir=s.move.dir;
        // During an external step we observed a drawn weapon with no gun
        // posture and the engine deliberately damping to 6–12% of the request.
        // Preserve that low output, without claiming to identify a ZK event.
        if(s.zk&&s.weapon==3&&s.gun==0&&std::isfinite(r.controllerSpeed)&&
           r.controllerSpeed>0&&speed<.2f*r.controllerSpeed){
            r.failure="lowFilterOutput";return;
        }
        if(dir==F&&(!s.fullForward()||!(s.canSprintAP())||
           speed>=d.target||speed<.2f*r.controllerSpeed)){
            r.cancel="forwardGuard";return;
        }
        if(s.motion.enabled){
            if(!(std::isfinite(r.planned)&&r.planned>r.controllerSpeed&&r.planned<=d.target&&
                 s.canSprintAP())){r.cancel="noFreshCommand";return;}
            // Respect original stops, strong damping, and faster external motion.
            if(!std::strcmp(r.source,"measuredXY")&&speed<.90f*r.controllerSpeed){
                r.cancel="engineDamping";return;
            }
            if(speed<.2f*r.controllerSpeed){r.cancel="engineDamping";return;}
            if(speed>=d.target){r.cancel="engineAtTarget";return;}
            if(speed>r.planned&&s.motion.phase==Phase::Entry){
                r.cancel="engineAhead";return;
            }
        }
        const float tolerance=(frontDiagonal(dir)||rearDiagonal(dir))?pi/8:pi/4;
        if(s.vanilla||(!s.sprint&&!s.motion.tail())||!s.managedRun()||
           !(std::abs(wrap(s.actor+local-s.move.angle))<=tolerance)){
            r.failure="directionPending";return;
        }
        if(dir==B&&std::isnan(r.controllerSpeed))r.source="rear";
    }
    // Absolute cap instead of adding a second boost to the current value.
    const float next=mode==Backend::E2&&s.motion.enabled ? r.planned :
        std::lerp(std::min(speed,d.target),d.target,d.blend);
    const float angle=finalProbe(mode)?local:wrap(s.move.angle-s.actor);
    if(!std::isfinite(next)||!std::isfinite(angle)){r.failure="invalidOutput";return;}
    speed=r.after=next;r.local=angle;r.applied=true;r.virt=d.virt;
    if(!finalProbe(mode))local=angle;
}
}
