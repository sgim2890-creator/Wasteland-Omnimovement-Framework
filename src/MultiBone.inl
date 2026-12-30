// Included inside wof after BoneAccess.inl. The batch shares the legacy
// selector so a single trial and a multi-joint pulse cannot both be enabled.
namespace multi_bone {
struct Symbols {
    P input[18]{},latch[18]{},gate[9]{};
    bool valid=false,fault=false;
    double retry=-1;
    bool resolve(double time){
        if(valid)return true;
        if(time<retry||!single_bone::names.resolve(0,time))return false;
        retry=time+.5;
        char in[]="fWOF62In00",out[]="fWOF62Out00",use[]="bWOF62Use0";
        for(int i=0;i<18;++i){
            in[8]=out[9]=char('0'+(i+1)/10);
            in[9]=out[10]=char('0'+(i+1)%10);
            GraphNames::acquire(input[i],in);
            GraphNames::acquire(latch[i],out);
            if(!input[i]||!latch[i])return false;
        }
        for(int j:MultiBone::joints){
            use[9]=char('0'+j);
            GraphNames::acquire(gate[j],use);
            if(!gate[j])return false;
        }
        valid=true;
        return true;
    }
};
static Symbols names;

struct Access {
    single_bone::Access io;
    MultiBone::Mail observed{};
    bool ready(U mask)const {
        if(!io.ready())return false;
        const auto& table=pose_probe::cache;
        for(int j:MultiBone::joints)if((mask&(1u<<j))&&j!=io.joint)
            for(int k:{PoseProbe::parents[j],j,BoneAccess::childOf(j)})
                if(!table.id[k]||table.id[k]>table.size||!table.matches(k,table.data,table.id[k]-1))return false;
        return true;
    }
    bool selector(float slot,float single)const {
        float val=nanf32;
        return io.real(single_bone::names.input,val)&&val==single&&
               io.real(single_bone::names.slot,val)&&val==slot;
    }
    const char* receive(U mask,MultiBone::Mail& m){
        if(!io.verify()||!ready(mask))return "contextChanged";
        if(!names.resolve(io.stamp)||!io.real(single_bone::names.slot,m.slot)||
           !io.real(single_bone::names.input,m.single))return "noBindings";
        for(int j:MultiBone::joints){
            bool gate=false;
            if(!io.boolean(names.gate[j],gate))return "noBatchGate";
            if(gate)m.gates|=1u<<j;
            if(mask&(1u<<j))for(int k=0;k<3;++k){
                const int i=BoneAccess::channel(j,k)-1;
                if(!io.real(names.input[i],m.input.degrees[j][k])||
                   !io.real(names.latch[i],m.latch.degrees[j][k]))return "noBatchAngle";
            }
        }
        if(!io.player()||!selector(m.slot,m.single))return "superseded";
        observed=m;
        return nullptr;
    }
    const char* put(int slot,U mask,const MultiBone::Targets& target,MultiBone::Batch& result)const {
        if(!io.player()||!selector(observed.slot,observed.single))return "mailChanged";
        float selected=nanf32;
        for(int j:MultiBone::joints)if(mask&(1u<<j))for(int k=0;k<3;++k){
            const int i=BoneAccess::channel(j,k)-1;
            const float value=target.degrees[j][k];
            float angle=nanf32;
            if(!io.real(names.input[i],angle)||angle!=observed.input.degrees[j][k])return "angleChanged";
            if(slot&&value!=0&&!io.set(names.input[i],value,angle))return "angleRejected";
        }
        // If interrupted during staging, the selector is still zero and the
        // next evaluation discards the disabled inputs. Never replay angles.
        if(slot)for(int j:MultiBone::joints)if(mask&(1u<<j))for(int k=0;k<3;++k){
            auto& angle=result.samples[j][k].readback;
            if(!io.real(names.input[BoneAccess::channel(j,k)-1],angle)||
               angle!=target.degrees[j][k])return "incompleteBatch";
        }
        if(!ready(mask)||!selector(observed.slot,observed.single))return "pulseSuperseded";
        // Revoke only the identical, owned selector. Its inbox will expire
        // on the next evaluation, including when retirement precedes a trial.
        if(!slot)return io.set(single_bone::names.slot,0,selected)?nullptr:"retireRejected";
        result.sent=true;
        if(!io.set(single_bone::names.slot,float(slot),selected))return "slotRejected";
        result.accepted=true;
        return nullptr;
    }
};
static const char* receive(Access& a,U mask,MultiBone::Mail& m) noexcept {
    if(names.fault||single_bone::names.fault)return "accessDisabled";
    __try{return a.receive(mask,m);}
    __except(pose_probe::readFault(GetExceptionCode())){names.fault=true;return "readFault";}
}
static const char* put(Access& a,int slot,U mask,const MultiBone::Targets& target,MultiBone::Batch& result) noexcept {
    if(names.fault||single_bone::names.fault)return "accessDisabled";
    __try{return a.put(slot,mask,target,result);}
    __except(pose_probe::readFault(GetExceptionCode())){names.fault=true;return "writeFault";}
}
}
MultiBone::Batch MultiBone::update(const Snapshot& s,P manager,U generation,double now,Fresh fresh,
                                   const PoseProbeSample& pose,bool enabled,bool owned,
                                   int stage,const Targets& angles) noexcept {
    multi_bone::Access access{{s,manager,generation,fresh,now,3,pose.rigSerial}};
    access.io.pelvisOnly=combatPelvis(s);
    access.io.stopEpoch=angles.beforeMask?generation:0;
    return cycle(s,manager,generation,now,fresh,pose,enabled,owned,stage,angles,
        [&](U mask,Mail& m){return multi_bone::receive(access,mask,m);},
        [&](int slot,U mask,const Targets& t,Batch& b){return multi_bone::put(access,slot,mask,t,b);});
}
