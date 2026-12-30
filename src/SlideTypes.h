#pragma once
namespace wof {
// Menu indices are stable. A capability failure never selects a different
// active experiment. Native ZK is always triggered by its own crouch edge.
enum class SlideMode { Disabled, NativeZK, Diagnostic, LowerBody, WOFControlled };
constexpr const char* slideModes[]{"Disabled","NativeZK","Diagnostic","LowerBody","WOFControlled"};
struct SlideOptions {
    bool operator==(const SlideOptions&)const=default;
    // Explicit dry-run harness for replaying older unpowered lower-layer
    // qualifications. Never enabled by the installed WOFControlled preset.
    bool auditOnlyPreflight=false;
    float refinement=1;
    bool inertial=true;
    // Independent of the walk/run preset. These values are snapshotted
    // once when the slide input is accepted.
    int preset=2;
    // -1 retains the pre-E6.3 INI pair. 0=world lock, 1=limited, 2=free.
    int steeringMode=-1;
    bool autoTime=false,scaleSprint=true,scaleTactical=true,independentLook=true;
    float brake=1,apScale=1;
    int halfMs=64;
    int mode=1,hotkey=0;
    int entryMs=280,anticipationMs=70,entryCurve=2;
    int glideMs=950,tacGlideMs=1200,exitMs=320;
    bool smoothEntry=true;
    bool enabled=true,ticket=false,omni=true,steer=false,cancel=true,jump=true,second=true,
        tactical=true,ap=true,trace=true,high=true,reload=false,hip=true,ads=true,resume=true;
    bool audio=true,audioLog=true;
    float master=.65f,hit=.80f,moving=.75f,gear=.45f,exitGain=.65f;
    float minimum=0,inherit=1,initial=600,duration=1.55f,cooldown=.4f,distance=7.5f,
        tacInitial=720,tacDuration=1.8f,tacCooldown=.7f,tacDistance=9.f,
        apNormal=20,apTactical=30,minCancel=.2f,steerLimit=15,steerStrength=.25f,minSpeed=0;
    SlideMode selected()const{return enabled&&mode>0&&mode<=4?SlideMode(mode):SlideMode::Disabled;}
    static constexpr double unitsPerMeter=69.9912510936;
    static constexpr double valid(double x,double lo,double hi,double fallback){
        return x>=lo&&x<=hi?x:fallback;
    }
    double peak(bool tac,float sprint=0)const{
        const double base=tac?635.:525.;
        const double value=valid(tac?tacInitial:initial,300,900,tac?720.:600.);
        const double mix=(tac?scaleTactical:scaleSprint)?valid(inherit,0.,1.,1.):0.;
        return std::min(900.,value*std::lerp(1.,std::clamp(valid(sprint,1.,2000.,base)/base,.5,1.4),mix));
    }
    double meters(bool tac)const{
        return tac?valid(tacDistance,3.,20.,9.):valid(distance,2.,15.,7.5);
    }
    // Same native clip rate and timer bounds as E5h (0.5..3.2 and
    // 0.58..3.2 s). Modify only the glide, never the entry/exit fades.
    int endpoints()const{return std::clamp(entryMs,100,500)+std::clamp(exitMs,100,600);}
    int rawMs(bool tac,float sprint=0)const{
        if(!autoTime)return endpoints()+std::clamp(tac?tacGlideMs:glideMs,200,tac?2500:2000);
        // Solve the reference integral. The smooth ramp starts at nominal
        // inherited speed, averages (v0+peak)/2 and lasts min(120ms,20% T).
        // The tail has mean 2k²/((k+1)(2k+1)). Live entry velocity refits k
        // without moving the already announced animation end.
        const double k=(tac?1.65:2.)/std::sqrt(valid(brake,.5,2.,1.));
        const double mean=2*k*k/((k+1)*(2*k+1)),v=peak(tac,sprint);
        const double base=tac?635.:525.;
        const double mix=(tac?scaleTactical:scaleSprint)?valid(inherit,0.,1.,1.):0.;
        const double inherited=std::lerp(base,valid(sprint,1.,2000.,base),mix);
        const double launch=.5*(1.+std::min(1.,inherited/v));
        const double sec=meters(tac)*unitsPerMeter/v;
        const double shortSpan=sec/(.2*launch+.8*mean);
        return int(std::lround(1000*(shortSpan<=.60?shortSpan:(sec-.12*(launch-mean))/mean)));
    }
    int spanMs(bool tac,float sprint=0)const{
        return std::clamp(rawMs(tac,sprint),std::max(500,endpoints()+200),
                          std::min(3100,endpoints()+(tac?2500:2000)));
    }
    double previewMeters(bool tac,float sprint=0)const{
        const double t=spanMs(tac,sprint)*.001,v=peak(tac,sprint);
        // Limit k to avoid sustained peak speed followed by abrupt late
        // braking. Short requests are met by reducing the boost instead.
        const double ramp=std::min(.12,t*.20);
        return std::min(meters(tac),(.5*ramp+.78*(t-ramp))*v/unitsPerMeter);
    }
    bool adjusted(bool tac,float sprint=0)const{
        return rawMs(tac,sprint)!=spanMs(tac,sprint)||
            std::abs(meters(tac)-previewMeters(tac,sprint))>.0005;
    }
    void applyPreset(int index){
        if(index<0||index>4)return;
        preset=index;
        if(index==4)return;
        struct Style{float normal,tac; int in,glide,tacGlide,out;float braking;};
        static constexpr Style styles[]{
            {3.5f,4.5f,220,640,740,260,1.40f},
            {5.f,6.5f,160,740,850,200,1.15f},
            {7.5f,9.f,280,950,1200,320,1.f},
            {10.f,12.f,340,1350,1550,390,.8f}};
        const auto& style=styles[index];
        distance=style.normal;tacDistance=style.tac;
        entryMs=style.in;exitMs=style.out;glideMs=style.glide;tacGlideMs=style.tacGlide;
        brake=style.braking;autoTime=false;
        anticipationMs=std::min(anticipationMs,entryMs/2);
        duration=spanMs(false)*.001f;tacDuration=spanMs(true)*.001f;
    }
};
struct SlideSample {
    // E6.7: per-publication evidence, never persisted across a reload.
    int policy67=0;
    // A filter-local orientation is sampled only after live ownership checks.
    // Never replace the immutable entry direction or the input camera.
    float filterActor67a=nanf32,filterX67a=nanf32,filterY67a=nanf32;
    float basis(float inputActor)const{
        return policy67>=2&&std::isfinite(filterActor67a)?filterActor67a:inputActor;
    }
    bool earlyDispatch67=false,reloadPending67=false,reloadCandidate67=false;
    bool singleStep67a=false,recheck67a=false,terminalRest67a=false;
    double minSprint67a=nanf32,sprintAge67a=nanf32,cooldownLeft67a=nanf32,cost67a=nanf32;
    double reloadSince67=-1;
    float predictedFilterDt67=nanf32,predictedSpeed67=nanf32,writtenDt67=nanf32;
    const char* driveTiming67="unobserved";
    double filterCostUs=-1; // own filter span only, copied with the receipt
    // Primary and legacy reads retain their original -1/0/1 values. These
    // bits describe validated capabilities, not a shared "inactive" flag.
    bool legacyUnavailable=false,providerVerified=false;
    bool adsTail=false,nativeHandoff=false,physicalEdge=false;
    double adsTailStart=-1;
    const char* drivePath="unknown";
    const char* compatibility="notChecked";
    float launchX=nanf32,launchY=nanf32,launchActor=nanf32,launchCamera=nanf32;
    float along=nanf32,cross=nanf32;
    std::uint32_t launchGeneration=0;
    // Nonzero only for an attached exterior cell. Identity only, never dereferenced.
    std::uintptr_t worldspace=0;
    std::uint64_t prepTicket=0; // confirmed sprint STOP, visual-only
    bool boundaryLinked=false;
    // Times measured from the sampled edge (physical Windows key-down time is unknown).
    double requestWallMs=nanf32,requestSimMs=nanf32;
    double pollOffsetMs=nanf32,eventOffsetMs=nanf32,writeOffsetMs=nanf32;
    std::uint64_t cleanupID=0;
    const char* cleanup="none";
    bool deferredSprint=false;
    int actorBlockFlags=-1;
    float refinement=1;
    bool inertial=false; // Set only by SlideEntry::configure for the selected curve.
    int halfMs=64;
    const char* gate="unverified";
    const char* gateCause="none";
    float gateAgeMs=0;
    const char* fileGuard="none";
    bool fileMotion=false; // only the unmodified approach to this private request
    const char* trialReason="inactive";
    float nativeDistance=0,nativeError=nanf32,trialMs=0;
    unsigned windows=0;
    float recheckMs=0;
    int glideMs=0,exitMs=0,totalMs=0,plannedMs=0;
    bool tacticalSlide=false,rising=false,clamped=false,transitionTrace=false;
    float clipRate=nanf32,clipRateRead=nanf32,timer=nanf32,timerRead=nanf32,
          riseTarget=nanf32,clearFadeRead=nanf32;
    const char* poseStage="None";
    int entryMs=0,anticipationMs=0,entryCurve=-1;
    bool entryWrite=false,entryAttempt=false,entryArmed=false,entryDone=false;
    float entryCommand=nanf32,entryClockMs=nanf32,entryRead=nanf32,entryPrior=nanf32,
          entryTarget=nanf32,entryFade=nanf32,entryFadeRead=nanf32;
    const char* entryResult="none";
    int ammoReserve=-1;
    std::uint32_t ammoForm=0;
    std::uintptr_t ammoInstance=0;
    std::uintptr_t retainedName=0; // identity only, never dereferenced
    int retainedStep=0; // retired metadata, never a live animation
    bool paused75=false,resuming75=false,usedResume75=false;
    double missedAt75=0;
    bool stopProbe75=false,slotEmpty75=false;
    unsigned fileHash75=0,fileCount75=0;
    std::uint64_t buffered75=0;
    std::int64_t deadline75=0;
    bool stepSample=false; // prior managed sprint write also observed in XY
    std::uint64_t combatSession=0,audioSession=0,watchOverlap=0;
    std::uint64_t retiredStop=0; // acknowledged STOP + same-ticket lower ON, never a command
    bool graphEnter=false,graphExit=false,feedbackTrace=false,contact=false,suppressed=false;
    float animationElapsed=nanf32,physicalElapsed=nanf32,deltaMs=nanf32,
          entryWeight=nanf32,exitWeight=nanf32,frictionVolume=0;
    const char *audioReason="none",*resume="none";
    unsigned available=0,audioRequest=0,audioStarted=0,audioActive=0,audioFailed=0,created=0,released=0;
    std::uint64_t id=0;
    // Nonzero only for a single, contiguous authorized slide receipt.
    std::uint64_t expectedUpdate=0,expectedIndex=0;
    bool sameDamper=false;
    int vk=0;
    bool monitored=false,foreground=false,down=false,keyEdge=false,nativeEdge=false;
    const char *input="none",*waiting="none";
    const char *state="Idle",*mode="Disabled",*reject="none",*dir="None",
        *owner="NOT_AVAILABLE",*animation="NOT_AVAILABLE",*apOwner="NOT_AVAILABLE",
        *cancel="none",*recovery="none",*exit="none";
    double stamp=nanf32,targetDistance=nanf32;
    float entryAngle=nanf32,actualAngle=nanf32,error=nanf32,entrySpeed=nanf32,requested=nanf32,
        actual=nanf32,distance=nanf32,elapsed=nanf32,progress=nanf32,apBefore=nanf32,
        shadowSpeed=nanf32,shadowDistance=nanf32,debit=0,priorCommand=nanf32,priorLocal=nanf32,world=nanf32;
    int eligible=-1,accepted=-1,idle=-1,mask=-1,collision=-1,ammoBefore=-1,ammoAfter=-1,actualShot=-1;
    bool sent=false,watchdog=false,write=false,high=false,trace=false,proof=false,safeGround=false,
         reserve=false,dispatch=false,off=false,lower=false,authorized=false,fire=false;
};
}
