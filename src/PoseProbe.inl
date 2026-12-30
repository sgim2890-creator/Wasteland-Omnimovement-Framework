// Included once in Runtime.cpp inside wof. This file has NO transform
// setter. The existing, version-checked applyParentHeading is the only
// submit path. BSFlattenedBoneTree access mirrors UpperBodyProbe.
namespace pose_probe {
constexpr U stride=0xa0;
constexpr int count=PoseProbe::count;
inline bool valid(P p) noexcept {
    return p>=0x10000&&p<0x00007fffffff0000ull&&!(p&7);
}
inline bool named(P object,const char* name,int offset) noexcept {
    if(!valid(object))return false;
    auto entry=get(object,offset);
    for(int i=0;i<4&&valid(entry);++i){
        const auto flags=get<U>(entry,8);
        if(flags&0x4000){entry=get(entry,0x10);continue;}
        if(flags&0x8000)return false;
        for(int k=0;k<32;++k){
            int ch=get<unsigned char>(entry,0x18+k);
            const int c=name[k];
            if(!c)return !ch;
            if(!ch||ch>=128)return false;
            if(ch>='a'&&ch<='z')ch-=32;
            if(ch!=(c>='a'&&c<='z'?c-32:c))return false;
        }
        break;
    }
    return false;
}
inline P rootFrom(P top) noexcept {
    if(!valid(top))return 0;
    if(named(top,"Root",0x10))return top;
    const P children=get(top,0x128);
    const auto capacity=get<uint16_t>(top,0x130),n=get<uint16_t>(top,0x132);
    if(!valid(children)||n>capacity||capacity>512)return 0;
    P found=0;
    for(int i=0;i<n;++i){
        const P child=get(children,i*8);
        if(!valid(child)||child==top||get(child,0x28)!=top||!named(child,"Root",0x10))continue;
        if(found)return 0;
        found=child;
    }
    return found;
}
// Cache only index hints. Never dereference a previous frame's memory.
// A different table, owner or generation triggers a fresh bounded lookup.
struct Table {
    P tree{},data{},player{},manager{};
    U size{},epoch{},weapon{};
    U id[count]{}; // index + 1
    uint64_t verifiedFrame{};
    U serial{};
    bool matches(int i,P table,U k)const noexcept {
        const auto record=table+k*stride;
        const int parent=get<int16_t>(record,0x80);
        if(parent>=int(k))return false;
        if(i==1){
            if(parent>=0){
                const auto root=table+U(parent)*stride;
                if(get<int16_t>(root,0x80)>=0||!named(root,"Root",0x90))return false;
            }
        }else{
            const auto ancestor=id[PoseProbe::parents[i]];
            if(!ancestor||parent<0||U(parent)+1!=ancestor)return false;
        }
        return named(record,PoseProbe::names[i],0x90);
    }
    bool discover(P table,U n) noexcept {
        for(U k=0;k<n;++k){
            for(int i=1;i<count;++i){
                if(!matches(i,table,k))continue;
                if(id[i])return false; // ambiguous same-name sibling
                id[i]=k+1;break;
            }
        }
        return true;
    }
    bool sample(const Snapshot& s,P graph,U gen,PoseProbeSample& out) noexcept {
        const auto live=rootFrom(s.clock.root);
        if(!valid(live)||get(live)!=base+0x2684fc0)return false;
        const P table=get(live,0x148);
        const U n=get<U>(live,0x140);
        if(!n||n>512||!valid(table))return false;
        if(live!=tree||table!=data||size!=n||player!=s.player||
           manager!=graph||gen!=epoch||weapon!=s.form){
            *this={live,table,s.player,graph,n,gen,s.form};
            static U serialSource=0; // used only on the verified main thread
            serial=++serialSource;
            if(!discover(table,n))return false;
        }
        out.bones=1;
        out.world[0]=ProbeTransform::decode(get<ProbeBasis>(live,0x70));
        for(int i=1;i<count;++i){
            if(!id[i])continue;
            const auto k=id[i]-1;
            if(k>=n||!matches(i,table,k))return false;
            out.bones|=1u<<i;
            out.world[i]=ProbeTransform::decode(get<ProbeBasis>(table+k*stride,0x40));
        }
        // Never consult 0x88 materialized-node aliases. A node parent and
        // a flattened pose parent need not describe the same attachment.
        if(rootFrom(s.clock.root)!=live||get(live)!=base+0x2684fc0||
           get(live,0x148)!=table||get<U>(live,0x140)!=n)return false;
        out.classify();
        out.rigSerial=serial;
        verifiedFrame=out.poseLevel==3?s.frame:0;
        return true;
    }
};
static Table cache;
inline bool current(const Snapshot& s,P graph) noexcept {
    return managerIdentity(s)==graph&&valid(s.clock.loaded)&&valid(s.clock.root)&&
        get(s.player,0xf0)==s.clock.loaded&&get(s.clock.loaded,8)==s.clock.root&&
        get<U>(s.player,0x134)==s.actions&&get<U>(s.player,0x130)==s.flags&&third(s.player);
}
inline int readFault(unsigned long code) noexcept {
    return code==EXCEPTION_ACCESS_VIOLATION||code==EXCEPTION_IN_PAGE_ERROR?
        EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH;
}
}
PoseProbeSample PoseProbe::capture(const Snapshot& s,P manager,U generation,double stamp) noexcept {
    auto& cache=pose_probe::cache;
    static bool fault=false;
    PoseProbeSample result;
    result.status="context";
    if(!animationReady||!alignmentReady||alignmentThread.load()!=GetCurrentThreadId()||
       !context(s,manager,generation,stamp))return result;
    if(fault){result.status="captureDisabled";return result;}
    __try{
        if(!pose_probe::current(s,manager)||!cache.sample(s,manager,generation,result)||
           !pose_probe::current(s,manager)){
            cache={};result={};result.status="unverifiedRig";return result;
        }
        result.status=result.poseLevel==3?"worldSnapshot":"partialRig";
    }__except(pose_probe::readFault(GetExceptionCode())){
        fault=true;cache={};result={};result.status="captureFault";
    }
    return result;
}
bool PoseProbe::currentRig(const Snapshot& s,P manager,bool pelvisOnly,U stopEpoch) noexcept {
    // Only MultiBone after its transport/angle guard can request this path.
    const auto& t=s.e4.token;
    const bool preparing=stopEpoch&&t.generation==stopEpoch&&t.pending&&t.watchArmed&&t.proof&&
        t.id&&s.slide.prepTicket==t.id&&s.stop==Stop::limited&&s.guard&&
        !std::strcmp(s.guard,"slideExclusive")&&s.slide.reserve&&s.slide.lower&&s.slide.id&&
        s.slide.mask==0&&!s.slide.dispatch&&!s.slide.sent&&!s.slide.authorized&&!s.slide.write&&
        s.vanilla&&s.e4.sprinting==1&&!s.e4.queued&&!pelvisOnly&&!t.stopCancelled&&!t.extraStops;
    if(!animationReady||!alignmentReady||alignmentThread.load()!=GetCurrentThreadId()||
       !manager||s.clock.manager!=manager||s.camera!=8||!s.frame||s.ground!=1||
       (s.stop!=Stop::ok&&!preparing&&!(pelvisOnly&&combatPelvis(s)))||!s.player||!s.cell||!s.form||externalAnimation(s))return false;
    const auto& cache=pose_probe::cache;
    if(cache.verifiedFrame!=s.frame||cache.manager!=manager||cache.player!=s.player||
       cache.weapon!=s.form)return false;
    __try{
        if(!pose_probe::current(s,manager))return false;
        const P live=pose_probe::rootFrom(s.clock.root);
        if(!live||live!=cache.tree||get(live)!=base+0x2684fc0||
           get<U>(live,0x140)!=cache.size)return false;
        const P table=get(live,0x148);
        if(!table||table!=cache.data)return false;
        for(int i:{1,2,3,4,5,16,19}){
            if(!cache.id[i]||cache.id[i]>cache.size||!cache.matches(i,table,cache.id[i]-1))return false;
        }
        return pose_probe::current(s,manager);
    }__except(pose_probe::readFault(GetExceptionCode())){
        pose_probe::cache={};return false;
    }
}
float PoseProbe::readParent(const Snapshot& s,P manager,U generation,bool(*fresh)(U,uint64_t)) noexcept {
    static bool fault=false;
    if(!alignmentReady||!animationReady||!parentReady||alignmentThread.load()!=GetCurrentThreadId()||
       !fresh||!fresh(generation,s.frame)||!manager||!s.player||!s.clock.root||!s.clock.loaded||
       fault||s.camera!=8||s.stop!=Stop::ok)return nanf32;
    __try{
        float actual=nanf32;
        int state=-1;
        auto key=graphNames.alignment.parent,stateKey=graphNames.weaponState;
        if(!key||!stateKey||!alignmentBindings()||!currentRig(s,manager)||
           !invoke<2230540,bool>(s.player+0x48,&stateKey,&state)||state!=48||
           !invoke<2230541,bool>(s.player+0x48,&key,&actual)||
           !fresh(generation,s.frame)||!pose_probe::current(s,manager))return nanf32;
        return actual;
    }__except(pose_probe::readFault(GetExceptionCode())){
        fault=true;return nanf32;
    }
}
