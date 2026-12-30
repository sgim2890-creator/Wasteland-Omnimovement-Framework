// Include inside wof, following PoseProbe.inl. No new engine function, actor
// hook, manual transform refresh, game-thread task or retained bone pointer.
namespace single_bone {
struct Symbols {
    P input{},slot{},latch{},gate[18]{};
    double retry=-1;
    bool fault=false;
    bool resolve(int i,double stamp){
        if(input&&slot&&latch&&gate[i])return true;
        if(stamp<retry||get<unsigned char>(addr<2703283>())!=1||
           invoke<2268736,P>()!=addr<2703281>())return false;
        retry=stamp+.5;
        GraphNames::acquire(input,"fWOF6Input");
        GraphNames::acquire(slot,"fWOF6Slot");
        GraphNames::acquire(latch,"fWOF6Latch");
        char name[]="bWOF6Use00";
        for(int k=0;k<18;++k){
            name[8]=char('0'+(k+1)/10);name[9]=char('0'+(k+1)%10);
            GraphNames::acquire(gate[k],name);
        }
        return input&&slot&&latch&&gate[i];
    }
};
static Symbols names;
struct Access {
    const Snapshot& s;
    P manager;
    U generation;
    BoneAccess::Fresh fresh;
    double stamp;
    int joint;
    U rig;
    BoneAccess::Mail observed{};
    bool pelvisOnly=false;
    U stopEpoch=0;
    bool player()const {
        if(!fresh(generation,s.frame)||!PoseProbe::currentRig(s,manager,pelvisOnly,stopEpoch))return false;
        const auto& table=pose_probe::cache;
        if(table.serial!=rig||table.epoch!=generation)return false;
        for(const int k:{PoseProbe::parents[joint],joint,BoneAccess::childOf(joint)})
            if(!table.id[k]||table.id[k]>table.size||!table.matches(k,table.data,table.id[k]-1))return false;
        return !recheckActor(s,!s.vanilla,pelvisOnly)&&!bit(s.player,0xe00,8)&&!bit(s.player,0xe00,32)&&
               !bit(s.player,0xe01,4)&&!bit(s.player,0xdfe,3)&&!bit(s.player,0xdfd,128);
    }
    bool verify()const {
        return parentReady&&alignmentReady&&animationReady&&
               alignmentThread.load()==GetCurrentThreadId()&&alignmentBindings()&&
               signature(addr<2214545>(),"f30f115424184883ec284c8d442440e85c2200004883c428c3")&&
               signature(addr<2214601>(),"405341544883ec48488b0132db4889742470488bf248897c2478488d5424604c896c2440498bf84533ed4c896c2460ff5020")&&
               signature(addr<2230535>(),"488b89b80200004885c90f8590fa070032c0c3")&&
               get(addr<1276847>(),4*8)==addr<2230535>()&&
               get(addr<1276847>(),21*8)==addr<2230539>()&&
               get(addr<1276847>(),20*8)==addr<2230540>();
    }
    bool real(P key,float& value)const {
        return key&&invoke<2230541,bool>(s.player+0x48,&key,&value)&&std::isfinite(value);
    }
    bool boolean(P key,bool& value)const {
        return key&&invoke<2230539,bool>(s.player+0x48,&key,&value);
    }
    bool ready()const {
        if(!player()||invoke<2230520,int>(s.player+0x128)!=0)return false;
        const P proc=get(s.player,0x300),middle=proc?get(proc,8):0;
        if(!middle||weapon(middle,nullptr)!=s.form)return false;
        Snapshot check;
        if(controlStop(get(addr<4799306>()),s.player,check)!=Stop::ok)return false;
        int state=-1;
        bool active=true;
        auto key=graphNames.weaponState;
        return key&&invoke<2230540,bool>(s.player+0x48,&key,&state)&&state==s.pose.graph&&
            boolean(graphNames.driven,active)&&!active&&boolean(graphNames.slideState,active)&&!active&&
            boolean(graphNames.sprinting,active)&&int(active)==s.e4.sprinting&&
            fresh(generation,s.frame)&&managerIdentity(s)==manager;
    }
    const char* receive(int slot,BoneAccess::Mail& m){
        if(!verify()||!ready())return "contextChanged";
        if(!names.resolve(slot-1,stamp)||!real(names.slot,m.slot)||!real(names.input,m.input)||
           !real(names.latch,m.latch)||!boolean(names.gate[slot-1],m.gate))return "noBindings";
        if(!player())return "superseded";
        observed=m;
        return nullptr;
    }
    bool set(P key,float value,float& result)const {
        return key&&invoke<2214545,bool>(s.player+0x48,&key,value)&&real(key,result)&&result==value;
    }
    const char* put(int slot,float input,BoneSample& out)const {
        float angle=nanf32,selected=nanf32;
        if(!player()||!real(names.input,angle)||!real(names.slot,selected)||
           angle!=observed.input||selected!=observed.slot)return "mailChanged";
        // The angle cannot select a joint. Publish the selected slot LAST.
        // On retirement remove selection BEFORE touching the owned input.
        if(!slot){
            if(!set(names.slot,0,selected))return "retireRejected";
            if(angle!=0&&(!player()||!set(names.input,0,out.readback)))return "retireAngle";
            return nullptr;
        }
        if(input!=0&&!set(names.input,input,out.readback))return "angleRejected";
        if(!player()||!real(names.slot,selected)||selected!=0||!real(names.input,angle)||angle!=input)
            return "pulseSuperseded";
        out.sent=true;
        if(!set(names.slot,float(slot),selected))return "slotRejected";
        out.accepted=true;
        out.readback=angle;
        return nullptr;
    }
};
static const char* receive(Access& a,int slot,BoneAccess::Mail& m) noexcept {
    if(names.fault)return "accessDisabled";
    __try{return a.receive(slot,m);}
    __except(pose_probe::readFault(GetExceptionCode())){names.fault=true;return "readFault";}
}
static const char* put(Access& a,int slot,float command,BoneSample& result) noexcept {
    if(names.fault)return "accessDisabled";
    __try{return a.put(slot,command,result);}
    __except(pose_probe::readFault(GetExceptionCode())){names.fault=true;return "writeFault";}
}
}
BoneSample BoneAccess::update(const Snapshot& s,P manager,U generation,double now,Fresh fresh,
                              const PoseProbeSample& pose,bool enabled,bool owned,
                              int joint,int axis,float degrees) noexcept {
    single_bone::Access access{s,manager,generation,fresh,now,joint,pose.rigSerial};
    return cycle(s,manager,generation,now,fresh,pose,enabled,owned,joint,axis,degrees,
        [&](int i,Mail& m){return single_bone::receive(access,i,m);},
        [&](int i,float n,BoneSample& b){return single_bone::put(access,i,n,b);});
}
