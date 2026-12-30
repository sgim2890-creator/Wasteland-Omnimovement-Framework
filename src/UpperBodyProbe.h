#pragma once
#include "Core.h"
#include "CameraComposition73.h"
#include "CameraBones74.h"
#include <windows.h>

namespace wof {
struct UpperReadings {
    camera7::composition::Landmarks landmarks;
    camera7::bones74::Frame observed;
    float root=nanf32,com=nanf32,pelvis=nanf32,spine1=nanf32,spine2=nanf32,chest=nanf32,shoulders=nanf32,weapon=nanf32;
    float neck=nanf32,head=nanf32,leftCollar=nanf32,rightCollar=nanf32;
    float pelvisLocal=nanf32,spineLocal=nanf32;
    const char* status="unknown";
    float leftFootX=nanf32,leftFootY=nanf32,rightFootX=nanf32,rightFootY=nanf32;
    const char* legStatus="unknown";
    float comZ=nanf32,pelvisZ=nanf32,leftFootZ=nanf32,rightFootZ=nanf32,comForward=nanf32;
    float upperArm=nanf32,forearm=nanf32,hand=nanf32;
    float spineZ=nanf32,chestZ=nanf32;
};

// Main-loop observation only. No game calls, references held or transforms written.
// F4SE 0.7.9 GameReferences.h LoadedData, NiObjects.h, NiNodes.h and
// GameTypes.h StringCache. Only visit named edges of the 3P character rig.
class UpperBodyProbe {
    struct Link { P parent{},node{}; U index{}; double retry{}; };
    struct Pose { float rot[3][4]; float x,y,z,scale; };
    struct Slots { P data; uint16_t capacity,size; };
    static_assert(sizeof(Pose)==64);
    static constexpr const char* names_[]={
        "Root","COM","Pelvis","SPINE1","SPINE2","Chest","LArm_Collarbone","RArm_Collarbone",
        "Neck","HEAD","RArm_UpperArm","RArm_ForeArm1","RArm_ForeArm2","RArm_ForeArm3","RArm_Hand","WEAPON",
        "LLeg_Thigh","LLeg_Calf","LLeg_Foot","RLeg_Thigh","RLeg_Calf","RLeg_Foot"
    };
    static constexpr int parents_[]={-1,0,1,1,3,4,5,5,5,8,7,10,11,12,13,14};
    static constexpr int count=sizeof(parents_)/sizeof(int);
    static constexpr const char* missing_[count]={
        "noRootBone","noCOM","noPelvis","noSpine1","noSpine2","noChest","noLeftCollar","noRightCollar",
        "noNeck","noHead","noUpperArm","noForeArm1","noForeArm2","noForeArm3","noHand","noWeaponNode"};
    static constexpr const char* badAxis_[count]={
        "badRootAxis","badCOMAxis","badPelvisAxis","badSpine1Axis","badSpine2Axis","badChestAxis",
        "badLeftCollarAxis","badRightCollarAxis","badNeckAxis","badHeadAxis",nullptr,nullptr,nullptr,
        nullptr,nullptr,"badWeaponAxis"};
    struct FlatCache {
        P root{},data{};
        U length{};
        U ids[count]{}; // 1-based, zero = not resolved
        double retry{};
    } flat_{};
    static constexpr int legCount=6;
    static_assert(sizeof(names_)/sizeof(names_[0])==count+legCount);
    Link links_[count+legCount]{};
    struct LegCache {
        P table{};
        U length{},pelvis{},ids[legCount]{};
        double retry{};
        bool fault{};
    } legs_{};
    P player_{},loaded_{},root_{},cell_{};
    U weapon_{};
    double time_{};

    static bool valid(P p) noexcept {
        return p>=0x10000 && p<0x00007fffffff0000ull && !(p&7);
    }
    // The outer SEH fence guards against decommit during a sampled read.
    template<class T> static T at(P p,U offset) noexcept {
        T value{};
        if(valid(p))std::memcpy(&value,reinterpret_cast<const void*>(p+offset),sizeof(T));
        return value;
    }
    static bool named(P node,const char* name,U offset=0x10) noexcept {
        P entry=at<P>(node,offset);
        for(int hop=0;hop<4 && valid(entry);++hop){
            U flags=at<U>(entry,8);
            if(flags&0x4000){entry=at<P>(entry,0x10);continue;}
            if(flags&0x8000)return false;
            // ASCII bone names. StringCache can retain another consumer's casing.
            for(U i=0;i<32;++i){
                unsigned char ch=at<unsigned char>(entry,0x18+i);
                if(!name[i])return !ch;
                if(!ch||ch>=128)return false;
                if(ch>='a'&&ch<='z')ch-=32;
                const int c=name[i];
                if(ch!=(c>='a'&&c<='z'?c-32:c))return false;
            }
            break;
        }
        return false;
    }
    P resolve(int i,P parent,double now) noexcept {
        Link& edge=links_[i];
        if(!valid(parent)){edge={};return 0;}
        if(edge.parent!=parent)edge={parent};
        if(!edge.node&&now<edge.retry)return 0;
        Slots a=at<Slots>(parent,0x128);
        if(!valid(a.data)||!a.size||a.size>a.capacity||a.capacity>512){
            edge={parent,0,0,now+.5};return 0;
        }
        // Always re-fetch from live parent. Never dereference a cached child pointer.
        if(edge.node&&edge.index<a.size){
            P child=at<P>(a.data,8*edge.index);
            if(child==edge.node&&at<P>(child,0x28)==parent&&named(child,names_[i]))return child;
        }
        edge={parent,0,0,now+.5};
        P match=0;U slot=0;
        for(U k=0;k<a.size;++k){
            P child=at<P>(a.data,8*k);
            if(!valid(child)||child==parent||at<P>(child,0x28)!=parent||!named(child,names_[i]))continue;
            if(match)return 0;
            match=child;slot=k;
        }
        if(!match)return 0;
        edge={parent,match,slot,0};
        return match;
    }
    static bool sane(const Pose& p) noexcept {
        if(!(p.scale>.01f&&p.scale<100.f&&std::abs(p.x)<1e7f&&std::abs(p.y)<1e7f&&std::abs(p.z)<1e7f))return false;
        for(int i=0;i<3;++i){
            const auto &a=p.rot[i],&b=p.rot[(i+1)%3];
            const float norm=a[0]*a[0]+a[1]*a[1]+a[2]*a[2],dot=a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
            if(!(std::abs(norm-1)<.03f&&std::abs(dot)<.03f))return false;
        }
        return true;
    }
    static float heading(float x,float y) noexcept {
        return x*x+y*y>.01f?std::atan2(x,y):nanf32;
    }
    // 1.11.240 x64 only, already version-gated at plugin load. Confirmed by local
    // RTTI and BSFlattenedBoneTree's update (RVA 16C7230) and name use (16C6BE1).
    // GetObjectByName is NOT a read-only fallback: 16C6AB0 may create nodes.
    static bool flattened(P root) noexcept {
        static const P image=P(GetModuleHandleW(nullptr));
        return image&&at<P>(root,0)==image+0x2684fc0;
    }
    static constexpr U stride=0xa0;
    bool flatParent(int i,U index,int parent) const noexcept {
        if(parent>=int(index))return false;
        if(parents_[i])return parent>=0&&parent+1==int(flat_.ids[parents_[i]]);
        // COM may be attached directly to the tree or to one named Root
        // record under the tree. Do not accept arbitrary helper ancestors.
        if(parent<0)return true;
        const P intermediate=flat_.data+U(parent)*stride;
        return at<int16_t>(intermediate,0x80)<0&&named(intermediate,names_[0],0x90);
    }
    static float localYaw(bool flat,P node,P com,int index,const char*& reason) noexcept {
        // Both Pelvis and SPINE1 are children of COM. Read their actual local
        // basis in parent space, not the difference between two world yaws.
        auto fail=[&](const char* pelvis,const char* spine){
            if(!reason)reason=index==2?pelvis:spine;
            return nanf32;
        };
        P source=node;
        U offset=0x30;
        if(flat){
            const P live=at<P>(node,0x88);
            if(live){
                // Materialized nodes supply the pose, not the flat local copy.
                const P parent=at<P>(com,0x88);
                if(!valid(live))return fail("pelvisLiveInvalid","spineLiveInvalid");
                if(!valid(parent))return fail("pelvisNoLiveCOM","spineNoLiveCOM");
                if(at<P>(live,0x28)!=parent)return fail("pelvisParentMismatch","spineParentMismatch");
                if(!named(live,names_[index])||!named(parent,"COM"))
                    return fail("pelvisNameMismatch","spineNameMismatch");
                source=live;
            }else offset=0;
        }
        const auto local=at<Pose>(source,offset);
        if(flat&&at<P>(node,0x88)!=(offset?source:P{}))
            return fail("pelvisLiveChanged","spineLiveChanged");
        if(!sane(local)){
            if(!(local.scale>.01f&&local.scale<100.f))return fail("pelvisLocalScale","spineLocalScale");
            if(!(std::abs(local.x)<1e7f&&std::abs(local.y)<1e7f&&std::abs(local.z)<1e7f))
                return fail("pelvisLocalOffset","spineLocalOffset");
            return fail("pelvisLocalMatrix","spineLocalMatrix");
        }
        const float yaw=heading(local.rot[1][0],local.rot[1][1]);
        return std::isfinite(yaw)?yaw:fail("pelvisVerticalAxis","spineVerticalAxis");
    }
    // Resolve only the expected hierarchy. Parent is a signed transform index;
    // a negative value uses the tree itself as parent. Data stays engine-owned.
    const char* resolveFlat(P root,P (&nodes)[count],double now) noexcept {
        const U n=at<U>(root,0x140);
        const P data=at<P>(root,0x148);
        if(!n||n>512)return "flatCountInvalid";
        if(!valid(data))return "flatArrayInvalid";
        if(flat_.root!=root||flat_.data!=data||flat_.length!=n){
            flat_={};flat_.root=root;flat_.data=data;flat_.length=n;
        }
        const bool retry=now>=flat_.retry;
        if(retry)flat_.retry=now+.5;
        const char* failure=nullptr;
        // Parent-first records. Visit at most 256 candidates once on discovery,
        // then validate the cached records against the live table on every read.
        for(int i=1;i<count;++i){
            U& id=flat_.ids[i];
            if(!id)continue;
            const P record=data+(id-1)*stride;
            const int parent=at<int16_t>(record,0x80);
            if(!nodes[parents_[i]]||!named(record,names_[i],0x90)||!flatParent(i,id-1,parent)){
                id=0;
                continue;
            }
            nodes[i]=record;
        }
        if(retry&&(!nodes[2]||!nodes[6]||!nodes[9]||!nodes[count-1])){
            for(U k=0;k<n&&k<256;++k){
                const P record=data+k*stride;
                const int parent=at<int16_t>(record,0x80);
                if(parent>=int(k))continue;
                for(int i=1;i<count;++i){
                    if(nodes[i]||!nodes[parents_[i]])continue;
                    if(!flatParent(i,k,parent))continue;
                    if(!named(record,names_[i],0x90))continue;
                    nodes[i]=record;flat_.ids[i]=k+1;
                    break;
                }
                if(nodes[2]&&nodes[6]&&nodes[9]&&nodes[count-1])break;
            }
        }
        for(int i=1;i<count;++i)if(!nodes[i]){failure=missing_[i];break;}
        if(!failure)flat_.retry=now;
        return !nodes[1]?"flatNoCOM":failure;
    }
    // Installed 3P skeleton: Pelvis -> [LR]Leg_Thigh -> [LR]Leg_Calf ->
    // [LR]Leg_Foot. The Foot origin is the ankle, not the toe or ground contact.
    // Resolve this branch independently, including its own scan/retry budget.
    void flatLegs(P (&parts)[legCount],double now) noexcept {
        const P table=flat_.data;
        const U n=flat_.length,pelvis=flat_.ids[2];
        if(!pelvis||pelvis>n||!valid(table)||n>512)return;
        if(legs_.table!=table||legs_.length!=n||legs_.pelvis!=pelvis)
            legs_={table,n,pelvis};
        const auto matches=[&](int i,P record,U index){
            const U parent=i%3?legs_.ids[i-1]:pelvis;
            return parent&&parent<=index&&at<int16_t>(record,0x80)==int(parent-1)&&
                named(record,names_[count+i],0x90);
        };
        for(int i=0;i<legCount;++i){
            U& id=legs_.ids[i];
            if(!id||id>n){id=0;continue;}
            const P record=table+(id-1)*stride;
            if(matches(i,record,id-1))parts[i]=record;
            else id=0;
        }
        if((parts[2]&&parts[5])||now<legs_.retry)return;
        legs_.retry=now+.5;
        for(U k=pelvis;k<n&&k<pelvis+128;++k){
            const P record=table+k*stride;
            for(int i=0;i<legCount;++i){
                if(parts[i]||!matches(i,record,k))continue;
                parts[i]=record;
                legs_.ids[i]=k+1;
                break;
            }
            if(parts[2]&&parts[5])break;
        }
    }
    void sampleFeet(bool flat,P pelvis,double now,UpperReadings& out) noexcept {
        if(!pelvis){out.legStatus="noPelvis";return;}
        static constexpr const char* missingLeg[]={
            "noLeftThigh","noLeftCalf","noLeftFoot","noRightThigh","noRightCalf","noRightFoot"};
        P parts[legCount]{};
        if(flat)flatLegs(parts,now);
        else for(int i=0;i<legCount;++i)
            parts[i]=resolve(count+i,i%3?parts[i-1]:pelvis,now);
        Pose pair[2]{};
        for(int i=0;i<legCount;++i){
            if(!parts[i]){out.legStatus=missingLeg[i];return;}
            if(i%3!=2)continue;
            const auto ankle=at<Pose>(parts[i],flat?0x40:0x70);
            if(!sane(ankle)){out.legStatus=i==2?"invalidLeftFoot":"invalidRightFoot";return;}
            pair[i/3]=ankle;
        }
        // Publish an unmodified, synchronous pair in Fallout world units.
        out.leftFootX=pair[0].x;out.leftFootY=pair[0].y;
        out.rightFootX=pair[1].x;out.rightFootY=pair[1].y;
        out.leftFootZ=pair[0].z;out.rightFootZ=pair[1].z;
        out.legStatus=flat?"flatOK":"ok";
    }
    void readFeet(bool flat,P pelvis,double now,UpperReadings& out) noexcept {
        if(legs_.fault){out.legStatus="legReadDisabled";return;}
        __try {sampleFeet(flat,pelvis,now,out);}
        __except(readFault(GetExceptionCode())){
            legs_.fault=true;out.legStatus="legReadFault";
            out.leftFootX=out.leftFootY=out.rightFootX=out.rightFootY=nanf32;
        }
    }
    UpperReadings sample(const Snapshot& s,bool bones) noexcept {
        UpperReadings out;
        if(s.camera!=8||!valid(s.player)||!valid(s.cell)||!std::isfinite(s.time)||
            at<P>(s.player,0xb8)!=s.cell){
            *this={};out.legStatus=out.status="invalid3PContext";return out;
        }
        const P loaded=at<P>(s.player,0xf0),top=at<P>(loaded,8);
        if(!valid(top)){*this={};out.legStatus=out.status="missing3PRoot";return out;}
        if(player_!=s.player||loaded_!=loaded||root_!=top||cell_!=s.cell||weapon_!=s.form||s.time<time_){
            *this={};player_=s.player;loaded_=loaded;root_=top;cell_=s.cell;weapon_=s.form;
        }
        time_=s.time;
        P nodes[count]{};
        float* values[]={&out.root,&out.com,&out.pelvis,&out.spine1,&out.spine2,&out.chest,
            &out.leftCollar,&out.rightCollar,&out.neck,&out.head};
        constexpr int axes=sizeof(values)/sizeof(values[0]);
        Pose left{},parents[6]{};
        nodes[0]=named(top,names_[0])?top:resolve(0,top,s.time);
        const bool flat=nodes[0]&&flattened(nodes[0]);
        const char* failure=flat?resolveFlat(nodes[0],nodes,s.time):nullptr;
        const char* localFailure=nullptr;
        for(int i=0;i<count;++i){
            if(i&&!flat)nodes[i]=resolve(i,nodes[parents_[i]],s.time);
            if(!nodes[i]){if(!failure)failure=missing_[i];continue;}
            if(i==12||i==13)continue;
            if(i==2)out.pelvisLocal=localYaw(flat,nodes[i],nodes[1],i,localFailure);
            if(i==3)out.spineLocal=localYaw(flat,nodes[i],nodes[1],i,localFailure);
            const auto world=at<Pose>(nodes[i],flat&&i?0x40:0x70);
            // World basis vectors are stored consecutively (16C72BF..16C73xx).
            // The second basis is +Y, not the second column of the stored rows.
            const float yaw=sane(world)?heading(world.rot[1][0],world.rot[1][1]):nanf32;
            if(!std::isfinite(yaw)){
                if(!failure)failure=badAxis_[i];
                if(!sane(world))continue;
            }
            if(bones&&i>=1&&i<=8){
                if(i<6)parents[i]=world;
                constexpr int order[]{-1,-1,0,1,2,-1,4,5,3};
                const int j=order[i];
                if(j>=0&&sane(parents[parents_[i]]))
                    out.observed.j[j]=camera7::bones74::read(world,parents[parents_[i]],
                        {s.pos.x,s.pos.y,s.pos.z},s.actor,i==2);
            }
            if(i<axes)*values[i]=yaw;
            const camera7::composition::Position xyz{world.x,world.y,world.z};
            if(i==9)out.landmarks.head=xyz;
            if(i==6)out.landmarks.left=xyz;
            if(i==7)out.landmarks.right=xyz;
            if(i==2)out.landmarks.pelvis=xyz;
            if(i==15)out.landmarks.weapon=xyz;
            if(i==10)out.upperArm=yaw;
            if(i==11)out.forearm=yaw;
            if(i==14)out.hand=yaw;
            if(i==1){
                out.comZ=world.z-s.pos.z;
                out.comForward=(world.x-s.pos.x)*std::sin(s.actor)+(world.y-s.pos.y)*std::cos(s.actor);
            }
            if(i==2)out.pelvisZ=world.z-s.pos.z;
            if(i==3)out.spineZ=world.z-s.pos.z;
            if(i==5)out.chestZ=world.z-s.pos.z;
            if(i==6)left=world;
            if(i==7&&left.scale>0){
                const float dx=world.x-left.x,dy=world.y-left.y;
                if(dx*dx+dy*dy<10000)out.shoulders=heading(-dy,dx);
            }
            if(i==count-1&&s.form&&s.weapon==3)out.weapon=yaw;
        }
        readFeet(flat,nodes[2],s.time,out);
        out.leftFootZ-=s.pos.z;out.rightFootZ-=s.pos.z;
        auto& f=out.observed;
        f.skeleton=flat?flat_.data:top;f.actor=s.actor;f.time=s.time;f.weapon=s.form;f.revision=s.revision;
        f.feet[0]=out.leftFootZ;f.feet[1]=out.rightFootZ;
        f.footValid=std::abs(f.feet[0])<100&&std::abs(f.feet[1])<100;
        if(at<P>(s.player,0xb8)!=s.cell||at<P>(s.player,0xf0)!=loaded||at<P>(loaded,8)!=top||
           (flat&&nodes[1]&&(!flattened(nodes[0])||at<P>(nodes[0],0x148)!=flat_.data||
                    at<U>(nodes[0],0x140)!=flat_.length))){
            *this={};out={};out.legStatus=out.status="changed3PRoot";return out;
        }
        if(!std::isfinite(out.pelvisLocal)||!std::isfinite(out.spineLocal))
            out.pelvisLocal=out.spineLocal=nanf32;
        out.status=flat?"flatOK":"ok";
        if(failure)out.status=failure;
        else if(localFailure)out.status=localFailure;
        else if(!std::isfinite(out.shoulders))out.status="noShoulderLine";
        else if(!std::isfinite(out.weapon))out.status="noDrawnWeaponAxis";
        return out;
    }
    static int readFault(unsigned long code) noexcept {
        return code==EXCEPTION_ACCESS_VIOLATION||code==EXCEPTION_IN_PAGE_ERROR?
            EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH;
    }
public:
    UpperReadings read(const Snapshot& s,bool bones=false) noexcept {
        __try {return sample(s,bones);}
        __except(readFault(GetExceptionCode())){
            *this={};UpperReadings out;out.legStatus=out.status="poseReadFault";return out;
        }
    }
};
}
