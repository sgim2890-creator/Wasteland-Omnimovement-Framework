#include "Runtime.h"
#include "Share8.h"
#include "ExternalCamera8.h"
#define WOF_PLUGIN_BUILD
#include "../include/WOF_RC1.h"
#include "Recorder.h"
#include "SettingsManager.h"
#include "TacticalSprint.h"
#include "Inertia.h"
#include "AnimationDispatch.h"
#include "ActionPoints.h"
#include "Combat.h"
#include "ForwardSector.h"
#include "DiagonalPose.h"
#include "DirectionalSpeed.h"
#include "MovementSpeed.h"
#include "SlideController.h"
#include "SlideEntry.h"
#include "Ownership/MovementDriver.h"
#include "Ownership/Trace67.h"
#include "Ownership/SprintReentry.h"
#include "ProceduralMotion.h"
#include "BoneAccess.h"
#include "MultiBone.h"
#include "BodyRoute.h"
#include "VisualRun.h"
#include "RequestTrace66.h"
#include "LabHud66.h"
#include "SlidePanel66a.h"
#include "SlideHud75.h"
#include "ControlTrace66a.h"
#include "MotionFrame66a.h"
#include "CameraRuntime.h"
#include "BoneTrial.h"
#include "SlideFeedback.h"
#include "SlideAudio.h"
#include "UpperBodyProbe.h"
#include <chrono>
#include <atomic>
#include <mutex>
#include <new>
#include <intrin.h>

namespace wof {
namespace {
// A permanent F4SE task can run on many different workers. Only the
// verified loop tail on the plugin load thread can now claim mail.
std::atomic<U> loopThread{};
std::atomic_uint64_t mainTicks{},wrongThreadTicks{},backgroundTicks{};
Settings cfg;
SettingsManager manager47;
double screenAspect=16./9;
// Input is the sole settings publisher. Filter and task readers observe
// whole revisions under the existing publication mutex.
static void appliedSettings(const Settings& s);
Recorder recorder;
std::atomic_bool running{},active{},installed{},gateReady{};
std::atomic_uint epoch{};
std::atomic_bool zkLoaded=false;
std::atomic_bool slideReady=false,lowerReady=false,slideBusy=false;
std::atomic_bool boneReady=false,multiReady=false;
bool extremeOverlay=false;
bool expandedOverlay=false; // immutable after plugin initialization
// Hotkeys originate at the validated loop tail. Only the input publisher
// changes the live configuration; never invalidate movement for a gain edge.
static std::atomic_int showcaseRequest{};
static bool setShowcasePreset(int newIndex){
    int free=0;
    return newIndex>=5&&newIndex<=7&&showcaseRequest.compare_exchange_strong(free,newIndex);
}
struct BodyStatus {
    U revision=0;
    double at=0;
    int active=0,evidence=0;
    const char* phase="idle";
    const char* reason="noSample";
    int stage=0,channels=0;
    U used=0;
    int receipt=-1;
    double cost=0;
    const char* fallback="none";
    double requested[6]{};
    double receiptAt{};
    U binding{};
    double requestGain=0,effectiveGain=0;
    const char* actualMode="OFF";
    bool limited=false;
} bodyStatus; // protected by publication mutex
static const char* motionMode(const MotionOptions& o){
    static constexpr const char* modeLabels[]={"Disabled","Subtle","Balanced","Cinematic","Custom",
        "Showcase100","Showcase150","Showcase200","Extreme250","Extreme300","Extreme350",
        "Extreme400","Extreme450","Extreme500","ExtremeDynamic","ExtremeTactical","Signature430"};
    return o.emergency?"Emergency":o.singleTest?"Test":!o.enabled?"Disabled":modeLabels[std::clamp(o.bodyPreset,0,16)];
}
// Transport never proves a bone responded. Higher scores require offline controls.
static int transportLevel(const BoneSample& b){
    return b.consumed&&b.gate&&std::abs(b.priorCommand)>.0001f&&
        std::abs(b.latch-b.priorCommand)<.0001f?3:b.accepted||b.consumed?2:
        b.sent||!std::strcmp(b.status,"occupied")||!std::strcmp(b.status,"awaitGraph")?1:0;
}
struct Counters {
    std::atomic_uint64_t input{},filter{},player{},write{},table{},wrong{},stale{};
    Counts snapshot()const{return {input,filter,player,write,table,wrong,stale};}
} calls;
// Identify the loose graph visible in the MO2 VFS. Once, at startup. The
// fingerprint cannot prove the engine selected a particular clip or pose.
static uint64_t visibleGraph(const wchar_t* file){
    wchar_t path[MAX_PATH]{};
    if(!dataPath(file,path))return 0;
    const auto handle=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(handle==INVALID_HANDLE_VALUE)return 0;
    LARGE_INTEGER n{};
    uint64_t hash=14695981039346656037ull;
    DWORD read=0,done=0;
    unsigned char buf[8192];
    if(GetFileSizeEx(handle,&n)&&n.QuadPart>0&&n.QuadPart<=2*1024*1024){
        while(done<n.QuadPart&&ReadFile(handle,buf,sizeof(buf),&read,nullptr)&&read){
            for(DWORD j=0;j<read;++j)hash=(hash^buf[j])*1099511628211ull;
            done+=read;
        }
    }
    CloseHandle(handle);
    if(!done||done!=n.QuadPart)return 0;
    return hash;
}
static void logVisibleOverlay(){
    const auto hash=visibleGraph(L"Data\\Meshes\\Actors\\Character\\Behaviors\\WeaponBehavior.hkx");
    const auto rule=visibleGraph(L"Data\\F4SE\\Plugins\\MWB\\WOF5Slide.json");
    const auto rootHash=visibleGraph(L"Data\\Meshes\\Actors\\Character\\Behaviors\\RaiderRootBehavior.hkx");
    extremeOverlay=rootHash==0xB8C447C0FC06476Eull;
    expandedOverlay=extremeOverlay||rootHash==0x905DE6558267C9D2ull;
    const bool e62=expandedOverlay||rootHash==0x90164CAFD65D00E0ull;
    lowerReady=hash==0xE8EA6D88C38625C7ull&&
        (e62||rootHash==0xEEC07B27056733F8ull||rootHash==0x0B27706E91C6CAA5ull)&&
        rule==0xEAF99BA66935D4B3ull;
    const auto looseSkeleton=GetFileAttributesW(L"Data\\Meshes\\Actors\\Character\\CharacterAssets\\skeleton.hkx");
    const auto lookupError=GetLastError();
    boneReady=lowerReady&&(e62||rootHash==0x0B27706E91C6CAA5ull)&&looseSkeleton==INVALID_FILE_ATTRIBUTES&&
        (lookupError==ERROR_FILE_NOT_FOUND||lookupError==ERROR_PATH_NOT_FOUND);
    multiReady=boneReady&&e62;
    recorder.log("E6 local graph fnv64=%016llX recognized=%d",rootHash,int(boneReady));
    recorder.log("E8.0 MWB private rule fnv64=%016llX pair=%d",rule,int(lowerReady));
    const char* label=lowerReady?"E8.0-MWB-LowerBody":
        hash==0x8810460BFAF5A0ABull?"E5b-legacyMask":
        hash==0x9C9CCCB581E2B0ABull?"E5a-legacyMask":
        hash==0x86ce3d9159576143ull?"E45a-OmniLower":
        hash==0x384e36486831b5f7ull?"E45-OmniStride":
        hash==0xede192c699dd465full?"E43h-LeftStride":
        hash==0x40c1efcef5cba504ull?"E43g-DirectionalCOM":
        hash==0xc693d8fa9cbddf65ull?"E43g-DirectionalCOM65":
        hash==0x45790d61c190e164ull?"E43f-SprintAlignment":
        hash==0x2ba7be018d924346ull?"E43e-Full":
        hash==0xea8b430b2af06936ull?"E43e-Half":
        hash==0x4aa4545b56595b3dull?"E43e-Off":"other";
    recorder.log("E45 VFS WeaponBehavior=%s fnv64=%016llX",label,hash);
}
double now(){
    using Clock=std::chrono::steady_clock;
    static auto zero=Clock::now();
    return std::chrono::duration<double>(Clock::now()-zero).count();
}
uint64_t wallStamp(){
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return (uint64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
}
struct Frame { Snapshot s; Decision d; Result r; };
struct View {
    bool virt=false,effective=false,velocityValid=false;
    Vec dir{},velocity{};
    double start=0,time=0;
};
std::mutex mutex;
Frame pending;
ownership::Driver authority;
ownership::Trace67 ownershipLog;
camera7::composition::Landmarks screenJoints;
camera7::bones74::Frame screenBones;
MotionFrame66a motionFrame; // by-value only, under the same publication mutex
View api;
CameraYield8 externalCamera;
bool cameraOwned8=false;
// The input thread owns Animation and never calls the event function.
// A single outstanding job carries IDs only. The pump re-checks the latest
// published input and the verified main thread before touching the graph.
AnimationMail mailbox;
PoseBridge poses;
std::atomic_bool poseReady{};
EventNames eventKeys{};
P publishedManager=0;
std::atomic_uint64_t publishedFrame{};
thread_local U executingEpoch=0;
thread_local bool inAnimationTask=false;
static bool gameInFocus();
bool currentDispatch(U tid,uint64_t frame){
    return inAnimationTask&&tid&&tid==GetCurrentThreadId()&&tid==loopThread.load()&&
        running&&active&&epoch.load()==executingEpoch&&frame&&publishedFrame.load()==frame&&gameInFocus();
}
std::atomic_bool mailReady{},pumpInstalled{};
static bool gameInFocus(){
    const HWND activeWindow=GetActiveWindow();
    return activeWindow&&activeWindow==GetForegroundWindow();
}
// PlayerControls is dispatched outside the window's input queue. Do not
// use GetActiveWindow here. The main-thread event gates above stay strict.
static bool inputInFocus(){
    const HWND window=GetForegroundWindow();
    if(!window)return false;
    DWORD pid=0;
    const DWORD tid=GetWindowThreadProcessId(window,&pid);
    return inputForeground(GetCurrentProcessId(),pid,tid,IsIconic(window)!=FALSE);
}
// Consume the current publication only on the validated main-loop tail.
// Optional parent heading writes one private REAL via the holder, never a
// bone or a shared locomotion input. No engine calls under our mutex.
static bool currentPoseSample(U generation,uint64_t frame){
    return active&&running&&epoch.load()==generation&&publishedFrame.load()==frame&&
        frame&&!mailReady.load()&&!poseReady.load()&&gameInFocus()&&
        GetCurrentThreadId()==loopThread.load();
}
static double bodyNoticeUntil=0; // HUD notices on the main loop only
static void sampleUpperPose(const Settings& visual){
    static BoneTrial trial;
    static BoneAccess bone;
    static MultiBone multi;
    static motion::BodyMotion body;
    static BodyRoute route;
    static VisualRun demo;
    static BodyCompare comparison;
    static motion::ProofCoverage coverage;
    static MotionButton cycleButton,emergencyButton;
    motion::ComparePulse pulse{};
    auto tuning=visual.procedural;
    tuning.extremeGraph=extremeOverlay&&tuning.expandedGraph;
    bool experimental=tuning.directBoneAllowed&&!tuning.emergency&&
        (tuning.singleTest||(tuning.enabled&&tuning.directBoneWrite&&tuning.bodyPreset!=0));
    if(!tuning.singleTest)trial={};
    static UpperBodyProbe bodyProbe;
    static bool readDisabled=false;
    static U probeEpoch=0;
    static uint64_t sampledFrame=0;
    static double next=0;
    const double stamp=now();
    if(readDisabled||!publishedFrame.load())return;
    const U generation=epoch.load();
    Snapshot s;
    P manager=0;
    bool owned=false;
    {
        std::lock_guard lock(mutex);
        if(!active||!publishedFrame||pending.s.frame==sampledFrame||pending.s.revision!=visual.revision)return;
        const auto& x=pending.s.slide;
        const bool burst=visual.slide.high&&visual.slide.trace&&visual.csv&&visual.transitions&&
            ((x.lower&&x.reserve&&(x.mask==0||x.elapsed<.6f||x.rising||
                x.elapsed*1000+100>=x.totalMs-x.exitMs))||x.transitionTrace);
        if(!burst&&!experimental&&!bone.outstanding()&&!multi.outstanding()&&stamp<next)return;
        next=stamp+1./30.;
        s=pending.s;manager=publishedManager;
        owned=poses.generation==generation&&poses.serial==s.pose.generation&&
            poses.grant==s.pose.request&&poses.entered&&poses.manager==manager&&
            !poses.stopping&&!poses.busy;
    }
    if(probeEpoch!=generation){
        if(probeEpoch&&trial.requested){trial.interrupt();trial.latched=true;}
        bodyProbe={};body={};bone.reset();multi.reset();probeEpoch=generation;
    }
    // Only the main-loop sampler touches the trial and the A/B latch.
    // The saved mode never changes when comparing or starting a temporary test.
    static int lastStep=-1,countShown=-1;
    static double compareDue=0;
    static U compareEpoch=0;
    const auto notifyProof=[&](const char* status,const char* message){
        if(visual.log)recorder.log("E64Proof frame=%llu wall=%.6f sim=%.6f event=%s serial=%u revision=%u rig=%u jointSet=%d gain=%.3f reason=%s axis=%d verified=%d restoreMuted=%d proofMode=%d trial=%d step=%d label=%s percent=%d restorePreset=%d repeat=%d buttons=%u",
            s.frame,s.time,s.clock.simTime,status,tuning.demoSerial,visual.revision,demo.rig,
            tuning.proofMode==1?tuning.proofJoint:0,tuning.proofStrength,
            demo.reason,pulse.axis,coverage.verified,int(comparison.muted),tuning.proofMode,pulse.trial,pulse.step,
            pulse.label,pulse.trial?int(std::lround(pulse.gain*100)):0,visual.procedural.bodyPreset,demo.iteration,s.combatButtons);
        if(message&&gameInFocus()&&s.camera==8&&(tuning.proofHUD||(!demo.active&&!demo.pending))){
            LabHud66::proof(tuning,status,message,demo.reason,pulse);
            bodyNoticeUntil=stamp+2.5;
        }
    };
    const int key=BodyCompare::key(tuning.bodyKey);
    const int proofKey=BodyCompare::proofKey(tuning.proofKey);
    const int cycleKey=BodyCompare::optionKey(tuning.cycleKey);
    const int emergencyKey=BodyCompare::optionKey(tuning.emergencyKey);
    const bool focus=gameInFocus();
    const bool hotContext=visual.enabled&&s.camera==8&&s.player&&s.weapon==3&&s.gameDt>0&&
        s.gameDt<=.12&&stamp>=s.time&&stamp-s.time<.075&&focus&&
        (s.stop==Stop::ok||s.stop==Stop::limited||s.stop==Stop::combat);
    const auto pressed=[](int vk){return vk&&(GetAsyncKeyState(vk)&0x8000)!=0;};
    const bool abDown=pressed(key),proofDown=pressed(proofKey);
    // Allow the ordinary held sprint modifier during a live comparison.
    // Do not consume the sprint edge or a global Ctrl/Alt combination.
    const bool plain=!pressed(VK_CONTROL)&&!pressed(VK_MENU)&&(!pressed(VK_SHIFT)||s.sprint);
    const bool allowAB=tuning.labBody&&experimental&&key&&key!=visual.slide.hotkey&&key!=visual.tactical.hotkey&&
        !tuning.singleTest&&hotContext&&plain;
    static double handledProof=-1.;
    const bool mcmRequest=tuning.proofEpoch==generation&&generation&&tuning.proofWall>0&&
        tuning.proofWall!=handledProof;
    const auto distinct=[&](int vk){return vk!=key&&vk!=proofKey&&vk!=visual.slide.hotkey&&vk!=visual.tactical.hotkey;};
    const bool bailout=emergencyButton.edge(generation,emergencyKey,pressed(emergencyKey))&&
        focus&&distinct(emergencyKey);
    // Restoring the lab master switch is an explicit keyboard-free rearm.
    // Changing unrelated settings or starting a test preserves the F11 mute.
    static bool previousLabOn=true;
    if(!previousLabOn&&tuning.labBody)comparison.muted=false;
    previousLabOn=tuning.labBody;
    const bool switching=comparison.update(generation,visual.revision,abDown,allowAB&&!bailout,true);
    const bool cycle=cycleButton.edge(generation,cycleKey,pressed(cycleKey))&&plain&&hotContext&&tuning.labBody&&
        !mcmRequest&&!switching&&!bailout&&!proofDown&&!abDown&&!demo.pending&&!demo.active&&
        cycleKey!=emergencyKey&&distinct(cycleKey)&&experimental&&!tuning.singleTest;
    if(cycle){
        const int preset=BodyCompare::nextPreset(tuning.bodyPreset);
        const bool available=tuning.expandedGraph&&multiReady&&tuning.stage==4&&tuning.fullBody&&tuning.xyzCalibration;
        const bool queued=available&&!tuning.autoCycle&&!tuning.independentGain&&setShowcasePreset(preset);
        if(visual.log)recorder.log("E65Cycle frame=%llu wall=%.6f sim=%.6f vk=%d preset=%d queued=%d muted=%d",
            s.frame,s.time,s.clock.simTime,cycleKey,preset,queued,comparison.muted);
        if(!queued)showHUD(available?"WOF BODY MOTION | CHANGE REJECTED":"WOF BODY MOTION | STAGE E GRAPH REQUIRED");
        else if(comparison.muted)showHUD("WOF BODY MOTION OFF | PRESET CHANGED");
        bodyNoticeUntil=stamp+2.5;
    }
    // A gameplay sweep is transient. Never persist its last gain to MCM or
    // let a pause, a manual experiment or an OFF interval advance its clock.
    static motion::PlayCycle sweep;
    const bool cycling=tuning.autoCycle&&experimental&&tuning.labBody&&!tuning.singleTest&&
        tuning.extremeGraph&&multiReady&&lowerReady&&boneReady&&tuning.fullBody&&tuning.stage==4&&
        tuning.xyzCalibration&&!comparison.muted&&!demo.active&&!demo.pending&&!mcmRequest&&!proofDown&&!bailout;
    if(sweep.step(visual.revision,generation,s.clock.simTime,tuning.cycleSeconds,
                  cycling,hotContext&&s.stop==Stop::ok)){
        if(visual.log)recorder.log("E66Cycle frame=%llu wall=%.6f sim=%.6f preset=%d active=%d",
            s.frame,s.time,s.clock.simTime,sweep.preset,cycling);
    }
    if(cycling){
        tuning.bodyPreset=sweep.preset;
        tuning.independentGain=false;
    }
    static int lastApplied=-1;
    if(lastApplied!=tuning.bodyPreset){
        if(lastApplied>=0&&tuning.bodyPreset>=5&&tuning.labBody&&!comparison.muted&&experimental&&focus){
            compareEpoch=generation;compareDue=stamp+.15;
        }
        lastApplied=tuning.bodyPreset;
    }
    const bool proofEdge=comparison.proofPress(generation,proofDown,!switching&&!bailout&&
        proofKey!=key&&proofKey!=visual.slide.hotkey&&proofKey!=visual.tactical.hotkey&&
        ((hotContext&&!pressed(VK_CONTROL)&&!pressed(VK_MENU))||(focus&&(demo.pending||demo.active))));
    if(bailout){
        comparison.muted=true;
        trial.interrupt();trial.latched=true;
        if(visual.log)recorder.log("E65Emergency frame=%llu vk=%d",s.frame,emergencyKey);
    }
    if(switching||bailout){
        if(mcmRequest)handledProof=tuning.proofWall;
        if(visual.log)recorder.log("E64Compare frame=%llu wall=%.6f sim=%.6f revision=%u vk=%d enabled=%d mode=%s",
            s.frame,s.time,s.clock.simTime,visual.revision,key,!comparison.muted,motionMode(tuning));
        if(demo.reset(bailout?"emergency":"bodyToggle")==VisualRun::Event::cancel)notifyProof("cancelAB",nullptr);
        demo.revision=visual.revision;
        body={};compareEpoch=generation;
        compareDue=comparison.muted?0.:stamp+.12;
        bodyNoticeUntil=stamp+2.6;
        if(comparison.muted)showHUD("WOF BODY MOTION OFF");
    }
    if(compareDue>0&&stamp>=compareDue){
        compareDue=0;
        if(generation==compareEpoch&&focus&&!comparison.muted&&tuning.labBody&&experimental&&s.camera==8){
            BodyStatus st;
            {std::lock_guard lock(mutex);st=bodyStatus;}
            const bool recent=st.revision==visual.revision&&stamp>=st.at&&stamp-st.at<.2;
            const bool restricted=tuning.bodyPreset>5&&(!tuning.expandedGraph||tuning.stage!=4||
                !tuning.fullBody||!tuning.xyzCalibration);
            const bool capped=tuning.bodyPreset>7&&!tuning.extremeGraph;
            const char* state=restricted?"100% fallback":capped?"200% fallback":
                !recent?"awaiting pose":!st.stage?"no stage":
                std::strcmp(st.fallback,"none")?st.fallback:!st.evidence?st.reason:
                st.channels?"consumed":"waiting for motion";
            char msg[200];
            const char* preset=restricted?"SHOWCASE 100%":capped?"SHOWCASE 200%":
                tuning.independentGain?"CUSTOM JOINTS":tuning.bodyPreset==7?"SHOWCASE 200%":tuning.bodyPreset==6?"SHOWCASE 150%":
                tuning.bodyPreset==5?"SHOWCASE 100%":motionMode(tuning);
            std::snprintf(msg,sizeof(msg),"WOF BODY MOTION ON / %s | STAGE %c | %d JOINTS / %d CHANNELS | %s",
                preset,recent&&st.stage?'A'+st.stage-1:'?',recent?st.active:0,recent?st.channels:0,state);
            showHUD(msg);
        }
    }
    bool request=mcmRequest&&demo.revision!=visual.revision&&!switching&&!bailout;
    const bool proofCapable=experimental&&!tuning.singleTest&&tuning.fullBody&&tuning.xyzCalibration&&
        tuning.stage==4&&tuning.expandedGraph&&multiReady&&lowerReady&&boneReady&&
        ((tuning.proofMode!=3&&tuning.proofMode!=4)||tuning.extremeGraph);
    const auto cancelNotice=[&](){
        char msg[112];
        std::snprintf(msg,sizeof(msg),"VISUAL PROOF CANCELLED | %s | SETTINGS RESTORED",demo.reason);
        notifyProof("cancel",msg);
    };
    const auto cancelProof=[&](const char* why){
        if(mcmRequest)handledProof=tuning.proofWall;
        demo.reset(why);demo.revision=visual.revision;body={};
        cancelNotice();
    };
    if((demo.active||demo.pending)&&demo.generation!=generation)cancelProof("load");
    if(request&&tuning.labCommand==2){
        if(demo.active||demo.pending)cancelProof("userCancelled");
        handledProof=tuning.proofWall;request=false;
    }
    if(request&&(demo.active||demo.pending)){
        if(tuning.labCommand==1){
            demo.reset("restart");notifyProof("cancel",nullptr);body={};
        }else{cancelProof("userCancelled");request=false;}
    }
    if((proofEdge||request||demo.pending||demo.active)&&!proofCapable){cancelProof("modeOrGraph");request=false;}
    if(proofCapable&&demo.pending&&!request)demo.keepPending(visual.revision,generation);
    const bool startKey=proofEdge&&proofCapable;
    const bool proofOverride=proofCapable&&(demo.pending||demo.active||request||startKey);
    // Copy only. Proof never persists its temporary stage selection, gain,
    // or A/B state. All cancellation paths naturally restore the last settings.
    if(proofOverride)tuning.jointSet=0;
    const bool muted=comparison.muted||(!tuning.labBody&&!tuning.singleTest);
    if(muted&&!proofOverride){
        experimental=tuning.enabled=tuning.directBoneWrite=tuning.showcaseTrial=false;
        tuning.diagnostics=true;
    }
    const bool slideSample=s.slide.reserve||s.slide.mask==1||s.slide.idle==3;
    const bool post=s.slide.transitionTrace&&visual.slide.high&&visual.slide.trace&&visual.csv&&
        visual.transitions&&!s.intent()&&!externalAnimation(s)&&s.ground==1&&
        (s.stop==Stop::ok||s.stop==Stop::combat||s.stop==Stop::limited||s.stop==Stop::stance);
    const bool observe=(tuning.enabled||tuning.diagnostics||experimental||bone.outstanding()||multi.outstanding())&&
        visual.enabled&&s.ground==1&&!externalAnimation(s)&&
        (s.stop==Stop::ok||s.stop==Stop::combat||s.stop==Stop::limited);
    const bool sighted=slideSample&&slideCameraSample(s);
    const bool boneStudy=visual.cam7.bonePercent()&&visual.cam7.boneMode>=2&&visual.cam7.cameraOn();
    const auto captureScreen=[&](const UpperReadings& obs){
        auto points=obs.landmarks;screenBones=obs.observed;
        points.frame=s.frame;points.epoch=generation;points.weaponForm=s.form;
        points.player=s.player;points.cell=s.cell;points.loaded=camera7::loaded3D(s);
        screenJoints=points;
    };
    // A zoom-only measurement has no permission to evaluate or write pose.
    if(!sighted&&visual.enabled&&visual.cam7.cameraOn()&&s.camSample.safeWeapon&&
       s.stop==Stop::otherCamera&&s.camera==8&&s.ground==1&&s.player&&s.weapon==3&&
       s.guard&&!std::strcmp(s.guard,"zoomAnimationADS")&&(s.gun==6||s.gun==8)&&
       !externalAnimation(s)&&focus&&stamp>=s.time&&stamp-s.time<.075){
        sampledFrame=s.frame;
        const auto observed=bodyProbe.read(s,boneStudy);
        if(!std::strcmp(observed.status,"poseReadFault")){bodyProbe={};}
        else{
            std::lock_guard lock(mutex);
            if(active&&generation==epoch&&publishedFrame==s.frame&&pending.s.player==s.player)
                captureScreen(observed);
        }
    }
    if(!s.player||s.weapon!=3||s.camera!=8||
       (!post&&!observe&&!sighted&&(slideSample ? ((!s.slide.lower&&(!visual.slide.trace||!visual.csv||!visual.transitions))||
                       (s.stop!=Stop::ok&&s.stop!=Stop::limited&&s.stop!=Stop::external&&s.stop!=Stop::combat)) :
                     (s.stop!=Stop::ok||!s.intent()||(!s.vanilla&&s.pose.graph!=48)||s.move.dir==None||
                      s.e4.primary||s.otherCombatHeld||s.secondaryHeld||externalAnimation(s))))||
       !(stamp>=s.time&&stamp-s.time<.075)||!gameInFocus()||(!sighted&&!third(s.player))){
        if(demo.pending&&!demo.active&&!startKey&&
           (s.stop==Stop::menu||s.weapon!=3||s.otherCombatHeld||s.camera!=8||!focus||!s.player||
            !(stamp>=s.time&&stamp-s.time<.075))){
            if(demo.qualified){
                demo.reason=s.stop==Stop::menu?"menu":s.weapon!=3?"weapon":"context";
                notifyProof("rearm",nullptr);
            }
            demo.qualified=false;demo.steady=0;countShown=-1;
        }else if(demo.active||demo.pending)
            cancelProof(startKey?"hotkey":s.camera!=8?"pov":s.ground!=1?"airborne":
                !focus?"focus":s.stop==Stop::menu?"menu":externalAnimation(s)?"external":"contextLost");
        trial.interrupt();bone.reset();multi.reset();body={};return;
    }
    const bool adjust=visual.diagonalPose&&!slideSample&&s.sector.virtualPose&&s.stop==Stop::ok&&
        s.intent()&&!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld&&!externalAnimation(s)&&
        !inFrontSector(s.move.dir)&&s.pose.held&&!s.pose.pending&&s.pose.graph==48&&
        manager&&owned&&wantArms(s);
    if(!adjust&&!slideSample&&!post&&!observe&&!(visual.upperDiagnostics&&visual.csv&&visual.transitions))return;
    sampledFrame=s.frame;
    const auto v=bodyProbe.read(s,boneStudy);
    if(!std::strcmp(v.status,"poseReadFault")){
        readDisabled=true;
        if(demo.active||demo.pending||startKey||request)cancelProof("poseReadFault");
        trial.interrupt();bone.reset();multi.reset();body={};return;
    }
    auto& sample=s.upper;
    sample={v.root,v.com,v.pelvis,v.spine1,v.spine2,v.chest,
            v.shoulders,v.weapon,nanf32,v.neck,v.head,v.leftCollar,v.rightCollar,v.status,
            v.pelvisLocal,v.spineLocal};
    sample.leftFootX=v.leftFootX;sample.leftFootY=v.leftFootY;
    sample.rightFootX=v.rightFootX;sample.rightFootY=v.rightFootY;
    sample.legStatus=v.legStatus;
    sample.comZ=v.comZ;sample.pelvisZ=v.pelvisZ;sample.comForward=v.comForward;
    sample.leftFootZ=v.leftFootZ;sample.rightFootZ=v.rightFootZ;
    sample.upperArm=v.upperArm;sample.forearm=v.forearm;sample.hand=v.hand;
    sample.spineZ=v.spineZ;sample.chestZ=v.chestZ;
    if(!readDisabled&&!slideSample)sampleGraphAlignment(s,sample);
    static PoseProbe inspection;
    const auto startProbe=observe?now():0.;
    auto probe=observe?PoseProbe::capture(s,manager,generation,stamp):PoseProbeSample{};
    const auto startMath=observe?now():0.;
    motion::Output response{};
    BoneSample applied{};
    BoneTrial::Command run{};
    const int index=tuning.singleTest?tuning.boneJoint:3;
    const int axis=tuning.singleTest?tuning.boneAxis:0;
    const auto routeReason=route.select(tuning,generation,visual.revision,probe,
        boneReady&&lowerReady,multiReady&&lowerReady);
    experimental=experimental&&(tuning.singleTest||tuning.directBoneWrite);
    // A private upper-body pulse during an acknowledged sprint STOP never
    // authorizes movement or alters the stop watchdog or animation layer.
    const auto& ticket=s.e4.token;
    tuning.slideAnticipation=experimental&&ticket.pending&&ticket.watchArmed&&ticket.proof&&
        ticket.id&&ticket.generation==generation&&s.slide.prepTicket==ticket.id&&
        !ticket.stopCancelled&&!ticket.extraStops&&!s.e4.queued&&s.vanilla&&s.e4.sprinting==1&&
        s.pose.graph==0&&s.stop==Stop::limited&&!std::strcmp(s.guard,"slideExclusive")&&
        std::isfinite(ticket.firstStop)&&!s.slide.dispatch;
    const bool prepare=motion::BodyMotion::anticipate(s,tuning);
    tuning.slideAnticipation=prepare;
    const bool many=!tuning.singleTest&&tuning.stage>0;
    const bool control=!tuning.singleTest&&!tuning.enabled&&!tuning.emergency&&tuning.diagnostics;
    const bool recognized=boneReady&&lowerReady&&(!many||multiReady);
    MultiBone::Batch batch{};
    double mathUs=0,totalUs=0;
    bool showing=false;
    if(observe){
        if(tuning.enabled&&!tuning.singleTest&&s.gameDt>0&&s.gameDt<=.12f)response=body.sample(s,generation,probe,tuning);
        else body={};
        const bool live=experimental&&recognized&&!readDisabled&&s.gameDt>0&&s.gameDt<=.12f&&
            BoneAccess::channel(index,axis)&&probe.poseLevel==3&&
            (!slideSample||prepare)&&((many&&combatPelvis(s))||(!s.e4.primary&&!s.otherCombatHeld&&!s.secondaryHeld))&&
            !s.pose.pending&&!s.pose.leaving&&!s.pose.transient&&(!s.e4.token.pending||prepare)&&
            (s.pose.graph==0||(owned&&s.pose.graph==48));
        // One deliberate button edge, never replayed after a load or camera gap.
        const double sim=s.clock.simTime;
        const bool neutralWeapon=s.gun==5||s.gun==1;
        static double lastProofYaw=0.;
        const bool validCamera=std::isfinite(s.actor)&&std::isfinite(s.yaw);
        const bool rotating=validCamera&&!tuning.observeCamera&&(demo.active||demo.qualified)&&
            std::abs(std::remainder(double(s.yaw)-lastProofYaw,6.28318530718))>.035;
        if(validCamera)lastProofYaw=s.yaw;
        const bool stationary=live&&many&&tuning.fullBody&&tuning.stage==4&&tuning.xyzCalibration&&
            validCamera&&!rotating&&!slideSample&&!std::strcmp(routeReason,"none")&&
            !s.jumpEdge&&!s.sneakEdge&&!s.intent()&&s.move.dir==None&&!s.vanilla&&s.stop==Stop::ok&&
            !combatPelvis(s)&&!s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld&&!s.combatButtons&&neutralWeapon&&
            std::isfinite(sim)&&response.speed<5&&probe.rigSerial;
        const char* block=!validCamera?"camera":rotating?"cameraTurn":slideSample?"slide":s.jumpEdge?"jump":s.gun==4?"reload":
            s.e4.primary?"fire":s.secondaryHeld?"aim":(s.combatButtons&4)?"melee":(s.combatButtons&8)?"weapon":
            (s.combatButtons&16)?"interact":(s.combatButtons&32)?"VATS":(s.combatButtons&64)?"throw":s.otherCombatHeld||combatPelvis(s)?"combat":
            s.move.dir!=None||s.intent()||response.speed>=5?"moving":
            !probe.rigSerial||probe.poseLevel<3?"rig":!recognized||std::strcmp(routeReason,"none")?"graph":
            !neutralWeapon?"weapon":"state";
        const int countdown=std::clamp(tuning.countdownSec,1,6);
        auto event=demo.update(visual.revision,generation,probe.rigSerial,s.form,s.dynamicsMass.massGeneration,
            stamp,sim,request&&proofCapable,stationary,
            motion::ComparePulse::duration(tuning.proofMode,tuning.proofTimeScale),tuning.proofWall,startKey,block,countdown,
            std::clamp(tuning.proofRepeats,1,5));
        if(mcmRequest)handledProof=tuning.proofWall;
        static bool previousComplete=true;
        if(event==VisualRun::Event::rearm){
            countShown=-1;
            char msg[100];
            std::snprintf(msg,sizeof(msg),"VISUAL PROOF | WAITING | %s",demo.reason);
            notifyProof("rearm",msg);
        }
        if(event==VisualRun::Event::repeat){
            previousComplete=previousComplete&&coverage.complete(tuning.proofMode);
            lastStep=-1;coverage={};
        }
        if(demo.pending||demo.active)bodyNoticeUntil=std::max(bodyNoticeUntil,stamp+.25);
        if(event==VisualRun::Event::waiting){
            lastStep=countShown=-1;compareDue=0;coverage={};previousComplete=true;
            notifyProof(startKey?"hotkey":"pending","VISUAL PROOF READY | RELEASE MOVEMENT KEYS");
        }
        if(demo.pending&&demo.qualified){
            const int remaining=std::max(1,int(std::ceil(countdown-demo.steady)));
            if(remaining!=countShown){
                countShown=remaining;
                char msg[96];
                std::snprintf(msg,sizeof(msg),"VISUAL PROOF | STARTING IN %d | KEEP STILL",remaining);
                notifyProof("countdown",msg);
            }
        }
        if(demo.active){
            pulse=motion::BodyMotion::testPulse(sim-demo.started,tuning);
            showing=body.compare(pulse,tuning);
            if(!showing)event=demo.reset("poseRejected");
            else {
                demo.label=pulse.label;
                if(lastStep!=pulse.slot()){
                    lastStep=pulse.slot();
                    char msg[180];
                    if(!pulse.isolated())
                        std::snprintf(msg,sizeof(msg),"WOF VISUAL PROOF %d/%d | %d%% | %s %02d/%d | E 6J 18CH",
                            pulse.trial,pulse.trials(),int(std::lround(pulse.gain*100)),pulse.cue,pulse.step,pulse.steps());
                    else
                        std::snprintf(msg,sizeof(msg),"WOF AXIS TEST %d/%d | %s %c | %s %d/5",
                            pulse.trial,pulse.trials(),PoseProbe::names[pulse.joint],'X'+pulse.axis,pulse.cue,pulse.step);
                    notifyProof(event==VisualRun::Event::start?"start":event==VisualRun::Event::repeat?"repeat":"cue",msg);
                }
            }
        }
        if(event==VisualRun::Event::complete||event==VisualRun::Event::cancel){
            const bool finished=event==VisualRun::Event::complete;
            const bool complete=finished&&previousComplete&&coverage.complete(tuning.proofMode);
            if(!finished)cancelNotice();
            else notifyProof(complete?"complete":"incomplete",
                !complete?"PROOF INCOMPLETE | MISSING GRAPH RECEIPTS | SETTINGS RESTORED":
                tuning.proofMode==1||tuning.proofMode==2?"AXIS PROOF COMPLETE | SETTINGS RESTORED":
                    "VISUAL PROOF COMPLETE | SETTINGS RESTORED");
            body={};response={};
        }
        const float angle=live&&response.joints?body.joint[index].localDegrees(axis):0;
        // A muted player can run a proof. No body pulse leaks into the
        // pending, cancelled or first post-test frame.
        if(muted&&!showing){tuning.enabled=tuning.directBoneWrite=false;experimental=false;}
        run=trial.plan(s,generation,probe.rigSerial,tuning,live,angle,motion::BodyMotion::strength(tuning));
        mathUs=(now()-startMath)*1e6;
        const bool allowed=recognized&&!readDisabled;
        if(many){
            bone.reset();
            if(allowed&&(experimental||multi.outstanding())){
                MultiBone::Targets targets{};
                targets.torsoDegrees=tuning.torsoDegrees;
                targets.beforeMask=prepare;
                targets.proofOnly=showing;
                targets.fullBody=tuning.fullBody&&tuning.stage>=2&&tuning.xyzCalibration;
                targets.expanded=tuning.expandedGraph;
                targets.extreme=tuning.extremeGraph;
                targets.factor=showing?pulse.gain:response.appliedGain;
                if(run.enable&&response.joints)for(int j:MultiBone::joints)if(BodyRoute::selected(tuning.jointSet,j))
                    for(int k=0;k<3;++k)targets.degrees[j][k]=body.joint[j].localDegrees(k);
                batch=multi.update(s,manager,generation,stamp,currentPoseSample,probe,
                    run.enable,live,tuning.stage+1,targets);
                route.observe(batch.status);
                if(showing){
                    if(batch.consumed){
                        U observed=0;
                        for(int j:MultiBone::joints)for(const auto& item:batch.samples[j])
                            if(std::abs(item.priorCommand)>.02)observed|=1u<<j;
                        const auto& sent=coverage.sent;
                        coverage.accept(observed,sent.isolated()?batch.samples[sent.joint][sent.axis].priorCommand:0.);
                    }
                    if(batch.accepted)coverage.sent=pulse;
                    const auto status=std::string_view(batch.status);
                    const bool healthy=status=="probeZero"||status=="queued"||status=="evaluated"||
                        status=="awaitGraph"||status=="idle"||status=="retired";
                    if(!healthy||(batch.sent&&!batch.accepted)||batch.stage!=tuning.stage+1){
                        demo.reset(batch.status);cancelNotice();
                        body={};response={};showing=false;
                    }
                }
                applied=batch.samples[3][0];applied.status=batch.status;
            }else multi.reset();
        }else{
            multi.reset();
            if(allowed&&(experimental||bone.outstanding()))
                applied=bone.update(s,manager,generation,stamp,currentPoseSample,probe,
                    run.enable,live,index,axis,run.degrees);
            else bone.reset();
        }
        if(control&&!applied.sent&&!applied.consumed&&probe.poseLevel==3){
            response.mode=motion::BodyMotion::gait(s);
            applied=BoneAccess::reference(probe,index);
            if(many){
                batch.stage=tuning.stage+1;
                batch.mask=MultiBone::stageMask(batch.stage);
                for(int j:MultiBone::joints)if(batch.mask&(1u<<j)){
                    const auto raw=BoneAccess::reference(probe,j);
                    for(auto& channel:batch.samples[j])channel=raw;
                }
            }
        }else if(!allowed)applied.status="noOverlay";
        else if(tuning.emergency)applied.status="emergency";
        else if(!tuning.directBoneAllowed)applied.status="packageOff";
        else if(!run.enable&&!applied.consumed)
            applied.status=tuning.singleTest?run.phase:!experimental?"modeOff":slideSample?"slide":
                probe.poseLevel!=3?probe.status:s.stop!=Stop::ok?"actorState":"graphBusy";
        totalUs=(now()-startProbe)*1e6;
    }else {
        if(demo.active||demo.qualified)cancelProof("lostPose");
        trial.interrupt();bone.reset();multi.reset();body={};
    }
    if(adjust&&!readDisabled){
        // The private REAL outlives the individual side pose. When the
        // option is switched off, clear only a live, owned non-front graph.
        const bool clear=!visual.omni.parentCompensation||visual.poseStrength==0;
        const float checkedHeading=parentHeading(s,sample);
        sample.parentCommand=checkedHeading*(clear?0.f:visual.poseStrength);
        // The private behaviour already smooths the default demand. The
        // optional response maps values above/below that default to one
        // time-domain step from the actual graph value, never a bone delta.
        if(std::isfinite(sample.parentCommand)&&std::isfinite(sample.parentRead)&&
           !clear&&visual.smoothingMs>0&&visual.smoothingMs!=100){
            static double lastRead=0;
            static uint64_t poseId=0;
            const double dt=stamp-lastRead;
            if(poseId==s.pose.request&&dt>0&&dt<.12&&std::abs(sample.parentRead)<=25.f){
                const float weight=float(1-std::exp(-2302.585*dt/visual.smoothingMs));
                sample.parentCommand=std::lerp(sample.parentRead,sample.parentCommand,weight);
            }
            lastRead=stamp;poseId=s.pose.request;
        }
        // Only use a verified E4 upper-layer command, never mutate the
        // sampled world transform. ProbeJoint selects the diagnostic channel.
        const float extra=tuning.testYaw!=0?tuning.testYaw:
            float(std::clamp((response.shoulder.z-response.twist*.3)*180/pi,-1.,1.));
        inspection.plan(s,manager,generation,stamp,observe,
            !experimental&&tuning.enabled&&tuning.graphWrite&&tuning.probeJoint==3&&!clear&&visual.smoothingMs==100,extra,sample,probe);
        // A 1 degree probe is below the ordinary E4 write threshold. On
        // disarm, allow one precise return to the current live base command
        // only while our last submission is still present on the owned graph.
        static P probeManager=0;
        static U probeGeneration=0;
        static float probeValue=nanf32;
        const bool retained=probeGeneration==generation&&manager==probeManager&&
            std::isfinite(probeValue)&&sample.parentRead==probeValue;
        if(!retained)probeValue=nanf32;
        sample.parentStatus=!std::isfinite(sample.parentCommand)?"unavailable":
            std::abs(sample.parentRead-sample.parentCommand)<(clear||probe.overrideCommand||retained?.001f:2.f)?"deadband":
            probe.overrideCommand&&!PoseProbe::currentRig(s,manager)?"rigChanged":
            !currentPoseSample(generation,s.frame)||now()-s.time>.075?"superseded":
            applyParentHeading(s,manager,generation,currentPoseSample,sample);
        if(!std::strcmp(sample.parentStatus,"submitted")){
            probeManager=manager;probeGeneration=generation;
            probeValue=probe.overrideCommand&&std::abs(probe.delta)>.0001f?sample.parentCommand:nanf32;
        }
        inspection.finish(s,manager,generation,currentPoseSample,sample,probe);
    }
    const auto elapsed=now()-s.time;
    std::unique_lock lock(mutex);
    if(!active||epoch.load()!=generation||publishedFrame.load()!=s.frame||
       pending.s.player!=s.player||pending.s.form!=s.form||elapsed<0||elapsed>=.10)return;
    sample.age=float(1000*elapsed);
    pending.s.upper=sample;
    if(visual.cam7.cameraOn()){
        captureScreen(v);
        if(boneStudy&&response.joints){
            constexpr int order[]{2,3,4,8,6,7};
            for(int i=0;i<6;++i){
                const auto& j=body.joint[order[i]];
                screenBones.j[i].drive=std::hypot(j.localDegrees(0),j.localDegrees(1),j.localDegrees(2));
            }
        }
    }
    static double nextReport=0, nextModel=0;
    static int lastStage=-1;
    static uint64_t sequence=0;
    const double diagStart=observe&&visual.log?now():0;
    int contributing=0,transport=transportLevel(applied),channels=0;
    U usedMask=0;
    if(observe){
        ++sequence;
        if(many){
            for(int j:MultiBone::joints)if(batch.mask&(1u<<j)){
                bool used=false;
                for(auto& item:batch.samples[j]){
                    const int level=transportLevel(item);
                    transport=std::max(transport,level);
                    if(level==3)++channels;
                    used|=level==3;
                }
                contributing+=int(used);if(used)usedMask|=1u<<j;
            }
        }else{
            contributing=channels=int(transport==3);
            if(channels)usedMask=1u<<index;
        }
        const bool previousStatus=experimental&&bodyStatus.binding==probe.rigSerial&&
            bodyStatus.revision==visual.revision&&stamp-bodyStatus.receiptAt<.20;
        const auto receiptAt=applied.sent?stamp:previousStatus?bodyStatus.receiptAt:0.;
        const int receipt=applied.sent?int(applied.accepted):previousStatus?bodyStatus.receipt:-1;
        bodyStatus={visual.revision,stamp,contributing,transport,
            showing?"demo":prepare?"preSlide":tuning.singleTest?run.phase:tuning.enabled?"body":"off",applied.status,
            many?batch.stage:tuning.stage+1,channels,usedMask,receipt,totalUs,routeReason};
        bodyStatus.binding=probe.rigSerial;
        bodyStatus.receiptAt=receiptAt;
        bodyStatus.actualMode=muted?"OFF":tuning.independentGain?"Custom joints":motionMode(tuning);
        if(many&&run.enable&&!muted){
            const auto& b=batch.budget;
            bodyStatus.requestGain=*std::max_element(std::begin(response.jointRequested),std::end(response.jointRequested));
            bodyStatus.effectiveGain=*std::max_element(std::begin(response.jointEffective),std::end(response.jointEffective));
            if(b.pre>1e-5)bodyStatus.effectiveGain*=std::clamp(b.post/b.pre,0.,1.);
            bodyStatus.limited=b.stepClamp||b.torsoClamp||b.jointClamp||response.cappedJoints||
                bodyStatus.requestGain>bodyStatus.effectiveGain+.005;
        }
        if(tuning.bodyHud&&many&&batch.accepted){
            int n=0;
            for(int j:MultiBone::joints){
                const auto& q=batch.samples[j];
                if(batch.mask&(1u<<j))bodyStatus.requested[n]=std::hypot(q[0].command,q[1].command,q[2].command);
                ++n;
            }
        }
    }
    const bool virtualReceipt=s.sprint&&pending.r.applied&&!s.vanilla&&!nativeGraph(s)&&!s.motion.tail()&&!s.slide.reserve;
    motionFrame=observe&&!showing&&!muted&&!tuning.singleTest?
        MotionFrame66a::sample(s,generation,body,response,sample.pelvisZ,virtualReceipt,
            many?batch.accepted:applied.accepted,bodyStatus.effectiveGain):MotionFrame66a{};
    if(motionFrame.valid&&authority.receipt.frame==s.frame){
        motionFrame.lease=authority.receipt.id;motionFrame.action=unsigned(authority.receipt.action);
        motionFrame.actionSince=authority.actionSince;
    }
    const BodyStatus publishedBody=bodyStatus;
    lock.unlock();
    // Keep adjacent publications for previous-command verification. Detail uses four adjacent frames out of seven.
    // Proof and single trials remain dense. Never downsample a rejected transmission.
    static unsigned burstLeft=0;
    const int event=applied.sent&&!applied.accepted?3:applied.accepted?2:applied.consumed?1:0;
    const bool reporting=observe&&visual.log&&(tuning.diagnostics||showing);
    const bool fault=event==3||(observe&&routeReason&&std::strcmp(routeReason,"none")&&stamp>=nextReport);
    if(reporting&&(stamp>=nextReport||event!=lastStage)){
        burstLeft=4;nextReport=stamp+.8;
    }
    const bool emitted=observe&&visual.log&&(fault||
        (reporting&&(burstLeft||(tuning.detail&&sequence%7<4)||tuning.singleTest||showing||prepare)));
    if(emitted){
        if(burstLeft)--burstLeft;
        lastStage=event;nextReport=fault?stamp+.8:nextReport;
        auto& rows=recorder.beginPose();
        const auto& m=s.dynamicsMass;
        const auto& b=applied;
        const float baseWeight=std::isfinite(m.baseWeaponMass)?m.baseWeaponMass:-1.f;
        const float weight=m.massValid?m.weaponMass:-1.f;
        rows.log("E6Pose frame=%llu generation=%u phase=%s joint=%s axis=%d angle=%.3f gain=%.4f level=%d graphLevel=%d status=%s sent=%d accepted=%d consumed=%d command=%.5f readback=%.5f localDelta=%.4f childDelta=%.4f worldDelta=%.4f form=%08X baseWeight=%.3f instanceWeight=%.3f attachmentDelta=%.3f finalWeight=%.3f weightSource=%s massValid=%d normalizedMass=%.4f bodyFactor=%.3f shoulderFactor=%.3f recoveryFactor=%.3f cameraFactor=%.3f engineUs=%.3f mathUs=%.3f totalUs=%.3f priorCommand=%.5f latch=%.5f childShift=%.4f gate=%d rig=%u reason=%s rawLocal=%.5f,%.5f,%.5f,%.5f rawWorld=%.5f,%.5f,%.5f,%.5f childWorld=%.5f,%.5f,%.5f,%.5f capture=%s sampleSeq=%llu revision=%u mode=%s stage=%d enabled=%d targetAngle=%.5f appliedAngle=%.5f motionObserved=%d blockReason=%s graphEvidence=%d activeJoints=%d gait=%d turnMs=%.2f transition=%d fullBody=%d",
            s.frame,generation,publishedBody.phase,PoseProbe::names[index],axis,
            many?body.joint[index].localDegrees(axis):run.degrees,run.gain,
            probe.poseLevel,b.level,b.status,b.sent,b.accepted,b.consumed,b.command,b.readback,
            b.localDeltaDeg,b.childDeltaDeg,b.worldDeltaDeg,s.form,baseWeight,weight,
            baseWeight>=0&&m.massValid?weight-baseWeight:nanf32,weight,m.massSource,m.massValid,
            m.normalizedMass,m.bodyInertiaMultiplier,m.shoulderLagMultiplier,m.recoveryMultiplier,
            m.cameraLagMultiplier,totalUs-mathUs,mathUs,totalUs,b.priorCommand,b.latch,b.childShift,
            b.gate,probe.rigSerial,m.massReason,b.rawLocal[0],b.rawLocal[1],b.rawLocal[2],b.rawLocal[3],
            b.rawWorld[0],b.rawWorld[1],b.rawWorld[2],b.rawWorld[3],b.childWorld[0],b.childWorld[1],
            b.childWorld[2],b.childWorld[3],probe.status,sequence,visual.revision,motionMode(tuning),many?batch.stage:1,
            run.enable,many?body.joint[index].localDegrees(axis):run.degrees,b.consumed?b.priorCommand:nanf32,b.level==5,
            b.accepted||b.consumed?"none":b.status,transportLevel(b),contributing,response.mode,response.turnMs,response.transition,tuning.fullBody&&tuning.stage>=2&&tuning.xyzCalibration);
        if(many&&(tuning.diagnostics||showing))for(int j:MultiBone::joints)if(batch.mask&(1u<<j)){
            for(int k=0;k<3;++k){
                if(j==index&&k==axis)continue; // anchor is already in E6Pose
                const auto& z=batch.samples[j][k];
                rows.log("E62Channel frame=%llu generation=%u phase=%s joint=%s axis=%d enabled=%d targetAngle=%.5f appliedAngle=%.5f command=%.5f readback=%.5f sent=%d accepted=%d consumed=%d priorCommand=%.5f latch=%.5f gate=%d graphLevel=%d graphEvidence=%d localDelta=%.4f childDelta=%.4f worldDelta=%.4f motionObserved=%d blockReason=%s rig=%u sampleSeq=%llu revision=%u stage=%d rawLocal=%.5f,%.5f,%.5f,%.5f",
                    s.frame,generation,publishedBody.phase,PoseProbe::names[j],k,run.enable,body.joint[j].localDegrees(k),
                    z.consumed?z.priorCommand:nanf32,z.command,z.readback,z.sent,z.accepted,z.consumed,
                    z.priorCommand,z.latch,z.gate,z.level,transportLevel(z),z.localDeltaDeg,z.childDeltaDeg,
                    z.worldDeltaDeg,z.level==5,z.accepted||z.consumed?"none":z.status,probe.rigSerial,
                    sequence,visual.revision,batch.stage,z.rawLocal[0],z.rawLocal[1],z.rawLocal[2],z.rawLocal[3]);
            }
        }
        if(diagStart&&(tuning.diagnostics||showing)){
            const auto& state=publishedBody;
            // These perspectives are post-evaluation samples, not a clean pre-IK pose.
            rows.log("E62Drive frame=%llu sampleSeq=%llu rig=%u rev=%u requested=%d effective=%d fallback=%s jointSet=%d calibrate=%d active=%d channels=%d lastAccept=%d actorYaw=%.7f cameraYaw=%.7f sim=%.6f dt=%.6f speed=%.4f accel=%.5f brake=%.5f force=%.6f,%.6f,%.6f gain=%.4f turn=%.5f turnRate=%.5f combat=%d weight=%.4f transition=%d bodyMass=%.4f turnEvent=%d demoSeconds=%.5f proofLabel=%s",
                s.frame,sequence,probe.rigSerial,visual.revision,visual.procedural.stage+1,state.stage,
                routeReason,tuning.jointSet,tuning.xyzCalibration,contributing,channels,state.receipt,
                s.actor,s.yaw,s.clock.simTime,s.gameDt,response.speed,response.accel,response.brake,
                response.force.x,response.force.y,response.force.z,response.gain,response.turn,response.headingRate,
                combatPelvis(s),weight,response.transition,response.bodyMass,response.directionTransition,
                showing?s.clock.simTime-demo.started:-1.,showing?demo.label:"none");
            if(many){
                const auto& limits=batch.budget;
                const auto requestGain=showing?pulse.gain:tuning.enabled?
                    *std::max_element(std::begin(response.jointRequested),std::end(response.jointRequested)):0.;
                const auto effective=showing?pulse.gain*tuning.proofStrength:run.enable?
                    *std::max_element(std::begin(response.jointEffective),std::end(response.jointEffective)):0.;
                const auto clipped=showing?0u:response.cappedJoints;
                const char* reason=limits.stepClamp||limits.torsoClamp||limits.jointClamp?limits.reason():clipped?"controllerJoint":
                    !showing&&requestGain>effective&&effective>0?"gainGate":"none";
                motion::Q chain{};
                int submitted=0;
                if(batch.accepted)for(int j:MultiBone::joints)if(batch.mask&(1u<<j)){
                    const auto& q=batch.samples[j];
                    for(auto& item:q)submitted+=std::abs(item.command)>.0001f;
                    if(j==3||j==4){
                        const motion::V xyz{q[0].command,q[1].command,q[2].command};
                        const auto rot=motion::JointAxes::project(body.joint[j].axisFrame,xyz*motion::radian);
                        chain=(chain*motion::Q::exp(rot)).shortest();
                    }
                }
                const double composite=chain.log().length()/motion::radian;
                double requestedLab[6]{},effectiveLab[6]{},publishedLab[6]{};
                for(int n=0;n<6;++n){
                    const bool driven=!showing||!pulse.isolated()||pulse.joint==motion::labJoints[n];
                    if(!driven)continue;
                    requestedLab[n]=showing?pulse.jointGain(motion::labJoints[n]):tuning.enabled?response.jointRequested[n]:0.;
                    effectiveLab[n]=showing?requestedLab[n]*tuning.proofStrength:run.enable?response.jointEffective[n]:0.;
                    // Ratio of accepted local arc to demanded local arc. A
                    // missing pulse or an actual zero carries no extra arc.
                    const int j=motion::labJoints[n];
                    if(batch.accepted&&(batch.mask&(1u<<j))&&limits.before[j]>.0001){
                        const auto& q=batch.samples[j];
                        const motion::V xyz{q[0].command,q[1].command,q[2].command};
                        const auto angle=motion::JointAxes::compose(xyz*motion::radian).log().length();
                        publishedLab[n]=effectiveLab[n]*std::clamp(angle/(motion::radian*limits.before[j]),0.,1.);
                    }
                }
                const char* modeLabel=showing?(pulse.isolated()?"AxisProof":
                    pulse.mode==5?"CurrentProof":pulse.gain==5.?"Extreme500":pulse.gain==4.?"Extreme400":
                    pulse.gain==3.?"Extreme300":pulse.gain==2.?"Showcase200":pulse.gain==1.5?"Showcase150":"Showcase100"):motionMode(tuning);
                rows.log("E65Motion frame=%llu sampleSeq=%llu BodyPreset=%s RequestedStrength=%.4f EffectiveStrength=%.4f PreClampRotation=%.6f PostClampRotation=%.6f JointClampReason=%s CompositeRotation=%.6f CompositeLimit=%.6f SaturationRatio=%.6f AppliedChannels=%d ConsumedChannels=%d proofMode=%d trial=%d step=%d axis=%d joint=%d curve=%.6f graphExpanded=%d jointClampMask=%u preSoft=%.5f postSoft=%.5f proofGain=%.3f exitResidual=%d jointRequested=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f jointEffective=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f actionIndex=%d actionGain=%.4f timingFactor=%.4f dampingFactor=%.4f extremeGraph=%d proofRepeat=%d jointPublished=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f",
                    s.frame,sequence,modeLabel,requestGain,effective,limits.pre,limits.post,reason,
                    composite,limits.limit,limits.limit>0?limits.post/limits.limit:0.,submitted,channels,
                    tuning.proofMode,pulse.trial,pulse.step,pulse.axis,pulse.joint,pulse.curve,
                    tuning.expandedGraph,limits.jointClamp|clipped,response.rawDemandDeg,response.softDemandDeg,
                    tuning.proofStrength,body.exitMatched,
                    requestedLab[0],requestedLab[1],requestedLab[2],requestedLab[3],requestedLab[4],requestedLab[5],
                    effectiveLab[0],effectiveLab[1],effectiveLab[2],effectiveLab[3],effectiveLab[4],effectiveLab[5],
                    response.actionIndex,response.actionGain,tuning.timingFactor,tuning.dampingFactor,tuning.extremeGraph,demo.iteration,
                    publishedLab[0],publishedLab[1],publishedLab[2],publishedLab[3],publishedLab[4],publishedLab[5]);
            }
            if(probe.poseLevel==3)for(int j:MultiBone::joints){
                const int parent=PoseProbe::parents[j],child=BoneAccess::childOf(j);
                const auto& a=probe.world[parent];const auto& w=probe.world[j];const auto& c=probe.world[child];
                const U required=(1u<<j)|(1u<<parent)|(1u<<child);
                if(!a.valid||!w.valid||!c.valid||(probe.bones&required)!=required)continue;
                const auto& q=body.joint[j];
                constexpr double deg=57.29577951308232;
                const auto target=q.targetAngle*deg,drive=q.command*deg,local=q.localCommand*deg;
                rows.log("E62Axis frame=%llu sampleSeq=%llu joint=%s track=%d parent=%s child=%s inBatch=%d model=%d actorTarget=%.5f,%.5f,%.5f actorSpring=%.5f,%.5f,%.5f localXYZ=%.5f,%.5f,%.5f halfMs=%.3f parentQ=%.7f,%.7f,%.7f,%.7f worldQ=%.7f,%.7f,%.7f,%.7f offset=%.5f,%.5f,%.5f source=postGraph parentIndex=%d residualXYZ=%.5f,%.5f,%.5f",
                    s.frame,sequence,PoseProbe::names[j],recognized?BodyRoute::track(j):-1,
                    PoseProbe::names[parent],PoseProbe::names[child],
                    many?int((batch.mask>>j)&1u):int(j==index),int(q.axisReady&&response.joints),
                    target.x,target.y,target.z,drive.x,drive.y,drive.z,local.x,local.y,local.z,q.responseHalf*1000,
                    a.qx,a.qy,a.qz,a.qw,w.qx,w.qy,w.qz,w.qw,c.x-w.x,c.y-w.y,c.z-w.z,parent,q.transitionLocal.x*deg,q.transitionLocal.y*deg,q.transitionLocal.z*deg);
            }
        }
        recorder.endPose();
    }
    if(observe&&visual.log&&tuning.enabled&&tuning.diagnostics&&stamp>=nextModel){
        nextModel=stamp+.25;
        const auto& mass=s.dynamicsMass;
        const auto& j=body.joint[tuning.probeJoint];
        recorder.log("Pose frame=%llu graphLevel=%d poseLevel=%d status=%s rig=%08X joints=%d target=%s real=%.4f add=%.4f sent=%.4f read=%.4f spineDeltaDeg=%.4f baseMass=%.3f instanceMass=%.3f source=%s reason=%s factor=%.3f mode=%d yawRate=%.4f lean=%.4f,%.4f shoulder=%.4f compression=%.4f cameraPreview=%.4f,%.4f",
            s.frame,probe.level,probe.poseLevel,probe.status,probe.bones,response.joints,PoseProbe::names[tuning.probeJoint],
            probe.baseline,probe.delta,probe.submitted,probe.readback,probe.spineYawDelta,
            mass.baseWeaponMass,mass.weaponMass,mass.massSource,mass.massReason,mass.normalizedMass,response.mode,
            response.turn,response.lean.x,response.lean.y,response.shoulder.z,response.compression,response.camera.x,response.camera.z);
        if(j.valid)recorder.log("PoseModel frame=%llu basis=root raw=%.4f,%.4f,%.4f q=%.5f,%.5f,%.5f,%.5f predicted=%.4f,%.4f,%.4f qNext=%.5f,%.5f,%.5f,%.5f velocity=%.3f,%.3f,%.3f omega=%.3f,%.3f,%.3f",
            s.frame,j.raw.pos.x,j.raw.pos.y,j.raw.pos.z,j.raw.rot.v.x,j.raw.rot.v.y,j.raw.rot.v.z,j.raw.rot.w,
            j.result.pos.x,j.result.pos.y,j.result.pos.z,j.result.rot.v.x,j.result.rot.v.y,j.result.rot.v.z,j.result.rot.w,
            j.raw.vel.x,j.raw.vel.y,j.raw.vel.z,j.raw.omega.x,j.raw.omega.y,j.raw.omega.z);
    }
    if(diagStart){
        const auto us=(now()-diagStart)*1e6;
        const int trace=showing?(pulse.mode?4:3):!tuning.diagnostics?0:tuning.detail?2:1;
        recorder.poseCost(publishedBody.stage,trace,emitted,totalUs,us,s.frame,tuning.stage+1);
    }
}
static void slidePump(uint64_t acceptedStop=0){
    if(!slideReady||!gameInFocus()||!publishedFrame)return;
    static double lastStepProbe=-1;
    Snapshot live;
    U gen=0;
    P manager=0;
    {
        std::lock_guard lock(mutex);
        if(publishedFrame!=pending.s.frame||pending.s.camera!=8||
           !pending.s.player||pending.s.stop==Stop::loading||pending.s.stop==Stop::menu||
           pending.s.stop==Stop::controls||pending.s.stop==Stop::actor||slideBusy)return;
        if(acceptedStop){
            if(acceptedStop!=pending.s.frame||!SlideController::afterStop75(pending.s))return;
            pending.s.slide.earlyDispatch67=true;
        }
        if(!pending.s.slide.id){
            // Sample the slot at <=25 Hz only during a verified sprint with
            // paired movement receipts. No new graph request or resource.
            if(!pending.s.slide.stepSample||pending.s.time-lastStepProbe<.04)return;
            lastStepProbe=pending.s.time;
            live=pending.s;gen=epoch;
        }else{
            if(!authority.lower(pending.s))return;
            live=pending.s;gen=epoch;manager=publishedManager;
            slideBusy=true;
        }
    }
    const auto& req=live.slide;
    const int observed=observeSlideIdle(live,gen);
    if(!req.id)return;
    int accepted=-1;
    bool sent=false;
    const char* why="none";
    const auto& t=live.e4.token;
    const bool retiring=req.lower&&req.watchOverlap&&req.watchOverlap==t.id&&t.watchArmed&&
        t.generation==gen&&t.proof&&!live.e4.queued&&std::isfinite(t.firstStop)&&
        t.graphOff>=t.firstStop&&t.actorOff>=t.firstStop&&
        SlideController::neutralGraph(live)&&req.mask==0&&!req.off;
    const bool stoppedNow=acceptedStop&&SlideController::afterStop75(live);
    if(req.earlyDispatch67&&!req.sent&&observed==0&&!t.pending&&(!live.pose.leaving||stoppedNow)&&
       live.pose.pending&&live.pose.held&&!live.pose.retries&&now()-live.time<.075&&
       currentPoseSample(gen,live.frame)&&refreshSlideNeutral67(live,manager)){
        live.pose.graph=0;live.pose.pending=live.pose.held=live.pose.leaving=false;
        live.slide.dispatch=true;live.slide.entryCommand=SlideEntry::gain(live.slide,1.f);
    }
    if(req.dispatch&&!req.off&&req.deadline75&&intentbuf::micros(now())>=req.deadline75){
        why="requestExpired";
    }else if(req.dispatch&&!req.sent&&(!t.pending||retiring)&&!std::strcmp(req.reject,"none")&&req.reserve&&
       (!req.cleanupID||(req.cleanupID==req.id&&req.lower&&req.off&&
           live.clock.loaded&&live.clock.root&&live.clock.manager==manager))&&
       !std::strcmp(live.guard,"slideExclusive")&&live.stop==Stop::limited&&
       now()-live.time<.075&&currentPoseSample(gen,live.frame)){
        // Restore only the eligibility already evaluated before WOF's own reservation.
        live.stop=Stop::ok;
        if(observed==-2&&req.lower&&!req.off){
            // Filename evidence can arrive after the input snapshot. Leave
            // Requested pending within its original deadline. Never send here.
        }else if(observed!=0)why="idleNotClear";
        else{
            inAnimationTask=true;
            if(req.lower&&!req.off&&std::isfinite(req.entryCommand))
                live.slide.entryResult=applySlideEntry(live,manager,gen,currentPoseSample);
            // A previous release may have left the layer almost transparent.
            // Do not start another clip without a verified fresh timeline.
            if(req.lower&&!req.off&&!live.slide.entryArmed)why="timelineNotArmed";
            else sent=req.lower?sendLowerEvent(live,manager,gen,currentPoseSample,accepted,why):
                dispatchSlideIdle(live,manager,gen,currentPoseSample,accepted,why);
            inAnimationTask=false;
        }
    }else if(!req.dispatch&&req.lower&&req.mask==1&&req.entryArmed&&observed==0&&
             !req.entryAttempt&&std::isfinite(req.entryCommand)&&now()-live.time<.075&&
             currentPoseSample(gen,live.frame)){
        inAnimationTask=true;
        live.slide.entryResult=applySlideEntry(live,manager?manager:live.clock.manager,gen,currentPoseSample);
        inAnimationTask=false;
    }
    {
        std::lock_guard lock(mutex);
        slideBusy=false;
        auto& x=pending.s.slide;
        if(gen!=epoch||x.id!=req.id||pending.s.frame!=live.frame)return;
        x.fileCount75=req.fileCount75;x.fileHash75=req.fileHash75;x.slotEmpty75=req.slotEmpty75;
        x.idle=observed;x.retainedName=observed==0?req.retainedName:0;x.fileGuard=req.fileGuard;
        x.retainedStep=observed==0?req.retainedStep:0;
        x.entryArmed=req.entryArmed;x.entryDone=req.entryDone;x.entryWrite=req.entryWrite;
        x.entryAttempt=req.entryAttempt;x.entryRead=req.entryRead;x.entryPrior=req.entryPrior;
        x.entryFadeRead=req.entryFadeRead;x.entryResult=req.entryResult;
        x.clipRateRead=req.clipRateRead;x.timerRead=req.timerRead;x.clearFadeRead=req.clearFadeRead;
        if(sent||std::strcmp(why,"none")){
            if(sent&&x.trace)x.eventOffsetMs=(now()-live.time)*1000;
            x.sent=sent;x.accepted=accepted;x.reject=sent?"none":why;
            if(sent&&req.earlyDispatch67){x.dispatch=true;x.entryCommand=req.entryCommand;}
            if(!sent)x.dispatch=true;
        }
    }
    if(req.trace&&(acceptedStop||(!req.sent&&req.reserve&&req.mask==0&&
       (live.frame<=req.id+2||observed==0||observed>0))))
        recorder.log("E75Idle frame=%llu session=%llu slotEmpty=%d file=%08X samples=%u idle=%d guard=%s driven=%d stopAck=%d dispatched=%d",
            live.frame,req.id,int(req.slotEmpty75),req.fileHash75,req.fileCount75,observed,req.fileGuard,
            live.e4.driven,int(acceptedStop!=0),int(sent));
    if(req.trace&&(sent||std::strcmp(why,"none")))
        recorder.log("E5 frame=%llu slide=%llu mode=%s off=%d sent=%d accepted=%d reason=%s",
            live.frame,req.id,req.mode,req.off,sent,accepted,why);
}
// Input runs on a PlayerControls worker in AE. Dispatch only immutable
// display data to the validated foreground MainLoop tail, never GUI calls.
struct CameraPanel71 {
    static inline std::atomic_bool ready{};
    static inline std::mutex guard;
    static inline unsigned revision{};
    static inline char line[224]{};
    static inline double stamp{};
    static void queue(unsigned generation,const char* text){
        std::unique_lock lock(guard,std::try_to_lock);
        if(!lock)return;
        revision=generation;stamp=now();strcpy_s(line,text);
        ready.store(true);
    }
    static void draw(const Settings& settings){
        if(!ready.load())return;
        char copy[224]{};
        {
            std::unique_lock lock(guard,std::try_to_lock);
            if(!lock||!ready.exchange(false)||revision!=epoch.load()||now()-stamp>.4)return;
            strcpy_s(copy,line);
        }
        if(gameInFocus()&&settings.cam7.cameraOn())LabHud66::send(settings.procedural,copy);
    }
};
static void animationPump(){
    if(!running||!active||inAnimationTask)return;
    const U tid=GetCurrentThreadId();
    if(tid!=loopThread.load()){
        if(++wrongThreadTicks==1)
            recorder.log("E42 loop refused tid=%u expected=%u mail retained",tid,loopThread.load());
        return;
    }
    if(++mainTicks==1)
        recorder.log("E42 loop first active tick tid=%u source=MainLoopTail",tid);
    Settings visual;
    {std::lock_guard lock(mutex);visual=cfg;}
    CameraPanel71::draw(visual);
    if(!mailReady.load()&&!poseReady.load()){
        slidePump();
        if(visual.enabled&&(visual.diagonalPose||lowerReady))sampleUpperPose(visual);
        return;
    }
    if(!gameInFocus()){++backgroundTicks;return;}
    U generation=0;
    uint64_t ticket=0;
    Snapshot live;
    EventNames keys{};
    Integration receipt;
    bool start=false,arms=false;
    P id=0;
    {
        std::lock_guard lock(mutex);
        if(!active||!running||!publishedFrame||publishedFrame!=pending.s.frame)return;
        const bool denied=pending.r.seen&&!pending.r.applied;
        id=publishedManager;
        if(mailbox.state==AnimationMail::State::queued){
            generation=mailbox.epoch;ticket=mailbox.ticket;
            if(epoch!=generation)return;
            const bool claimed=mailbox.claim(pending.s,id,generation,tid,loopThread.load(),now(),denied,pending.r.applied);
            mailReady=mailbox.state==AnimationMail::State::queued;
            if(!claimed)return;
            receipt=mailbox.result;start=mailbox.enter;
        }else{
            generation=epoch;ticket=pending.s.frame;
            if(mailbox.state!=AnimationMail::State::empty||!poseReady.exchange(false)||
               !poses.claim(pending.s,id,generation,now(),denied,pending.r.seen&&pending.r.applied))return;
            arms=true;start=poses.start;receipt.taskThread=tid;receipt.thread=pending.s.e4.thread;
        }
        live=pending.s;keys=eventKeys;
    }
    // Do not hold the frame mutex across a game call. An outgoing
    // notify may invoke other plugins and they may query WOF's API.
    executingEpoch=generation;inAnimationTask=true;
    int& accepted=start?receipt.entered:receipt.exited;
    bool& sent=start?receipt.enter:receipt.exit;
    const double at=now()*1000.;
    sent=animationNotify(live,id,start,accepted,receipt,keys,currentDispatch,arms);

    if(sent)(start?receipt.token.start:receipt.token.stop)=at;
    inAnimationTask=false;
    if(arms){
        {
            std::lock_guard lock(mutex);
            if(epoch!=generation||poses.generation!=generation)return;
            const auto why=sent?(accepted==1?"accepted":"rejected"):receipt.gateReason;
            poses.receipt(live,id,sent,accepted,why,live.pose,at*.001);
            if(pending.s.frame==ticket)pending.s.pose=live.pose;
        }
        if(!start&&sent&&accepted==1&&live.slide.stopProbe75)slidePump(ticket);
        if(visual.log&&visual.gateLogging)recorder.log("E45 weapon pose frame=%llu id=%llu dir=%s start=%d names=%d stateBefore=%d sent=%d accepted=%d gate=%s",
            ticket,live.pose.request,labels[live.move.dir],start,live.pose.names,
            live.pose.graph,sent,accepted,receipt.gateReason);
        return;
    }
    {
        std::lock_guard lock(mutex);
        if(!mailbox.matches(generation,ticket)||epoch!=generation)return;
        mailbox.result=receipt;
        mailbox.state=AnimationMail::State::completed;
    }
    if(visual.log&&visual.gateLogging)
        recorder.log("E42 task request=%llu frame=%llu start=%d inputTid=%u taskTid=%u provider=%s age=%.2f gate=%s sent=%d accepted=%d id=%llu generation=%u recovery=%d",
            ticket,live.frame,start,receipt.thread,receipt.taskThread,receipt.route,
            receipt.queueAgeMs,receipt.gateReason,sent,accepted,receipt.token.id,receipt.token.generation,receipt.token.recover);
}

bool fresh(){return running&&active&&now()-api.time<.15;}
void early(P self,P previous,P output,float dt){
    // Copy only the new per-direction request. Let all vanilla processing run.
    const float raw=output?*reinterpret_cast<const float*>(output+0x20):nanf32;
    const float rawLocal=output?*reinterpret_cast<const float*>(output+8):nanf32;
    originalEarly(self,previous,output,dt);
    if(!active||!running||!output)return;
    std::lock_guard lock(mutex);
    auto& [s,d,r]=pending;
    if(!cfg.enabled||!s.player||self!=s.player+0x4c0||now()-s.time>.12||!active)return;
    static uint64_t movementUpdate=0; // serialised by mutex, NOT a renderer frame
    if(s.speed.active)SpeedOwnership::begin(r,++movementUpdate,dt);
    if(r.seen||r.applied)return;
    if(s.speed.active){
        r.controllerSpeed=raw;r.evidence.rawLocal=rawLocal;d={};
        if(s.speed.permitted){d.target=s.speed.target;d.blend=s.motion.amount;}
    }else if(cfg.mode==Backend::E2)observeE2Request(s,d,r,raw,cfg);
    else observeRequest(s,d,r,raw,cfg.mode==Backend::E1&&!cfg.backOnly);
    if(cfg.mode==Backend::BackRequest){
        auto& speed=*reinterpret_cast<float*>(output+0x20);
        r.before=speed;
        if(!d.extend)return;
        if(auto why=recheck(s,true)){r.failure=why;return;}
        if(writeRequest(d,r,speed,*reinterpret_cast<const float*>(output+8)))++calls.write;
    }
}
// Alternative diagnostic path. The controller at ID 2196089 asks for a fresh
// stack copy of MaxSpeeds. Never alter queries from any other caller.
bool table(P self,P output){
    const auto caller=P(_ReturnAddress());
    const bool ok=originalTable(self,output);
    if(!running||!active||!playerTableCaller(caller))return ok;
    ++calls.table;
    std::lock_guard lock(mutex);
    auto& [s,d,r]=pending;
    if(!cfg.enabled||!s.player||self!=s.player+0x128||!active||now()-s.time>.12)return ok;
    r.tableSeen=true;
    if(!ok||!output){r.failure="tableUnavailable";return ok;}
    auto& backRun=*reinterpret_cast<float*>(output+0x38);
    if(!r.applied)r.before=backRun;
    if(d.extend&&cfg.mode==Backend::BackTable){
        if(auto why=recheck(s,true)){r.failure=why;return ok;}
        if(scaleTable(r,backRun))++calls.write;
    }
    return ok;
}
void filter(P self,P previous,P output){
    originalFilter(self,previous,output);
    if(++calls.filter==1)recorder.log("Filter callback entered active=%d",int(active));
    if(!active||!running||!output)return;
    std::lock_guard lock(mutex);
    auto& [s,d,r]=pending;
    if(!cfg.enabled||!s.player)return;
    if(self!=s.player+0x4c0){++calls.wrong;return;}
    const auto index=++calls.player;
    static double lastFilter=0;
    const double filterTime=now();
    struct FilterCost {
        Result& result;
        double start;
        ~FilterCost(){
            if(start){result.meteredFilterUs+=(now()-start)*1e6;++result.meteredFilters;}
        }
    } meter{r,cfg.log&&cfg.cam7.detail?filterTime:0.};
    if(s.speed.active){
        SpeedOwnership::arrive(r,index,filterTime,lastFilter);
        lastFilter=filterTime;
    }
    if(r.seen)return;
    if(filterTime-s.time>.12){++calls.stale;r.failure="staleInput";return;}
    if(previous){
        r.previousSpeed=*reinterpret_cast<const float*>(previous+0x20);
        if(s.speed.active)r.evidence.previousAngle=*reinterpret_cast<const float*>(previous+8);
    }
    auto& speed=*reinterpret_cast<float*>(output+0x20);
    auto& angle=*reinterpret_cast<float*>(output+8);
    if(s.slide.reserve){
        const char* denied=!s.slide.authorized?"slideReserved":
            r.evidence.earlyCalls!=1||r.evidence.calls!=1?"slideFilterOrder":slideMovementBlock(s);
        bool alt=false;
        // Both policies use the same physical proof on ordinary ticks.
        // Only split clocks and the explicitly witnessed step need a second pass.
        const bool compareClock=authority.enabled&&s.slide.providerVerified&&
            (!SlideClock67::sameStep(s,r.evidence.movementDt)||s.slide.singleStep67a);
        if(!denied&&compareClock){
            Result alternate=r;
            const auto mode=s.slide.policy67;
            s.slide.policy67=mode>=2?0:2;
            alt=slideFilterOwned(s,alternate,speed,angle);
            s.slide.policy67=mode;
        }
        if(!denied&&!slideFilterOwned(s,r,speed,angle))denied="slideForeignVelocity";
        float proposal=speed,heading=angle;
        const bool accepted=!denied&&writeSlide(s,r,proposal,heading);
        if(!compareClock)alt=accepted;
        if(!denied&&!accepted)alt=false;
        const auto budget=now();
        const bool activePolicy=authority.manages(true);
        const bool grant=authority.decide(s,r,true,activePolicy?(alt&&!s.slide.reloadPending67):accepted,activePolicy?accepted:alt,
            speed,angle,proposal,heading,denied);
        authority.receipt.us+=(now()-budget)*1e6;
        if(accepted&&grant){
            speed=proposal;angle=heading;
            if(s.slide.trace)s.slide.writeOffsetMs=(now()-s.time)*1000;
            ++calls.write;
            if(cfg.csv&&cfg.transitions)r.writtenAt=wallStamp();
        }else{
            if(accepted){denied="slideLeaseDenied";s.slide.write=false;s.slide.owner="None";}
            r.before=r.after=r.filterSpeed=speed;r.local=angle;r.seen=true;r.speedSkip="slideReserved";
            if(s.slide.authorized)s.slide.reject=denied?denied:"filterReceiptDenied";
        }
        if(s.slide.trace&&s.slide.authorized)s.slide.filterCostUs=(now()-filterTime)*1e6;
        api.effective=api.virt=false;return;
    }
    if(s.speed.active){
        const auto why=s.speed.permitted?(active?recheckSpeed(s):"inactive"):nullptr;
        if(intentbuf::SprintReentry::expired(s,filterTime)){
            r.before=r.after=r.filterSpeed=speed;r.local=angle;r.seen=true;
            r.speedSkip="bufferExpired";api.effective=api.virt=false;
            if(authority.manages(false)&&authority.receipt.frame==s.frame&&
               intentbuf::SprintReentry::sprint(authority.receipt.action)&&!authority.receipt.write)
                authority.close("bufferExpired");
            return;
        }
        if(why){
            r.before=r.after=r.filterSpeed=speed;r.local=angle;r.seen=true;
            r.speedSkip=why;api.effective=api.virt=false;return;
        }
        if(r.evidence.previous&&speed>1.05f*r.controllerSpeed&&!sameSpeedContext(s)){
            r.evidence.previous=false;r.evidence.reason="lateContext";
        }
        float proposal=speed;
        applyUnified(s,r,proposal,angle);
        const auto budget=now();
        const bool linked=!authority.enabled||!r.unifiedWrite||liveLease67(s);
        const bool grant=authority.decide(s,r,false,r.unifiedWrite,r.unifiedWrite&&linked,
            speed,angle,proposal,angle,linked?r.speedSkip:"liveBinding");
        authority.receipt.us+=(now()-budget)*1e6;
        if(!grant&&r.unifiedWrite){
            r.after=speed;r.applied=r.unifiedWrite=r.evidence.bypassed=false;
            r.evidence.write=0;r.speedSkip="leaseDenied";
        }
        if(r.unifiedWrite){
            speed=proposal;
            ++calls.write;
            if(cfg.csv&&cfg.transitions)r.writtenAt=wallStamp();
        }
        api.effective=(s.vanilla&&s.camera==8&&s.stop==Stop::ok)||
            (r.applied&&s.intent()&&!s.motion.tail());
        return;
    }
    if(d.extend&&!upstream(cfg.mode)){
        if(auto why=active?recheck(s,d.virt||probe(cfg.mode)):"inactive"){
            api.virt=false;api.effective=false;
            r.before=r.filterSpeed=speed;r.local=angle;
            r.seen=true;r.failure=why;return;
        }
    }
    adjust(s,d,r,speed,angle,cfg.mode);
    if(r.applied&&!upstream(cfg.mode)){
        ++calls.write;
        if(cfg.csv&&cfg.transitions&&cfg.mode==Backend::E2)r.writtenAt=wallStamp();
    }
    if(cfg.mode==Backend::E2){
        api.effective=s.vanilla&&s.camera==8&&s.stop==Stop::ok;
        if(r.applied&&s.intent()&&!s.motion.tail())api.effective=true;
        return;
    }
    if(probe(cfg.mode))return;
    if(r.applied){
        api.virt=r.virt;api.effective=!s.motion.tail();
    }else if(d.virt){api.virt=false;api.effective=false;}
}
float gateAngle(float x,float y){
    float a=originalAngle(x,y);
    if(!running||!active||!std::isfinite(a))return a;
    std::lock_guard lock(mutex);
    auto& [s,d,r]=pending;
    if(cfg.enabled&&s.stop==Stop::ok&&s.move.extended(cfg.backOnly)&&s.toggled&&
       now()-s.time<.12&&x==s.right&&y==s.forward&&third(s.player)){
        r.gate=true;
        return 0.f; // Only the directional cancellation predicate sees this value.
    }
    return a;
}
static void appliedSettings(const Settings& s){
    const auto& m=s.procedural;
    recorder.log("E66Settings revision=%u extremeGraph=%d labBody=%d global=%.1f custom=%d independent=%d actions=%d phase=%d observe=%d command=%d repeats=%d cycle=%d lang=%d",
        s.revision,m.extremeGraph,m.labBody,m.globalPercent,m.labCustom,m.independentGain,m.actionsEnabled,m.phaseEnabled,
        m.observeCamera,m.labCommand,m.proofRepeats,m.autoCycle,m.labLanguage);
    recorder.log("E65Settings expanded=%d strengthMode=%d cycleVK=%d emergencyVK=%d proofMode=%d countdown=%d stepScale=%.2f hud=%d slideHud=%d",
        int(m.expandedGraph),m.bodyPreset,BodyCompare::optionKey(m.cycleKey),BodyCompare::optionKey(m.emergencyKey),m.proofMode,m.countdownSec,m.proofTimeScale,int(m.bodyHud),int(m.slideStatus));
    recorder.log("E641Controls revision=%u sprint=%s compareVK=%d proofVK=%d demoSerial=%u pending=%d body=%s stage=%c",
        s.revision,s.unifiedGraph?"UnifiedGraph":"LegacyForward",BodyCompare::key(m.bodyKey),
        BodyCompare::proofKey(m.proofKey),m.demoSerial,m.showcaseTrial,motionMode(m),'A'+m.stage);
    recorder.log("E63Settings revision=%u full=%d limit=%d hud=%d detail=%d steering=%d rearMode=%d rear=%.2f,%.2f,%.2f diagonal=%.2f,%.2f,%.2f side=%.2f smooth=%d",
        s.revision,m.fullBody,m.maxStage,m.bodyHud,m.detail,s.slide.steeringMode,s.speed.rearMode,
        s.speed.rearRun,s.speed.rearSprint,s.speed.rearTactical,s.speed.rearRunDiagonal,
        s.speed.rearSprintDiagonal,s.speed.rearTacticalDiagonal,s.speed.side,s.speed.smoothRear);
    recorder.log("E62Settings revision=%u mode=%s stage=%d model=%d write=%d test=%d serial=%u paused=%d package=%d singleGraph=%d batchGraph=%d transitions=%d mass=%d diagnostics=%d status=%d",
        s.revision,motionMode(m),m.stage+1,m.enabled,m.directBoneWrite,m.singleTest,m.trialSerial,m.paused,
        m.directBoneAllowed,int(boneReady&&lowerReady),int(multiReady&&lowerReady),m.transitions,m.mass,m.diagnostics,m.statusSignal);
    recorder.log("E5 slideMode=%s hotkey=%d ticket=%d trace=%d high=%d",slideModes[int(s.slide.selected())],
                 s.slide.hotkey,s.slide.ticket,s.slide.trace,s.slide.high);
    recorder.log("E47 APPLIED revision=%u movementPreset=%s enabled=%d speed=%d omni=%d pose=%d inertia=%d "
        "customGoals=%.1f/%.1f/%.1f/%.1f/%.1f tacticalGoal=%.1f tacticalEnabled=%d AP=%d normal=%.2f tactical=%.2f "
        "ZKGate=%d installed=%d MCM=%d override=%d invalid=%d",
        s.revision,movementNames[s.speed.preset],s.enabled,s.speed.enabled,s.omnidirectional,s.poseMaster,
        s.dynamics.active(),s.speed.target[1],s.speed.target[2],s.speed.target[3],s.speed.target[4],s.speed.target[5],
        s.speed.target[6],s.tactical.enabled,s.apEnabled,s.drain,s.tactical.ap,s.zkGate,int(gateReady),
        s.mcm,manager47.attempted.user.exists(),s.errors);
}
void input(P controls,P head){
    static camera7::Runtime camera;
    static Controller controller;
    static Reference reference;
    static BackReference backReference;
    static ForwardRequestLimit forwardLimit;
    static ForwardResume resume;
    static AimResume aimResume;
    static ActionPoints points;
    static Combat combat;
    static Animation animation;
    static ForwardSector sector;
    static UnifiedSprintRoute sprintRoute;
    static PoseContext poseContext;
    static DiagonalCrouchGuard diagonalCrouch;
    static Inertia inertia;
    static DirectionalSpeed speeds;
    static MovementSpeedController unified;
    static TacticalSprint tactical;
    static intentbuf::SprintReentry sprintInput;
    static uint64_t dispatchSequence=0;
    static SlideController slides;
    static SlideFeedback feedback;
    static uint64_t mixerSession=0;
    static TraversalGuard traversal;
    static unsigned seenEpoch=0;
    static uint64_t sequence=0;
    static double yielding=0,combatUntil=0,opportunity=0,grace=0;
    static Yield candidate=Yield::none;
    static bool returning=false,announced=false,filterSeen=false;
    static Snapshot graphState;
    static std::atomic_flag processing=ATOMIC_FLAG_INIT;
    if(++calls.input==1)recorder.log("Input callback entered active=%d",int(active));
    if(!running||!active||processing.test_and_set()){
        originalInput(controls,head);return;
    }
    struct Exit {std::atomic_flag& busy;~Exit(){busy.clear();}} done{processing};
    const auto generation=epoch.load();
    const double inputStart=now();
    Buttons b=events(head);
    Frame old;
    MotionFrame66a cameraFrame{};
    View last;
    bool awaiting=false,received=false;
    {
        std::lock_guard lock(mutex);
        publishedFrame=0;
        old=pending;pending={};last=api;
        if(cfg.cam7.cameraOn()){cameraFrame=motionFrame;camera.joints=screenJoints;camera.bones=screenBones;}
        if(generation==epoch&&generation==seenEpoch){
            received=mailbox.collect(old.s,animation,&old.r);
            awaiting=mailbox.state!=AnimationMail::State::empty;
        }
    }
    if(generation!=seenEpoch){
        camera.magazine={};camera.command=0;manager47.resetCameraEdge();
        showcaseRequest=0;
        feedback={};mixerSession=0;applySlideAudio(0,0,0,0,0,0);
        sprintInput.reset();
        seenEpoch=generation;old={};last={};controller={};reference={};backReference={};returning=false;slides={};
        forwardLimit={};points={};combat={};animation.resetEpoch();sector={};poseContext={};diagonalCrouch={};resume={};aimResume={};inertia={};speeds={};unified={};traversal={};tactical={};
        yielding=combatUntil=opportunity=grace=0;candidate=Yield::none;recorder.reset();graphState={};
    }
    const double t=now();
    // Mutually exclusive regions. The input callback sometimes exits
    // during slide ownership. The destructor still closes that frame.
    struct FrameCost {
        double last{},part[11]{};
        uint64_t frame{};
        void mark(unsigned stage){
            if(!last)return;
            const auto stop=now();part[stage]+=(stop-last)*1e6;last=stop;
        }
        ~FrameCost(){
            if(!frame||!last)return;
            mark(10);
            double sum=0;for(double p:part)sum+=p;
            recorder.log("E75Time frame=%llu prepUs=%.2f journalUs=%.2f settingsUs=%.2f captureUs=%.2f weaponUs=%.2f graphUs=%.2f stateUs=%.2f slideUs=%.2f cameraUs=%.2f bufferUs=%.2f locomotionUs=%.2f inputUs=%.2f",
                frame,part[0],part[1],part[2],part[3],part[4],part[5],part[6],part[7],part[8],part[9],part[10],sum);
        }
    } meter{cfg.log&&cfg.cam7.detail?inputStart:0.};
    meter.mark(0);
    if(old.r.meteredFilters)recorder.log("E75Filter frame=%llu count=%u us=%.2f",old.s.frame,old.r.meteredFilters,old.r.meteredFilterUs);
    if(!announced){recorder.log("PlayerControls input callback reached");announced=true;}
    if(old.r.seen&&!filterSeen){filterSeen=true;recorder.log("L1 Player movement filter callback reached");}
    if(received&&cfg.log&&cfg.gateLogging){
        const auto& x=old.s.e4;
        recorder.log("E42 receipt frame=%llu requested=%llu executed=%llu phase=%s stage=%s reason=%s inputTid=%u taskTid=%u evaluated=%08X failed=%08X enter=%d accepted=%d exit=%d exited=%d mainTid=%u ticks=%llu wrongTid=%llu background=%llu",
           old.s.frame,x.queueFrame,x.dispatchFrame,x.phase,x.stage,x.gateReason,x.thread,x.taskThread,x.checked,x.failed,
           x.enter,x.entered,x.exit,x.exited,loopThread.load(),mainTicks.load(),wrongThreadTicks.load(),backgroundTicks.load());
    }
    if(cfg.log&&cfg.gateLogging&&old.s.e4.token.id){
        auto& q=old.s.e4.token;
        if(q.startRequest||q.confirmed||q.stopRequest||q.stopped||q.recover||q.stopCancelled||q.cellHandoff||
           std::strcmp(q.result,"pending")||std::strcmp(q.owner,q.previous))
            recorder.log("E42 ownership frame=%llu id=%llu generation=%u %s->%s phase=%s reason=%s result=%s key=%d dir=%s actor=%d graph=%d stopPending=%d recovery=%s handoff=%d retryCount=%u watch=%s cancelled=%d",
                old.s.frame,q.id,q.generation,q.previous,q.owner,q.lifecycle,q.reason,q.result,
                old.s.sprint,labels[old.s.move.dir],old.s.vanilla,old.s.e4.sprinting,q.pending,q.recovery,
                q.cellHandoff,q.extraStops,q.watchResult,q.stopCancelled);
    }
    static ControlTrace66a trace;
    const bool slideTracing=cfg.log&&cfg.slide.trace;
    if(!slideTracing||trace.generation!=generation)trace.reset(generation,t);
    if(slideTracing)trace.observe(recorder,old.s,old.r);
    if(old.s.frame)recorder.sample(old.s,old.d,old.r,passes(),calls.snapshot(),showHUD);
    meter.mark(1);
    // Poll metadata at most 2.5 times/s and never parse while a task is
    // outstanding. Stop obligations are retained through a master disable.
    bool busy;
    {std::lock_guard lock(mutex);busy=awaiting||poses.busy||inAnimationTask||slideBusy||slides.owned()||slides.cleanup.id;}
    static double hudDue=0;
    if(int requested=showcaseRequest.exchange(0)){
        bool saved=cfg.enabled&&cfg.procedural.enabled&&!cfg.procedural.emergency&&
            !cfg.procedural.singleTest&&cfg.procedural.expandedGraph&&
            manager47.storeShowcase(requested);
        if(saved){
            std::lock_guard lock(mutex);
            cfg.procedural.bodyPreset=requested;
        }else if(gameInFocus())showHUD("WOF BODY MOTION | CHANGE NOT SAVED");
        recorder.log("E65Preset frame=%llu request=%d saved=%d live=%d",old.s.frame,requested,int(saved),cfg.procedural.bodyPreset);
    }
    const bool writingPreset=share::busy();
    const bool safeSettings=!busy&&!old.s.sprint&&!old.s.vanilla&&!old.s.e4.token.pending&&
        !old.s.pose.pending&&!old.s.pose.held&&!old.s.slide.reserve;
    auto cameraOptions=cfg.cam7;
    if(!writingPreset&&!share::pendingApply()&&manager47.cameraPoll(t,cameraOptions)){
        {std::lock_guard lock(mutex);cfg.cam7=cameraOptions;}
        if(!cameraOptions.cameraOn())camera.stop();
        recorder.log("E71Settings frame=%llu preset=%d strength=%d detail=%d extraCollision=%d",
            old.s.frame,cameraOptions.preset,cameraOptions.percent(),int(cameraOptions.detail),int(cameraOptions.collision));
    }
    const int cameraEdge=manager47.cameraEdge();
    if(cameraEdge)camera.command=cameraEdge;
    const int command67=manager47.ownershipEdge(t);
    static bool recheckSlide=false,recheckSprint=false;
    if(command67){
        recheckSlide|=command67==1||command67==2||command67==5;
        recheckSprint|=command67==1||command67==3||command67==5;
        recorder.log("E67Command frame=%llu command=%d queued=%d",old.s.frame,command67,int(busy));
    }
    ownershipLog.observe(recorder,authority,old.s,old.r,cfg,command67!=0);
    sprintInput.settle(recorder,cfg,old.s,old.r,authority,tactical);
    if(old.s.slide.reloadCandidate67&&cfg.ownershipDiff)
        recorder.log("E67Guard frame=%llu session=%llu gate=upperInput legacy=0 managed=1 mask=%u gun=%d pending=%d",
            old.s.frame,old.s.slide.id,old.s.combatButtons,old.s.gun,int(old.s.slide.reloadPending67));
    if(manager47.emergencyEdge(t)||command67==2||command67==5){
        std::lock_guard lock(mutex);
        slides.emergencyRelease();
    }
    if(!writingPreset&&safeSettings){
        Settings next;
        const auto pollStart=slideTracing?now():0.;
        const auto beforeShare=manager47.attempted;
        auto change=manager47.poll(t,cfg,next);
        if(share::pendingApply()&&manager47.attempted!=beforeShare&&
           manager47.attempted==manager47.observed&&change!=SettingsManager::Change::rejected){
            // Unlock the separate camera reader only after a stable full profile read.
            share::acceptProfile();
        }
        if(slideTracing)trace.settings.add((now()-pollStart)*1e6);
        if(change==SettingsManager::Change::status){
            hudDue=t+.50;
            std::lock_guard lock(mutex);
            cfg.procedural.statusSignal=next.procedural.statusSignal;
        }
        if(change==SettingsManager::Change::rejected)
            recorder.log("E47 settings rejected, retaining revision=%u",cfg.revision);
        if(change==SettingsManager::Change::applied){
            next.procedural.expandedGraph=expandedOverlay;next.procedural.extremeGraph=extremeOverlay;
            if(next.procedural.statusSignal!=cfg.procedural.statusSignal)hudDue=t+.50;
            if(next.procedural.showcaseTrial){
                next.procedural.proofEpoch=generation;
                next.procedural.proofWall=t;
            }else if(next.procedural.demoSerial&&next.procedural.demoSerial==cfg.procedural.demoSerial&&
                     cfg.procedural.proofEpoch==generation){
                // Preserve an unconsumed menu edge through a second settings edit.
                next.procedural.proofEpoch=generation;
                next.procedural.proofWall=cfg.procedural.proofWall;
            }
            if(!next.enabled||!next.apEnabled)points={};
            sprintInput.reset();
            tactical.reconfigure(cfg,next);
            {std::lock_guard lock(mutex);cfg=next;api={};poseReady=false;}
            recorder.configure(cfg);
            appliedSettings(cfg);
            controller={};reference={};backReference={};forwardLimit={};speeds={};
            resume={};aimResume={};inertia={};unified={};
            returning=false;opportunity=grace=0;setTicket(0);
            old.r={};last={};animation.retry={};
        }
    }
    static double nextBodyHud=0;
    if(GetCurrentThreadId()==loopThread.load()&&(old.s.camera!=8||!gameInFocus()))LabHud66::leave();
    if(!(cfg.cam7.hud&&cfg.cam7.cameraOn())&&cfg.reentry.hud&&old.s.camera==8&&gameInFocus()&&t>=nextBodyHud){
        nextBodyHud=t+.20;
        char panel[460]{};
        const auto& q=sprintInput.queue;
        auto k=q.get(sprintInput.tacticalKey).live()?sprintInput.tacticalKey:sprintInput.key;
        const auto& r=q.get(k);
        const auto& receipt=authority.receipt;
        std::snprintf(panel,sizeof(panel),!cfg.procedural.labLanguage?
            "WOF 질주 | Shift %s | %s #%llu %s %.0fms | %s | 소유 %s | %s | 지연 %.1fms · 재시도 %u · 중복 %llu":
            "WOF SPRINT | Shift %s | %s #%llu %s %.0fms | %s | owner %s | %s | latency %.1fms retry %u dup %llu",
            old.s.sprint?"HELD":"UP",ownership::name(k.action),k.id,intentbuf::name(r.state),
            r.live()?std::max<intentbuf::Tick>(0,r.deadline-intentbuf::micros(t))*.001:0.,
            r.live()?r.reason:sprintInput.last,receipt.write?ownership::name(receipt.action):
                authority.context.external?"External":"Engine",
            old.s.unifiedGraph?"UnifiedGraph":"LegacyForward",sprintInput.latency,r.retries,q.duplicates);
        LabHud66::send(cfg.procedural,panel);
    }
    if(!(cfg.cam7.hud&&cfg.cam7.cameraOn())&&!cfg.reentry.hud&&cfg.ownershipHud&&old.s.camera==8&&gameInFocus()&&t>=nextBodyHud){
        nextBodyHud=t+.40;
        char panel[460]{};
        BodyStatus st;
        {std::lock_guard lock(mutex);st=bodyStatus;}
        const bool fresh=st.revision==cfg.revision&&t>=st.at&&t-st.at<=.20;
        ownershipLog.panel(panel,authority,old.s,!cfg.procedural.labLanguage,
            fresh?st.actualMode:"?",fresh?st.requestGain:nanf32);
        LabHud66::send(cfg.procedural,panel);
    }
    if(!cfg.reentry.hud&&!cfg.ownershipHud&&cfg.procedural.bodyHud&&!cfg.procedural.slideStatus&&!hudDue&&t>=bodyNoticeUntil&&t>=nextBodyHud&&!busy&&old.s.camera==8&&gameInFocus()){
        nextBodyHud=t+cfg.procedural.labRefresh;
        BodyStatus st;
        {std::lock_guard lock(mutex);st=bodyStatus;}
        if(st.revision==cfg.revision&&t>=st.at&&t-st.at<=.20){
            char msg[240];
            const bool kr=cfg.procedural.labLanguage==0;
            std::snprintf(msg,sizeof(msg),kr?
                "%s · 단계 %c | 요청 %.0f%% · 명령 추정 %.0f%% %s | 소비 %d관절 %d채널 · %s | %s · 활주 %s":
                "%s · Stage %c | Request %.0f%% · Cmd est. %.0f%% %s | Consumed %dJ %dCH · %s | %s · Slide %s",
                st.actualMode,st.stage?'A'+st.stage-1:'?',100*st.requestGain,100*st.effectiveGain,
                st.limited?(kr?"제한":"LIMIT"):"",st.active,st.channels,st.reason,
                old.s.unifiedGraph?"UnifiedGraph":"LegacyForward",old.s.slide.gate);
            LabHud66::send(cfg.procedural,msg);
        }
    }
    if(hudDue&&t>=hudDue&&!busy&&gameInFocus()&&old.s.camera==8){
        hudDue=0;
        BodyStatus st;
        {std::lock_guard lock(mutex);st=bodyStatus;}
        if(st.revision!=cfg.revision||t-st.at>.20)st={};
        const auto& o=cfg.procedural;
        const auto& sl=cfg.slide;
        const auto normal=cfg.speed.target[5],tac=cfg.speed.target[6];
        const bool adj=sl.adjusted(false,normal)||sl.adjusted(true,tac);
        char msg[300];
        const auto has=[&](int j){return (st.used&(1u<<j))!=0;};
        std::snprintf(msg,sizeof(msg),"WOF %s x%.2f %c rev%u | Graph %s G%d | %d joints %s%s%s%s%s%s %dch | ack=%s %.0fus | %s %s %s | %.2fm/%dms + %.2fm/%dms%s | slide %s %s",
            st.actualMode,st.effectiveGain,o.singleTest?'T':st.stage?'A'+st.stage-1:'?',cfg.revision,
            !o.directBoneAllowed?"locked":boneReady&&lowerReady?(st.evidence?"seen":"file"):"missing",
            st.evidence,st.active,has(2)?"Pel ":"",has(3)?"S1 ":"",has(4)?"S2 ":"",has(8)?"Neck ":"",
            has(6)?"LC ":"",has(7)?"RC ":"",st.channels,st.receipt<0?"-":st.receipt?"yes":"no",
            st.cost,st.phase,st.reason,st.fallback,sl.previewMeters(false,normal),sl.spanMs(false,normal),
            sl.previewMeters(true,tac),sl.spanMs(true,tac),adj?" (limited)":"",old.s.slide.gate,old.s.slide.owner);
        LabHud66::send(o,msg);
        recorder.log("E62Status %s",msg);
    }
    bool recent=old.s.frame&&t-old.s.time>0&&t-old.s.time<.12;
    const bool full=cfg.enabled&&cfg.forwardMode==ForwardMode::FullWOFForward;
    const bool tickets=cfg.slide.selected()!=SlideMode::Disabled&&!slides.owned()&&!slideBusy&&!slides.cleanup.id;
    const bool fullGate=tickets&&cfg.zkGate&&gateReady&&full&&cfg.mode==Backend::E2;
    const bool eligibleSlide=fullGate&&recent&&b.sneak&&b.held&&!b.combat&&!b.jump&&
        (fullSlideSource(old.s,old.r,b.mask)||directionalTicket(old.s,old.r,b.mask,cfg))&&!recheck(old.s,true);
    if(eligibleSlide||(tickets&&cfg.enabled&&cfg.zkGate&&gateReady&&recent&&old.r.virt&&b.sneak&&!b.combat&&!b.jump&&third(old.s.player))){
        grace=t+(eligibleSlide?fullCrouchWindow:.14);setTicket(old.s.player);
        if(cfg.log&&cfg.zkTrace&&eligibleSlide)recorder.log("E4 ZK forward candidate after frame=%llu",old.s.frame);
    } else if(t>=grace||b.combat||b.jump||!recent||(fullGate&&b.mask!=17)){
        grace=0;setTicket(0);
    }
    PressCheck pre;
    if(full&&b.press&&(cfg.omnidirectional||mappedDirection(b.mask)==F)){
        const bool inspectZoom=recent&&old.s.zoomForm&&old.s.stop==Stop::otherCamera&&
            !old.r.applied&&t>=traversal.until&&t>=yielding&&
            (b.mask&255u)==49&&!b.otherCombat;
        if(recent&&b.sneak&&b.mask==113&&!b.jump&&!b.combat&&old.s.stop==Stop::stance&&
           !old.r.applied&&t>=traversal.until&&t>=yielding&&t>=combatUntil){
            pre=beforeSprintPress(false);
            pre.stanceProbe=true;
        }else if(b.sneak||b.jump||(b.combat&&!(inspectZoom&&b.secondary)))pre.state="priorityInput";
        else pre=beforeSprintPress(inspectZoom);
        // Use the expired sample only to detect the clock gap. This edge
        // cannot revive its filter, motion, AP or graph ownership.
        // 6696 -> 6697 was 50.103 ms apart: too old for adjacentRun but
        // still within the ordinary .12s motion clock. Require a new pair
        // there too, only after a clean forward or matched diagonal run.
        const bool expiredEdge=recent&&t-old.s.time>.05&&old.s.stop==Stop::ok&&
            plainFrontHistory(old.s,b.mask)&&old.s.gun==5&&old.r.seen&&!old.r.applied;
        const bool postGap=recent&&cfg.ownershipMode==3&&cfg.reentry.enabled&&cfg.reentry.bufferMs&&
            cfg.reentry.rapid&&!command67&&!b.overflow&&old.r.seen&&!old.r.applied&&
            old.r.evidence.calls==1&&old.r.evidence.earlyCalls==1&&postGapRun(old.s,b.mask);
        if((postGap||expiredEdge||(!recent&&old.s.frame&&t-old.s.time>=.12))&&cfg.mode==Backend::E2&&
           t>=traversal.until&&t>=yielding&&t>=combatUntil&&active&&epoch==generation){
            pre.adjacentExpired=expiredEdge||postGap;
            pre.postGap=postGap;
            pre.sampleFresh(controls,head,b,cfg,t);
        }
    }
    const bool boundaryEdge=full&&recent&&!b.press&&b.held&&b.mask==17&&!b.combat&&!b.jump&&!b.sneak&&
        (reloadBoundaryCandidate(old.s)||stanceGraphCandidate(old.s))&&t>=traversal.until&&t>=yielding&&t>=combatUntil&&!old.r.applied;
    if(boundaryEdge)pre=beforeSprintPress(false);
    Snapshot s;
    const bool e4=cfg.mode==Backend::E2&&cfg.forwardMode!=ForwardMode::Observation;
    // A native comparison must read the same Graph signals as Full, but
    // cannot own an event, switch the sprint request or settle an AP cost.
    const bool observer=cfg.mode==Backend::E2&&cfg.forwardMode==ForwardMode::Observation;
    if(e4)s.e4.mode=cfg.animation;
    else if(observer&&cfg.animation!=AnimationMode::Disabled)s.e4.mode=AnimationMode::ObserveOnly;
    bool queueEntry=false;
    const auto notify=[&](const Snapshot&,P,bool enter,int&){
        auto& a=s.e4;
        if(!pumpInstalled){
            a.failed=a.checked=1;a.gateReason="MainLoopUnavailable";return false;
        }
        a.queued=true;a.queueFrame=s.frame;a.thread=GetCurrentThreadId();
        a.phase=enter?"queueEntry":"queueExit";
        queueEntry=enter;
        return false; // Queued is never an event receipt.
    };
    meter.mark(2);
    originalInput(controls,head);
    if(meter.last)meter.last=now();
    if(!active||epoch!=generation){setTicket(0);return;}
    s.time=t;s.frame=++sequence;s.zk=zkLoaded;meter.frame=s.frame;
    s.settingsEnabled=cfg.enabled;s.revision=cfg.revision;s.movementPreset=cfg.speed.preset;s.zkTrace=cfg.zkTrace;
    const bool tracing=cfg.csv&&unifiedSpeed(cfg);
    s.clock.ownershipTrace=tracing&&cfg.ownershipTrace;
    s.clock.timeTrace=tracing&&cfg.timeTrace;
    s.clock.apTrace=tracing&&cfg.apTrace;
    if(s.clock.timeTrace){
        static const double frequency=[](){LARGE_INTEGER n{};QueryPerformanceFrequency(&n);return double(n.QuadPart);}();
        LARGE_INTEGER ticks{};
        if(frequency>0&&QueryPerformanceCounter(&ticks)){
            s.clock.qpc=double(ticks.QuadPart)/frequency;
            if(old.s.clock.qpc>0)s.clock.qpcMs=(s.clock.qpc-old.s.clock.qpc)*1000;
        }
    }
    s.e4.token.generation=generation;
    s.dt=recent?float(t-old.s.time):0;
    if(cfg.csv&&cfg.transitions&&cfg.mode==Backend::E2)s.capturedAt=wallStamp();
    capture(s,controls,b,cfg,slides.owned()&&slides.lower());
    meter.mark(3);
    const bool inspectBody=cfg.enabled&&(cfg.procedural.enabled||cfg.procedural.diagnostics||
        cfg.procedural.singleTest)&&!cfg.procedural.emergency;
    if(inspectBody&&cfg.procedural.mass)observeWeaponDynamics(s,generation);
    meter.mark(4);
    s.sneakEdge=b.sneak;s.jumpEdge=b.jump;
    s.sprintRenewed=b.renewal&&!b.overflow&&cfg.ownershipMode==3&&cfg.reentry.enabled&&cfg.reentry.rapid;
    for(unsigned i=0;i<b.sprintEdges;++i){
        ++dispatchSequence;
        if(cfg.log&&cfg.reentry.trace)
            recorder.log("E67bInput frame=%llu wall=%.6f sequence=%llu order=%u edge=%s overflow=%d",
                s.frame,s.time,dispatchSequence,i,(b.pressBits&(1u<<i))?"press":"release",int(b.overflow));
    }
    // Keep the same verified external-state check during a possible release
    // even when the optional movement CSV is off. graph() still requires graphReady.
    const bool mayRelease=cfg.mode==Backend::E2&&cfg.dynamics.active()&&
        cfg.dynamics.deceleration&&recent&&old.r.applied;
    if(s.camera==8&&s.player&&(unifiedSpeed(cfg)||cfg.csv||s.sprint||s.toggled||mayRelease)){
        if(graphState.player!=s.player||graphState.cell!=s.cell||graphState.form!=s.form||
           graphState.actions!=s.actions||graphState.vanilla!=s.vanilla||
           graphState.stop!=s.stop||t-graphState.time>=.05){
            graph(s,cfg.csv);graphState=s;
        }else{
            s.graphDriven=graphState.graphDriven;s.graphSprint=graphState.graphSprint;
            s.graphPosture=graphState.graphPosture;s.graphLocomotion=graphState.graphLocomotion;
        }
        if(s.graphDriven==1&&s.stop==Stop::ok)s.stop=Stop::external;
    }
    const bool observeGraph=(e4||observer)&&cfg.animation!=AnimationMode::Disabled;
    const P sampledManager=observeGraph||(s.speed.ready&&unifiedSpeed(cfg))?animationSample(s):0;
    const P manager=observeGraph?sampledManager:0;
    meter.mark(5);
    if(unifiedSpeed(cfg)||inspectBody){
        if(!s.clock.manager)s.clock.manager=sampledManager;
        s.clock.simTime=old.s.clock.simTime;
        if(s.gameDt>0&&s.gameDt<=.166f)s.clock.simTime+=s.gameDt;
    }
    if(observer&&s.vanilla)s.e4.owner="Vanilla";
    if(s.e4.driven==1&&s.stop==Stop::ok){s.stop=Stop::external;s.guard="animationDriven";}
    if(full)trackZoomExit(s,old.s,recent);
    const bool same=recent&&old.s.player==s.player&&old.s.cell==s.cell&&old.s.form==s.form&&s.camera==8&&old.s.camera==8;
    if(e4)poseContext.sample(s,old.s,manager,recent);
    if((recheckSlide||recheckSprint)&&!busy&&!slides.owned()&&
       UnifiedSprintRoute::clear(old.s)&&UnifiedSprintRoute::clear(s)&&manager&&same&&s.clock.root&&s.e4.graphAvailable==1){
        if(recheckSlide)slides.suspend(s,"manualReview");
        if(recheckSprint)sprintRoute={};
        authority.close("manualReview",true);
        recorder.log("E67Review frame=%llu slide=%d sprint=%d",s.frame,int(recheckSlide),int(recheckSprint));
        recheckSlide=recheckSprint=false;
    }
    const char* sprintSelection=sprintRoute.select(s,old.s,cfg,pumpInstalled,lowerReady&&multiReady);
    if(e4&&cfg.log){
        static const char* priorHealth="initial";
        static bool priorBlock=false;
        if(std::strcmp(priorHealth,sprintRoute.state)||priorBlock!=sprintRoute.blockBoost||
           (sprintRoute.blockBoost&&cfg.gateLogging&&s.frame%6==0)){
            recorder.log("E66Sprint frame=%llu health=%s reason=%s error=%.3f alignedMs=%.2f blockBoost=%d retries=%u fallback=%d",
                s.frame,sprintRoute.state,sprintSelection,sprintRoute.error,sprintRoute.aligned*1000.,
                int(sprintRoute.blockBoost),sprintRoute.retries,int(sprintRoute.fallback));
            priorHealth=sprintRoute.state;priorBlock=sprintRoute.blockBoost;
        }
    }
    if(!same){
        controller={};returning=false;opportunity=0;yielding=combatUntil=grace=0;setTicket(0);
        if(s.stop==Stop::ok)s.stop=Stop::cell;
    }
    if(b.combat)combatUntil=t+.18;
    if(pre.stanceProbe&&s.stop!=Stop::ok){pre={};pre.state="stanceBlocked";}
    if(probe(cfg.mode)&&(b.sneak||b.jump)&&s.stop==Stop::ok)s.stop=Stop::external;
    if(!probe(cfg.mode)&&s.zk&&(b.sneak||b.jump||s.graphDriven==1)&&s.camera==8){
        if(b.sneak||b.jump||t>=yielding)candidate=b.sneak?Yield::slide:Yield::traversal;
        yielding=t+cfg.yield;
    }
    if(t<yielding){
        s.external=candidate;
        if(s.stop==Stop::ok)s.stop=Stop::external;
    }
    if(t<combatUntil&&s.stop==Stop::ok){s.stop=Stop::combat;s.guard="combatCooldown";}
    if(cfg.mode==Backend::E2)
        traversal.update(s,old.s,old.r,same,cfg.parkourProtection);
    const double budget67=now();
    authority.begin(s,old.s,old.r,cfg,recent&&old.s.player==s.player);
    if(authority.manages(true)&&authority.reversal&&slides.owned())slides.emergencyRelease();
    authority.receipt.us=(now()-budget67)*1e6;
    if(finalProbe(cfg.mode))backReference.observe(s,old.s,same,old.r.applied,old.r.before);
    if(cfg.mode==Backend::E1||cfg.mode==Backend::E2)
        forwardLimit.observe(s,old.s,same,old.r.controllerSpeed);
    if(!probe(cfg.mode))reference.observe(s,old.s,old.r.before,same);
    if((s.stop!=Stop::ok&&s.stop!=Stop::stance&&s.stop!=Stop::external)||
       (fullGate&&(!same||s.ground!=1||s.vanilla||s.toggled||s.graphDriven==1||
                   s.e4.driven==1||s.external!=Yield::none||!s.canSprintAP()||
                   (old.s.stop==Stop::stance&&s.stop==Stop::ok)))){
        grace=0;setTicket(0);
    }
    if(fullGate&&awaitCrouch(s,old.s,grace)){
        s.stop=Stop::external;s.guard="awaitCrouch";
    }
    diagonalCrouch.update(s,old.s,old.r,fullGate&&e4&&cfg.diagonalPose,same);
    // Settle a single previous confirmed virtual output on the next input tick.
    // Never charge while vanilla or an external action owns movement.
    if(same&&old.r.virt&&s.stop==Stop::ok&&!s.vanilla&&!recheck(s,true)){
        s.debit=spend(s.player,old.s.charge);
        controller.budget-=old.s.charge;
        if(!(s.debit>0)){s.stop=Stop::limited;controller.budget=0;}
        else if(s.ap<=s.debit)s.stop=Stop::exhausted;
    }
    const bool sawRun=old.r.seen&&std::isfinite(old.r.controllerSpeed)&&old.r.controllerSpeed>0;
    if(full){
        const bool quiet=same&&t>=combatUntil&&t>=traversal.until&&t>=yielding;
        const bool ordinary=sawRun&&!old.r.applied&&std::isfinite(old.r.filterSpeed)&&
            old.r.filterSpeed>=.2f*old.r.controllerSpeed;
        trackStraightRun(s,old.s,same,quiet,ordinary);
    }
    // The physical Shift edge is evaluated before the slide controller.
    // Use current provider evidence here too, never the previous frame alone.
    const bool sampleSlide=e4&&cfg.forwardMode==ForwardMode::FullWOFForward&&
        (s.zk||slides.owned()||cfg.slide.selected()>=SlideMode::Diagnostic);
    if(sampleSlide){
        s.slide.legacyUnavailable=legacyGraphUnavailable();
        s.slide.providerVerified=slideReady&&lowerReady&&multiReady&&pumpInstalled&&
            zkLoaded&&verifiedSlideProvider();
    }
    if((full&&b.press&&(cfg.omnidirectional||mappedDirection(b.mask)==F))||(boundaryEdge&&completedBoundaryRequest(s,old.s,pre,same,sawRun))){
        const bool gapValid=!pre.postGap||(authority.manages(false)&&authority.context.ok()&&
            authority.surface.safe()&&authority.matches(old.s)&&authority.matches(s));
        if(pre.freshManager&&(!gapValid||!freshDispatchCurrent(pre,manager,now(),active,epoch,generation))){
            pre.freshManager=0;pre.state="freshInvalidated";
        }
        s.stanceGraphEdge=b.press&&sawRun&&stanceGraphHistory(old.s,s,pre,same);
        if(same&&b.press&&cfg.enabled&&!command67&&!b.overflow){
            pre.releasedSession=authority.completedMask(s,old.s,old.r);
            const auto& opt=cfg.reentry;
            if(old.s.slide.mask==1&&(!opt.enabled||opt.bufferMs==0||!opt.rapid||!opt.afterSlide||!cfg.slide.resume))
                pre.releasedSession=0;
            if(opt.enabled&&opt.bufferMs&&opt.rapid&&b.renewal&&authority.manages(false)&&
               authority.context.ok()&&authority.matches(old.s)&&authority.matches(s)){
                const auto prev=authority.manager.GetSnapshot(authority.ticket);
                pre.orderedRenewal=old.r.unifiedWrite&&prev.lastWrite==old.s.frame&&
                    prev.session==old.s.sector.session&&intentbuf::SprintReentry::sprint(prev.action);
            }
        }
        withdrawNewRequest(s,old.s,pre,same,sawRun);
        if(cfg.log)recorder.log("Forward edge frame=%llu dir=%s check=%s previous=%d before=%d after=%d final=%d vanilla=%d intent=%d priorFilter=%d admission=%s guard=%s priorGuard=%s priorStanceBits=%d stanceBits=%d priorRun=%d priorDtMs=%.3f secondary=%d otherCombat=%d priorZoomForm=%08X",
            s.frame,labels[s.move.dir],s.pressCheck,s.previousRequest,s.beforeRequest,s.afterRequest,
            s.toggled,s.vanilla,s.intent(),sawRun,s.admission,s.guard,same?old.s.guard:"unknown",
            same?int(old.s.actions&0x3800u):-1,s.player?int(s.actions&0x3800u):-1,
            old.s.confirmedRun,same?1000*(s.time-old.s.time):-1.,b.secondary,b.otherCombat,old.s.zoomForm);
    }
    if(command67==5&&s.stop==Stop::ok){
        // Stop only WOF proposals. Existing cleanup and native watchdogs
        // remain responsible for their own observed animation receipts.
        s.stop=Stop::limited;s.guard="manualRetirement";
    }
    if(!cfg.enabled&&s.stop==Stop::ok){s.stop=Stop::limited;s.guard="settingsDisabled";}
    if(e4&&cfg.enabled)combat.update(s,old.s,old.r,recent,cfg);
    meter.mark(6);
    const bool cameraEnabled=cfg.cam7.cameraOn();
    const bool clientFocus=(sampleSlide||cameraEnabled||cfg.tactical.hotkey)&&inputInFocus();
    bool sampledAmmo=false;
    if(sampleSlide){
        const bool focus=clientFocus;
        const bool down=cfg.slide.hotkey>0&&focus&&(GetAsyncKeyState(cfg.slide.hotkey)&0x8000)!=0;
        if(down&&cfg.slide.trace)s.slide.pollOffsetMs=(now()-s.time)*1000;
        const P slideManager=manager?manager:s.clock.manager;
        const auto checkStart=slideTracing?now():0.;
        s.sprintAgePause=same&&authority.pauseSprintAge(s,old.s,old.r);
        if(s.sprintAgePause&&cfg.log&&cfg.reentry.trace)
            recorder.log("E67bAge frame=%llu previous=%llu session=%llu earned=%.6f pause=rawAngle",
                s.frame,old.s.frame,old.s.sector.session,slides.sprintAge);
        slides.update(s,old.s,old.r,cfg,slideManager,same,focus,down,slideReady&&pumpInstalled&&!slideBusy,lowerReady,
            [&](float amount){return authority.payment(true,s,old.s)?settleSlide(s,amount):0.f;});
        if(slideTracing)trace.gate.add((now()-checkStart)*1e6);
        if(s.slide.reserve&&slides.stopAck==slides.sprintTicket&&slides.id==s.slide.id)
            s.slide.prepTicket=slides.stopAck;
        const bool sameSlide=same||s.slide.boundaryLinked;
        SlideEntry::plan(s,old.s,sameSlide,slides.opts);
        static bool lastWrite64=false;
        static const char* lastFileGuard="none";
        const auto& prior=old.s.slide;
        if(cfg.procedural.bodyHud&&s.camera==8&&focus&&
           (s.slide.keyEdge||std::strcmp(prior.gate,s.slide.gate))){
            const auto gate=s.slide.gate;
            if(!std::strcmp(gate,"preflight"))showHUD("SLIDE CHECK - no propulsion yet");
            else if(!std::strcmp(gate,"revalidated")||!std::strcmp(gate,"preflightConfirmed"))
                showHUD("SLIDE READY");
            else if(!std::strcmp(gate,"suspended"))showHUD("SLIDE PAUSED - verifying ownership");
            else if(s.slide.keyEdge&&!std::strcmp(gate,"awaitRevalidation"))
                showHUD("SLIDE RECHECK - move normally or stop briefly");
        }
        if(cfg.log&&cfg.slide.trace&&(s.slide.keyEdge||s.cell!=old.s.cell||
           std::strcmp(prior.gateCause,s.slide.gateCause)||std::strcmp(lastFileGuard,prior.fileGuard)||
           s.slide.id!=prior.id||std::strcmp(prior.gate,s.slide.gate)||std::strcmp(prior.cleanup,s.slide.cleanup)||
           (prior.id&&(s.slide.mask!=prior.mask||s.vanilla!=old.s.vanilla||s.e4.sprinting!=old.s.e4.sprinting||
                  prior.write!=lastWrite64||std::strcmp(prior.owner,s.slide.owner))))){
            recorder.log("E64Slide frame=%llu wall=%.6f sim=%.6f key=%d session=%llu gate=%s owner=%s mask=%d cleanup=%s obligation=%llu exterior=%d cellChange=%d linked=%d actor=%d sprintGraph=%d yaw=%.5f camera=%.5f lock=%.5f prevWrite=%d prevHeading=%.5f prevSpeed=%.4f gateCause=%s gateAgeMs=%.2f fileGuard=%s fileGuardFrame=%llu sprintMode=%s",
                s.frame,s.time,s.clock.simTime,s.slide.keyEdge,s.slide.id,s.slide.gate,s.slide.owner,s.slide.mask,
                s.slide.cleanup,s.slide.cleanupID,int(s.slide.worldspace!=0),s.cell!=old.s.cell,s.slide.boundaryLinked,
                s.vanilla,s.e4.sprinting,s.actor,s.yaw,s.slide.world,prior.write,prior.actualAngle,prior.actual,
                s.slide.gateCause,s.slide.gateAgeMs,prior.fileGuard,old.s.frame,
                s.unifiedGraph?"UnifiedGraph":"LegacyForward");
        }
        lastWrite64=prior.write;
        lastFileGuard=prior.fileGuard;
        auto& x=s.slide;
        x.proof=slides.proof;
        auto& watch=slides.watch75;
        const auto& retry=slides.retry75;
        if(prior.idle==-2&&x.id&&prior.id==x.id&&prior.mask==0&&x.dispatch)++watch.attempts;
        if(slides.proof&&prior.authorized&&prior.write&&watch.pending&&watch.lostAt<=old.s.time&&prior.id&&x.id==prior.id)watch.recovered(s.time);
        if(x.id&&prior.id==x.id&&prior.idle==-2&&x.mask==0&&
           !std::strcmp(x.state,"Requested")&&!prior.sent&&(!prior.fileCount75||prior.fileCount75<2))
            watch.lost(s.time,prior.fileGuard);
        if(cfg.log&&cfg.slide.trace&&(x.paused75||x.resuming75||std::strcmp(retry.event,"none")||x.buffered75||
           watch.lostAt==s.time||watch.lastReady==s.time||watch.lastAlarm==s.time))
            recorder.log("E75Recovery frame=%llu session=%llu origin=%llu generation=%u event=%s pending=%d remainingMs=%.3f reason=%s loss=%.6f attempts=%u recovered=%u elapsedMs=%.3f alarm=%d",
                s.frame,x.id,retry.origin,generation,retry.event,int(retry.pending()),retry.remaining(s.time),
                watch.why,watch.lostAt,watch.attempts,watch.restored,watch.elapsedMs,int(watch.alarm));
        static RequestTrace66 requestTrace;
        if(cfg.log&&cfg.slide.trace)requestTrace.update(recorder,s,old.s);
        else requestTrace={};
        if(cfg.log&&cfg.procedural.diagnostics&&s.combatButtons!=old.s.combatButtons)
            recorder.log("E66Buttons frame=%llu wall=%.6f sim=%.6f mask=%u primary=%d secondary=%d melee=%d readyWeapon=%d activate=%d vats=%d thrown=%d gun=%d guard=%s",
                s.frame,s.time,s.clock.simTime,s.combatButtons,int(s.e4.primary),int(s.secondaryHeld),!!(s.combatButtons&4),
                !!(s.combatButtons&8),!!(s.combatButtons&16),!!(s.combatButtons&32),!!(s.combatButtons&64),s.gun,s.guard);
        const bool changed=x.keyEdge||prior.id!=x.id||prior.authorized!=x.authorized||
            std::strcmp(x.drivePath,prior.drivePath)||std::strcmp(x.compatibility,prior.compatibility)||
            std::strcmp(x.gate,prior.gate)||std::strcmp(x.gateCause,prior.gateCause)||
            std::strcmp(x.reject,prior.reject)||std::strcmp(x.exit,prior.exit);
        if(cfg.log&&cfg.slide.trace&&(changed||x.id)){
            recorder.log("E65Slide frame=%llu sim=%.6f wall=%.6f provider=%d legacyUnavailable=%d primary=%d legacy=%d drivePath=%s compatibility=%s owner=%s id=%llu reject=%s exit=%s wait=%s along=%.4f cross=%.4f launchX=%.4f launchY=%.4f actor=%.5f camera=%.5f generation=%u gate=%s cause=%s authorized=%d run=%d collision=%d",
                s.frame,s.clock.simTime,s.time,int(x.providerVerified),int(x.legacyUnavailable),
                s.e4.driven,s.graphDriven,x.drivePath,x.compatibility,x.owner,x.id,x.reject,x.exit,
                x.waiting,x.along,x.cross,x.launchX,x.launchY,x.launchActor,x.launchCamera,
                x.launchGeneration,x.gate,x.gateCause,int(x.authorized),int(s.run),x.collision);
        }
        if(x.keyEdge&&!s.run&&s.vanilla&&focus&&s.camera==8)
            showHUD("WOF SLIDE | VANILLA SPRINT - CHECK RUN MODE");
        static SlidePanel66a panel;
        if(!cfg.reentry.hud&&!cfg.ownershipHud&&cfg.procedural.slideStatus){
            char msg[480];
            const bool due=focus&&t>=bodyNoticeUntil&&(!hudDue||x.id)&&s.stop!=Stop::menu&&s.stop!=Stop::loading;
            const bool rich=LabHud66::view&&LabHud66::ready.load()==LabHud66::view;
            const char* actual="--";
            if(due&&t>=panel.next){
                std::lock_guard lock(mutex);
                if(bodyStatus.revision==cfg.revision&&t>=bodyStatus.at&&t-bodyStatus.at<.2)
                    actual=bodyStatus.actualMode;
            }
            if(panel.format(msg,s,old.s,generation,!cfg.procedural.labLanguage,due,actual,rich)){
                const auto& lease=authority.receipt;
                SlideHud75::append(msg,s,generation,!cfg.procedural.labLanguage,rich,
                    {watch.why,watch.lostAt,watch.attempts,watch.restored,retry.pending(),retry.remaining(s.time),
                     watch.pending&&watch.lostAt>=0?(s.time-watch.lostAt)*1000.:watch.elapsedMs,watch.alarm,
                     slides.id,lease.write?ownership::name(lease.action):authority.context.external?"External":"Engine"});
                const auto hudStart=slideTracing?now():0.;
                LabHud66::send(cfg.procedural,msg);
                if(slideTracing)trace.hud.add((now()-hudStart)*1e6);
            }
        }else panel={};
        if(cfg.log&&cfg.slide.trace&&(s.sneakEdge||x.keyEdge||std::strcmp(x.input,"none")||
           s.revision!=old.s.revision||focus!=old.s.slide.foreground||
           (x.id&&std::strcmp(x.waiting,old.s.slide.waiting))||
           (x.mask!=old.s.slide.mask&&x.id)||x.proof!=old.s.slide.proof)){
            recorder.log("E8.0 input frame=%llu tid=%u main=%u foreground=%d threadActive=%d vk=%d down=%d edge=%d crouch=%d route=%s configured=%s mode=%s intent=%d stop=%s guard=%s mask=%d idlePrev=%d ready=%d lower=%d session=%llu wait=%s reject=%s proof=%d",
                s.frame,GetCurrentThreadId(),loopThread.load(),focus,gameInFocus(),x.vk,down,x.keyEdge,s.sneakEdge,
                x.input,slideModes[int(cfg.slide.selected())],x.mode,s.intent(),stops[int(s.stop)],s.guard,x.mask,
                old.s.slide.idle,int(slideReady),int(lowerReady),x.id,x.waiting,x.reject,x.proof);
        }
        // Input and movement filter precede MainLoopTail. Use the latest
        // synchronized IDLE receipt and revalidate occupancy in the filter.
        if(x.authorized&&sameSlide&&old.s.slide.id==x.id)x.idle=old.s.slide.idle;
        if(x.authorized&&x.idle==0){
            x.retainedName=old.s.slide.retainedName;
            x.retainedStep=old.s.slide.retainedStep;x.fileHash75=old.s.slide.fileHash75;
        }
        const auto mix=feedback.update(s,old.s,sameSlide,cfg,feedback.id||x.id?slideAudioAvailable():0);
        if(mix.session||mixerSession){
            x.audioRequest=applySlideAudio(mix.session,cfg.slide.master,mix.hit,mix.friction,mix.gear,mix.exitGain);
            mixerSession=mix.session;
        }
        if(x.feedbackTrace&&x.audioSession){
            const auto a=slideAudioStatus(x.audioSession);
            x.audioStarted=a.started;x.audioActive=a.active;x.audioFailed=a.failed;
            x.created=a.created;x.released=a.released;x.suppressed=a.suppressed!=0;
        }
        if(cfg.slide.trace&&(x.id||x.combatSession||s.gun==4||s.sprint)&&
           s.player&&s.cell&&s.camera==8&&s.stop!=Stop::menu&&s.stop!=Stop::loading){
            observeSlideAmmo(s);sampledAmmo=true;
            x.ammoAfter=x.ammoBefore;
            const auto& prev=old.s.slide;
            x.ammoBefore=same&&old.s.frame+1==s.frame&&x.ammoInstance&&
                prev.ammoInstance==x.ammoInstance&&prev.ammoForm==x.ammoForm?prev.ammoAfter:-1;
        }
        if(slides.waitRelease&&s.sprint&&s.stop==Stop::ok){
            s.stop=Stop::limited;s.guard="slideReleaseSprint";
        }
        if(s.slide.trace&&cfg.log&&s.slide.id&&(s.slide.id!=old.s.slide.id||
           std::strcmp(s.slide.state,old.s.slide.state)||s.slide.watchdog))
            recorder.log("E5 slide=%llu frame=%llu mode=%s state=%s dir=%s reason=%s exit=%s mask=%d proof=%d",
                s.slide.id,s.frame,s.slide.mode,s.slide.state,s.slide.dir,s.slide.reject,s.slide.exit,s.slide.mask,slides.proof);
    }else if(mixerSession||feedback.id){
        applySlideAudio(0,0,0,0,0,0);feedback={};mixerSession=0;
    }
    // A native ZK observation window can outlast the clip. Only a positive
    // external clip receipt warrants yielding here, not the filename alone.
    if(s.stop==Stop::ok&&s.slide.id&&!std::strcmp(s.slide.owner,"ZKClipObserved")){
        s.stop=Stop::external;s.guard="zkClipActive";s.speed.ready=false;
    }
    // Observe the previous committed E6 frame. Do this before the ordinary
    // gait controller receives the slideExclusive guard.
    // Read the active game client instead of assuming a fullscreen desktop.
    static double aspectPoll=0;
    meter.mark(7);
    const bool foregroundCamera=cameraEnabled&&clientFocus;
    if(foregroundCamera&&t>=aspectPoll){
        aspectPoll=t+1.;
        if(cfg.cam7.detail||camera.command||camera.proof.busy())
            recorder.log("E71Window frame=%llu foreground=%d threadActive=%d tid=%u main=%u",s.frame,
                int(foregroundCamera),int(gameInFocus()),GetCurrentThreadId(),loopThread.load());
        RECT client{};
        if(GetClientRect(GetForegroundWindow(),&client)&&client.bottom>0&&
            client.right>=client.bottom&&client.right<=4*client.bottom)
            screenAspect=double(client.right)/client.bottom;
    }
    const int shoulderKey=cfg.cam7.shoulderVK();
    if(shoulderKey){
        const auto& lab=cfg.procedural;
        const bool free=shoulderKey!=cfg.slide.hotkey&&shoulderKey!=cfg.tactical.hotkey&&
            shoulderKey!=BodyCompare::key(lab.bodyKey)&&shoulderKey!=BodyCompare::proofKey(lab.proofKey)&&
            shoulderKey!=BodyCompare::optionKey(lab.cycleKey)&&shoulderKey!=BodyCompare::optionKey(lab.emergencyKey);
        const bool held=(GetAsyncKeyState(shoulderKey)&0x8000)!=0;
        camera.key(cfg.cam7.shoulder,held,free&&foregroundCamera&&s.camera==8&&s.stop==Stop::ok&&
            !camera.proof.busy()&&!cfg.cam7.legacy&&!(GetAsyncKeyState(VK_CONTROL)&0x8000)&&
            !(GetAsyncKeyState(VK_MENU)&0x8000));
    }else{camera.keyHeld=false;camera.switchSide=-1;camera.menuSide=cfg.cam7.shoulder;}
    if(cfg.cam7.adsComposition){
        static const bool aimProvider=GetModuleHandleW(L"AimCamera.dll")!=nullptr;
        camera.externalAim=aimProvider;
    }
    // Optional recoil translation needs both a firing state and a spent
    // round on the same stack. No inference from an attack button.
    camera.shot=0;
    if(foregroundCamera&&cfg.cam7.gunOn()&&cfg.cam7.shotImpulse&&s.camera==8&&s.weapon==3&&
       s.camSample.safeWeapon&&s.form&&s.cell&&s.player&&s.external==Yield::none&&
       generation==epoch&&active&&s.e4.weaponType==9&&
       (s.stop==Stop::ok||s.stop==Stop::combat||s.stop==Stop::limited||
        (s.stop==Stop::otherCamera&&s.guard&&!std::strcmp(s.guard,"zoomAnimationADS")))){
        if(!sampledAmmo){
            Snapshot probe{};
            probe.player=s.player;probe.cell=s.cell;probe.camera=s.camera;probe.weapon=s.weapon;
            probe.form=s.form;probe.e4.weaponType=s.e4.weaponType;
            observeSlideAmmo(probe,false);
            const auto& a=probe.slide;
            camera.shot=camera.magazine.observe({s.frame,s.player,s.cell,camera7::loaded3D(s),a.ammoInstance,
                generation,s.form,a.ammoForm,a.ammoBefore,s.time},s.gun==7||s.gun==8);
        }else{
            const auto& a=s.slide;
            camera.shot=camera.magazine.observe({s.frame,s.player,s.cell,camera7::loaded3D(s),a.ammoInstance,
                generation,s.form,a.ammoForm,a.ammoAfter,s.time},s.gun==7||s.gun==8);
        }
    }else camera.magazine={};
    uint64_t yieldToken8{};
    {std::lock_guard lock(mutex);yieldToken8=externalCamera.sample(t);}
    camera.update(s,old.s,old.r,cameraFrame,cfg.cam7,generation,!yieldToken8&&cfg.enabled&&
        !cfg.errors&&!cfg.procedural.emergency&&generation==epoch&&active&&
        foregroundCamera,screenAspect,recorder.beginCamera(cfg.log),now,
        [&](int level,const char* why,float x,float y,float z){
            char line[192]{};
            std::snprintf(line,sizeof(line),"WOF Camera | %d%% | L%d %s | X %.1f Y %.1f Z %.1f",
                camera.comparison.active&&!camera.comparison.framing?camera.comparison.percent(camera.comparison.phase,cfg.cam7.custom):
                    cfg.cam7.percent(),level,why,x,y,z);
            if(cfg.cam7.compositionHUD&&camera.info[0]&&!camera.comparison.active&&!camera.proof.busy())
                std::snprintf(line,sizeof(line),"L%d %s | %s",level,why,camera.info);
            CameraPanel71::queue(generation,line);
        });
    recorder.endCamera();
    meter.mark(8);
    const bool timingIntent=cfg.log&&cfg.reentry.trace;
    const auto intentStart=timingIntent?now():0.;
    // The existing controller owns slide travel until it explicitly retires.
    // Validate the live held state after that controller, before AP and pose.
    sprintInput.update(recorder,cfg,s,old.s,old.r,authority,b.press,b.release,b.overflow,command67==5);
    if(timingIntent){
        const double cost=(now()-intentStart)*1.e6;
        sprintInput.traceSum+=cost;sprintInput.tracePeak=std::max(sprintInput.tracePeak,cost);
        if(++sprintInput.traceSamples==256){
            recorder.log("E67bCost frame=%llu count=256 meanUs=%.4f peakUs=%.4f",s.frame,
                sprintInput.traceSum/256,sprintInput.tracePeak);
            sprintInput.traceSamples=0;sprintInput.traceSum=sprintInput.tracePeak=0;
        }
    }
    meter.mark(9);
    if(s.slide.reserve||slideBusy||s.slide.mask==1){
        if(s.stop==Stop::ok){s.stop=Stop::limited;s.guard="slideExclusive";}
        s.speed.ready=false;setTicket(0);grace=0;
        inertia={};unified={};speeds={};controller={};opportunity=0;returning=false;
    }
    if(cfg.enabled&&cfg.mode==Backend::E2&&!cfg.backOnly&&!full&&cfg.forwardMode!=ForwardMode::Observation){
        s.aimReturn=cfg.autoResume&&cfg.returnAfterAim&&aimResume.update(s,old.s,recent);
        if(resume.update(s,old.s,same,old.r.applied)||s.aimReturn){
            s.resumeAttempt=true;
            s.requested=!recheck(s,true)&&toggle(s.player);
        }
    }
    if(!cfg.enabled||observer||probe(cfg.mode)||s.sprintInhibited||!s.sprint||s.stop!=Stop::ok||cfg.mode==Backend::Observe){
        returning=false;opportunity=0;
    }else{
        if(old.r.virt)returning=true;
        // The stock SprintHandler checks the previous input magnitude. A simultaneous
        // press from idle may be filtered out. Issue at most one eligible request.
        if(b.press&&old.s.move.magnitude<=.5f)opportunity=t+.25;
        if(s.toggled||s.vanilla){opportunity=0;returning=false;}
        else if((returning||t<opportunity)&&s.move.magnitude>.5f&&
                (s.move.dir==F||(cfg.mode==Backend::Native&&s.move.extended(cfg.backOnly)))){
            opportunity=0;returning=false;
            s.requested=toggle(s.player);s.toggled|=s.requested;
        }
    }
    if(e4)selectPosePolicy(s,old.s,cfg);
    if(e4&&cfg.diagonalPose&&!cfg.nativeDiagonalProbe)checkPoseSample(s,old.s);
    if(e4&&cfg.enabled&&cfg.apEnabled&&!s.slide.reserve&&s.slide.mask!=1&&!slideBusy){
        s.e4.apOwner=(e4APReady()||s.godMode==1)?points.update(s,old.s,old.r,same,cfg,true,old.s.tactical.active?old.s.tactical.multiplier:cfg.drain,
            [&](P p,float dt){return sprintCost(p,dt,s.clock.apTrace?&s.cost:nullptr);},
            [&](P,float amount){return authority.payment(false,s,old.s)?settleSprint(s,amount):0.f;}):"bindingsUnavailable";
        if(!e4APReady()&&s.godMode!=1){
            s.e4.apResult="ActualFailure";s.e4.apFailure="bindingsUnavailable";
            if(ActionPoints::candidate(s,cfg)){
                s.stop=Stop::limited;s.guard=s.e4.apBlocked="apBindingsUnavailable";
            }
        }
        if(cfg.log&&s.stop==Stop::limited&&old.s.stop!=Stop::limited&&std::strcmp(s.guard,"awaitDiagonalCrouch"))
            recorder.log("E4 AP suspended frame=%llu reason=%s",s.frame,s.e4.apOwner);
        if(s.stop!=Stop::ok&&s.e4.resumeRequest){s.e4.resumeRequest=false;s.e4.resume="cancelled";}
    }
    if(e4){
        sector.update(s,old.s,same,cfg.nativeDiagonalProbe);
        // The conditional pass itself is reported by zkPass. This bit
        // records only the local offer before the original input handler.
        s.pose.ticket=eligibleSlide;
        if(b.sneak&&cfg.zkTrace){
            s.sector.zk=!s.zk?"notLoaded":!recent?"noPriorSample":
                old.s.vanilla?"actorCandidate":eligibleSlide?"virtualTicket":
                frontDiagonal(mappedDirection(b.mask))?"noDiagonalTicket":"notOffered";
        }
    }
    if(e4&&cfg.animation!=AnimationMode::Disabled){
        if(!awaiting&&cfg.diagonalPose&&s.move.dir==F){
            std::lock_guard lock(mutex);
            s.pose.blockNative=poses.blocksNative(s,manager,generation);
        }
        if(!awaiting)animation.update(s,old.s,old.r,manager,same,notify,cfg);
        if(s.e4.queued)s.e4.attempt=false; // Count only the task result once.
        const auto& a=s.e4;
        if(cfg.log&&cfg.gateLogging&&(a.attempt||a.failed||a.exit||a.transition==1||std::strcmp(a.cancel,"none")))
            recorder.log("E42 frame=%llu dir=%s key=%d vanilla=%d form=%08X weapon=%s gun=%d stage=%s try=%u retry=%u age=%.1f phase=%s provider=%s TID=%u task=%u evaluated=%08X failed=%08X reason=%s line=%u graph=%d camera=%d enter=%d accepted=%d observed=%d exit=%d exited=%d cancel=%s",
                s.frame,labels[s.move.dir],s.sprint,s.vanilla,s.form,weaponLabel(a.weaponType),s.gun,
                a.stage,a.attemptNo,a.retries,a.ageMs,a.phase,a.route,a.thread,a.taskThread,a.checked,a.failed,
                a.gateReason,a.gateLine,a.graphAvailable,a.camera,a.enter,a.entered,a.transition,a.exit,a.exited,a.cancel);
        const bool fallback=s.sprint&&s.move.dir==F&&std::strcmp(a.fallback,"none")&&
            std::strcmp(a.fallback,"awaitForwardWrite")&&std::strcmp(a.fallback,old.s.e4.fallback);
        if(cfg.log&&fallback&&!std::strcmp(a.fallback,"cameraEnabled"))
            recorder.log("E4 animation blocked by sprint camera. Check MWB.log ThirdPersonSprintFOV.bEnabled and effective MWB_Custom.ini.");
        if(cfg.log&&(a.enter||a.exit||fallback||(std::strcmp(a.failure,"none")&&std::strcmp(a.failure,old.s.e4.failure))))
            recorder.log("E4 frame=%llu enter=%d accepted=%d exit=%d accepted=%d sync=%d graphSprint=%d cameraGate=%d failure=%s fallback=%s weapon=%s",
                s.frame,a.enter,a.entered,a.exit,a.exited,a.sync,a.sprinting,a.camera,a.failure,a.fallback,weaponLabel(a.weaponType));
    }
    if(cfg.log&&e4&&(!old.s.frame||s.revision!=old.s.revision||s.slide.keyEdge||
       s.unifiedGraph!=old.s.unifiedGraph||s.sector.virtualPose!=old.s.sector.virtualPose||
       s.sprint!=old.s.sprint||((s.sprint||old.s.sprint)&&(s.move.dir!=old.s.move.dir||
       s.pose.graph!=old.s.pose.graph||s.vanilla!=old.s.vanilla||s.e4.sprinting!=old.s.e4.sprinting)))){
        recorder.log("E641Sprint frame=%llu wall=%.6f sim=%.6f revision=%u requested=%s effective=%s reason=%s dir=%s session=%llu actor=%d sprintGraph=%d graph=%d priorPoseId=%llu private=%d native=%llu stopPending=%d priorFrame=%llu priorWrite=%d priorVirtual=%d ap=%s slide=%llu",
            s.frame,s.time,s.clock.simTime,s.revision,cfg.unifiedGraph?"UnifiedGraph":"LegacyForward",
            s.unifiedGraph?"UnifiedGraph":"LegacyForward",sprintSelection,labels[s.move.dir],s.sector.session,
            s.vanilla,s.e4.sprinting,s.pose.graph,old.s.pose.request,s.sector.virtualPose,s.e4.token.id,
            s.e4.token.pending,old.s.frame,old.r.applied,old.r.applied&&old.r.unifiedWrite&&old.s.speed.virtualRun,
            s.e4.apOwner,s.slide.id);
    }
    if(cfg.enabled&&cfg.mode==Backend::E2)inertia.update(s,old.s,old.r,same,cfg);
    const bool hot=cfg.tactical.enabled&&cfg.tactical.activation==1&&cfg.tactical.hotkey>0&&
        clientFocus&&(GetAsyncKeyState(cfg.tactical.hotkey)&0x8000)!=0;
    if(t<traversal.until)s.speed.ready=false;
    const auto priorTactical=tactical.intentKey();
    const auto priorState=sprintInput.queue.get(priorTactical).state;
    tactical.update(s,old.s,same,cfg,b.press,hot,sprintInput.queue,authority.bound,b.renewal&&!b.overflow,b.doublePress());
    sprintInput.tacticalKey=tactical.intentKey();
    const auto tk=sprintInput.tacticalKey;
    const auto& tq=sprintInput.queue.get(tk);
    if(tk&&tk!=priorTactical)sprintInput.trace(recorder,cfg,s,authority,tk,"request","tactical");
    if(tk&&tq.state==intentbuf::State::Pending&&priorState!=tq.state)
        sprintInput.trace(recorder,cfg,s,authority,tk,"pending",tq.reason);
    if(priorTactical&&priorTactical!=tk&&priorState==intentbuf::State::Pending){
        const auto& retired=sprintInput.queue.get(priorTactical);
        sprintInput.trace(recorder,cfg,s,authority,priorTactical,
            retired.state==intentbuf::State::Expired?"expired":"cancelled",retired.reason);
    }
    if(unifiedSpeed(cfg)){
        unified.update(s,old.s,old.r,same,cfg);
    }else if(cfg.enabled&&e4)speeds.update(s,old.s,old.r,same,cfg);
    auto d=cfg.enabled?controller.update(s,cfg,same&&old.r.virt):Decision{};
    View v;
    v.time=t;v.dir=s.move.unit;
    v.effective=s.vanilla&&s.camera==8&&s.stop==Stop::ok;
    v.start=last.effective&&same&&old.s.move.dir!=None?last.start:t;
    // Keep the previous confirmed result visible until this tick's output is known.
    if(d.virt&&old.r.virt&&same)v.virt=v.effective=true;
    if(cfg.mode==Backend::E2&&old.r.applied&&same&&s.intent()&&e2Direction(s,cfg)&&
       s.move.dir==old.s.move.dir&&old.s.sprint&&!old.s.motion.tail())v.effective=true;
    if(same&&s.dt>.0001f&&s.player&&s.stop!=Stop::loading){
        v.velocity={(s.pos.x-old.s.pos.x)/s.dt,(s.pos.y-old.s.pos.y)/s.dt};
        v.velocityValid=std::isfinite(v.velocity.x)&&std::isfinite(v.velocity.y);
    }
    {
        std::lock_guard lock(mutex);
        if(active&&generation==epoch){
            if(awaiting){
                mailbox.watch(s,manager,old.r.applied,animation,&old.s);
                if(mailbox.state==AnimationMail::State::completed)mailReady=false;
            }else if(s.e4.queued){
                mailbox.post(s,manager,queueEntry,generation,s.e4.thread);
                eventKeys=currentEventNames();
                mailReady=true;
            }
            const bool arms=e4&&pumpInstalled&&cfg.diagonalPose&&!cfg.nativeDiagonalProbe&&
                cfg.animation==AnimationMode::OwnedSprintDirectional;
            const bool written=same&&old.r.applied&&old.s.sprint&&
                poseSector(old.s)&&old.s.sector.session==s.sector.session&&!old.s.motion.tail();
            poseReady=poses.queue(s,manager,generation,arms,written,mailbox.state!=AnimationMail::State::empty,cfg.poseOptions);
            // PoseBridge may have observed a new heading fault on this very
            // update. Revoke its speed proposal before publishing the filter.
            sprintRoute.guardSpeed(s);
            const auto planStart=now();
            sprintInput.seal(s);
            authority.plan(s);
            authority.receipt.us+=(now()-planStart)*1e6;
            if(poseReady)eventKeys=currentEventNames();
            publishedManager=manager;
            pending={s,d,{}};
            if(s.speed.active)SpeedOwnership::prepare(s,old.s,old.r,pending.r,cfg);
            api=cfg.enabled?v:View{};publishedFrame=s.frame;
            cameraOwned8=camera.owner.held;
            externalCamera.publish(yieldToken8,cameraOwned8);
        }
    }
}
void message(Message* msg){
    if(!msg||!running)return;
    // Flush outstanding complete rows at F4SE lifecycle boundaries, including exit.
    recorder.flush();
    const auto c=calls.snapshot();
    recorder.log("Message=%u inputCalls=%llu filterCalls=%llu playerCalls=%llu writeCalls=%llu tableCalls=%llu",
        msg->type,c.input,c.filter,c.player,c.write,c.table);
    if(msg->type==3||msg->type==8||msg->type==9||(msg->type==10&&msg->data))
        hookStatus(input,filter,table);
    switch(msg->type){
    case 1: // PostPostLoad
        recorder.log("E71Install result=%s preset=%d strength=%d aspect=%.4f",camera7::install(),
            cfg.cam7.preset,cfg.cam7.percent(),screenAspect);
        if(ownsEvents(cfg.animation))cacheAnimationProvider();
        zkLoaded=GetModuleHandleW(L"ZKFluidMovement.dll")!=nullptr;
        if(zkLoaded&&pumpInstalled){
            try{slideReady=initSlideIdle();}catch(...){slideReady=false;}
        }
        if(!GetModuleHandleW(L"MWB.dll"))lowerReady=false;
        useLowerGraph(slideReady&&lowerReady);
        if(slideReady&&lowerReady)recorder.log("E8.0 slide audio %s",initSlideAudio());
        recorder.log("E5 slide provider ZK=%d idleBindings=%d lowerPair=%d motion requires clean preflight",
            int(zkLoaded),int(slideReady),int(lowerReady));
        if((cfg.zkGate||cfg.mcm)&&zkLoaded&&!gateReady&&(cfg.mode==Backend::Hybrid||
           (cfg.mode==Backend::E2&&cfg.forwardMode==ForwardMode::FullWOFForward&&!cfg.backOnly))){
            try{gateReady=installGate();}catch(...){gateReady=false;}
        }
        recorder.log("ZK loaded=%d optional comparison requested=%d installed=%d",int(zkLoaded),cfg.zkGate,int(gateReady));
        break;
    case 2: case 3: case 8: case 10: {
        active=false;++epoch;camera7::submit({});setTicket(0);
        applySlideAudio(0,0,0,0,0,0);
        uint64_t retired=0;
        {std::lock_guard lock(mutex);retired=pending.s.e4.token.id;
            externalCamera.invalidate();cameraOwned8=false;
            publishedFrame=0;mailReady=false;poseReady=false;poses={};mailbox={};pending={};api={};motionFrame={};screenJoints={};screenBones={};}
        if(retired)recorder.log("E42 generation boundary id=%llu invalidated message=%u",retired,msg->type);
        if(msg->type==8||(msg->type==3&&msg->data))active=true;
        recorder.log("Lifecycle message=%u sessionActive=%d",msg->type,int(active));}
        break;
    }
}
}
void report(const char* text){recorder.log("%s",text);}
struct Version {
    U format,plugin;char name[256],author[256];U address,layout,compatible[16],required,padding[2];unsigned char reserved[512];
};
static_assert(sizeof(Version)==1116);
extern "C" {
__declspec(dllexport) Version F4SEPlugin_Version{
    1,0x01000001,"WastelandOmnimovement","rtg",4,0,{gameVersion},hostVersion,{},{}};
__declspec(dllexport) bool F4SEPlugin_Load(const Host* h){
    if(!h||installed.exchange(true))return false;
    wchar_t ini[MAX_PATH]{};
    if(!dataPath(L"Data\\F4SE\\Plugins\\WastelandOmnimovement.ini",ini))return false;
    wchar_t userIni[MAX_PATH]{},mcmDll[MAX_PATH]{},menu[MAX_PATH]{};
    if(!dataPath(L"Data\\MCM\\Settings\\WastelandOmnimovement.ini",userIni))return false;
    const bool mcm=dataPath(L"Data\\F4SE\\Plugins\\mcm.dll",mcmDll)&&
        dataPath(L"Data\\MCM\\Config\\WastelandOmnimovement\\config.json",menu)&&
        GetFileAttributesW(mcmDll)!=INVALID_FILE_ATTRIBUTES&&GetFileAttributesW(menu)!=INVALID_FILE_ATTRIBUTES;
    cfg=manager47.initial(ini,userIni,mcm);
    // Reserve the session outputs once. Changing diagnostics never opens
    // a second file set under a different ID or writes to another profile.
    auto files=cfg;
    if(cfg.mcm){files.log=true;files.csv=true;files.transitions=true;}
    if(!recorder.open(files)&&(cfg.log||cfg.csv))return false;
    if(cfg.mcm)recorder.configure(cfg);
    recorder.log("L0 load called runtime=%08X F4SE=%08X configFallbacks=%d",h->runtime,h->version,cfg.errors);
    if(cfg.mode==Backend::E2)recorder.log("E2 stage=%s speed-only, vanilla priority",
        cfg.forwardDiagonals?"AB":"A");
    if(cfg.mode==Backend::E2)recorder.log("E2.5 baseline=%d resumeAfterAim=%d normalization=%d FR/R/BR/B/BL/L/FL=%.3f/%.3f/%.3f/%.3f/%.3f/%.3f/%.3f",
        cfg.collectBaseline,cfg.returnAfterAim,cfg.normalization,cfg.multiplier[FR],cfg.multiplier[R],
        cfg.multiplier[BR],cfg.multiplier[B],cfg.multiplier[BL],cfg.multiplier[L],cfg.multiplier[FL]);
    if(cfg.mode==Backend::E2)recorder.log("E3 preset=%s enabled=%d entry=%.3f release=%.3f memory=%.3f parkour=%d transitions=%d scalar only",
        presetNames[int(cfg.dynamics.preset)],cfg.dynamics.active(),cfg.dynamics.curve.entry,cfg.dynamics.curve.release,
        cfg.dynamics.curve.memory,cfg.parkourProtection,cfg.csv&&cfg.transitions);
    recorder.log("E47 selfResidual=%d trace=%d clock=%d costTrace=%d retryWrite=%d limit=%u windowMs=%u",
        cfg.recognizeSelfResidual,cfg.ownershipTrace,cfg.timeTrace,cfg.apTrace,cfg.retryOnValidWrite,
        cfg.maxAnimationRetries,cfg.animationRetryWindowMs);
    recorder.log("E47 unifiedSpeed=%d clock=gameSeconds walk=%.1f crouch=%.1f ads=%.1f run=%.1f sprint=%.1f tacticalGoal=%.1f tactical=%d calibration=%d adaptive=%d",
        unifiedSpeed(cfg),cfg.speed.target[1],cfg.speed.target[2],cfg.speed.target[3],cfg.speed.target[4],
        cfg.speed.target[5],cfg.speed.target[6],cfg.tactical.enabled,cfg.speed.calibration,cfg.speed.calibration&&cfg.speed.adaptive);
    recorder.log("WOF 1.0.0 E8.0 enabled=%d backendKeyRead=%d backend=%s backOnly=%d csv=%d interval=%d hud=%d experiment=%d zkGate=%d",
        cfg.enabled,cfg.iniFound,names[int(cfg.mode)],cfg.backOnly,cfg.csv,cfg.interval,cfg.hud,cfg.experiment,cfg.zkGate);
    if(h->editor||h->runtime!=gameVersion||h->version!=hostVersion||!h->query||!h->handle){
        report("Unsupported runtime or F4SE");return false;
    }
    if(!cfg.enabled)report("Disabled, settings listener remains available");
    if(cfg.diagonalPose)logVisibleOverlay();
    cfg.procedural.expandedGraph=expandedOverlay;cfg.procedural.extremeGraph=extremeOverlay;
    if(cfg.animation==AnimationMode::OwnedSprintDirectional)
        recorder.log("E5 diagonalPolicy=%s nativeDiagonalProbe=%d",cfg.nativeDiagonalProbe?
            "NativeProbe":"VirtualFirst",int(cfg.nativeDiagonalProbe));
    if(cfg.legacyAnimationRequested)
        report("E42 legacy animation option mapped to ObserveOnly.");
    if(cfg.animation==AnimationMode::ObserveOnly)
        report("E42 observation only: no WOF sprintStart or sprintStop, no animation loop hook.");
    if(mcm&&h->runtime==gameVersion&&h->version==hostVersion){
        try{
            share::setup(ini,userIni);
            recorder.log("E8 PresetVM registration=%d",int(share::bind(h->query(3))));
        }catch(...){report("Preset service unavailable");}
    }
    camera7::reserve(h->query(7),h->handle());
    const auto sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN);
    if(sh>0&&sw>=sh&&sw<=4*sh)screenAspect=double(sw)/sh;
    auto bus=static_cast<Messaging*>(h->query(1));
    if(!bus||bus->version<1||!bus->listen||!bus->listen(h->handle(),"F4SE",message)){
        report("No message listener");return false;
    }
    if(!install(input,filter,gateAngle,table,cfg.mode,early)){
        report("L1 failed, no movement enabled");return true;
    }
    if(cfg.forwardMode==ForwardMode::FullWOFForward&&!fullSupported()){
        cfg.forwardMode=ForwardMode::UnifiedHybrid;
        recorder.log("Full unavailable: sprint dispatcher, toggle or early slot unverified. Using UnifiedHybrid.");
    }
    if(ownsEvents(cfg.animation)&&(cfg.mode!=Backend::E2||cfg.backOnly||
       cfg.forwardMode!=ForwardMode::FullWOFForward)){
        cfg.animation=AnimationMode::ObserveOnly;
        report("E42 ownership needs E2 FullWOFForward. Effective animation=ObserveOnly.");
    }
    recorder.log("E4 forwardMode=%s cameraDiagnostics=%d vanillaOwnsActiveSprint=1 animation=%s autoResume=%d AP=%d APBindings=%d drain=%.3f",
        forwardNames[int(cfg.forwardMode)],cfg.csv&&cfg.cameraDiagnostics,animationNames[int(cfg.animation)],
        cfg.autoResume,cfg.apEnabled,e4APReady(),cfg.drain);
    if(cfg.mode==Backend::E2&&cfg.forwardMode==ForwardMode::FullWOFForward&&
       ownsEvents(cfg.animation)){
        recorder.log("E42 ownership mode=%s start=sprintStart stop=sprintStop maxRecovery=2 acknowledgedMs=380,760 rejectedMs=80,200",animationNames[int(cfg.animation)]);
        loopThread=GetCurrentThreadId();
        pumpInstalled=installAnimationPump(animationPump);
        if(pumpInstalled)
            recorder.log("E42 registered source=MainLoopTail mainTid=%u site=4484191+1ED target=4506295 awaiting first tick",loopThread.load());
        else {
            cfg.animation=AnimationMode::ObserveOnly;
            report("E42 MainLoopUnavailable. Effective animation=ObserveOnly. Movement stays enabled.");
        }
    }
    recorder.log("E45 CompensateParentYaw=%d private variable only, cap=25 deg",cfg.omni.parentCompensation);
    recorder.log("E45 OmniSprintPose=%d F=%d FR=%d R=%d BR=%d B=%d BL=%d L=%d FL=%d",
        cfg.omni.enabled,cfg.omni.direction[F],cfg.omni.direction[FR],cfg.omni.direction[R],
        cfg.omni.direction[BR],cfg.omni.direction[B],cfg.omni.direction[BL],cfg.omni.direction[L],
        cfg.omni.direction[FL]);
    recorder.log("E45 upperProbe=%d mainTail maxHz=30, world radians, overlay selected by MO2",
        cfg.upperDiagnostics&&cfg.csv&&cfg.transitions);
    recorder.log("E45 measuredCorrection=%d commandCeiling=%.2f blocks=4x0.20s warmup=0.30s filter=scalar",
        cfg.measuredCorrection,cfg.maxCommandRatio);
    recorder.log("E45 continuity=%d graceMs=%.0f directionBridge=%d stopRecovery=%d",
        int(cfg.poseOptions.continuity),cfg.poseOptions.grace()*1000,int(cfg.poseOptions.bridge),int(cfg.poseOptions.retry));
    recorder.log("E45 DiagonalWeaponPose=%d requires WOF43PoseOn/Off in local graph pair, state=48",
        int(cfg.diagonalPose&&!cfg.nativeDiagonalProbe&&pumpInstalled&&cfg.animation==AnimationMode::OwnedSprintDirectional));
    appliedSettings(cfg);
    recorder.log("E42 active mode=%s pump=%d forward=%s",animationNames[int(cfg.animation)],
        int(pumpInstalled),forwardNames[int(cfg.forwardMode)]);
    running=true;
    recorder.log("Runtime validated, hooks installed backend=%s. Awaiting actual input and movement callbacks",names[int(cfg.mode)]);
    return true;
}
__declspec(dllexport) std::uint32_t WOF_GetAPIVersion(){return 1;}
__declspec(dllexport) bool WOF_ReadState(WOF_StateV1* out,std::uint32_t bytes){
    if(!out||bytes<sizeof(*out))return false;
    std::lock_guard lock(mutex);
    *out={};out->size=sizeof(*out);out->version=1;
    if(!fresh()||!publishedFrame||pending.s.frame!=publishedFrame)return false;
    const auto& x=pending.s.slide;
    out->active=cfg.enabled&&!cfg.errors;out->frame=publishedFrame;
    out->sprint=api.effective;out->virtualSprint=api.virt||(pending.s.sprint&&pending.r.unifiedWrite&&!pending.s.vanilla);
    out->directionX=api.dir.x;out->directionY=api.dir.y;
    out->velocityValid=api.velocityValid;
    if(api.velocityValid){out->velocityX=api.velocity.x;out->velocityY=api.velocity.y;}
    out->slideSession=x.id;out->slideReserved=x.reserve;out->slideWrite=x.write;
    out->slideProgress=x.id&&std::isfinite(x.progress)?std::clamp(x.progress,0.f,1.f):0.f;
    out->cameraOwned=cameraOwned8;out->bodyEnabled=cfg.enabled&&cfg.procedural.enabled;
    return true;
}
__declspec(dllexport) std::uint64_t WOF_RequestCameraYield(std::uint32_t ms){
    std::lock_guard lock(mutex);
    return fresh()&&cameraOwned8?externalCamera.request(now(),ms):0;
}
__declspec(dllexport) bool WOF_CameraYielded(std::uint64_t token){
    std::lock_guard lock(mutex);
    return token&&fresh()&&externalCamera.sample(now())==token&&externalCamera.confirmed==token;
}
__declspec(dllexport) bool WOF_ReturnCamera(std::uint64_t token){
    std::lock_guard lock(mutex);return externalCamera.release(token,now());
}
__declspec(dllexport) bool IsVirtualSprinting(){std::lock_guard lock(mutex);return fresh()&&api.virt;}
__declspec(dllexport) bool IsEffectiveSprinting(){std::lock_guard lock(mutex);return fresh()&&api.effective;}
__declspec(dllexport) float GetSprintDuration(){std::lock_guard lock(mutex);return fresh()&&api.effective?float(now()-api.start):0.f;}
__declspec(dllexport) bool GetSprintDirection(float* x,float* y){
    std::lock_guard lock(mutex);
    if(!fresh()||!api.effective||!x||!y||(!api.dir.x&&!api.dir.y))return false;
    *x=api.dir.x;*y=api.dir.y;return true;
}
__declspec(dllexport) bool GetCurrentHorizontalVelocity(float* x,float* y){
    std::lock_guard lock(mutex);
    if(!fresh()||!api.velocityValid||!x||!y)return false;
    *x=api.velocity.x;*y=api.velocity.y;return true;
}
}
}
