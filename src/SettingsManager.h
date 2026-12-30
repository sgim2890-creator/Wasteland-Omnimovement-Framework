#pragma once
#include "Core.h"
#include <windows.h>
#include <cwchar>
#include <type_traits>

namespace wof {
namespace motion_settings {
// One short-lived Win32 section snapshot per settings transaction. Many
// hundreds of individual profile reads on an MCM edit can stall the input
// callback. Keep Win32 path resolution/encoding, never cache across edits.
// Only index plain ASCII keys. Fall back to the original reader for
// ambiguous sections and for values with special quoting/whitespace.
template<DWORD Capacity=16384, unsigned Slots=1024>
struct Section {
    static_assert((Slots&(Slots-1))==0 && Capacity<65536);
    struct Entry { unsigned short key,value; };
    wchar_t data[Capacity];
    Entry entries[Slots];
    const wchar_t* file=nullptr;
    const wchar_t* section=nullptr;
    bool indexed=false;
    static unsigned hash(const wchar_t* key){
        unsigned h=0;
        for(;*key;++key){
            auto c=*key;
            if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
            if(!((c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9')||c==L'_'))return Slots;
            h=33u*h+c;
        }
        return h&(Slots-1);
    }
    void load(const wchar_t* path,const wchar_t* name){
        file=path;section=name;indexed=false;
        if(!file)return;
        const DWORD count=GetPrivateProfileSectionW(section,data,Capacity,file);
        if(count>=Capacity-2)return;
        std::fill_n(entries,Slots,Entry{});
        unsigned used=0;
        for(DWORD pos=0;pos<count;){
            wchar_t* key=data+pos;
            const auto next=pos+DWORD(std::wcslen(key))+1;
            wchar_t* eq=std::wcschr(key,L'=');
            if(!eq||next>count||++used>=Slots)return;
            wchar_t* value=eq+1;
            while(eq>key&&(eq[-1]==L' '||eq[-1]==L'\t'))--eq;
            if(eq==key)return;
            *eq=0;
            unsigned i=hash(key);
            if(i==Slots)return;
            while(entries[i].value){
                if(!_wcsicmp(key,data+entries[i].key))return;
                i=(i+1)&(Slots-1);
            }
            entries[i]={static_cast<unsigned short>(pos),static_cast<unsigned short>(value-data)};
            pos=next;
        }
        indexed=true;
    }
    template<size_t N>
    bool read(const wchar_t* key,wchar_t (&buf)[N])const{
        buf[0]=0;
        if(!file)return false;
        unsigned i=hash(key);
        if(indexed&&i<Slots){
            for(;;i=(i+1)&(Slots-1)){
                const auto& e=entries[i];
                if(!e.value)return false;
                if(_wcsicmp(key,data+e.key))continue;
                const auto* v=data+e.value;
                const auto size=std::wcslen(v);
                if(!size)return false;
                if(size>=N-1||*v==L'"'||*v==L'\''||*v<=L' '||v[size-1]<=L' ')break;
                std::wmemcpy(buf,v,size+1);
                return true;
            }
        }
        return GetPrivateProfileStringW(section,key,L"",buf,DWORD(N),file)!=0;
    }
};
struct ProfilePair {
    Section<> defaults,overrides;
    ProfilePair(const wchar_t* base,const wchar_t* file){
        defaults.load(base,L"WOF");overrides.load(file,L"WOF");
    }
};

// Stable MCM dropdown order. The INI stores PoseProbe indices directly.
inline constexpr int jointIDs[]{3,4,2,6,7,8};
inline void validate(Settings& s){
    auto& m=s.procedural;
    bool supported=false;
    for(int id:jointIDs)if(m.boneJoint==id)supported=true;
    if(!supported){m.boneJoint=jointIDs[0];++s.errors;}
    m.advanced=s.slide.inertial;
    s.slide.refinement=m.slideStrength;
    if(m.emergency||s.errors)m.graphWrite=false;
    if(!m.directBoneAllowed||m.emergency||s.errors)m.directBoneWrite=m.singleTest=false;
}
}
// MCM owns its override file. Never write defaults back into a profile.
// All runtime changes are prepared on a copy, between input publications.
struct SettingsManager {
    wchar_t plugin[MAX_PATH]{},user[MAX_PATH]{};
    struct File {
        DWORD high=0,low=0,size=0;
        bool operator==(const File&) const = default;
        bool exists()const{return high||low||size;}
    };
    struct Fingerprint {
        File plugin,user;
        bool operator==(const Fingerprint&) const = default;
    } observed{},attempted{};
    // Keep a lossless copy of the profile section apart from the readback
    // command. A status check must not reset a running trial or alter gait.
    // On truncation, corruption, or any other edit use the full transaction.
    // ModSettingInt stores one sequence plus a command in the low decimal
    // digit. Strict parsing prevents a malformed value becoming a request.
    static int commandValue(const wchar_t* value,int maximum=5){
        if(!value)return -1;
        while(*value==L' '||*value==L'\t')++value;
        if(*value<L'0'||*value>L'9')return -1;
        int n=0;
        while(*value>=L'0'&&*value<=L'9'){
            n=n*10+(*value++-L'0');
            if(n>999999)return -1;
        }
        while(*value==L' '||*value==L'\t')++value;
        return *value||n%10>maximum?-1:n;
    }
    struct Profile {
        static constexpr DWORD capacity=16384;
        wchar_t data[capacity]{};
        DWORD used=0;
        int command=0,cameraCommand=0,cameraReset=0;
        unsigned cameraStorage=0;
        bool valid=false;
        void capture(const wchar_t* file){
            valid=false;used=0;command=cameraCommand=cameraReset=0;cameraStorage=0;
            if(!file){valid=true;return;}
            const auto count=GetPrivateProfileSectionW(L"WOF",data,capacity,file);
            if(!count||count>=capacity-2)return;
            for(DWORD pos=0;pos<count;){
                const auto* line=data+pos;
                const auto n=DWORD(std::wcslen(line))+1;
                const auto* eq=std::wcschr(line,L'=');
                if(!eq||n>count-pos)return;
                const auto* value=eq+1;
                while(eq>line&&(eq[-1]==' '||eq[-1]=='\t'))--eq;
                constexpr wchar_t key[]=L"bMotionStatus";
                constexpr wchar_t ownerKey[]=L"iOwnershipCommand";
                constexpr wchar_t proofKey[]=L"iCam7Command";
                if(eq-line==_countof(proofKey)-1&&!_wcsnicmp(line,proofKey,_countof(proofKey)-1)){
                    cameraCommand=commandValue(value,7);
                }else if(eq-line==8&&!_wcsnicmp(line,L"bReset",6)&&
                         ((line[6]==L'1'&&line[7]>=L'5'&&line[7]<=L'9')||
                          (line[6]==L'2'&&line[7]>=L'0'&&line[7]<=L'7'))){
                    const int page=10*(line[6]-L'0')+(line[7]-L'0');
                    if(commandValue(value)==1)cameraReset|=1<<(page-15);
                }else if((eq-line>=8&&!_wcsnicmp(line+1,L"Store74",7))||
                         (eq-line>=6&&!_wcsnicmp(line+1,L"Share",5))){
                    // A save to the MCM camera backup bank can take several
                    // setter calls. Do not reset locomotion during those writes.
                    for(DWORD j=0;j<n;++j)cameraStorage=cameraStorage*31u+unsigned(line[j]);
                }else if(eq-line>=5&&!_wcsnicmp(line+1,L"Cam7",4)){
                    // Camera-only edits do not retire an active movement lease.
                }else if(eq-line==_countof(ownerKey)-1&&!_wcsnicmp(line,ownerKey,_countof(ownerKey)-1)){
                    command=commandValue(value);
                }else if(eq-line!=_countof(key)-1||_wcsnicmp(line,key,_countof(key)-1)){
                    std::wmemmove(data+used,line,n);
                    used+=n;
                }
                pos+=n;
            }
            valid=true;
        }
        bool same(const Profile& other)const{
            return valid&&other.valid&&used==other.used&&std::wmemcmp(data,other.data,used)==0;
        }
    } appliedProfile,reading;
    File appliedPlugin{};
    camera7::Options appliedCamera{};
    double next=0;
    bool present=false;
    unsigned rejected=0;
    static File stamp(const wchar_t* p){
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(!p||!*p||!GetFileAttributesExW(p,GetFileExInfoStandard,&data))return {};
        return {data.ftLastWriteTime.dwHighDateTime,data.ftLastWriteTime.dwLowDateTime,data.nFileSizeLow};
    }
    Fingerprint fingerprint()const{return {stamp(plugin),present?stamp(user):File{}};}

    static void cameraValues(Settings& s,const wchar_t* base,const wchar_t* file){
        const motion_settings::ProfilePair profiles(base,file);
        readCamera(s,profiles);
    }
    static void readCamera(Settings& s,const motion_settings::ProfilePair& profiles){
        auto& c=s.cam7;
        c.valid=true;
        auto parse=[&](const wchar_t* key,int low,int high,auto& dst){
            wchar_t buf[32]{};
            if(!profiles.overrides.read(key,buf)&&!profiles.defaults.read(key,buf))return;
            wchar_t* end=nullptr;
            const double value=std::wcstod(buf,&end);
            while(end&&(*end==L' '||*end==L'\t'))++end;
            if(!end||end==buf||*end||wcslen(buf)>=31||!std::isfinite(value)||value<low||
               value>high||value!=std::trunc(value)){
                // A camera-only read error cannot invalidate the movement profile.
                c.valid=false;return;
            }
            dst=static_cast<std::remove_reference_t<decltype(dst)>>(value);
        };
        parse(L"bCam7Enable",0,1,c.enabled);parse(L"iCam7Preset",0,10,c.preset);
        parse(L"iCam7Custom",0,1000,c.custom);parse(L"iCam7Side",0,200,c.side);
        parse(L"iCam7Forward",0,200,c.forward);parse(L"iCam7Vertical",0,200,c.vertical);
        parse(L"iCam7Stop",0,200,c.stop);parse(L"iCam7Turn",0,200,c.turn);
        parse(L"iCam7Distance",0,200,c.distance);parse(L"iCam7Bob",0,200,c.bob);
        parse(L"iCam7SprintBob",0,200,c.sprintBob);parse(L"bCam7Slide",0,1,c.slide);
        parse(L"iCam7ADS",80,100,c.ads);parse(L"bCam7Weight",0,1,c.weight);
        parse(L"iCam7HorizontalMs",100,600,c.horizontalMs);
        parse(L"iCam7VerticalMs",100,600,c.verticalMs);
        parse(L"iCam7DepthMs",100,600,c.depthMs);parse(L"iCam7StopMs",100,600,c.stopMs);
        parse(L"bCam7Collision",0,1,c.collision);parse(L"bCam7HUD",0,1,c.hud);
        parse(L"bCam7Detail",0,1,c.detail);
        parse(L"iCam7Accel",0,200,c.accel);parse(L"iCam7Rise",0,200,c.rise);
        parse(L"iCam7WeightInfluence",0,100,c.weightInfluence);
        parse(L"iCam7LimitX",0,150,c.limitX);parse(L"iCam7LimitY",0,145,c.limitY);
        parse(L"iCam7LimitZ",0,70,c.limitZ);
        parse(L"bCam7Legacy",0,1,c.legacy);
        parse(L"bCam7AutoShoulder",0,1,c.autoShoulder);
        parse(L"bCam7FOV",0,1,c.fov);
        parse(L"bCam7ADSProfile",0,1,c.adsProfile); // E7.2 compatibility only
        parse(L"iCam7Composition",0,8,c.composition);
        parse(L"iCam7ADSComposition",0,3,c.adsComposition);
        parse(L"iCam7CharScale",75,125,c.charScale);
        parse(L"iCam7ADSMin",45,220,c.adsMin);
        parse(L"iCam7ADSZoom",80,120,c.adsZoom);
        parse(L"iCam7ADSIn",50,600,c.adsIn);
        parse(L"iCam7ADSOut",50,600,c.adsOut);
        parse(L"iCam7CorrectionMax",0,20,c.correctionMax);
        parse(L"iCam7CorrectionMs",100,900,c.correctionMs);
        parse(L"iCam7Deadzone",0,10,c.deadzone);
        parse(L"bCam7AspectAuto",0,1,c.aspectAuto);
        parse(L"bCam7FramingGuard",0,1,c.framingGuard);
        parse(L"bCam7Calibrate",0,1,c.calibrate);
        parse(L"bCam7CorrectHead",0,1,c.correctHead);
        parse(L"bCam7CorrectShoulder",0,1,c.correctShoulder);
        parse(L"bCam7CompositionHUD",0,1,c.compositionHUD);
        parse(L"iCam7Shoulder",0,2,c.shoulder);
        parse(L"iCam7ShoulderKey",0,11,c.shoulderKey);
        parse(L"iCam7BaseDistance",65,140,c.baseDistance);
        parse(L"iCam7BaseHeight",-25,40,c.baseHeight);
        parse(L"iCam7BaseSide",0,200,c.baseSide);
        parse(L"iCam7IdleSide",0,20,c.idleSide);
        parse(L"iCam7ReadySide",0,20,c.readySide);
        parse(L"iCam7RunSide",0,20,c.runSide);
        parse(L"iCam7SprintSide",0,20,c.sprintSide);
        parse(L"iCam7TacticalSide",0,20,c.tacticalSide);
        parse(L"iCam7SlideSide",0,20,c.slideSide);
        parse(L"iCam7ADSSide",0,20,c.adsSide);
        parse(L"iCam7IdleDistance",65,140,c.idleDistance);
        parse(L"iCam7ReadyDistance",65,140,c.readyDistance);
        parse(L"iCam7RunDistance",65,140,c.runDistance);
        parse(L"iCam7SprintDistance",65,140,c.sprintDistance);
        parse(L"iCam7TacticalDistance",65,140,c.tacticalDistance);
        parse(L"iCam7SlideDistance",65,140,c.slideDistance);
        parse(L"iCam7ADSDistance",65,115,c.adsDistance);
        parse(L"iCam7ADSHeight",-25,35,c.adsHeight);
        parse(L"iCam7WalkBob",0,200,c.walkBob);
        parse(L"iCam7TacticalBob",0,200,c.tacticalBob);
        parse(L"iCam7Period",60,180,c.period);
        parse(L"iCam7Pelvis",0,200,c.pelvis);
        parse(L"iCam7Landing",0,200,c.landing);
        parse(L"iCam7Rebound",0,200,c.rebound);
        parse(L"iCam7Reload",0,200,c.reload);
        parse(L"iCam7SlideDrop",0,55,c.slideDrop);
        parse(L"iCam7SlideDelay",0,250,c.slideDelay);
        parse(L"iCam7SlideSideLag",0,200,c.slideSideLag);
        parse(L"iCam7SlideStability",0,100,c.slideStability);
        parse(L"iCam7RiseDelay",0,250,c.riseDelay);
        parse(L"iCam7RiseBounce",0,200,c.riseBounce);
        parse(L"iCam7Model",0,2,c.model);
        parse(L"iCam7FOVRun",0,60,c.fovRun);
        parse(L"iCam7FOVSprint",0,70,c.fovSprint);
        parse(L"iCam7FOVTactical",0,70,c.fovTactical);
        parse(L"iCam7FOVSlide",0,70,c.fovSlide);
        parse(L"iCam7GainGeneral",0,200,c.gainGeneral);
        parse(L"iCam7GainPistol",0,200,c.gainPistol);
        parse(L"iCam7GainSMG",0,200,c.gainSMG);
        parse(L"iCam7GainRifle",0,200,c.gainRifle);
        parse(L"iCam7GainShotgun",0,200,c.gainShotgun);
        parse(L"iCam7GainSniper",0,200,c.gainSniper);
        parse(L"iCam7GainHeavy",0,200,c.gainHeavy);
        parse(L"iCam7Look74",0,7,c.look74);
        parse(L"iCam7Breath",0,200,c.breath);
        parse(L"iCam7FootImpulse",0,200,c.footImpulse);
        parse(L"iCam7MicroSide",0,200,c.microSide);
        parse(L"iCam7MicroUp",0,200,c.microUp);
        parse(L"iCam7ShotImpulse",0,200,c.shotImpulse);
        parse(L"iCam7ADSMicro",0,100,c.adsMicro);
        parse(L"iCam7ImpactMs",50,500,c.impactMs);
        parse(L"bCam7PreventCenter",0,1,c.preventCenter);
        parse(L"iCam7MassFrequency",0,200,c.massFrequency);
        parse(L"iCam7MassDamping",0,200,c.massDamping);
        parse(L"iCam7MassLag",0,200,c.massLag);
        parse(L"iCam7MassAccel",0,200,c.massAccel);
        parse(L"iCam7MassStop",0,200,c.massStop);
        parse(L"iCam7MassTurn",0,200,c.massTurn);
        parse(L"iCam7MassFoot",0,200,c.massFoot);
        parse(L"iCam7MassRecovery",0,200,c.massRecovery);
        parse(L"iCam7BonePreset",0,5,c.bonePreset);
        parse(L"iCam7BoneMode",0,3,c.boneMode);
        parse(L"iCam7BoneGain",0,200,c.boneGain);
        parse(L"iCam7BonePosPelvis",0,200,c.bonePosition[0]);
        parse(L"iCam7BoneRotPelvis",0,200,c.boneRotation[0]);
        parse(L"iCam7BonePosSpine1",0,200,c.bonePosition[1]);
        parse(L"iCam7BoneRotSpine1",0,200,c.boneRotation[1]);
        parse(L"iCam7BonePosSpine2",0,200,c.bonePosition[2]);
        parse(L"iCam7BoneRotSpine2",0,200,c.boneRotation[2]);
        parse(L"iCam7BonePosNeck",0,200,c.bonePosition[3]);
        parse(L"iCam7BoneRotNeck",0,200,c.boneRotation[3]);
        parse(L"iCam7BonePosLeft",0,200,c.bonePosition[4]);
        parse(L"iCam7BoneRotLeft",0,200,c.boneRotation[4]);
        parse(L"iCam7BonePosRight",0,200,c.bonePosition[5]);
        parse(L"iCam7BoneRotRight",0,200,c.boneRotation[5]);
        parse(L"iCam7BoneX",0,200,c.boneX);
        parse(L"iCam7BoneY",0,200,c.boneY);
        parse(L"iCam7BoneZ",0,200,c.boneZ);
        parse(L"iCam7BoneRotate",0,200,c.boneRotate);
        parse(L"iCam7BoneRhythm",0,200,c.boneRhythm);
        parse(L"iCam7BoneADS",0,100,c.boneAds);
        parse(L"iCam7BoneFilter",0,100,c.boneFilter);
        parse(L"iCam7BoneLimit",0,80,c.boneLimit);
        parse(L"iCam7BoneRoll",0,15,c.boneRoll);
        parse(L"bCam7GunEnable",0,1,c.gunEnable);
        parse(L"iCam7GunPreset",0,7,c.gunPreset);
        parse(L"iCam7GunOverride",0,11,c.gunOverride);
        parse(L"iCam7GunVertical",0,200,c.gunVertical);
        parse(L"iCam7GunBack",0,200,c.gunBack);
        parse(L"iCam7GunSide",0,200,c.gunSide);
        parse(L"iCam7GunRoll",0,200,c.gunRoll);
        parse(L"iCam7GunAbsorb",0,200,c.gunAbsorb);
        parse(L"iCam7GunReturn",25,200,c.gunReturn);
        parse(L"iCam7GunDown",0,100,c.gunDown);
        parse(L"iCam7GunTail",0,200,c.gunTail);
        parse(L"iCam7GunADS",0,100,c.gunAds);
        parse(L"iCam7GunBone",0,100,c.gunBone);
        parse(L"iCam7GunReload",0,200,c.gunReload);
        parse(L"iCam7GunGeneral",0,200,c.gunClass[0]);
        parse(L"iCam7GunPistol",0,200,c.gunClass[1]);
        parse(L"iCam7GunSMG",0,200,c.gunClass[2]);
        parse(L"iCam7GunAssault",0,200,c.gunClass[3]);
        parse(L"iCam7GunShotgun",0,200,c.gunClass[4]);
        parse(L"iCam7GunSniper",0,200,c.gunClass[5]);
        parse(L"iCam7GunMG",0,200,c.gunClass[6]);
        parse(L"iCam7GunHeavy",0,200,c.gunClass[7]);
        parse(L"iCam7GunBattle",0,200,c.gunClass[8]);
        parse(L"iCam7GunEnergy",0,200,c.gunClass[9]);
        if(!c.valid)c.enabled=false;
    }
    // Read independent camera controls on an MCM file edge even during
    // a long sprint. The settings object itself belongs to the input thread.
    File cameraFile{};
    double cameraAt=0;
    // State belongs to the input callback. The command sequence is persisted
    // by MCM in one setter. A fresh game or epoch takes only the baseline.
    int observedCamera=0,pendingCamera=0;
    void resetCameraEdge(){
        observedCamera=present&&stamp(user).exists()?readCommand(user,L"iCam7Command"):0;
        pendingCamera=0;cameraAt=0;cameraFile={};
    }
    int cameraEdge(){
        const int edge=pendingCamera;
        pendingCamera=0;
        return edge;
    }
    bool cameraPoll(double wall,camera7::Options& current){
        if(!present||wall<cameraAt)return false;
        cameraAt=wall+.2;
        const auto f=stamp(user);
        if(f==cameraFile)return false;
        if(f.exists()&&!f.size)return false;
        Settings temp;
        cameraValues(temp,plugin,f.exists()?user:nullptr);
        const int token=f.exists()?readCommand(user,L"iCam7Command"):-1;
        if(stamp(user)!=f)return false;
        cameraFile=f;
        if(token>=0&&token!=observedCamera){
            observedCamera=token;
            // Deliver cancellation even when the selected profile is OFF.
            pendingCamera=token%10;
        }
        if(temp.cam7==current)return false;
        current=temp.cam7;return true;
    }

    static void overlay(Settings& s,const wchar_t* base,const wchar_t* file,const MotionOptions* active=nullptr){
        const motion_settings::ProfilePair profiles(base,file);
        int preset=s.speed.preset,mode=0;
        float turnStrength=1;
        auto from=[&](const wchar_t* path,const wchar_t* key,double lo,double hi,auto& dst){
            wchar_t buf[96]{};
            if(!(path==file?profiles.overrides:profiles.defaults).read(key,buf))return false;
            wchar_t* end=nullptr;
            const double x=std::wcstod(buf,&end);
            using T=std::remove_reference_t<decltype(dst)>;
            if(end==buf||*end||wcslen(buf)>=95||!std::isfinite(x)||x<lo||x>hi||
               (std::is_integral_v<T>&&std::trunc(x)!=x)){
                ++s.errors;return false;
            }
            dst=static_cast<T>(x);return true;
        };
        auto num=[&](const wchar_t* key,double lo,double hi,auto& dst){
            const auto before=s.errors;
            return from(file,key,lo,hi,dst)||(s.errors==before&&from(base,key,lo,hi,dst));
        };
        auto bit=[&](const wchar_t* k,bool& dst){return num(k,0,1,dst);};
        bit(L"bEnabled",s.enabled);bit(L"bSpeed",s.speed.enabled);bit(L"bOmni",s.omnidirectional);
        num(L"iSprintControl",0,1,s.unifiedGraph);
        num(L"iOwnershipMode",0,3,s.ownershipMode);
        bit(L"bOwnershipHUD",s.ownershipHud);
        bit(L"bOwnershipDiff",s.ownershipDiff);
        bit(L"bLeaseTrace",s.leaseTrace);
        readCamera(s,profiles);
        auto& entry=s.reentry;
        bit(L"bSprintBuffer",entry.enabled);
        num(L"iSprintBufferMs",0,500,entry.bufferMs);
        num(L"iTacticalBufferMs",0,500,entry.tacticalMs);
        if(entry.bufferMs%10||entry.tacticalMs%10)++s.errors;
        bit(L"bSprintHoldRetry",entry.hold);
        bit(L"bSprintRapid",entry.rapid);
        bit(L"bSprintAfterSlide",entry.afterSlide);
        bit(L"bSprintTrace",entry.trace);
        bit(L"bSprintHUD",entry.hud);
        bit(L"bAnimation",s.poseMaster);bit(L"bInertia",s.dynamics.enabled);
        const bool selected=num(L"iPreset",0,3,preset);
        constexpr float standard[]{120,160,205,350,525,635};
        constexpr float light[]{110,140,175,290,470,560};
        constexpr const wchar_t* keys[]{L"iWalk",L"iCrouch",L"iADS",L"iRun",L"iSprint",L"iTactical"};
        constexpr int low[]{50,50,50,150,300,350},high[]{250,300,350,500,750,850};
        float custom[6];
        bool edited=false;
        for(int i=0;i<6;++i){
            custom[i]=s.speed.target[i+1];
            edited|=num(keys[i],low[i],high[i],custom[i]);
        }
        // The menu's global callback selects Custom on a slider edit. A
        // sparse override without the dropdown is also a custom bank.
        if(!selected&&edited)preset=3;
        if(preset==3&&(custom[3]<=custom[0]||custom[4]<=custom[3]||custom[5]<=custom[4]))++s.errors;
        const float* bank=preset==3?custom:preset==1?light:standard;
        std::copy(bank,bank+6,s.speed.target+1);s.speed.preset=preset;
        num(L"iDirectionMode",0,2,mode);
        constexpr const wchar_t* dirs[]{L"fForward",L"fForwardRight",L"fRight",L"fBackwardRight",
             L"fBackward",L"fBackwardLeft",L"fLeft",L"fForwardLeft"};
        auto& direction=s.speed.direction;
        for(int i=0;i<8;++i)num(dirs[i],.5,1.2,direction[i]);
        if(mode==1){direction[FL]=direction[FR];direction[L]=direction[R];direction[BL]=direction[BR];}
        if(mode==2)std::fill_n(direction,8,direction[F]);
        auto& v=s.speed;
        num(L"iRearMode",0,2,v.rearMode);
        bit(L"bSmoothRear",v.smoothRear);
        num(L"fRearRun",.5,1.2,v.rearRun);
        num(L"fRearRunDiagonal",.5,1.2,v.rearRunDiagonal);
        num(L"fRearSprint",.5,1.2,v.rearSprint);
        num(L"fRearSprintDiagonal",.5,1.2,v.rearSprintDiagonal);
        num(L"fRearTactical",.5,1.2,v.rearTactical);
        num(L"fRearTacticalDiagonal",.5,1.2,v.rearTacticalDiagonal);
        num(L"fSideGait",.5,1.2,v.side);
        auto& slide=s.slide;
        bit(L"bSlides",slide.enabled);
        num(L"iSlideMode",0,4,slide.mode);
        num(L"iSlideKey",0,254,slide.hotkey);
        bit(L"bSlideTicket",slide.ticket);
        bit(L"bSlideOmni",slide.omni);
        num(L"fSlideMinimum",0,1,slide.minimum);
        bit(L"bSlideLog",slide.trace);
        bit(L"bSlideHigh",slide.high);
        bit(L"bSlidePoseSmoothing",slide.smoothEntry);
        for(auto path:{file,base}){
            if(!from(path,L"iSlideEntryBlendMs",50,500,slide.entryMs))continue;
            if(slide.entryMs<100){
                // E5e allowed 50–99 ms. Only migrate a legacy timing page.
                int ms=0;float total=0;
                if(from(path,L"iSlideGlideMs",200,2000,ms)||!from(path,L"fSlideTime",.5,1.3,total))
                    ++s.errors;
                slide.entryMs=100;
            }
            break;
        }
        num(L"iSlideAnticipationMs",0,100,slide.anticipationMs);
        num(L"iSlideEntryCurve",0,2,slide.entryCurve);
        num(L"iSlideExitBlendMs",100,600,slide.exitMs);
        // Earlier MCM versions saved entire pages, including defaults. Migrate
        // only custom values. An explicit new key wins in the same file.
        const int endpoints=slide.entryMs+slide.exitMs;
        auto glide=[&](const wchar_t* key,const wchar_t* legacy,float oldDefault,int& ms,int maximum){
            for(auto path:{file,base}){
                if(from(path,key,200,maximum,ms))break;
                float total=0;
                if(from(path,legacy,.5,1.3,total)&&total!=oldDefault){
                    ms=std::clamp(int(std::lround(total*1000))-endpoints,300,2000);
                    break;
                }
            }
            return (endpoints+ms)/1000.f;
        };
        slide.duration=glide(L"iSlideGlideMs",L"fSlideTime",1.f,slide.glideMs,2000);
        slide.tacDuration=glide(L"iTacSlideGlideMs",L"fTacSlideTime",1.2f,slide.tacGlideMs,2500);
        auto meters=[&](const wchar_t* key,const wchar_t* legacy,float oldDefault,float low,float high,
                        float oldHigh,float& value){
            for(auto path:{file,base}){
                if(from(path,key,low,high,value))break;
                float previous=0;
                if(from(path,legacy,2,oldHigh,previous)&&previous!=oldDefault){
                    value=std::clamp(previous,low+1,high);
                    break;
                }
            }
        };
        meters(L"fSlideTargetMeters",L"fSlideDistance",5.5f,2,15,10,slide.distance);
        meters(L"fTacSlideTargetMeters",L"fTacSlideDistance",7.5f,3,20,12,slide.tacDistance);
        int braking=100,cost=100;
        num(L"iSlideBrake",50,200,braking);
        num(L"iSlideAPScale",0,300,cost);
        slide.brake=braking/100.f;slide.apScale=cost/100.f;
        // A saved E5 profile has no slide preset. Migrate a modified bank
        // to Custom, even when the packaged INI supplies a Full COD default.
        const bool slideCustom=slide.entryMs!=280||slide.exitMs!=320||slide.glideMs!=950||
            slide.tacGlideMs!=1200||slide.distance!=7.5f||slide.tacDistance!=9.f||braking!=100;
        int style=slideCustom?4:2;
        if(!from(file,L"iSlidePreset",0,4,style)){
            int baseStyle=style;
            if(from(base,L"iSlidePreset",0,4,baseStyle)&&(!slideCustom||baseStyle!=2))style=baseStyle;
        }
        if(style==4)slide.preset=4;
        else slide.applyPreset(style);
        bit(L"bSlideAutoTime",slide.autoTime);
        bit(L"bSlideScaleSprint",slide.scaleSprint);
        bit(L"bSlideScaleTactical",slide.scaleTactical);
        bit(L"bSlideIndependentLook",slide.independentLook);
        slide.anticipationMs=std::min(slide.anticipationMs,slide.entryMs/2);
        bit(L"bSlideHip",slide.hip);
        bit(L"bSlideADS",slide.ads);
        bit(L"bSlideReload",slide.reload);
        bit(L"bSlideCancel",slide.cancel);
        num(L"fSlideCancelTime",0,.8,slide.minCancel);
        bit(L"bSlideJump",slide.jump);
        bit(L"bSlideAgain",slide.second);
        bit(L"bSlideResume",slide.resume);
        num(L"fSlideInitial",300,850,slide.initial);
        num(L"fSlideInherit",0,1,slide.inherit);
        num(L"fSlideCooldown",.2,3,slide.cooldown);
        num(L"fSlideEnd",0,200,slide.minSpeed);
        bit(L"bSlideSteer",slide.steer);
        num(L"iSlideSteering",0,2,slide.steeringMode);
        num(L"fSlideLimit",0,30,slide.steerLimit);
        num(L"fSlideStrength",0,1,slide.steerStrength);
        bit(L"bSlideTactical",slide.tactical);
        num(L"fTacSlideInitial",350,900,slide.tacInitial);
        num(L"fTacSlideCooldown",.2,3,slide.tacCooldown);
        bit(L"bSlideAP",slide.ap);
        num(L"fSlideCost",0,80,slide.apNormal);
        num(L"fTacSlideCost",0,80,slide.apTactical);
        slide.duration=slide.spanMs(false,s.speed.target[5])/1000.f;
        slide.tacDuration=slide.spanMs(true,s.speed.target[6])/1000.f;
        bit(L"bSlideAudio",slide.audio);
        bit(L"bSlideAudioLog",slide.audioLog);
        num(L"fSlideMaster",0,1,slide.master);
        num(L"fSlideHit",0,1,slide.hit);
        num(L"fSlideMoving",0,1,slide.moving);
        num(L"fSlideGear",0,1,slide.gear);
        num(L"fSlideExit",0,1,slide.exitGain);
        auto& t=s.tactical;
        bit(L"bTactical",t.enabled);num(L"iActivation",0,1,t.activation);
        num(L"iHotkey",0,254,t.hotkey);num(L"iDoubleTapMs",100,600,t.windowMs);
        auto& curve=s.dynamics.curve;
        auto milliseconds=[&](const wchar_t* k,float& value){
            int ms=0;if(num(k,0,750,ms))value=ms*.001f;
        };
        milliseconds(L"iAccelerationMs",curve.entry);milliseconds(L"iDecelerationMs",curve.release);
        num(L"iTacticalInMs",0,750,t.inMs);num(L"iTacticalOutMs",0,750,t.outMs);
        num(L"fTurnStrength",0,1,turnStrength);
        constexpr const wchar_t* ret[]{L"fRetention45",L"fRetention90",L"fRetention135",L"fRetention180"};
        for(int i=0;i<4;++i){
            num(ret[i],.5,1,curve.retention[i]);
            curve.retention[i]=1-(1-curve.retention[i])*turnStrength;
        }
        auto& pose=s.omni.direction;
        bit(L"bPoseForward",pose[F]);bit(L"bPoseBackward",pose[B]);
        if(bit(L"bPoseFrontDiagonal",pose[FR]))pose[FL]=pose[FR];
        if(bit(L"bPoseSide",pose[R]))pose[L]=pose[R];
        if(bit(L"bPoseRearDiagonal",pose[BR]))pose[BL]=pose[BR];
        bit(L"bParentYaw",s.omni.parentCompensation);
        num(L"fPoseStrength",0,1,s.poseStrength);num(L"iPoseSmoothingMs",0,200,s.smoothingMs);
        num(L"iForwardHandoffMs",0,100,s.poseOptions.forwardMs);
        bit(L"bAP",s.apEnabled);num(L"fNormalAP",.25,2,s.drain);num(L"fTacticalAP",1,3,t.ap);
        num(L"fDuration",.5,15,t.duration);num(L"fCooldown",0,30,t.cooldown);
        bit(L"iExhaustion",s.recoverAP);
        bit(L"bZK",s.zkGate);bit(L"bAutoResume",s.autoResume);
        bit(L"bLog",s.log);bit(L"bCSV",s.csv);bit(L"bTransitions",s.transitions);
        bit(L"bAnimationTrace",s.gateLogging);
        if(bit(L"bSpeedTrace",s.speed.diagnostics))s.ownershipTrace=s.timeTrace=s.speed.diagnostics;
        bit(L"bAPTrace",s.apTrace);bit(L"bZKTrace",s.zkTrace);
        // No mapping for DirectBoneAllowed. Only the plugin INI can grant it.
        auto& m=s.procedural;
        const bool unified=num(L"iBodyMode63",0,16,m.bodyPreset)||num(L"iMotionMode",0,4,m.bodyPreset);
        // Separate selector keeps a prior Stage A intact when reverting packages.
        if(!num(L"iCalibratedStage",0,4,m.stage))
            num(L"iMotionStage",0,4,m.stage);
        num(L"iJointSet",0,6,m.jointSet);
        if(m.stage>m.maxStage)m.stage=m.maxStage;
        bit(L"bBodyHUD",m.bodyHud);
        num(L"iBodyKey64",0,4,m.bodyKey);
        num(L"iProofKey",0,4,m.proofKey);
        num(L"iCycleKey65",0,5,m.cycleKey);
        num(L"iEmergencyKey65",0,5,m.emergencyKey);
        bit(L"bLabBody",m.labBody);
        bit(L"bLabCustom",m.labCustom);
        bit(L"bLabIndependent",m.independentGain);
        bit(L"bLabSync",m.syncCollars);
        bit(L"bLabPhase",m.phaseEnabled);
        bit(L"bLabActions",m.actionsEnabled);
        bit(L"bLabObserve",m.observeCamera);
        bit(L"bLabHUD",m.proofHUD);
        bit(L"bLabCycle",m.autoCycle);
        num(L"iLabCycleSec",10,60,m.cycleSeconds);
        num(L"iLabRepeats",1,5,m.proofRepeats);
        num(L"iLabLang",0,1,m.labLanguage);
        num(L"iLabRefresh",2,10,m.labRefresh);
        num(L"iLabCorner",0,3,m.labCorner);
        num(L"iLabSize",70,160,m.labSize);
        num(L"iLabDuration",1,10,m.labDuration);
        num(L"iLabCommand",0,2,m.labCommand);
        num(L"fLabTiming",.5,1.5,m.timingFactor);
        num(L"fLabDamping",.5,1.5,m.dampingFactor);
        bool live=true;bit(L"bLabLive",live);
        num(live?L"iLabGlobal":L"iLabApplied",0,500,m.globalPercent);
        num(L"iLabPelvis",0,500,m.jointPercent[0]);
        num(L"iLabSpine1",0,500,m.jointPercent[1]);
        num(L"iLabSpine2",0,500,m.jointPercent[2]);
        num(L"iLabNeck",0,500,m.jointPercent[3]);
        num(L"iLabLeft",0,500,m.jointPercent[4]);
        num(L"iLabRight",0,500,m.jointPercent[5]);
        num(L"iGainWalk",0,500,m.actionPercent[0]);
        num(L"iGainRun",0,500,m.actionPercent[1]);
        num(L"iGainSprint",0,500,m.actionPercent[2]);
        num(L"iGainLaunch",0,500,m.actionPercent[3]);
        num(L"iGainStop",0,500,m.actionPercent[4]);
        num(L"iGainLateral",0,500,m.actionPercent[5]);
        num(L"iGainReverse",0,500,m.actionPercent[6]);
        num(L"iGainCircle",0,500,m.actionPercent[7]);
        num(L"iGainEntry",0,500,m.actionPercent[8]);
        num(L"iGainGlide",0,500,m.actionPercent[9]);
        num(L"iGainRise",0,500,m.actionPercent[10]);
        num(L"iGainADS",0,500,m.actionPercent[11]);
        num(L"iGainFire",0,500,m.actionPercent[12]);
        num(L"iGainReload",0,500,m.actionPercent[13]);
        num(L"iProofMode65",0,5,m.proofMode);
        if(num(L"iProofJoint65",0,5,m.proofJoint))++m.proofJoint;
        num(L"iProofAxis65",0,2,m.proofAxis);
        num(L"iCountdown65",1,6,m.countdownSec);
        num(L"fProofTiming65",.5,2,m.proofTimeScale);
        bit(L"bSlideStatus65",m.slideStatus);
        num(L"fProofGain",0.25,1,m.proofStrength);
        num(L"fStartGain",0,1.5,m.startGain);
        num(L"fStopGain",0,1.5,m.stopGain);
        num(L"fSideGain",0,1.5,m.sideGain);
        num(L"fTurnGain",0,1.5,m.turnGain);
        num(L"fCurveGain",0,1.5,m.curveGain);
        num(L"fPhaseGain",0,1.5,m.phaseGain);
        num(L"fFireRetain",0,0.25,m.fireStrength);
        num(L"fReloadRetain",0,0.25,m.reloadStrength);
        num(L"fSlideBodyGain",0,1,m.slideBodyStrength);
        num(L"fTorsoLimit",1,5.45,m.torsoDegrees);
        bit(L"bMotionDetail",m.detail);
        num(L"iDemoSerial",0,999999,m.demoSerial);
        m.showcaseTrial=m.fullBody&&active&&m.demoSerial&&active->demoSerial!=m.demoSerial;
        bit(L"bXYZCalibration",m.xyzCalibration);
        if(!m.batchAllowed){m.stage=0;m.jointSet=0;}
        bit(L"bMotionTransitions",m.transitions);
        bit(L"bMotionStatus",m.statusSignal);
        constexpr const wchar_t* halfKeys[]{L"iSpine1HalfMs",L"iSpine2HalfMs",L"iPelvisHalfMs",
            L"iLeftClavicleHalfMs",L"iRightClavicleHalfMs",L"iNeckHalfMs"};
        constexpr const wchar_t* gainKeys[]{L"fSpine1Gain",L"fSpine2Gain",L"fPelvisGain",
            L"fLeftClavicleGain",L"fRightClavicleGain",L"fNeckGain"};
        for(int i=0;i<6;++i){
            num(halfKeys[i],25,150,m.jointHalfMs[i]);
            num(gainKeys[i],0,1.5,m.jointStrength[i]);
        }
        if(!unified){
            bit(L"bProceduralMotion",m.enabled);
            num(L"iBodyPreset",0,4,m.bodyPreset);
            bit(L"bDirectBoneWrite",m.directBoneWrite);
            bit(L"bSingleTest",m.singleTest);
        }
        num(L"fBodyStrength",0,1.5,m.bodyStrength);
        bit(L"bAdvancedInertialization",s.slide.inertial);
        bit(L"bAccelerationLean",m.acceleration);
        bit(L"bDecelerationLean",m.braking);
        bit(L"bDirectionalLean",m.lateral);
        bit(L"bTurnInertia",m.turning);
        bit(L"bShoulderInertia",m.shoulder);
        bit(L"bWeaponWeight",m.mass);
        bit(L"bHeadStabilization",m.headStabilization);
        num(L"fADSMotionStrength",0,1,m.adsStrength);
        num(L"fSlideTransitionStrength",0,1.5,m.slideStrength);
        num(L"fRecoveryStrength",.25,2,m.recoveryStrength);
        bit(L"bMotionDiagnostics",m.diagnostics);
        int target=0;
        if(num(L"iBoneTarget",0,5,target))m.boneJoint=motion_settings::jointIDs[target];
        num(L"iBoneAxis",0,2,m.boneAxis);
        num(L"fBoneDegrees",-10,10,m.boneDegrees);
        bool emergency=false;
        if(bit(L"bMotionEmergency",emergency)&&emergency)m.emergency=true;
        // Trial intent is process-local. A persisted serial supplies only
        // the startup baseline. Even a wholly legacy E5h install cannot
        // replay a saved SingleTest from an earlier game.
        bool request=false,pause=false;
        bit(L"bMotionTrial",request);bit(L"bMotionPaused",pause);
        num(L"iTrialSerial",0,999999,m.trialSerial);
        const bool permitted=m.directBoneAllowed&&s.enabled&&!m.emergency&&!s.errors;
        const bool trial=permitted&&request&&active&&
            (active->singleTest||active->trialSerial!=m.trialSerial);
        if(!unified&&m.singleTest)m.graphWrite=m.directBoneWrite=false;
        m.singleTest=trial;
        m.paused=trial&&pause;
        if(unified||trial){
            m.graphWrite=false;
            m.directBoneWrite=m.enabled=permitted&&!trial&&m.bodyPreset!=0;
            if(!trial){m.boneJoint=motion_settings::jointIDs[0];if(!m.jointSet)m.boneAxis=0;}
        }
        motion_settings::validate(s);
    }

    Settings initial(const wchar_t* ini,const wchar_t* overrides,bool mcmPresent){
        wcscpy_s(plugin,ini);wcscpy_s(user,overrides);
        present=mcmPresent;attempted=observed=fingerprint();
        appliedPlugin=observed.plugin;
        appliedProfile.capture(present&&observed.user.exists()?user:nullptr);
        // Saved requests are startup baselines only, never active commands.
        observedCommand=present&&observed.user.exists()?readCommand(user):0;
        pendingCommand=0;
        resetCameraEdge();
        checkEmergency=0;lastEmergencyFile={};pendingEmergency=lastEmergency=false;
        Settings s=readSettings(plugin);s.mcm=present;
        Settings candidate=s;
        overlay(candidate,plugin,present?user:nullptr);
        if(candidate.errors==s.errors){appliedCamera=candidate.cam7;return candidate;}
        ++rejected;
        s.cam7.enabled=false;
        // A corrupt override never enables a feature or disables a guard.
        Settings fallback=s;overlay(fallback,plugin,nullptr);
        if(fallback.errors==s.errors)s=fallback;
        s.cam7.enabled=false;
        if(!candidate.enabled)s.enabled=false; // a bad slider must never re-enable WOF
        s.procedural.emergency|=candidate.procedural.emergency;
        s.errors=candidate.errors;
        motion_settings::validate(s);
        return s;
    }
    // Persist just the requested MCM mode on an explicit user hotkey.
    // Defer to any pending profile edit. No automatic bulk defaults or
    // movement revision change for this one presentation-only setting.
    bool storeShowcase(int value){
        if(!present||!user[0]||value<5||value>7||fingerprint()!=attempted||
           attempted!=observed||appliedPlugin!=observed.plugin||!appliedProfile.valid)return false;
        Profile before;
        before.capture(observed.user.exists()?user:nullptr);
        if(!before.same(appliedProfile))return false;
        const wchar_t text[]{wchar_t(L'0'+value),0};
        if(!WritePrivateProfileStringW(L"WOF",L"iBodyMode63",text,user)||
           GetPrivateProfileIntW(L"WOF",L"iBodyMode63",-1,user)!=UINT(value))return false;
        const auto f=fingerprint();
        reading.capture(user);
        if(!reading.valid||fingerprint()!=f||f.plugin!=appliedPlugin)return false;
        appliedProfile=reading;observed=attempted=f;
        return true;
    }
    static int readCommand(const wchar_t* path,const wchar_t* key=L"iOwnershipCommand"){
        // Read the startup baseline even if third-party settings made the
        // profile too long for the fast status comparison.
        wchar_t command[32]{};
        const auto count=GetPrivateProfileStringW(L"WOF",key,L"",command,_countof(command),path);
        return count&&count<_countof(command)-1?commandValue(command,!_wcsicmp(key,L"iCam7Command")?7:5):-1;
    }
    // An emergency edge can interrupt an owned slide even when full reload is deferred.
    // Both readers share the same throttled fingerprint. MCM can defer a
    // normal reload until a safe handoff, but a cleanup must still reach it.
    void sampleCommands(double now){
        if(!present||now<checkEmergency)return;
        checkEmergency=now+.18;
        const auto file=stamp(user);
        if(file==lastEmergencyFile||!file.exists()||!file.size)return;
        const bool stop=GetPrivateProfileIntW(L"WOF",L"bMotionEmergency",0,user)==1;
        const int token=readCommand(user);
        if(stamp(user)!=file)return;
        lastEmergencyFile=file;
        pendingEmergency|=stop&&!lastEmergency;
        lastEmergency=stop;
        if(token>=0&&token!=observedCommand){
            observedCommand=token;
            pendingCommand=token%10;
        }
    }
    bool emergencyEdge(double now){
        sampleCommands(now);
        const bool edge=pendingEmergency;
        pendingEmergency=false;
        return edge;
    }
    int ownershipEdge(double now){
        sampleCommands(now);
        const int edge=pendingCommand;
        pendingCommand=0;
        return edge;
    }
    double checkEmergency=0;
    File lastEmergencyFile{};
    int observedCommand=0,pendingCommand=0;
    bool lastEmergency=false,pendingEmergency=false;
    enum class Change { none, rejected, applied, status };
    Change poll(double now,const Settings& active,Settings& output){
        if(now<next)return Change::none;
        next=now+.40;
        const auto f=fingerprint();
        // MCM commits a page reset one setting at a time. Require two
        // consecutive stable observations and recheck after parsing.
        if(f!=observed){observed=f;return Change::none;}
        if(f==attempted)return Change::none;
        attempted=f;
        Settings s=readSettings(plugin);s.mcm=present;
        overlay(s,plugin,present&&f.user.exists()?user:nullptr,&active.procedural);
        reading.capture(present&&f.user.exists()?user:nullptr);
        if(f!=fingerprint()){attempted={};return Change::none;}
        if(s.errors||!s.iniFound||!f.plugin.exists()||(f.user.exists()&&!f.user.size)){
            ++rejected;
            // Partial or malformed input must not leave an old write armed.
            // Only stop requests can cross this rejected transaction.
            const bool stop=active.enabled&&!s.enabled&&s.iniFound&&f.plugin.exists();
            const auto& live=active.procedural;
            if(stop||live.directBoneWrite||live.singleTest||live.graphWrite||
               (s.procedural.emergency&&!live.emergency)){
                output=active;
                if(stop)output.enabled=false;
                output.procedural.emergency|=s.procedural.emergency;
                output.procedural.directBoneWrite=output.procedural.singleTest=false;
                output.procedural.graphWrite=false;
                output.errors=s.errors;
                output.revision=active.revision+1;return Change::applied;
            }
            return Change::rejected;
        }
        if(!active.errors&&f.plugin==appliedPlugin&&reading.same(appliedProfile)){
            const bool commandChanged=reading.command!=appliedProfile.command||
                reading.cameraCommand!=appliedProfile.cameraCommand||reading.cameraReset!=appliedProfile.cameraReset||
                reading.cameraStorage!=appliedProfile.cameraStorage;
            appliedProfile.command=reading.command;
            appliedProfile.cameraCommand=reading.cameraCommand;
            appliedProfile.cameraReset=reading.cameraReset;
            appliedProfile.cameraStorage=reading.cameraStorage;
            if(s.procedural.statusSignal!=active.procedural.statusSignal){
                output=active;output.procedural.statusSignal=s.procedural.statusSignal;
                return Change::status;
            }
            const bool cameraOnly=s.cam7!=appliedCamera;appliedCamera=s.cam7;
            if(commandChanged||cameraOnly)return Change::none; // No gait reset on a one-shot button.
        }
        appliedPlugin=f.plugin;
        appliedCamera=s.cam7;
        appliedProfile=reading;
        // Hooks, runtime capability checks and the filter backend are launch
        // properties. A UI change can gate requests, never enable new hooks.
        s.mode=active.mode;s.forwardMode=active.forwardMode;s.backOnly=active.backOnly;
        s.animation=active.animation;s.nativeDiagonalProbe=active.nativeDiagonalProbe;
        s.diagonalPose=active.diagonalPose;
        s.revision=active.revision+1;
        output=s;return Change::applied;
    }
};
}
