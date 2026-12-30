// Caller validates ownership and executes under the main-loop SEH boundary.
static bool slideReal(P holder,P key,float value,float low,float high,float& result){
    float prior=nanf32;
    if(!key||!(value>=low&&value<=high)||!invoke<2230541,bool>(holder,&key,&prior)||
       !(prior>=low&&prior<=high))return false;
    if(prior!=value&&!invoke<2214545,bool>(holder,&key,value))return false;
    return invoke<2230541,bool>(holder,&key,&result)&&std::abs(result-value)<.00001f;
}
const char* applySlideEntry(Snapshot& s,P manager,U generation,CurrentTask fresh){
    static bool fault=false; // main-thread only
    auto& x=s.slide;
    const bool arm=x.mask==0&&x.dispatch&&!x.sent&&!x.off;
    const bool active=x.mask==1&&x.entryArmed&&!x.dispatch&&!x.off&&
        x.entryClockMs>=0&&x.entryClockMs<=x.totalMs+1&&!x.entryDone&&!std::strcmp(x.animation,"WOFLower");
    if(fault||!lowerGraphReady||!alignmentReady||!parentReady||!animationReady||
       alignmentThread.load()!=GetCurrentThreadId()||!manager||manager!=s.clock.manager||
       !fresh||!fresh(generation,s.frame)||!x.id||!x.lower||!x.reserve||(!arm&&!active)||
       x.watchdog||x.entryAttempt||!(x.entryCommand>=.009f&&x.entryCommand<=1)||
       !(x.entryFade>=.069f&&x.entryFade<=.351f)||!s.player||!s.cell||!s.form||
       s.camera!=8||s.weapon!=3||s.e4.weaponType!=9||s.ground!=1||s.vanilla||
       s.e4.sprinting!=0||s.e4.sync!=0||s.e4.driven!=0||externalAnimation(s)||
       s.pose.pending||s.pose.held||!s.clock.loaded||!s.clock.root)
        return "entryGuard";
    if(arm?(!slideStartGate(s)||s.stop!=Stop::ok):
       (!slideUpper(s)||!x.safeGround||
        !(s.stop==Stop::limited||s.stop==Stop::combat||s.stop==Stop::ok||
          (s.stop==Stop::otherCamera&&!std::strcmp(s.guard,"zoomAnimationADS")))))return "entryContext";
    x.entryAttempt=true;
    __try{
        if(!signature(addr<2214545>(),"f30f115424184883ec284c8d442440e85c2200004883c428c3")||
           !signature(addr<2214601>(),"405341544883ec48488b0132db4889742470488bf248897c2478488d5424604c896c2440498bf84533ed4c896c2460ff5020")||
           !signature(addr<2230535>(),"488b89b80200004885c90f8590fa070032c0c3")||
           get(addr<1276847>(),4*8)!=addr<2230535>()||!alignmentBindings()){
            fault=true;return "entryCodeChanged";
        }
        const P p=s.player,holder=p+0x48;
        P weight=graphNames.entryWeight,fade=graphNames.entryFade,mask=graphNames.slideState,
          sprint=graphNames.sprinting,driver=graphNames.driven,sync=graphNames.sync;
        if(!weight||!fade||!mask||!sprint||!driver||!sync)return "entryNames";
        if(managerIdentity(s)!=manager||get(p,0xf0)!=s.clock.loaded||get(s.clock.loaded,8)!=s.clock.root||
           cameraBlock(p,active&&x.safeGround&&(s.gun==6||s.gun==8||x.adsTail))||
           bit(p,0x131,1)||bit(p,0xe00,8)||get<U>(p,0x134)!=s.actions||
           invoke<2230520,int>(p+0x128)!=0)return "entryPlayerChanged";
        const P proc=get(p,0x300),middle=proc?get(proc,8):0;
        if(!middle||weapon(middle,nullptr)!=s.form)return "entryWeaponChanged";
        Snapshot gate;
        if(controlStop(get(addr<4799306>()),p,gate)!=Stop::ok)return "entryNoControl";
        bool playing=false,native=false,driven=false;
        int syncing=-1;
        float prior=nanf32,duration=nanf32;
        if(!invoke<2230539,bool>(holder,&mask,&playing)||playing!=active||
           !invoke<2230539,bool>(holder,&driver,&driven)||driven||
           !invoke<2230539,bool>(holder,&sprint,&native)||native||
           !invoke<2230540,bool>(holder,&sync,&syncing)||syncing!=0||
           !invoke<2230541,bool>(holder,&weight,&prior)||!(prior>=0&&prior<=1)||
           !invoke<2230541,bool>(holder,&fade,&duration)||!(duration>=.069f&&duration<=.351f)||
           managerIdentity(s)!=manager||!fresh(generation,s.frame))return "entryGraphChanged";
        x.entryPrior=prior;x.entryFadeRead=duration;
        if(arm){
            if(!slideReal(holder,graphNames.lowerRelease,.16f,.03f,.17f,x.clearFadeRead)||
               !slideReal(holder,graphNames.legsRate,x.clipRate,.50f,3.2f,x.clipRateRead)||
               !slideReal(holder,graphNames.lowerTimeout,x.timer,.58f,3.2f,x.timerRead))
                return "timelineRejected";
        }
        if(arm&&duration!=x.entryFade){
            if(!invoke<2214545,bool>(holder,&fade,x.entryFade)||
               !invoke<2230541,bool>(holder,&fade,&x.entryFadeRead))return "entryFadeRejected";
        }
        if(std::abs(x.entryFadeRead-x.entryFade)>.00001f)return "entryFadeMismatch";
        if(!fresh(generation,s.frame)||managerIdentity(s)!=manager)return "entrySuperseded";
        if(prior!=x.entryCommand){
            x.entryWrite=invoke<2214545,bool>(holder,&weight,x.entryCommand);
            if(!x.entryWrite)return "entryWeightRejected";
        }
        float read=nanf32;
        if(!invoke<2230541,bool>(holder,&weight,&read))return "entryUnreadable";
        x.entryRead=read;
        if(!(std::abs(read-x.entryCommand)<=.00001f))return "entryMismatch";
        x.entryArmed=true;
        if(x.rising){
            // Preserve the original cancel fade unless the remaining pose
            // has actually reached the last 10 percent of its contribution.
            if(read<=.10f&&!slideReal(holder,graphNames.lowerRelease,.035f,.03f,.17f,x.clearFadeRead))
                return "nativeRelease";
            return "exitApplied";
        }
        x.entryDone=active&&x.entryCommand==1.f;
        return arm?"entryPrepared":x.entryDone?"entryComplete":"entryApplied";
    }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
              EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        fault=true;return "entryFault";
    }
}
