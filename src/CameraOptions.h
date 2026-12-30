#pragma once
namespace wof::camera7 {
struct Options {
    bool enabled=true,slide=true,weight=true,collision=true,detail=false,hud=false;
    int preset=7,custom=500,side=100,forward=100,vertical=100,stop=100,turn=100,
        distance=100,bob=65,sprintBob=85,ads=90,horizontalMs=280,verticalMs=235,
        depthMs=300,stopMs=220;
    int accel=100,rise=100,weightInfluence=100,limitX=118,limitY=112,limitZ=52;
    // Studio percentages are relative to the native view. Offsets and drops
    // are game units, timings are real milliseconds, optical angles tenths.
    bool adsProfile=false,legacy=false,autoShoulder=false,roll=false,fov=false;
    int shoulder=1,shoulderKey=0,baseDistance=100,baseHeight=8,baseSide=100;
    int idleSide=8,readySide=12,runSide=10,sprintSide=9,tacticalSide=8,slideSide=10,adsSide=16;
    int idleDistance=100,readyDistance=95,runDistance=105,sprintDistance=115,
        tacticalDistance=120,slideDistance=115,adsDistance=80,adsHeight=0;
    int walkBob=55,tacticalBob=100,period=100,pelvis=100,landing=100,rebound=100,reload=100;
    int slideDrop=26,slideDelay=70,slideSideLag=100,slideStability=65,riseDelay=100,riseBounce=100;
    int model=1,rollScale=100,rollLimit=45,fovRun=15,fovSprint=40,fovTactical=55,fovSlide=30;
    int gainGeneral=100,gainPistol=100,gainSMG=100,gainRifle=100,
        gainShotgun=100,gainSniper=100,gainHeavy=100;
    // Independent E7.3 composition. Preset tokens and percent() still refer
    // to motion. The obsolete adsProfile bit is read for E7.2 compatibility.
    // 0 native, 1 native+, 2 reference, 3 tactical, 4 cinematic, 5 showcase,
    // 6 extreme, 7 custom, 8 MWII. ADS uses native, BO6, tactical, custom.
    int composition=8,adsComposition=2,charScale=100,adsMin=100,adsZoom=100,
        adsIn=180,adsOut=240,correctionMax=6,correctionMs=350,deadzone=2;
    bool aspectAuto=true,framingGuard=true,calibrate=false,
        correctHead=true,correctShoulder=true,compositionHUD=false;
    // The recorded look selects a tuning bank independently of the global
    // effect strength. Zero follows the original composition selection.
    int look74=0,breath=100,footImpulse=100,microSide=100,microUp=100,
        shotImpulse=100,adsMicro=10,impactMs=150;
    bool preventCenter=true;
    int massFrequency=100,massDamping=100,massLag=100,massAccel=100,
        massStop=100,massTurn=100,massFoot=100,massRecovery=100;
    // Modes A/B/C/D leave the composition, camera owner and E6 untouched.
    // Each array follows Pelvis, Spine1, Spine2, Neck, left/right Clavicle.
    int bonePreset=0,boneMode=3,boneGain=100,
        bonePosition[6]{100,100,100,100,100,100},
        boneRotation[6]{100,100,100,100,100,100},
        boneX=100,boneY=100,boneZ=100,boneRotate=100,boneRhythm=100,
        boneAds=100,boneFilter=50,boneLimit=30,boneRoll=5;
    int bonePercent()const{
        constexpr int gains[]{0,5,10,20,35,50};
        return bonePreset>0&&bonePreset<6?gains[bonePreset]:0;
    }
    bool dynamicsOn()const{return boneMode==1||boneMode==3;}
    // Independent of the movement and bone banks. 0 off, 1 tactical,
    // 2 MWII, 3 BO6, 4 heavy impact, 5 signature, 6 custom, 7 E7.4.
    bool gunEnable=true;
    int gunPreset=5,gunOverride=0,gunVertical=100,gunBack=100,gunSide=100,
        gunRoll=100,gunAbsorb=100,gunReturn=100,gunDown=0,gunTail=100,
        gunAds=80,gunBone=20,gunReload=100;
    // General, pistol, SMG, assault, shotgun, sniper, MG, heavy, battle,
    // energy. Manual profiles 10 and 11 share sniper and heavy gain.
    int gunClass[10]{100,100,100,100,100,100,100,100,100,100};
    bool gunOn()const{return gunEnable&&gunPreset>0&&gunPreset<=7;}
    double classGain(int weaponClass) const {
        switch(weaponClass){
        case 1:return gainPistol*.01;
        case 2:return gainSMG*.01;
        case 3:return gainRifle*.01;
        case 4:return gainShotgun*.01;
        case 5:return gainSniper*.01;
        case 7:return gainHeavy*.01;
        default:return gainGeneral*.01; // includes unclassified weapons
        }
    }
    int shoulderVK() const {
        constexpr int keys[]{0,'H','J','K','N','O','P','U','Y',0x67,0x68,0x69};
        return shoulderKey>=1&&shoulderKey<=11?keys[shoulderKey]:0;
    }
    bool valid=true;
    int percent()const{
        // Keep all pre-E7.2 indices, including 6=Custom.
        constexpr int values[]{0,50,100,150,200,300,0,500,750,1000};
        if(!enabled||!valid||preset<=0||preset>=10)return 0;
        if(legacy)return 300;
        return preset==6?custom:values[preset];
    }
    // Preset 10 is composition-only, also usable for the bone-only lab.
    bool cameraOn()const{return percent()!=0||(enabled&&valid&&preset==10);}
    bool operator==(const Options&) const = default;
};
}
