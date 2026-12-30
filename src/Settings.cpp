#include "SettingsManager.h"
namespace wof {
Settings readSettings(const wchar_t* path){
    Settings s;
    wchar_t buf[96]{};
    motion_settings::Section<4096,128> snapshot;
    auto read=[&](const wchar_t* sec,const wchar_t* key){
        if(!snapshot.section||std::wcscmp(sec,snapshot.section))snapshot.load(path,sec);
        return snapshot.read(key,buf);
    };
    auto number=[&](const wchar_t* sec,const wchar_t* key,double lo,double hi,auto& dst){
        if(!read(sec,key))return;
        wchar_t* end{};
        double x=std::wcstod(buf,&end);
        using T=std::remove_reference_t<decltype(dst)>;
        if(end==buf||*end||wcslen(buf)>=95||!std::isfinite(x)||x<lo||x>hi||
           (std::is_integral_v<T>&&x!=std::trunc(x))) ++s.errors;
        else dst=static_cast<T>(x);
    };
    number(L"General",L"Enabled",0,1,s.enabled);
    number(L"ProceduralMotion",L"SlideInertialization",0,1,s.slide.inertial);
    number(L"ProceduralMotion",L"SlideHalfLifeMs",15,140,s.slide.halfMs);
    number(L"ProceduralMotion",L"Enabled",0,1,s.procedural.enabled);
    number(L"ProceduralMotion",L"Diagnostics",0,1,s.procedural.diagnostics);
    auto& motion=s.procedural;
    number(L"ProceduralMotion",L"DirectBoneAllowed",0,1,motion.directBoneAllowed);
    number(L"ProceduralMotion",L"FullBody",0,1,motion.fullBody);
    number(L"ProceduralMotion",L"MaxStage",0,4,motion.maxStage);
    number(L"ProceduralMotion",L"BatchAllowed",0,1,motion.batchAllowed);
    number(L"ProceduralMotion",L"DirectBoneWrite",0,1,motion.directBoneWrite);
    number(L"ProceduralMotion",L"SingleTest",0,1,motion.singleTest);
    number(L"ProceduralMotion",L"EmergencyDisable",0,1,motion.emergency);
    number(L"ProceduralMotion",L"BoneJoint",2,8,motion.boneJoint);
    number(L"ProceduralMotion",L"BoneAxis",0,2,motion.boneAxis);
    number(L"ProceduralMotion",L"BoneDegrees",-10,10,motion.boneDegrees);
    number(L"ProceduralMotion",L"BodyPreset",0,16,motion.bodyPreset);
    number(L"ProceduralMotion",L"BodyStrength",0,1.5,motion.bodyStrength);
    number(L"ProceduralMotion",L"ADSStrength",0,1,motion.adsStrength);
    number(L"ProceduralMotion",L"SlideStrength",0,1.5,motion.slideStrength);
    number(L"ProceduralMotion",L"RecoveryStrength",.25,2,motion.recoveryStrength);
    number(L"ProceduralMotion",L"HeadStabilization",0,1,motion.headStabilization);
    number(L"ProceduralMotion",L"GraphWrite",0,1,s.procedural.graphWrite);
    number(L"ProceduralMotion",L"TestYawDegrees",-2,2,s.procedural.testYaw);
    number(L"ProceduralMotion",L"ProbeJoint",1,26,s.procedural.probeJoint);
    number(L"ProceduralMotion",L"UseInstanceWeight",0,1,s.procedural.mass);
    number(L"ProceduralMotion",L"AccelerationLean",0,1,s.procedural.acceleration);
    number(L"ProceduralMotion",L"Braking",0,1,s.procedural.braking);
    number(L"ProceduralMotion",L"LateralLean",0,1,s.procedural.lateral);
    number(L"ProceduralMotion",L"TurnInertia",0,1,s.procedural.turning);
    number(L"ProceduralMotion",L"ShoulderLag",0,1,s.procedural.shoulder);
    number(L"ProceduralMotion",L"BodyHalfLifeMs",10,220,s.procedural.bodyHalfMs);
    number(L"ProceduralMotion",L"CameraPreview",0,1,s.procedural.cameraModel);
    number(L"ProceduralMotion",L"HorizontalHalfLifeMs",10,280,s.procedural.horizontalMs);
    number(L"ProceduralMotion",L"VerticalHalfLifeMs",10,280,s.procedural.verticalMs);
    if(read(L"Movement",L"Backend")){
        s.iniFound=true;
        if(!_wcsicmp(buf,L"Observe"))s.mode=Backend::Observe;
        else if(!_wcsicmp(buf,L"E1"))s.mode=Backend::E1;
        else if(!_wcsicmp(buf,L"E2"))s.mode=Backend::E2;
        else if(!_wcsicmp(buf,L"BackProbe"))s.mode=Backend::BackProbe;
        else if(!_wcsicmp(buf,L"BackRequest"))s.mode=Backend::BackRequest;
        else if(!_wcsicmp(buf,L"BackTable"))s.mode=Backend::BackTable;
        else if(!_wcsicmp(buf,L"Native"))s.mode=Backend::Native;
        else if(_wcsicmp(buf,L"Hybrid")){s.mode=Backend::Observe;++s.errors;}
    }else{s.mode=Backend::Observe;++s.errors;}
    number(L"Movement",L"BackwardOnly",0,1,s.backOnly);
    number(L"Movement",L"EnableForwardDiagonals",0,1,s.forwardDiagonals);
    number(L"Movement",L"ResumeAfterAim",0,1,s.returnAfterAim);
    number(L"SpeedNormalization",L"Enabled",0,1,s.normalization);
    number(L"UpperBodyAlignment",L"Diagnostics",0,1,s.upperDiagnostics);
    number(L"DirectionalSpeed",L"EnableMeasuredCorrection",0,1,s.measuredCorrection);
    number(L"DirectionalSpeed",L"MaxCommandRatio",1.,1.30,s.maxCommandRatio);
    constexpr const wchar_t* keys[]{L"ForwardMultiplier",L"ForwardRightMultiplier",L"RightMultiplier",
        L"BackwardRightMultiplier",L"BackwardMultiplier",L"BackwardLeftMultiplier",
        L"LeftMultiplier",L"ForwardLeftMultiplier"};
    for(int i=F;i<=FL;++i)
        number(L"SpeedNormalization",keys[i],.95,1.05,s.multiplier[i]);
    number(L"Validation",L"EnableBaselineCollection",0,1,s.collectBaseline);
    number(L"Transition",L"AccelerationTime",0,1,s.accel);
    number(L"Transition",L"DirectionChangeTime",0,1,s.turn);
    number(L"Compatibility",L"ExternalYieldSeconds",1.8,5,s.yield);
    number(L"Compatibility",L"EnableZKGate",0,1,s.zkGate);
    number(L"Diagnostics",L"EnableLogging",0,1,s.log);
    number(L"Diagnostics",L"EnableMovementCSV",0,1,s.csv);
    number(L"Diagnostics",L"EnableDebugHUD",0,1,s.hud);
    number(L"Diagnostics",L"LogIntervalMs",50,1000,s.interval);
    number(L"Diagnostics",L"Experiment",0,7,s.experiment);
    number(L"Compatibility",L"EnableParkourProtection",0,1,s.parkourProtection);
    number(L"Diagnostics",L"EnableTransitionCSV",0,1,s.transitions);
    number(L"Diagnostics",L"EnableCameraDiagnostics",0,1,s.cameraDiagnostics);
    if(s.mode==Backend::E2&&!s.backOnly){
        if(read(L"ForwardControl",L"Mode")){
            if(!_wcsicmp(buf,L"UnifiedHybrid"))s.forwardMode=ForwardMode::UnifiedHybrid;
            else if(!_wcsicmp(buf,L"FullWOFForward"))s.forwardMode=ForwardMode::FullWOFForward;
            else if(_wcsicmp(buf,L"Legacy"))++s.errors;
        }
        bool observe=false;
        number(L"ForwardControl",L"ObservationOnly",0,1,observe);
        if(observe)s.forwardMode=ForwardMode::Observation;
    }
    number(L"Animation",L"NativeDiagonalProbe",0,1,s.nativeDiagonalProbe);
    number(L"Animation",L"DiagonalWeaponPose",0,1,s.diagonalPose);
    number(L"SpeedOwnership",L"RecognizeSelfResidual",0,1,s.recognizeSelfResidual);
    number(L"SpeedOwnership",L"Diagnostics",0,1,s.ownershipTrace);
    number(L"AnimationRecovery",L"RetryOnValidWrite",0,1,s.retryOnValidWrite);
    number(L"AnimationRecovery",L"MaxRetryCount",0,2,s.maxAnimationRetries);
    number(L"AnimationRecovery",L"RetryWindowMs",20,250,s.animationRetryWindowMs);
    number(L"TimeDiagnostics",L"Enabled",0,1,s.timeTrace);
    number(L"APDiagnostics",L"TraceFreeCost",0,1,s.apTrace);
    number(L"MovementSpeed",L"Enabled",0,1,s.speed.enabled);
    if(read(L"MovementSpeed",L"Profile")){
        if(!_wcsicmp(buf,L"Vanilla"))s.speed.preset=0;
        else if(!_wcsicmp(buf,L"LightCOD"))s.speed.preset=1;
        else if(!_wcsicmp(buf,L"Custom"))s.speed.preset=3;
        else if(_wcsicmp(buf,L"Arcade")&&_wcsicmp(buf,L"FullCOD"))++s.errors;
    }
    constexpr const wchar_t* paceKeys[]{L"Walk",L"Crouch",L"ADS",L"Run",L"Sprint",L"TacticalSprint"};
    constexpr double minimum[]{50,50,50,150,300,350};
    constexpr double maximum[]{250,300,350,500,750,850};
    for(int i=0;i<6;++i)
        number(L"MovementSpeed",paceKeys[i],minimum[i],maximum[i],s.speed.target[i+1]);
    if(s.speed.target[5]<=s.speed.target[4]||s.speed.target[4]<=s.speed.target[1]){
        ++s.errors;
        s.speed.target[5]=525;s.speed.target[4]=350;s.speed.target[1]=120;
    }
    if(read(L"MovementSpeed",L"CrouchADS")){
        if(!_wcsicmp(buf,L"ADS"))s.speed.combined=SpeedOptions::Combined::ADS;
        else if(!_wcsicmp(buf,L"Crouch"))s.speed.combined=SpeedOptions::Combined::Crouch;
        else if(_wcsicmp(buf,L"Lower"))++s.errors;
    }
    if(s.speed.target[6]<=s.speed.target[5]){
        ++s.errors;s.speed.target[6]=std::max(635.f,s.speed.target[5]+5);
    }
    number(L"MovementSpeed",L"EnableTacticalSprint",0,1,s.tactical.enabled);
    s.speed.wideDirections=true;
    number(L"SpeedCalibration",L"Enabled",0,1,s.speed.calibration);
    number(L"SpeedCalibration",L"AdaptiveCorrection",0,1,s.speed.adaptive);
    number(L"SpeedCalibration",L"Diagnostics",0,1,s.speed.diagnostics);
    number(L"OmniSprintPose",L"Enabled",0,1,s.omni.enabled);
    number(L"OmniSprintPose",L"CompensateParentYaw",0,1,s.omni.parentCompensation);
    constexpr const wchar_t* poseKeys[]{L"Forward",L"ForwardRight",L"Right",L"BackwardRight",
        L"Backward",L"BackwardLeft",L"Left",L"ForwardLeft"};
    for(int i=F;i<=FL;++i)
        number(L"OmniSprintPose",poseKeys[i],0,1,s.omni.direction[i]);
    for(int i=F;i<=FL;++i)
        number(L"DirectionalMultiplier",poseKeys[i],.5,1.2,s.speed.direction[i]);
    auto& pose=s.poseOptions;
    number(L"DiagonalPose",L"ContinuityProtection",0,1,pose.continuity);
    number(L"DiagonalPose",L"ForwardHandoffMs",0,100,pose.forwardMs);
    number(L"DiagonalPose",L"TransientGraceMs",0,100,pose.graceMs);
    number(L"DiagonalPose",L"TransientGraceMaxMs",0,100,pose.maxGraceMs);
    number(L"DiagonalPose",L"PreservePoseOnDirectionChange",0,1,pose.bridge);
    // E4.7 retains both watchdogs even when using a legacy test INI.
    pose.retry=true;
    number(L"Animation",L"EnableDetailedEntryDiagnostics",0,1,s.gateLogging);
    if(read(L"Animation",L"Mode")){
        // Never activate native sprint as a side effect of an old INI.
        if(!_wcsicmp(buf,L"Automatic")||!_wcsicmp(buf,L"PairedProbe")||!_wcsicmp(buf,L"Compatibility")){
            s.animation=AnimationMode::ObserveOnly;s.legacyAnimationRequested=true;
        }else if(!_wcsicmp(buf,L"ObserveOnly"))s.animation=AnimationMode::ObserveOnly;
        else if(!_wcsicmp(buf,L"OwnedSprintForward"))s.animation=AnimationMode::OwnedSprintForward;
        else if(!_wcsicmp(buf,L"OwnedSprintDirectional"))s.animation=AnimationMode::OwnedSprintDirectional;
        else if(_wcsicmp(buf,L"Disabled"))++s.errors;
    }
    number(L"CombatTransition",L"AutoResumeSprint",0,1,s.autoResume);
    number(L"ActionPoints",L"Enabled",0,1,s.apEnabled);
    number(L"ActionPoints",L"DrainMultiplier",.25,2,s.drain);
    auto& opt=s.dynamics;
    number(L"Inertia",L"Enabled",0,1,opt.enabled);
    number(L"Inertia",L"EnableAcceleration",0,1,opt.acceleration);
    number(L"Inertia",L"EnableDeceleration",0,1,opt.deceleration);
    number(L"Inertia",L"EnableDirectionalInertia",0,1,opt.turns);
    if(read(L"Inertia",L"Preset")){
        if(!_wcsicmp(buf,L"Legacy"))opt.preset=Preset::Legacy;
        else if(!_wcsicmp(buf,L"Heavy"))opt.preset=Preset::Heavy;
        else if(!_wcsicmp(buf,L"Tactical"))opt.preset=Preset::Tactical;
        else if(!_wcsicmp(buf,L"Custom"))opt.preset=Preset::Custom;
        else if(_wcsicmp(buf,L"Arcade")){++s.errors;opt.preset=Preset::Legacy;}
    }
    auto& c=opt.curve;
    c=presetCurve(opt.preset);
    if(opt.preset==Preset::Custom){
        number(L"Acceleration",L"AccelerationTime",0,.75,c.entry);
        number(L"Acceleration",L"DecelerationTime",0,.75,c.release);
        number(L"Acceleration",L"DirectionMemoryTime",0,.20,c.memory);
        constexpr const wchar_t* retain[]{L"Retention45",L"Retention90",L"Retention135",L"Retention180"};
        constexpr const wchar_t* recover[]{L"Recovery45",L"Recovery90",L"Recovery135",L"Recovery180"};
        for(int i=0;i<4;++i){
            number(L"DirectionalInertia",retain[i],.5,1,c.retention[i]);
            number(L"DirectionalInertia",recover[i],0,.60,c.recovery[i]);
        }
    }
    // Pre-E4.7 installs have Arcade and six editable goals. Preserve those numbers.
    constexpr float standard[]{120,160,205,350,525,635};
    if(s.speed.preset==2&&!std::equal(standard,standard+6,s.speed.target+1))s.speed.preset=3;
    if(s.speed.preset==1){
        constexpr float light[]{110,140,175,290,470,560};
        std::copy(light,light+6,s.speed.target+1);
    }
    motion_settings::validate(s);
    return s;
}
}
