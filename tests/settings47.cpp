#include "SettingsManager.h"
#include "MovementSpeed.h"
#include "ForwardSector.h"
#include "ActionPoints.h"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <chrono>
using namespace wof;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<" "#x<<"\n"; return 1;}}while(0)

int wmain(int argc,wchar_t** argv){
    if(argc==4&&!wcscmp(argv[1],L"--bench")){
        // Read-only. Supply absolute names as the INI functions resolve bare paths differently.
        for(int i=0;i<16;++i){
            using clock=std::chrono::steady_clock;
            auto us=[](auto a,auto b){return std::chrono::duration<double,std::micro>(b-a).count();};
            Settings temp;
            const auto start=clock::now();
            SettingsManager::cameraValues(temp,argv[2],argv[3]);
            const auto mid=clock::now();
            auto s=readSettings(argv[2]);
            SettingsManager::overlay(s,argv[2],argv[3]);
            SettingsManager::Profile section;
            section.capture(argv[3]);
            const auto end=clock::now();
            CHECK(!s.errors&&s.cam7==temp.cam7&&section.valid);
            std::cout<<i<<","<<us(start,mid)<<","<<us(mid,end)<<"\n";
        }
        return 0;
    }
    if(argc==3){ // Optional read-only check of the packaged INI plus the active MO2 override.
        SettingsManager check;
        const auto init=check.initial(argv[1],argv[2],true);
        const auto& m=init.procedural;
        Snapshot sample{};sample.e4.token.generation=1;
        UnifiedSprintRoute route{};
        const auto policy=route.select(sample,{},init,true,true);
        std::cout<<"errors="<<init.errors<<" mode="<<m.bodyPreset<<" stage="<<char('A'+m.stage)
                 <<" cap="<<m.directBoneAllowed<<" enabled="<<m.enabled<<" graphRequest="<<m.directBoneWrite
                 <<" trial="<<m.singleTest<<" joint="<<m.boneJoint<<" axis="<<m.boneAxis
                 <<" batch="<<m.batchAllowed<<" xyz="<<m.xyzCalibration<<" selection="<<m.jointSet
                 <<" mass="<<m.mass<<" logs="<<m.diagnostics<<" slidePreset="<<init.slide.preset
                 <<" slideMode="<<init.slide.mode<<" slideKey="<<init.slide.hotkey
                 <<" meters="<<init.slide.previewMeters(false,init.speed.target[5])<<" steering="<<init.slide.steeringMode
                 <<" full="<<m.fullBody<<" hud="<<m.bodyHud<<" detail="<<m.detail
                 <<" transitions="<<m.transitions<<" demos="<<m.showcaseTrial<<" rear="<<init.speed.rearMode
                 <<" run="<<init.speed.rearRun<<" sprint="<<init.speed.rearSprint
                 <<" tactical="<<init.speed.rearTactical<<" diagonal="<<init.speed.rearRunDiagonal
                 <<" sprintControl="<<init.unifiedGraph<<" proofKeyIndex="<<m.proofKey<<" abKeyIndex="<<m.bodyKey<<" proof="<<m.proofStrength<<" capDeg="<<m.torsoDegrees
                 <<" labGlobal="<<m.globalPercent<<" labCustom="<<m.labCustom<<" independent="<<m.independentGain
                 <<" lab="<<m.labBody<<" observe="<<m.observeCamera<<" actionStop="<<m.actionPercent[4]<<" labRepeat="<<m.proofRepeats<<" cycle="<<m.cycleKey<<" proofMode="<<m.proofMode<<" countdown="<<m.countdownSec
                 <<" reloadCancels="<<init.slide.reload<<" timings="<<m.proofTimeScale<<" motionStatus="<<m.slideStatus
                 <<" ownershipMode="<<init.ownershipMode<<" ownershipHud="<<init.ownershipHud
                 <<" ownershipDiff="<<init.ownershipDiff<<" leaseTrace="<<init.leaseTrace
                 <<" cameraEnabled="<<init.cam7.enabled<<" cameraPreset="<<init.cam7.preset
                 <<" cameraStrength="<<init.cam7.percent()<<" cameraCollision="<<init.cam7.collision
                 <<" cameraDetail="<<init.cam7.detail<<" cameraValid="<<init.cam7.valid
                 <<" cameraCaps="<<init.cam7.limitX<<"/"<<init.cam7.limitY<<"/"<<init.cam7.limitZ
                 <<" cameraBootEdge="<<check.cameraEdge()
                 <<" composition="<<init.cam7.composition<<" adsComposition="<<init.cam7.adsComposition
                 <<" charScale="<<init.cam7.charScale<<" aspectAuto="<<init.cam7.aspectAuto
                 <<" adsMin="<<init.cam7.adsMin<<" adsZoom="<<init.cam7.adsZoom
                 <<" adsIn="<<init.cam7.adsIn<<" adsOut="<<init.cam7.adsOut
                 <<" framingGuard="<<init.cam7.framingGuard<<" calibrate="<<init.cam7.calibrate
                 <<" compositionHUD="<<init.cam7.compositionHUD
                 <<" look74="<<init.cam7.look74<<" preventCenter="<<init.cam7.preventCenter
                 <<" bonePreset="<<init.cam7.bonePreset<<" boneMode="<<init.cam7.boneMode
                 <<" bonePercent="<<init.cam7.bonePercent()<<" shotImpulse="<<init.cam7.shotImpulse
                 <<" gunEnable="<<init.cam7.gunEnable<<" gunPreset="<<init.cam7.gunPreset
                 <<" gunOverride="<<init.cam7.gunOverride<<" gunVertical="<<init.cam7.gunVertical
                 <<" gunBack="<<init.cam7.gunBack<<" gunSide="<<init.cam7.gunSide
                 <<" gunRoll="<<init.cam7.gunRoll<<" gunAbsorb="<<init.cam7.gunAbsorb
                 <<" gunReturn="<<init.cam7.gunReturn<<" gunDown="<<init.cam7.gunDown
                 <<" gunTail="<<init.cam7.gunTail<<" gunAds="<<init.cam7.gunAds
                 <<" gunBone="<<init.cam7.gunBone<<" gunReload="<<init.cam7.gunReload
                 <<" gunClass="<<init.cam7.gunClass[0];
        for(int i=1;i<10;++i)std::cout<<"/"<<init.cam7.gunClass[i];
        std::cout
                 <<" sprintBuffer="<<init.reentry.enabled<<" sprintMs="<<init.reentry.bufferMs
                 <<" tacticalMs="<<init.reentry.tacticalMs<<" holdRetry="<<init.reentry.hold
                 <<" rapid="<<init.reentry.rapid<<" afterSlide="<<init.reentry.afterSlide
                 <<" sprintTrace="<<init.reentry.trace<<" sprintHUD="<<init.reentry.hud
                 <<" durations="<<init.slide.entryMs<<"/"<<init.slide.glideMs<<"/"<<init.slide.exitMs
                 <<" overlayPolicy="<<policy<<" eligibleIfRecognized="<<sample.unifiedGraph<<" movementPreset="<<init.speed.preset<<"\n";
        return int(!init.iniFound||init.errors||!check.observed.user.exists());
    }
    auto dir=fs::temp_directory_path()/("wof47-"+std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    auto main=dir/"plugin.ini",mcm=dir/"test.ini";
    const char* ini="[Movement]\nBackend=E2\n[ForwardControl]\nMode=FullWOFForward\n[MovementSpeed]\nEnabled=1\n";
    std::ofstream(main)<<ini<<"Profile=Arcade\nSprint=535\n";
    auto user=[&](const char* text){std::ofstream(mcm)<<"[WOF]\n"<<text<<"\n";};
    // Compare the transaction-local reader against Windows itself, including
    // ambiguous input which must fall back to the key-based API.
    {
        motion_settings::Section<> batch;
        const auto same=[&](const auto& image,const wchar_t* key){
            wchar_t fast[32]{},direct[32]{};
            const bool present=image.read(key,fast);
            const auto count=GetPrivateProfileStringW(L"WOF",key,L"",direct,32,mcm.c_str());
            return present==bool(count)&&!wcscmp(fast,direct);
        };
        user("iCam7GunDown = 23\nquoted=\"46\"\nsingle='7'\nempty=\n"
             "pad =  17  \nzero=0\nlong=12345678901234567890123456789012345");
        batch.load(mcm.c_str(),L"WOF");
        CHECK(batch.indexed);
        for(const auto* key:{L"ICAM7GUNDOWN",L"quoted",L"single",L"empty",L"pad",
                             L"zero",L"long",L"missing"})CHECK(same(batch,key));
        motion_settings::Section<40,8> tiny;
        tiny.load(mcm.c_str(),L"WOF");
        CHECK(!tiny.indexed&&same(tiny,L"zero"));
        user("iCam7GunDown=23\niCAM7GunDown=65");
        batch.load(mcm.c_str(),L"WOF");
        CHECK(same(batch,L"iCam7GunDown"));
        user("iCam7GunDown=99");
        batch.load(mcm.c_str(),L"WOF");
        CHECK(same(batch,L"iCam7GunDown")&&same(batch,L"zero"));
    }
    user("iPreset=1\niSprint=610");
    SettingsManager mg;
    auto a=mg.initial(main.c_str(),mcm.c_str(),false);
    CHECK(!a.errors&&a.speed.preset==3&&a.speed.target[5]==535&&!a.tactical.enabled);
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(a.speed.preset==1&&a.speed.target[5]==470&&a.speed.target[6]==560);
    Settings b;
    auto poll=[&](double now){
        using Change=SettingsManager::Change;
        if(mg.poll(now,a,b)!=Change::none)return -1;
        return int(mg.poll(now+.5,a,b));
    };
    user("iPreset = 3\niSprint=610\niRun=375\nfRight=.75\niDirectionMode=1\nbEnabled=0");
    CHECK(poll(1)==2&&!b.enabled&&b.speed.target[5]==610&&b.speed.target[4]==375&&b.revision==2);
    CHECK(b.speed.direction[R]==.75f&&b.speed.direction[L]==.75f);
    a=b;
    user("iPreset=2\niSprint=610\nbEnabled=1");
    CHECK(poll(2)==2&&b.enabled&&b.speed.target[5]==525&&b.speed.target[2]==160);
    a=b;
    user("iPreset=3\niSprint=610\niDirectionMode=2\nfForward=1.2\niHotkey=67\nbTactical=1\nbAnimation=0");
    CHECK(poll(3)==2&&b.speed.target[5]==610&&b.tactical.enabled&&b.tactical.hotkey==67&&!b.poseMaster);
    for(auto d:b.speed.direction)CHECK(d==1.2f);
    Snapshot s;s.buttons=17;s.sprint=true;
    selectPosePolicy(s,{},b);CHECK(!s.sector.poseAllowed);
    a=b;
    user("iPreset=3\niRun=500\niSprint=310");
    CHECK(poll(4)==1&&a.speed.target[5]==610);
    user("bEnabled=0\niPreset=3\niRun=500\niSprint=310");
    CHECK(poll(5)==2&&!b.enabled&&b.speed.target[5]==610&&b.errors);
    CHECK(!mg.initial(main.c_str(),mcm.c_str(),true).enabled);
    for(const char* bad:{"iSprint=nan","iSprint=inf","iRun=-3","iTactical=350","iDirectionMode=6",
                         "iHotkey=256","fNormalAP=0","fCooldown=-1","iAccelerationMs=10.5"}){
        user(bad);
        auto result=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(result.errors&&!result.tactical.enabled&&result.speed.target[5]==535);
    }
    user("iPreset=0\nfTurnStrength=0\niAccelerationMs=190\niExhaustion=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.speed.preset==0&&a.dynamics.curve.retention[3]==1&&a.recoverAP);
    CHECK(std::abs(a.dynamics.curve.entry-.19f)<1e-6);
    DirectionalPace pace{};
    auto x=Snapshot{};
    x.player=1;x.cell=2;x.camera=8;x.yaw=x.actor=0;x.ground=1;x.run=true;x.ap=60;
    x.buttons=8;x.move=resolve(1,0,0);x.stop=Stop::ok;
    x.speed.ready=true;x.speed.gameplay="ok";x.speed.encumbered=x.speed.injured=0;x.speed.modifier=1;
    x.e4.sync=x.e4.sprinting=x.e4.driven=0;x.forwardMode=ForwardMode::FullWOFForward;
    CHECK(!std::strcmp(MovementSpeedController::classify(x,x,a,pace),"vanillaEngine"));
    x.sprint=true;x.buttons|=16;x.referenceCap=433;
    CHECK(!std::strcmp(MovementSpeedController::classify(x,x,a,pace),"none")&&x.speed.target==433);
    x.referenceCap=nanf32;x.clock.damperReference=360;
    CHECK(!std::strcmp(MovementSpeedController::classify(x,x,a,pace),"none")&&x.speed.target==396);
    ActionPoints points;
    points.locked=true;
    x.ap=10;x.frame=3;x.time=2;x.gameDt=.01f;
    auto old=x;old.ap=9;old.frame=2;old.time=1.99;
    points.update(x,old,{},true,a,true,1.f,[](P,float){return 0.f;},[](P,float){return 0.f;});
    CHECK(!points.locked);
    user("iSlideMode=4\niSlideKey=119\nbSlideTicket=1\nfSlideTime=1.2\nbSlideHip=0\nfSlideCost=23");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.selected()==SlideMode::WOFControlled&&a.slide.hotkey==119&&
        a.slide.ticket&&a.slide.duration==1.2f&&!a.slide.hip&&a.slide.apNormal==23);
    CHECK(!a.slide.reload&&a.slide.audio&&a.slide.audioLog&&a.slide.master==.65f&&
        a.slide.hit==.8f&&a.slide.moving==.75f&&a.slide.gear==.45f&&a.slide.exitGain==.65f);
    CHECK(a.slide.smoothEntry&&a.slide.entryMs==280&&a.slide.anticipationMs==70&&a.slide.entryCurve==2);
    CHECK(a.slide.exitMs==320&&a.slide.glideMs==600&&a.slide.tacGlideMs==1200&&a.slide.tacDuration==1.8f);
    user("iSlideEntryBlendMs=100\niSlideAnticipationMs=100\niSlideEntryCurve=0\n"
         "iSlideGlideMs=300\niTacSlideGlideMs=300\niSlideExitBlendMs=100\n"
         "fSlideTargetMeters=3\nfTacSlideTargetMeters=4");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.entryMs==100&&a.slide.anticipationMs==50&&a.slide.entryCurve==0);
    CHECK(a.slide.duration==.5f&&a.slide.tacDuration==.5f&&a.slide.distance==3&&a.slide.tacDistance==4);
    user("iSlideEntryBlendMs=500\niSlideAnticipationMs=100\niSlideEntryCurve=2\nbSlidePoseSmoothing=0\n"
         "iSlideGlideMs=2000\niTacSlideGlideMs=2000\niSlideExitBlendMs=600\n"
         "fSlideTargetMeters=15\nfTacSlideTargetMeters=18");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.slide.smoothEntry&&a.slide.entryMs==500&&
          a.slide.anticipationMs==100&&a.slide.entryCurve==2);
    CHECK(a.slide.duration==3.1f&&a.slide.tacDuration==3.1f&&a.slide.distance==15&&a.slide.tacDistance==18);
    for(const char* bad:{"iSlideEntryBlendMs=99","iSlideEntryBlendMs=501","iSlideEntryBlendMs=155.5",
                         "iSlideAnticipationMs=-1","iSlideAnticipationMs=101","iSlideEntryCurve=3",
                         "iSlideExitBlendMs=99","iSlideExitBlendMs=601","iSlideGlideMs=199",
                         "iTacSlideGlideMs=2501","iSlideGlideMs=345.5","fSlideTargetMeters=1.9",
                         "fSlideTargetMeters=15.1","fTacSlideTargetMeters=2.9","fTacSlideTargetMeters=20.1",
                         "iSlideEntryCurve=nan","bSlidePoseSmoothing=2"}){
        user(bad);
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(a.errors&&a.slide.smoothEntry&&a.slide.entryMs==280&&
              a.slide.anticipationMs==70&&a.slide.entryCurve==2);
    }
    user("bSlideAudio=0\nbSlideAudioLog=0\nbSlideReload=1\nfSlideMaster=0\n"
         "fSlideHit=1\nfSlideMoving=0.4\nfSlideGear=0.1\nfSlideExit=0.95");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.slide.audio&&!a.slide.audioLog&&a.slide.reload&&a.slide.master==0&&
        a.slide.hit==1&&a.slide.moving==.4f&&a.slide.gear==.1f&&a.slide.exitGain==.95f);
    user("fSlideMaster=nan\nfSlideHit=1.01\nfSlideMoving=-0.01\nbSlideReload=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(a.errors&&!a.slide.reload&&a.slide.master==.65f&&a.slide.hit==.8f&&a.slide.moving==.75f);
    user("iSlideMode=4\nfSlideTime=nan\nfSlideCost=-1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(a.errors&&a.slide.selected()==SlideMode::NativeZK);
    std::ofstream(main)<<ini<<"[WOF]\niSlideEntryBlendMs=210\niSlideAnticipationMs=0\niSlideEntryCurve=2\n";
    a=mg.initial(main.c_str(),mcm.c_str(),false);
    CHECK(!a.errors&&a.slide.entryMs==210&&a.slide.anticipationMs==0&&a.slide.entryCurve==2);
    CHECK(a.slide.duration==1.48f&&a.slide.tacDuration==1.73f);
    std::ofstream(main)<<ini<<"[WOF]\niSlideGlideMs=950\niTacSlideGlideMs=1200\n"
        "fSlideTargetMeters=7.5\nfTacSlideTargetMeters=9.0\n";
    user("iSlideMode=4\niSlideKey=67\nbSlideReload=0\nfSlideTime=1\nfSlideDistance=5.5\n"
         "fTacSlideTime=1.2\nfTacSlideDistance=7.5");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.selected()==SlideMode::WOFControlled&&a.slide.hotkey==67&&!a.slide.reload);
    CHECK(a.slide.duration==1.55f&&a.slide.tacDuration==1.8f&&a.slide.distance==7.5f&&a.slide.tacDistance==9.f);
    user("iSlideEntryBlendMs=50\nfSlideTime=1.1\niSlideKey=67");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.entryMs==100&&a.slide.duration==1.1f&&a.slide.hotkey==67);
    user("iSlideEntryBlendMs=50\nfSlideTime=1.1\niSlideGlideMs=950");
    CHECK(mg.initial(main.c_str(),mcm.c_str(),true).errors);
    user("fSlideTime=1.1\nfSlideDistance=6.4\nfTacSlideTime=.5\nfTacSlideDistance=2");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.glideMs==500&&a.slide.tacGlideMs==300&&a.slide.duration==1.1f&&
        a.slide.tacDuration==.9f&&a.slide.distance==6.4f&&a.slide.tacDistance==4);
    user("iSlideGlideMs=1100\nfSlideTime=nan\nfSlideDistance=5\nfSlideTargetMeters=8");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.duration==1.7f&&a.slide.distance==8);

    // Legacy profile, sparse menu, no MCM and the INI-only safety lock.
    auto plugin=[&](const char* text){std::ofstream(main)<<ini<<"[ProceduralMotion]\n"<<text<<"\n";};
    plugin("Enabled=1\nProbeJoint=18\nSlideInertialization=0\nBodyHalfLifeMs=60\nUseInstanceWeight=0");
    user("iPreset=3\niSprint=550\nbDirectBoneWrite=1\nbSingleTest=1\nbDirectBoneAllowed=1\n"
         "DirectBoneAllowed=1\n[ProceduralMotion]\nDirectBoneAllowed=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.enabled&&a.procedural.probeJoint==18&&a.procedural.boneJoint==3);
    CHECK(!a.procedural.directBoneAllowed&&!a.procedural.directBoneWrite&&!a.procedural.singleTest);
    CHECK(!a.procedural.advanced&&!a.slide.inertial&&!a.procedural.mass&&a.procedural.bodyHalfMs==60);
    CHECK(a.speed.preset==3&&a.speed.target[5]==550&&a.procedural.bodyPreset==1);
    plugin("DirectBoneAllowed=0\nDirectBoneWrite=1\nSingleTest=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.procedural.directBoneAllowed&&!a.procedural.directBoneWrite&&!a.procedural.singleTest);
    plugin("DirectBoneAllowed=1\nDirectBoneWrite=0\nSingleTest=1\nBoneJoint=8\nBoneAxis=2\n"
           "BoneDegrees=-10\nBodyPreset=0\nBodyStrength=0.8\nHeadStabilization=0\n"
           "ADSStrength=.06\nSlideStrength=.5\nRecoveryStrength=1.65");
    a=mg.initial(main.c_str(),mcm.c_str(),false);
    CHECK(!a.errors&&a.procedural.directBoneAllowed&&!a.procedural.directBoneWrite&&!a.procedural.singleTest);
    CHECK(!a.procedural.enabled&&a.procedural.boneAxis==2&&a.procedural.boneJoint==8);
    CHECK(a.procedural.boneDegrees==-10&&a.procedural.bodyPreset==0&&a.procedural.bodyStrength==.8f);
    CHECK(!a.procedural.headStabilization&&a.procedural.adsStrength==.06f&&
        a.procedural.slideStrength==.5f&&a.procedural.recoveryStrength==1.65f);

    plugin("DirectBoneAllowed=1\nSlideInertialization=1");
    user("iPreset=1\nbProceduralMotion=1\niBodyPreset=4\nfBodyStrength=1.5\nbAdvancedInertialization=0\n"
         "bAccelerationLean=0\nbDecelerationLean=0\nbDirectionalLean=0\nbTurnInertia=0\nbShoulderInertia=0\n"
         "bWeaponWeight=0\nbHeadStabilization=0\nfADSMotionStrength=0\nfSlideTransitionStrength=1.5\n"
         "fRecoveryStrength=.25\nbMotionDiagnostics=1\nbDirectBoneWrite=1\nbSingleTest=0\n"
         "iBoneTarget=4\niBoneAxis=1\nfBoneDegrees=10");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    const auto motion=a.procedural;
    CHECK(!a.errors&&motion.directBoneAllowed&&motion.directBoneWrite&&!motion.singleTest&&!motion.emergency);
    CHECK(motion.enabled&&motion.diagnostics&&motion.bodyPreset==4&&motion.bodyStrength==1.5f);
    CHECK(motion.boneJoint==7&&motion.boneAxis==1&&motion.boneDegrees==10);
    CHECK(!a.slide.inertial&&!motion.advanced&&!motion.acceleration&&!motion.braking&&!motion.lateral);
    CHECK(!motion.turning&&!motion.shoulder&&!motion.mass&&!motion.headStabilization);
    CHECK(motion.adsStrength==0&&motion.slideStrength==1.5f&&motion.recoveryStrength==.25f);
    CHECK(a.speed.preset==1&&a.speed.target[5]==470);
    // Invalid edits still disarm live writes without replacing the old speed bank.
    user("bMotionEmergency=1\nbDirectBoneWrite=1\nbSingleTest=1\niSprint=nan\niPreset=0");
    CHECK(poll(20)==2&&b.errors&&b.procedural.emergency&&!b.procedural.directBoneWrite&&
          !b.procedural.singleTest&&!b.procedural.graphWrite&&b.speed.preset==1);
    a=b;
    user("bMotionEmergency=0\nbDirectBoneWrite=0\nbSingleTest=0\n");
    CHECK(poll(21)==2&&!b.errors&&!b.procedural.emergency&&!b.procedural.directBoneWrite&&
          !b.procedural.singleTest);

    const int expected[]{3,4,2,6,7,8};
    for(int index=0;index<6;++index){
        const auto text="iBoneTarget="+std::to_string(index)+"\niBodyPreset="+std::to_string(index%5)+
                        "\niBoneAxis="+std::to_string(index%3)+"\nbSingleTest=1";
        user(text.c_str());
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(!a.errors&&a.procedural.boneJoint==expected[index]&&a.procedural.boneAxis==index%3);
        CHECK(!a.procedural.singleTest&&a.procedural.bodyPreset==index%5);
        user((text+"\nbMotionTrial=1\niTrialSerial=1").c_str());
        CHECK(poll(22+index)==2&&b.procedural.singleTest&&!b.procedural.enabled&&!b.procedural.directBoneWrite);
        CHECK(b.procedural.boneJoint==expected[index]&&b.procedural.boneAxis==index%3);
    }
    for(const char* bad:{"bProceduralMotion=2","iBodyPreset=5","fBodyStrength=1.51","iBoneTarget=-1",
                         "iBoneTarget=6","iBoneTarget=1.1","iBoneAxis=3","fBoneDegrees=-11",
                         "fBoneDegrees=10.2","fBoneDegrees=inf","fADSMotionStrength=nan",
                         "fRecoveryStrength=0","fRecoveryStrength=2.1","fSlideTransitionStrength=-.1",
                         "bMotionEmergency=2","bAdvancedInertialization=1.5"}){
        user((std::string("bSingleTest=1\nbDirectBoneWrite=1\n")+bad).c_str());
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(a.errors&&!a.procedural.singleTest&&!a.procedural.directBoneWrite);
    }
    plugin("DirectBoneAllowed=1\nDirectBoneWrite=1\nSingleTest=1\nBoneJoint=5");
    a=mg.initial(main.c_str(),mcm.c_str(),false);
    CHECK(a.errors&&a.procedural.boneJoint==3&&!a.procedural.singleTest&&!a.procedural.directBoneWrite);
    plugin("DirectBoneAllowed=1\nGraphWrite=1\nEmergencyDisable=1");
    user("bMotionEmergency=0\nbSingleTest=1\nbDirectBoneWrite=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.emergency&&!a.procedural.graphWrite&&
          !a.procedural.directBoneWrite&&!a.procedural.singleTest);
    // E6.2 unifies body and graph activation. A stale E5h trial selecting
    // the neck cannot seize a body frame or auto-start an experiment.
    auto modern=[&](bool grant=true){
        std::ofstream(main)<<ini<<"[ProceduralMotion]\nDirectBoneAllowed="<<int(grant)
            <<"\n[WOF]\niMotionMode=2\niMotionStage=0\niSlidePreset=2\n";
    };
    modern();
    user("bProceduralMotion=1\niBodyPreset=3\nbDirectBoneWrite=0\nbSingleTest=1\niBoneTarget=5\n"
         "iBoneAxis=2\niSlideKey=67\niSlideMode=4\niPreset=1\nfSlideTargetMeters=6.8");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.enabled&&a.procedural.directBoneWrite&&!a.procedural.singleTest);
    CHECK(a.procedural.bodyPreset==2&&a.procedural.stage==0&&a.procedural.boneAxis==0&&a.procedural.boneJoint==3);
    CHECK(a.speed.preset==1&&a.slide.preset==4&&a.slide.distance==6.8f&&a.slide.mode==4&&a.slide.hotkey==67);
    user("bMotionTrial=1\niTrialSerial=9\nbMotionPaused=1\niBoneTarget=5\niBoneAxis=2");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.procedural.singleTest&&a.procedural.trialSerial==9&&a.procedural.directBoneWrite);
    user("bMotionTrial=1\niTrialSerial=10\niBoneTarget=5\niBoneAxis=2");
    CHECK(poll(30)==2&&!b.errors&&b.procedural.singleTest&&!b.procedural.enabled&&!b.procedural.directBoneWrite);
    CHECK(b.procedural.boneJoint==8&&b.procedural.boneAxis==2&&!b.procedural.paused);
    a=b;
    user("bMotionTrial=1\niTrialSerial=10\niBoneTarget=5\niBoneAxis=2\nbMotionPaused=1");
    CHECK(poll(31)==2&&b.procedural.singleTest&&b.procedural.paused);
    a=b;
    user("bMotionTrial=1\niTrialSerial=11\niBoneTarget=1\niBoneAxis=2\nbMotionPaused=0");
    CHECK(poll(32)==2&&b.procedural.singleTest&&!b.procedural.paused&&b.procedural.trialSerial==11);
    CHECK(b.procedural.boneJoint==4);
    a=b;
    user("bMotionTrial=0\niTrialSerial=11\niMotionMode=4\niMotionStage=4\nbMotionTransitions=0\n"
         "bMotionStatus=1\nfLeftClavicleGain=0.7\niRightClavicleHalfMs=110\niPelvisHalfMs=50");
    CHECK(poll(33)==2&&!b.errors&&b.procedural.enabled&&!b.procedural.singleTest&&b.procedural.directBoneWrite);
    CHECK(b.procedural.bodyPreset==4&&b.procedural.stage==4&&b.procedural.statusSignal&&!b.procedural.transitions);
    CHECK(b.procedural.jointStrength[3]==.7f&&b.procedural.jointHalfMs[4]==110&&b.procedural.jointHalfMs[2]==50);
    a=b;
    user("bMotionTrial=0\niTrialSerial=11\niMotionMode=4\niMotionStage=4\nbMotionTransitions=0\n"
         "bMotionStatus = 0\nfLeftClavicleGain=0.7\niRightClavicleHalfMs=110\niPelvisHalfMs=50");
    CHECK(poll(34)==3&&!b.procedural.statusSignal&&b.revision==a.revision);
    a=b;
    user("bMotionTrial=0\niTrialSerial=11\niMotionMode=4\niMotionStage=4\nbMotionTransitions=0\n"
         "bMotionStatus = 1\nfLeftClavicleGain=0.75\niRightClavicleHalfMs=110\niPelvisHalfMs=50");
    CHECK(poll(35)==2&&b.procedural.statusSignal&&b.procedural.jointStrength[3]==.75f&&b.revision==a.revision+1);
    a=b;
    user("bMotionEmergency=1\niMotionMode=2\nbMotionTrial=1\niTrialSerial=12");
    CHECK(poll(36)==2&&b.procedural.emergency&&!b.procedural.directBoneWrite&&!b.procedural.singleTest);
    modern(false);
    user("iMotionMode=3\nbMotionTrial=1\niTrialSerial=6\nbDirectBoneAllowed=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.procedural.directBoneAllowed&&!a.procedural.directBoneWrite&&!a.procedural.singleTest);
    modern();
    user("iMotionMode=0\nbDirectBoneWrite=1\nbSingleTest=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.procedural.enabled&&!a.procedural.singleTest&&!a.procedural.directBoneWrite);
    for(const char* bad:{"iSprintControl=2","iProofKey=5","fProofGain=nan","iBodyKey64=5","fTorsoLimit=5.46","fReloadRetain=-1","fFireRetain=.26","fStartGain=2","fPhaseGain=9","iCalibratedStage=5","iJointSet=-1","iJointSet=7","iBodyMode63=17","iLabGlobal=501","fLabDamping=0.1","iLabLeft=-1","iGainStop=700","iCountdown65=0","iProofMode65=6","iProofJoint65=6","iCycleKey65=6","iEmergencyKey65=6","iProofAxis65=3","fProofTiming65=nan","fRearRun=0.49","iRearMode=3","iSlideSteering=3","bXYZCalibration=2","iMotionMode=5","iMotionStage=-1","iSpine1HalfMs=151","fNeckGain=nan",
        "bMotionTrial=2","iTrialSerial=-1","bMotionStatus=2","iSlideBrake=201","iSlideAPScale=-1",
        "iSlidePreset=5","iSlideGlideMs=2001","iTacSlideGlideMs=199","bSlideAutoTime=9"}){
        user(bad);
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(a.errors&&!a.procedural.singleTest&&!a.procedural.directBoneWrite);
    }
    user("iBodyMode63=5\niCalibratedStage=4\niProofJoint65=5\niProofMode65=2\niProofAxis65=1\niCountdown65=3\nfProofTiming65=1.25\niSlidePreset=3\nbSingleTest=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.bodyPreset==5&&a.procedural.proofJoint==6&&a.procedural.proofMode==2);
    CHECK(a.procedural.proofAxis==1&&a.procedural.proofTimeScale==1.25f&&!a.procedural.singleTest);
    CHECK(!mg.storeShowcase(4)&&!mg.storeShowcase(8));
    for(int gain:{6,7,5,7}){
        CHECK(mg.storeShowcase(gain));
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(!a.errors&&a.procedural.bodyPreset==gain&&a.slide.preset==3&&a.slide.distance==10);
    }
    for(int i=8;i<=16;i++){
        std::string text="iBodyMode63="+std::to_string(i)+"\niProofKey=0\niBodyKey64=0\niLabCommand=1\niDemoSerial=3\n"
            "iProofMode65=3\niLabRepeats=5\nbLabObserve=1\niLabGlobal=475\niLabNeck=125\niGainADS=0\niLabCycleSec=45";
        user(text.c_str());
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        const auto& o=a.procedural;
        CHECK(!a.errors&&o.bodyPreset==i&&o.proofMode==3&&!o.showcaseTrial&&o.labCommand==1&&o.proofRepeats==5);
        CHECK(o.observeCamera&&o.globalPercent==475&&o.jointPercent[3]==125&&o.actionPercent[11]==0&&o.cycleSeconds==45);
    }
    user("iBodyMode63=1");
    CHECK(!mg.storeShowcase(6));
    for(int style=0;style<5;++style){
        user(("iSlidePreset="+std::to_string(style)+"\niPreset=1\nfSlideTargetMeters=2\nfTacSlideTargetMeters=20\n"
              "iSlideAPScale=150\niSlideBrake=50\niSlideGlideMs=200\niTacSlideGlideMs=2500\nbSlideScaleSprint=0\n"
              "bSlideScaleTactical=0\nbSlideIndependentLook=0").c_str());
        a=mg.initial(main.c_str(),mcm.c_str(),true);
        CHECK(!a.errors&&a.speed.preset==1&&a.slide.preset==style&&a.slide.apScale==1.5f);
        CHECK(!a.slide.scaleSprint&&!a.slide.scaleTactical&&!a.slide.independentLook);
        constexpr float dist[]{3.5f,5.f,7.5f,10.f,2.f},tac[]{4.5f,6.5f,9.f,12.f,20.f};
        CHECK(a.slide.distance==dist[style]&&a.slide.tacDistance==tac[style]);
        if(style==4)CHECK(a.slide.brake==.5f&&a.slide.glideMs==200&&a.slide.tacGlideMs==2500);
    }
    user("iSlidePreset=3\nbSlideAutoTime=1\niSlideAPScale=0\nfSlideInitial=350\niPreset=1");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.slide.autoTime&&a.slide.apScale==0&&a.slide.duration==a.slide.spanMs(false,470)/1000.f);
    auto calibrated=[&](bool batch){
        std::ofstream(main)<<ini<<"[ProceduralMotion]\nDirectBoneAllowed=1\nBatchAllowed="<<int(batch)
            <<"\n[WOF]\niMotionMode=2\niCalibratedStage=1\niJointSet=0\nbXYZCalibration=1\n";
    };
    calibrated(true);
    user("iMotionStage=0\nbSingleTest=1\niSlidePreset=3\nbSlideReload=0");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.stage==1&&a.procedural.xyzCalibration&&a.procedural.directBoneWrite&&
          !a.procedural.singleTest&&a.slide.distance==10&&a.slide.spanMs(false,525)==2080&&!a.slide.reload);
    user("iCalibratedStage=2\niJointSet=1\nbXYZCalibration=0\niSlidePreset=3");
    CHECK(poll(60)==2&&b.procedural.stage==2&&b.procedural.jointSet==1&&!b.procedural.xyzCalibration);
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(a.procedural.stage==2&&a.procedural.jointSet==1&&a.slide.distance==10);
    calibrated(false);
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.stage==0&&a.procedural.jointSet==0&&a.procedural.directBoneWrite);
    auto package63=[&](bool full){
        std::ofstream(main)<<ini<<"[ProceduralMotion]\nDirectBoneAllowed=1\nBatchAllowed=1\nFullBody="<<full
          <<"\nMaxStage="<<(full?4:1)<<"\n[WOF]\niBodyMode63="<<(full?3:2)
          <<"\niCalibratedStage=4\niRearMode=1\niSlideSteering=0\n";
    };
    package63(true);
    user("iMotionMode=2\niMotionStage=0\niSlidePreset=3\nbSlideSteer=1\niDemoSerial=17");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.fullBody&&a.procedural.stage==4&&a.procedural.bodyPreset==3&&
          !a.procedural.showcaseTrial&&a.slide.steeringMode==0&&a.slide.distance==10&&a.speed.rearMode==1);
    user("iBodyMode63=5\niJointSet=6\niRearMode=2\niSlideSteering=1\nfRearRun=.60\nbBodyHUD=1\n"
         "bMotionDetail=1\niDemoSerial=18\niBodyKey64=2\niProofKey=3\niSprintControl=1\niBoneAxis=2\nfProofGain=0.75\nfStopGain=1.15\nfTorsoLimit=4.70");
    CHECK(poll(70)==2&&b.procedural.showcaseTrial&&b.procedural.bodyPreset==5&&b.procedural.jointSet==6&&
          b.speed.rearMode==2&&b.slide.steeringMode==1&&b.speed.rearRun==.6f&&b.procedural.bodyHud&&b.procedural.detail);
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.procedural.showcaseTrial&&a.procedural.bodyPreset==5);
    CHECK(a.unifiedGraph&&a.procedural.proofKey==3&&a.procedural.boneAxis==2);
    CHECK(a.procedural.bodyKey==2&&a.procedural.stopGain==1.15f&&a.procedural.proofStrength==.75f&&
          a.procedural.torsoDegrees==4.7f&&a.procedural.startGain==1.f);
    user("iBodyMode63=16\niLabGlobal=430\niLabApplied=430\nbLabCustom=0\niLabNeck=115\nbWeaponWeight=0");
    CHECK(poll(72)==2&&b.procedural.bodyPreset==16&&b.procedural.globalPercent==430&&!b.procedural.labCustom);
    CHECK(!b.procedural.mass&&b.procedural.jointPercent[3]==115);
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&a.procedural.bodyPreset==16&&a.procedural.globalPercent==430&&a.procedural.enabled);
    user("iBodyMode63=4\nbLabCustom=1\nbLabLive=0\niLabGlobal=440\niLabApplied=430");
    CHECK(poll(74)==2&&b.procedural.bodyPreset==4&&b.procedural.labCustom&&b.procedural.globalPercent==430);
    CHECK(!mg.emergencyEdge(80.));
    user("bMotionEmergency=1");
    CHECK(mg.emergencyEdge(81.)&&!mg.emergencyEdge(82.));
    user("bMotionEmergency=0\nbBodyHUD=1");
    CHECK(!mg.emergencyEdge(83.));
    package63(false);
    user("iCalibratedStage=4\nbFullBody=1\niMotionMode=3\niDemoSerial=19");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.procedural.fullBody&&a.procedural.stage==1&&a.procedural.bodyPreset==2);
    // Legacy profile without the new section retains its motion presets.
    package63(true);
    user("iBodyMode63=16\niLabApplied=430\niLabGlobal=430");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(a.ownershipMode==3&&!a.ownershipHud&&a.ownershipDiff&&a.leaseTrace);
    CHECK(a.reentry.enabled&&a.reentry.bufferMs==200&&a.reentry.tacticalMs==200&&a.reentry.hold&&
          a.reentry.rapid&&a.reentry.afterSlide&&a.reentry.trace&&!a.reentry.hud);
    CHECK(!mg.ownershipEdge(100.));
    for(int i=0;i<=3;++i){
        std::string row="iBodyMode63=16\niOwnershipMode="+std::to_string(i)+
            "\nbOwnershipHUD=1\nbOwnershipDiff=0\nbLeaseTrace=0";
        user(row.c_str());
        CHECK(poll(101+i)==2&&!b.errors&&b.ownershipMode==i&&b.ownershipHud&&
              !b.ownershipDiff&&!b.leaseTrace&&b.procedural.bodyPreset==16);
        a=b;
    }
    // Oversized profiles skip the status shortcut but must never re-issue
    // a recovery persisted by an earlier game process.
    std::string longProfile="iOwnershipCommand=15\n";
    for(int i=0;longProfile.size()<=SettingsManager::Profile::capacity;++i)longProfile+="Extra"+std::to_string(i)+"=abc\n";
    user(longProfile.c_str());
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!mg.appliedProfile.valid&&!mg.ownershipEdge(109.));
    user("iOwnershipCommand = 999995");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!mg.ownershipEdge(110.)); // Persisted emergency must never replay.
    for(int i=1;i<=5;++i){
        const auto text="iOwnershipCommand = "+std::to_string(i);
        user(text.c_str());
        CHECK(!mg.emergencyEdge(110.+i));
        CHECK(mg.ownershipEdge(110.+i)==i&&!mg.ownershipEdge(110.+i));
        CHECK(poll(110.+i)==0); // A command by itself cannot reset gait.
    }
    user("iOwnershipCommand=15\nbMotionEmergency=1");
    CHECK(mg.ownershipEdge(116.)==5&&mg.emergencyEdge(116.));
    CHECK(!mg.ownershipEdge(117.)&&!mg.emergencyEdge(117.));
    user("iOwnershipCommand=15\nbMotionEmergency=0\niOwnershipMode=2");
    CHECK(!mg.ownershipEdge(118.)&&poll(118.)==2&&b.ownershipMode==2);
    a=b;
    user("iOwnershipCommand=21\niOwnershipMode=4");
    CHECK(poll(119.)==2&&b.errors);
    for(const wchar_t* bad:{L"5xyz",L" -5",L"1000001",L"51.5",L"7",L""}){
        CHECK(SettingsManager::commandValue(bad)==-1);
    }
    // A sparse profile can override the regular and tactical windows independently.
    user("iBodyMode63=16\niSprintBufferMs=0\niTacticalBufferMs=500\nbSprintBuffer=0\n"
         "bSprintHoldRetry=0\nbSprintRapid=0\nbSprintAfterSlide=0\nbSprintTrace=0\nbSprintHUD=1");
    CHECK(poll(120.)==2&&!b.errors&&!b.reentry.enabled&&!b.reentry.bufferMs&&b.reentry.tacticalMs==500&&
          !b.reentry.hold&&!b.reentry.rapid&&!b.reentry.afterSlide&&!b.reentry.trace&&b.reentry.hud);
    CHECK(b.procedural.bodyPreset==16);
    a=b;
    user("iBodyMode63=16\niSprintBufferMs=130\nbSlideResume=0");
    CHECK(poll(121.)==2&&!b.errors&&b.reentry.enabled&&b.reentry.bufferMs==130&&b.reentry.tacticalMs==200&&
          b.reentry.afterSlide&&!b.slide.resume&&b.reentry.hold&&b.reentry.rapid&&!b.reentry.hud);
    a=b;
    for(const auto* bad:{"iSprintBufferMs=510","iTacticalBufferMs=-10","iSprintBufferMs=195",
                        "bSprintHoldRetry=2","bSprintAfterSlide=0.1","iTacticalBufferMs=nan"}){
        user(bad);
        Settings draft{};
        SettingsManager::overlay(draft,main.c_str(),mcm.c_str());
        CHECK(draft.errors);
    }
    user("iBodyMode63=16\niSprintBufferMs=130\nbSlideResume=0\niCam7Preset=6\niCam7Custom=325");
    CHECK(mg.cameraPoll(123.,a.cam7)&&a.cam7.percent()==325);
    CHECK(poll(124.)==0); // camera only, no movement restart
    user("bCam7Enable=0");
    CHECK(mg.cameraPoll(125.,a.cam7)&&a.cam7.percent()==0);
    user("iCam7Preset=11"); // first invalid bank after the E7.4 strength extension
    camera7::Options defaults;
    CHECK(mg.cameraPoll(126.,defaults)&&defaults.percent()==0);
    // Camera controls are independent. Even an invalid camera profile cannot
    // invalidate the current movement grant or disarm Stage E.
    user("iBodyMode63=16\niCam7Command = 999995\niCam7Preset=5\niCam7Accel=205");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!a.errors&&!a.cam7.valid&&a.cam7.percent()==0&&a.procedural.bodyPreset==16);
    CHECK(!mg.cameraPoll(127.,a.cam7)&&!mg.cameraEdge());
    user("iBodyMode63=16\niCam7Command=1\niCam7Preset=5\niCam7Accel=95\niCam7Rise=90\n"
         "iCam7WeightInfluence=75\niCam7LimitX=25\niCam7LimitY=20\niCam7LimitZ=0");
    CHECK(mg.cameraPoll(128.,a.cam7)&&mg.cameraEdge()==1&&!mg.cameraEdge());
    CHECK(a.cam7.percent()==300&&a.cam7.valid&&a.cam7.accel==95&&a.cam7.rise==90&&
          a.cam7.weightInfluence==75&&a.cam7.limitX==25&&a.cam7.limitY==20&&a.cam7.limitZ==0);
    CHECK(!poll(128.)&&!mg.ownershipEdge(128.));
    user("iBodyMode63=16\niCam7Command=14");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!mg.cameraPoll(129.,a.cam7)&&!mg.cameraEdge()); // no replay at startup
    CHECK(a.cam7.percent()==500&&a.cam7.limitX==118&&a.cam7.limitY==112&&a.cam7.limitZ==52);
    for(int i=1;i<=5;++i){
        const std::string next="iBodyMode63=16\niCam7Command="+std::to_string(10+11*i);
        user(next.c_str());
        CHECK(!mg.cameraPoll(130.+i,a.cam7)); // command-only changes leave camera options intact
        CHECK(mg.cameraEdge()==i&&!mg.cameraEdge()&&!mg.ownershipEdge(130.+i));
        CHECK(!poll(130.+i)); // preserves sprint buffer and movement revision
    }
    user("iBodyMode63=16\niCam7Command=74");
    CHECK(!mg.cameraPoll(136.,a.cam7));
    mg.resetCameraEdge();
    CHECK(!mg.cameraEdge()&&!mg.cameraPoll(137.,a.cam7)&&!mg.cameraEdge());
    user("iBodyMode63=16\niCam7Command=74\nbReset16=1\nbReset15=1");
    CHECK(!mg.cameraPoll(138.,a.cam7)&&!mg.cameraEdge()&&!poll(138.));
    user("iBodyMode63=16\niCam7Command=85\nbCam7Enable=0\niOwnershipCommand=12");
    CHECK(mg.cameraPoll(139.,a.cam7)&&!a.cam7.percent()&&mg.cameraEdge()==5&&mg.ownershipEdge(139.)==2);
    CHECK(!poll(139.));
    user("iBodyMode63=16\niCam7Command=93x\niCam7LimitX=151");
    CHECK(mg.cameraPoll(140.,a.cam7)&&!a.cam7.valid&&!a.cam7.percent()&&!mg.cameraEdge());
    CHECK(!poll(140.)&&!a.errors);
    user("iBodyMode63=16\niCam7Command=94\niCam7Preset=4");
    user("iBodyMode63=16\niCam7Command=105\niCam7Preset=4"); // last MCM request wins
    CHECK(mg.cameraPoll(141.,a.cam7)&&a.cam7.valid&&a.cam7.percent()==200&&mg.cameraEdge()==5&&!mg.cameraEdge());
    CHECK(!mg.cameraPoll(141.5,a.cam7)&&!mg.cameraEdge());
    // Camera action 6 is scoped to the comparison sweep. Other resources
    // must keep their original five commands and independent edge counters.
    CHECK(SettingsManager::commandValue(L"6")==-1);
    user("iBodyMode63=16\niCam7Command=116\niCam7Preset=6\niCam7Custom=1000\n"
         "iCam7Shoulder=2\niCam7ShoulderKey=5\niCam7Model=2\nbCam7FOV=1\niCam7FOVSprint=62\n"
         "iCam7GainGeneral=25\niCam7GainRifle=50\niCam7GainHeavy=150");
    CHECK(mg.cameraPoll(142.,a.cam7)&&mg.cameraEdge()==6&&!mg.cameraEdge()&&!mg.ownershipEdge(142.));
    CHECK(a.cam7.percent()==1000&&a.cam7.shoulder==2&&a.cam7.shoulderVK()=='O'&&
          a.cam7.model==2&&a.cam7.fov&&a.cam7.fovSprint==62&&!a.cam7.adsProfile);
    CHECK(a.cam7.classGain(0)==.25&&a.cam7.classGain(3)==.50&&a.cam7.classGain(4)==1.&&
          a.cam7.classGain(7)==1.50&&a.cam7.classGain(91)==.25);
    CHECK(!poll(142.));
    user("iBodyMode63=16\nbReset17=1\nbReset18=1\niCam7Command=116\nbCam7Legacy=1");
    CHECK(mg.cameraPoll(143.,a.cam7)&&a.cam7.legacy&&a.cam7.percent()==300&&!a.cam7.fov);
    CHECK(!mg.cameraEdge()&&!poll(143.)&&a.procedural.bodyPreset==16);
    user("iBodyMode63=16\niCam7Preset=0\nbCam7Legacy=1\niCam7ShoulderKey=11\nbCam7ADSProfile=1");
    CHECK(mg.cameraPoll(144.,a.cam7)&&a.cam7.percent()==0&&a.cam7.adsProfile&&a.cam7.shoulderVK()==0x69);
    // A previously installed E7.2 profile may carry a comparison sequence
    // and the old unscoped-aim toggle. Neither selects a new ADS preset.
    CHECK(a.cam7.adsComposition==2);
    user("iBodyMode63=16\niCam7Command=127\niCam7Preset=7\nbCam7ADSProfile=0");
    a=mg.initial(main.c_str(),mcm.c_str(),true);
    CHECK(!mg.cameraPoll(145.,a.cam7)&&!mg.cameraEdge());
    CHECK(a.cam7.percent()==500&&a.cam7.composition==8&&a.cam7.adsComposition==2&&
          a.cam7.charScale==100&&a.cam7.aspectAuto&&a.cam7.framingGuard&&
          a.cam7.adsMin==100&&a.cam7.adsZoom==100&&a.cam7.adsIn==180&&a.cam7.adsOut==240&&
          !a.cam7.calibrate&&a.cam7.correctHead&&a.cam7.correctShoulder&&
          a.cam7.correctionMs==350&&a.cam7.correctionMax==6&&a.cam7.deadzone==2&&!a.cam7.compositionHUD);
    user("iBodyMode63=16\niCam7Command=137\niCam7Preset=7\niCam7Composition=7\niCam7ADSComposition=3\n"
         "iCam7CharScale=125\nbCam7AspectAuto=0\niCam7ADSMin=220\niCam7ADSZoom=80\niCam7ADSIn=50\niCam7ADSOut=600\n"
         "bCam7Calibrate=1\nbCam7FramingGuard=0\nbCam7CorrectHead=0\nbCam7CorrectShoulder=0\n"
         "iCam7CorrectionMax=20\niCam7CorrectionMs=900\niCam7Deadzone=10\nbCam7CompositionHUD=1");
    CHECK(mg.cameraPoll(146.,a.cam7)&&mg.cameraEdge()==7&&!mg.cameraEdge()&&!mg.ownershipEdge(146.)&&!poll(146.));
    CHECK(a.cam7.percent()==500&&a.cam7.composition==7&&a.cam7.adsComposition==3&&
          a.cam7.charScale==125&&!a.cam7.aspectAuto&&!a.cam7.framingGuard&&
          a.cam7.adsMin==220&&a.cam7.adsZoom==80&&a.cam7.adsIn==50&&a.cam7.adsOut==600&&
          a.cam7.calibrate&&!a.cam7.correctHead&&!a.cam7.correctShoulder&&
          a.cam7.correctionMs==900&&a.cam7.correctionMax==20&&a.cam7.deadzone==10&&a.cam7.compositionHUD);
    user("iBodyMode63=16\niCam7Command=137\niCam7Preset=7\nbReset19=1\nbReset20=1\nbReset21=1");
    CHECK(mg.cameraPoll(147.,a.cam7)&&a.cam7==camera7::Options{}&&!mg.cameraEdge()&&!poll(147.));
    user("iBodyMode63=16\niCam7Command=137\niCam7Preset=7\nbReset19=0\nbReset20=0\nbReset21=0");
    CHECK(!mg.cameraPoll(148.,a.cam7)&&!mg.cameraEdge()&&!poll(148.));
    CHECK(!a.errors&&a.procedural.bodyPreset==16&&SettingsManager::commandValue(L"7")==-1);
    user("iBodyMode63=16\niCam7Command=148");
    CHECK(!mg.cameraPoll(149.,a.cam7)&&!mg.cameraEdge());
    user("iBodyMode63=16\niCam7Composition=2\niCam7ADSComposition=1");
    CHECK(mg.cameraPoll(150.,a.cam7)&&a.cam7.composition==2&&a.cam7.adsComposition==1&&!mg.cameraEdge());
    user("iBodyMode63=16\niCam7Composition=8\niCam7ADSComposition=2");
    CHECK(mg.cameraPoll(151.,a.cam7)&&a.cam7.composition==8&&a.cam7.adsComposition==2&&
          a.cam7.valid&&a.cam7.percent()==500&&!mg.cameraEdge());
    CHECK(a.cam7.cameraOn()&&a.cam7.dynamicsOn()&&a.cam7.look74==0&&a.cam7.preventCenter&&
          a.cam7.bonePercent()==0&&a.cam7.boneMode==3&&a.cam7.shotImpulse==100);
    CHECK(a.cam7.gunOn()&&a.cam7.gunPreset==5&&!a.cam7.gunOverride&&a.cam7.gunAds==80&&
          a.cam7.gunBone==20&&!a.cam7.gunDown);
    for(auto gain:a.cam7.gunClass)CHECK(gain==100);
    user("iBodyMode63=16\niCam7Preset=8\niCam7Look74=7\niCam7MassTurn=185\niCam7MassRecovery=125\n"
         "iCam7ADSMicro=25\niCam7ShotImpulse=135\niCam7BonePreset=4\niCam7BoneMode=2\n"
         "iCam7BonePosRight=155\niCam7BoneRotSpine2=55\niCam7BoneFilter=95\niCam7BoneLimit=65");
    CHECK(mg.cameraPoll(152.,a.cam7)&&!mg.cameraEdge()&&!poll(152.));
    CHECK(a.cam7.cameraOn()&&a.cam7.percent()==750&&a.cam7.look74==7&&a.cam7.massTurn==185&&
          a.cam7.massRecovery==125&&a.cam7.adsMicro==25&&a.cam7.shotImpulse==135&&
          !a.cam7.dynamicsOn()&&a.cam7.bonePercent()==35&&a.cam7.bonePosition[5]==155&&
          a.cam7.bonePosition[4]==100&&a.cam7.boneRotation[2]==55&&a.cam7.boneRotation[1]==100&&
          a.cam7.boneFilter==95&&a.cam7.boneLimit==65);
    user("iBodyMode63=16\niCam7Preset=9\niCam7Look74=2\niCam7BonePreset=2\nbCam7PreventCenter=0");
    CHECK(mg.cameraPoll(153.,a.cam7)&&!mg.cameraEdge()&&!poll(153.));
    CHECK(a.cam7.percent()==1000&&a.cam7.dynamicsOn()&&a.cam7.bonePercent()==10&&
          !a.cam7.preventCenter&&a.cam7.look74==2);
    user("iBodyMode63=16\niCam7Preset=10\niCam7BoneMode=2\niCam7BonePreset=2");
    CHECK(mg.cameraPoll(154.,a.cam7)&&!poll(154.));
    CHECK(a.cam7.cameraOn()&&!a.cam7.percent()&&!a.cam7.dynamicsOn()&&a.cam7.bonePercent()==10);
    user("iBodyMode63=16\niCam7Preset=10\niCam7BoneMode=2\niCam7BonePreset=2\n"
         "bStore74Complete=1\niStore74BonePreset=5\niStore74Look74=4");
    CHECK(!mg.cameraPoll(155.,a.cam7)&&!mg.cameraEdge()&&!poll(155.));
    CHECK(a.cam7.bonePercent()==10&&a.cam7.look74==0&&a.procedural.bodyPreset==16);
    user("iBodyMode63=16\niCam7Preset=10\niCam7BoneMode=2\niCam7BonePreset=2\n"
         "bStore74Complete=1\niStore74BonePreset=5\niStore74Look74=4\nbReset22=1\nbReset23=1\nbReset24=1\nbReset25=1");
    CHECK(!mg.cameraPoll(156.,a.cam7)&&!poll(156.));
    user("iBodyMode63=16\niCam7Preset=10\nbCam7Enable=0");
    CHECK(mg.cameraPoll(157.,a.cam7)&&!a.cam7.cameraOn()&&!poll(157.));
    const std::string gunSettings="iBodyMode63=16\niCam7GunPreset=6\niCam7ShotImpulse=120\niCam7GunOverride=11\n"
        "iCam7GunVertical=150\niCam7GunBack=125\niCam7GunSide=45\niCam7GunRoll=70\n"
        "iCam7GunAbsorb=130\niCam7GunReturn=25\niCam7GunDown=35\niCam7GunTail=110\n"
        "iCam7GunADS=95\niCam7GunBone=15\niCam7GunReload=30\niCam7GunGeneral=0\n"
        "iCam7GunPistol=10\niCam7GunSMG=20\niCam7GunAssault=30\niCam7GunShotgun=40\n"
        "iCam7GunSniper=50\niCam7GunMG=60\niCam7GunHeavy=70\niCam7GunBattle=80\niCam7GunEnergy=90";
    user(gunSettings.c_str());
    CHECK(mg.cameraPoll(158.,a.cam7)&&!mg.cameraEdge()&&!poll(158.));
    CHECK(a.cam7.valid&&a.cam7.gunOn()&&a.cam7.gunPreset==6&&a.cam7.shotImpulse==120&&
          a.cam7.gunOverride==11&&a.cam7.gunVertical==150&&a.cam7.gunBack==125&&a.cam7.gunSide==45&&
          a.cam7.gunRoll==70&&a.cam7.gunAbsorb==130&&a.cam7.gunReturn==25&&a.cam7.gunDown==35&&
          a.cam7.gunTail==110&&a.cam7.gunAds==95&&a.cam7.gunBone==15&&a.cam7.gunReload==30);
    for(int i=0;i<10;++i)CHECK(a.cam7.gunClass[i]==i*10);
    user((gunSettings+"\nbReset26=1\nbReset27=1\nbStore74HasGun75=1\niStore74GunPreset=5").c_str());
    CHECK(!mg.cameraPoll(159.,a.cam7)&&!mg.cameraEdge()&&!poll(159.));
    user((gunSettings+"\nbCam7GunEnable=0").c_str());
    CHECK(mg.cameraPoll(160.,a.cam7)&&!a.cam7.gunOn()&&a.cam7.cameraOn()&&!poll(160.));
    CHECK(!a.errors&&a.procedural.bodyPreset==16);
    for(int i=0;i<12;++i){
        const auto choices="iCam7GunOverride="+std::to_string(i)+"\niCam7GunPreset="+std::to_string(i%8);
        user(choices.c_str());
        Settings options{};
        SettingsManager::cameraValues(options,main.c_str(),mcm.c_str());
        CHECK(options.cam7.valid&&options.cam7.gunOverride==i&&options.cam7.gunPreset==i%8&&
              options.cam7.gunOn()==bool(i%8));
    }
    for(int mode=0; mode<4; ++mode){
        constexpr int percent[]{0,5,10,20,35,50};
        for(int i=0;i<6;++i){
            const auto choices="iCam7BoneMode="+std::to_string(mode)+"\niCam7BonePreset="+std::to_string(i);
            user(choices.c_str());
            Settings options{};
            SettingsManager::cameraValues(options,main.c_str(),mcm.c_str());
            CHECK(options.cam7.bonePercent()==percent[i]&&options.cam7.dynamicsOn()==bool(mode&1));
        }
    }
    for(auto invalid:{"iCam7Composition=9","iCam7ADSComposition=-1","iCam7CharScale=126",
                      "bCam7GunEnable=2","iCam7GunPreset=8","iCam7GunOverride=12","iCam7GunADS=101",
                      "iCam7GunReturn=24","iCam7GunDown=-1","iCam7GunBone=101","iCam7GunBattle=201",
                      "iCam7GunEnergy=nan","iCam7GunGeneral=201","iCam7GunVertical=201",
                      "iCam7Look74=8","iCam7Preset=11","iCam7BonePreset=6","iCam7BoneMode=4",
                      "iCam7BoneLimit=81","iCam7BoneRotNeck=201","iCam7BonePosRight=-1",
                      "iCam7MassLag=nan","iCam7ImpactMs=501","iCam7ADSMicro=101","bCam7PreventCenter=2",
                      "iCam7ADSMin=44","iCam7ADSZoom=121","iCam7ADSIn=49","iCam7ADSOut=xyz",
                      "iCam7CorrectionMax=21","iCam7CorrectionMs=901","iCam7Deadzone=NaN",
                      "bCam7FramingGuard=2","bCam7Calibrate=-1","bCam7AspectAuto=on",
                      "iCam7Custom=1001","iCam7ShoulderKey=12","iCam7BaseHeight=-26",
                      "iCam7FOVSlide=71","iCam7GainSMG=201","iCam7SlideDelay=251","iCam7SlideStability=101",
                      "iCam7Model=3","iCam7Period=nan","iCam7LimitZ=71","bCam7ADSProfile=2"}){
        user(invalid);
        Settings invalidCamera{};
        SettingsManager::cameraValues(invalidCamera,main.c_str(),mcm.c_str());
        CHECK(!invalidCamera.errors&&!invalidCamera.cam7.valid&&!invalidCamera.cam7.percent());
    }
    fs::remove(main);fs::remove(mcm);fs::remove(dir);
    return 0;
}
