#pragma once
// Input/dispatch state tests. All graph values and receipts are fixtures.
template<class Input>
int omniPolicyChecks(Input input){
    constexpr U keys[]{17,25,24,26,18,22,20,21}; // F FR R BR B BL L FL
    Settings cfg;
    cfg.mode=Backend::E2;cfg.diagonalPose=true;
    auto tick=[&](ForwardSector& sector,const Snapshot& prev,U mask,double dt=.01){
        auto s=input(int(prev.frame+1),prev.time+dt,mask,0);
        s.sector={}; // discard the historical diagonal-only fixture policy
        if(mask==19||mask==28)s.stop=Stop::opposed;
        selectPosePolicy(s,prev,cfg);
        if(!cfg.nativeDiagonalProbe)checkPoseSample(s,prev);
        sector.update(s,prev,true,cfg.nativeDiagonalProbe);
        return s;
    };
    // Legacy defaults, master switch, and each independent direction gate.
    for(int off=-3;off<8;++off){
        cfg.omni.enabled=off!=-2;
        if(off!=-3)for(int i=0;i<8;++i)cfg.omni.direction[i]=i!=off;
        for(int i=0;i<8;++i){
            ForwardSector sector;
            auto s=tick(sector,{},keys[i]);
            const bool allow=off==-3?inFrontSector(Dir(i)):off!=-2&&i!=off;
            CHECK(s.move.dir==Dir(i)&&s.sector.poseAllowed==allow);
            CHECK(s.sector.virtualPose==(allow&&i!=F));
            CHECK(startEligible(s)==(allow&&i==F));
            CHECK(canStartPose(s)==(allow&&i!=F));
        }
    }
    for(bool& d:cfg.omni.direction)d=true;
    for(U mask:{21u,25u}){
        ForwardSector sector;
        cfg.forwardDiagonals=false;
        auto s=tick(sector,{},mask);
        CHECK(!s.sector.poseAllowed&&!canStartPose(s)&&!startEligible(s));
        cfg.forwardDiagonals=true;cfg.nativeDiagonalProbe=true;
        s=tick(sector,s,mask);
        CHECK(!s.sector.virtualPose&&!canStartPose(s)&&startEligible(s));
        cfg.nativeDiagonalProbe=false;
    }
    for(int sign:{-1,1}){
        ForwardSector sector;Snapshot prev{};
        for(int step=0;step<=8;++step){
            const int i=(8+step*sign)%8;
            auto s=tick(sector,prev,keys[i]);
            CHECK(s.sector.session==1&&s.sector.omniSession==1);
            CHECK(s.sector.virtualPose==(i!=F));
            // Direction is normalized graph yaw. Only measured COM relative to
            // actor can choose the correction sign, even across the +/-pi seam.
            s.actor=179.f*pi/180;s.pose.held=true;s.pose.request=1;s.pose.graph=48;
            auto& v=s.upper;
            v.direction=i/8.f;v.root=v.pelvis=s.actor;
            v.turnGoal=v.leftTurn=v.parentRead=0;
            for(float yaw:{-50.f,-16.f,4.f,16.f,50.f}){
                v.com=wrap(s.actor+yaw*pi/180);
                const float cmd=parentHeading(s,v);
                if(inFrontSector(s.move.dir))CHECK(!std::isfinite(cmd));
                else {
                    const float expected=std::abs(yaw)<6?0:std::copysign(std::abs(yaw)>40?25.f:8.f,yaw);
                    CHECK(std::abs(cmd-expected)<.001f);
                }
            }
            if(!inFrontSector(s.move.dir)){
                for(int gate=0;gate<10;++gate){
                    auto bad=s;
                    switch(gate){
                        case 0:bad.upper.direction+=.125f;break;
                        case 1:bad.upper.com=bad.actor+2;break;
                        case 2:bad.upper.root+=1;break;
                        case 3:bad.upper.parentRead=nanf32;break;
                        case 4:bad.pose.leaving=true;break;
                        case 5:bad.vanilla=true;break;
                        case 6:bad.external=Yield::slide;break;
                        case 7:bad.ap=0;break;
                        case 8:bad.secondaryHeld=true;break;
                        case 9:bad.pose.graph=0;break;
                    }
                    CHECK(!std::isfinite(parentHeading(bad,bad.upper)));
                }
            }
            prev=s;
        }
    }
    for(U overlap:{19u,28u}){
        ForwardSector sector;
        auto last=tick(sector,{},overlap==19?18:20);
        last.pose.held=true;last.pose.graph=48;
        auto gap=tick(sector,last,overlap);
        CHECK(!gap.intent()&&!gap.sector.session&&!gap.sector.virtualPose);
        CHECK(gap.sector.omniSession==last.sector.omniSession);
        gap.pose.held=true;gap.pose.graph=48;
        auto prolonged=sector;
        CHECK(!tick(prolonged,gap,overlap,.061).sector.omniSession);
        auto resume=tick(sector,gap,24);
        CHECK(resume.sector.omniSession==last.sector.omniSession);
        CHECK(resume.sector.session==resume.frame&&resume.sector.session!=last.sector.session);
        for(U release:{0u,16u,8u}){
            auto branch=sector;
            auto up=tick(branch,resume,release);
            CHECK(!up.sector.omniSession&&!up.sector.session&&!up.sector.virtualPose);
            auto next=tick(branch,up,24);
            CHECK(next.sector.omniSession==next.frame&&next.sector.omniSession!=resume.sector.omniSession);
        }
    }
    return 0;
}

template<class Input>
int omniPoseChecks(Input input){
    CHECK(!omniPolicyChecks(input));
    constexpr U path[]{21,20,22,18,26,24,25}; // FL L BL B BR R FR
    auto tick=[&](int frame,double t,U keys,int state=48){
        auto s=input(frame,t,keys,state);
        s.sector.virtualPose=s.move.dir!=None&&s.move.dir!=F;
        if(keys==19||keys==28)s.stop=Stop::opposed;
        return s;
    };
    for(U mask:path){
        auto s=tick(1,1.,mask,0);
        CHECK(virtualPoseAxes(s)&&canStartPose(s)&&!startEligible(s));
        if(s.forward&&s.right){
            s.forward*=.70710678f;s.right*=.70710678f;
            s.move=resolve(s.right,s.forward,0);
            CHECK(virtualPoseAxes(s)&&canStartPose(s));
        }
        auto bad=s;bad.right=-bad.right;bad.forward=-bad.forward;
        CHECK(!virtualPoseAxes(bad)&&!canStartPose(bad));
        bad=s;bad.forward=nanf32;CHECK(!virtualPoseAxes(bad));
        bad=s;bad.right=.01f;bad.forward=-.02f;CHECK(!virtualPoseAxes(bad));
        bad=s;bad.e4.token.id=77;CHECK(!canStartPose(bad));
        bad=s;bad.ap=0;CHECK(!canStartPose(bad));
        bad.godMode=1;CHECK(canStartPose(bad));
        bad.debit=.1f;CHECK(!canStartPose(bad));
        bad=s;bad.sector.poseAllowed=false;CHECK(!canStartPose(bad));
        bad=s;bad.sector.virtualPose=bad.sector.virtualDiagonal=false;
        CHECK(!canStartPose(bad));
        bad=s;bad.e4.mode=AnimationMode::ObserveOnly;CHECK(!canStartPose(bad));
        PoseBridge b;
        CHECK(!b.queue(s,9,7,true,false,false));
        CHECK(!b.queue(s,9,7,true,true,true));
        CHECK(b.queue(s,9,7,true,true,false));
        bad=s;bad.cell++;CHECK(!b.claim(bad,9,7,s.time,false));
        bad=s;bad.sector.session++;CHECK(!b.claim(bad,9,7,s.time,false));
        bad=s;bad.pose.request++;CHECK(!b.claim(bad,9,7,s.time,false));
        bad=s;bad.sector.poseAllowed=false;CHECK(!b.claim(bad,9,7,s.time,false));
        CHECK(!b.claim(s,8,7,s.time,false));
        CHECK(b.claim(s,9,7,s.time,false));
        b.receipt(s,9,true,1,"accepted",s.pose);
        auto live=tick(2,1.01,mask);CHECK(!b.queue(live,9,7,true,true,false)&&b.entered);
        live.pose.actorId=live.pose.cellId=1;
        auto gap=tick(3,1.15,mask);gap.stop=Stop::cell;gap.pose.actorId=gap.pose.cellId=1;
        gap.e4.graphAvailable=1;CHECK(poseClockPair(gap,live));
        gap.sector.poseAllowed=false;CHECK(!poseClockPair(gap,live));
        auto mismatch=tick(3,1.02,mask);
        mismatch.right=-mismatch.right;mismatch.forward=-mismatch.forward;
        checkPoseSample(mismatch,live);CHECK(mismatch.stop==Stop::stale);
        auto paused=b;
        CHECK(!paused.queue(mismatch,9,7,true,true,false)&&mismatch.pose.transient);
        auto matching=tick(4,1.04,mask);
        CHECK(!paused.queue(matching,9,7,true,false,false)&&!paused.stopping&&matching.pose.request==1);
        auto tgm=b;matching.ap=0;matching.godMode=1;
        CHECK(!tgm.queue(matching,9,7,true,true,false)&&!tgm.stopping);
        matching=tick(5,1.05,mask);matching.ap=0;matching.godMode=0;
        CHECK(tgm.queue(matching,9,7,true,true,false)&&tgm.stopping);
        for(int blocker=0;blocker<14;++blocker){
            auto branch=b;
            auto k=tick(3,1.02,blocker==1?17:mask);
            switch(blocker){
                case 0:case 1:k.sector.poseAllowed=false;break;
                case 2:k.sprint=false;break;
                case 3:k.buttons=16;break;
                case 4:k.vanilla=true;break;
                case 5:k.e4.sprinting=1;break;
                case 6:k.e4.primary=true;break;
                case 7:k.stop=Stop::exhausted;break;
                case 8:k.external=Yield::slide;break;
                case 9:k.external=Yield::traversal;break;
                case 10:k.stop=Stop::menu;break;
                case 11:k.camera=0;break;
                case 12:k.secondaryHeld=true;break;
                case 13:k.stop=Stop::combat;k.gun=4;break;
            }
            bool ready=branch.queue(k,9,7,true,true,false);
            CHECK(branch.stopping&&!k.pose.transient&&!k.pose.entering);
            CHECK(ready==(blocker<=3||blocker==7));
        }
        // Isolated heading collapse must request cleanup even for rear or side keys.
        auto stuck=b;
        for(int i=1;i<=9&&!stuck.stopping;++i){
            auto k=tick(i+2,1.01+i*.11,mask);k.pos.y=float(i*30);
            stuck.queue(k,9,7,true,true,false);
        }
        CHECK(stuck.locked&&stuck.stopping&&!std::strcmp(stuck.stopReason,"straightLock"));
        // Reproduce R/L/BR collapsing onto a camera-relative FL trajectory.
        // Test every nonforward key, mirroring the wrong trajectory for FL.
        // Cross +/-pi in world space, with correctly aligned controller axes.
        const float wrong=mask==21?pi/4:-pi/4;
        auto trajectory=[&](int i,float angle){
            auto k=tick(i+2,1.01+.051*i,mask);
            k.yaw=3.10f;
            k.move=resolve(k.right,k.forward,k.yaw);
            const Vec vector=axis(k.yaw+angle);
            k.pos={vector.x*i*14,vector.y*i*14,0};
            return k;
        };
        auto wrongWay=b;
        for(int i=1;i<=10;++i){
            auto k=trajectory(i,wrong);
            const bool dispatch=wrongWay.queue(k,9,7,true,true,false);
            CHECK(k.stop==Stop::ok&&k.intent()&&k.sector.virtualPose);
            if(i<10){CHECK(!dispatch&&!wrongWay.stopping&&!wrongWay.locked);continue;}
            CHECK(dispatch&&k.pose.leaving&&wrongWay.locked&&wrongWay.stopping);
            CHECK(!std::strcmp(k.pose.cause,"directionMismatch")&&wrongWay.claim(k,9,7,k.time,false));
            wrongWay.receipt(k,9,true,1,"accepted",k.pose);
        }
        auto ended=tick(13,1.54,mask,0);
        CHECK(!wrongWay.queue(ended,9,7,true,true,false)&&!wrongWay.grant);
        auto rejected=tick(14,1.55,mask,0);
        CHECK(!wrongWay.queue(rejected,9,7,true,true,false)&&wrongWay.locked);
        CHECK(rejected.intent()&&!std::strcmp(rejected.pose.reason,"directionMismatch"));
        // A receipt and correct controller axes alone never clear a quarantine.
        // Use a new uninterrupted interval, with no second Shift edge.
        for(int fps:{30,60,120,165}){
            auto branch=wrongWay;
            const double dt=1./fps;
            const int limit=std::max(3,int(std::ceil(fps*.060)));
            for(int i=0;i<=limit;++i){
                auto k=tick(16+i,2.+i*dt,mask,0);
                k.pos={k.move.unit.x*float(i*400*dt),k.move.unit.y*float(i*400*dt),0};
                const bool ready=branch.queue(k,9,7,true,true,false);
                if(i<limit)CHECK(!ready&&branch.locked&&!k.pose.entering);
                else {
                    CHECK(ready&&!branch.locked&&k.pose.entering);
                    CHECK(!std::strcmp(k.pose.gap,"headingRecovered")&&branch.claim(k,9,7,k.time,false));
                    branch.receipt(k,9,true,1,"accepted",k.pose);
                    CHECK(branch.grant==k.frame);
                }
            }
        }
        for(int guard=0;guard<11;++guard){
            auto branch=wrongWay;
            for(int i=0;i<9;++i){
                auto k=tick(i+16,2.+.01*i,mask,0);
                k.pos={k.move.unit.x*4*i,k.move.unit.y*4*i,0};
                if(i==4)switch(guard){
                case 0:k.pos={0,0,0};break;
                case 1:k.sprint=false;break;
                case 2:k.external=Yield::slide;break;
                case 3:k.stop=Stop::exhausted;break;
                case 4:k.yaw=1;break;
                case 5:k.cell++;break;
                case 6:k.pos.z=10;break;
                case 7:k.pose.graph=48;break;
                case 8:k.e4.primary=true;break;
                case 9:k.sector.session++;break;
                case 10:break;
                }
                CHECK(!branch.queue(k,9,7,true,guard!=10||i!=4,false)&&branch.locked);
            }
        }
        {
            auto branch=wrongWay;
            branch.rejected[live.move.dir].retries=2;
            for(int i=0;i<12;++i){
                auto k=tick(i+16,2.+.01*i,mask,0);
                k.pos={k.move.unit.x*4*i,k.move.unit.y*4*i,0};
                CHECK(!branch.queue(k,9,7,true,true,false)&&branch.locked);
                CHECK(!std::strcmp(k.pose.phase,"RepeatedFailure"));
            }
        }
        if(mask==24){
            // Actual recorded D hold after L release, E4.7 #1338–1343.
            // Use measured world coordinates, clock and camera yaw. The
            // graph grant is a fixture. The exit is proposed, not sent.
            constexpr Position observed[]={
                {49415.93f,6937.882f,797.9222f},{49416.63f,6937.2773f,797.70667f},
                {49416.17f,6937.849f,797.5423f},{49414.63f,6939.5015f,797.4361f},
                {49411.645f,6942.6084f,797.37335f},{49408.402f,6946.169f,797.2821f}};
            constexpr double times[]={51.408209,51.4249126,51.4433436,51.4628877,51.4799027,51.4989244};
            auto branch=b;
            for(int i=0;i<6;++i){
                auto k=tick(1338+i,times[i],mask);
                k.yaw=.7857204f;k.move=resolve(k.right,k.forward,k.yaw);k.pos=observed[i];
                const bool ready=branch.queue(k,9,7,true,true,false);
                if(i<5)CHECK(!ready&&!branch.stopping);
                else CHECK(ready&&k.pose.leaving&&!std::strcmp(k.pose.cause,"reverseHeading"));
            }
            // Independent replay of the old fallback sequence. No simulation
            // of where a new early exit might have moved the player.
            constexpr Position resumed[]={
                {49378.027f,7021.4155f,796.3207f},{49383.387f,7016.0654f,796.0442f},
                {49390.01f,7009.515f,795.6803f},{49395.94f,7003.674f,795.2719f}};
            constexpr double resumeTimes[]={52.1778887,52.1996962,52.2188006,52.2382885};
            branch=wrongWay;
            for(int i=0;i<4;++i){
                auto k=tick(1374+i,resumeTimes[i],mask,0);
                k.yaw=.7857204f;k.move=resolve(k.right,k.forward,k.yaw);k.pos=resumed[i];
                const bool ready=branch.queue(k,9,7,true,true,false);
                if(i<3)CHECK(!ready&&branch.locked);
                else CHECK(ready&&k.pose.entering&&!std::strcmp(k.pose.gap,"headingRecovered"));
            }
        }
        for(int changed=0;changed<3;++changed){
            auto branch=wrongWay;
            auto next=tick(15,1.56,changed==0?(mask==24?20:24):mask,0);
            if(changed==1)++next.form;
            if(changed==2)++next.pose.graphKey;
            CHECK(branch.queue(next,9,7,true,true,false)&&next.pose.entering&&!branch.locked);
            if(changed==0){
                CHECK(branch.claim(next,9,7,next.time,false));
                branch.receipt(next,9,true,1,"accepted",next.pose);
                auto active=tick(16,1.57,next.buttons);
                CHECK(!branch.queue(active,9,7,true,true,false)&&branch.entered);
                auto back=tick(17,1.58,mask);
                CHECK(branch.queue(back,9,7,true,true,false)&&back.pose.leaving);
                CHECK(!std::strcmp(back.pose.cause,"directionMismatch"));
            }
        }
        for(int control=0;control<7;++control){
            auto branch=b;
            for(int i=1;i<=12;++i){
                auto k=trajectory(i,control==0?int(live.move.dir)*pi/4:wrong);
                if(control==1)k.pos.z=i*6.f;
                if(control==2)k.yaw+=.05f*i;
                if(control==3)k.pos={0,0,0};
                if(control==4&&i==9)k.cell++;
                if(control==5&&i==9)k.pos.x=nanf32;
                if(control==6&&i==9)k=tick(i+2,k.time,mask==24?20:24);
                CHECK(!branch.queue(k,9,7,true,true,false)&&!branch.stopping&&!branch.locked);
            }
        }
        for(int fps:{30,60,120,165}){
            auto branch=b;
            const double dt=1./fps;
            int frame=2;
            for(U other:{21u,20u,22u,18u,26u,24u,25u,22u,25u,20u,24u,20u,26u,21u}){
                ++frame;auto k=tick(frame,1.01+(frame-2)*dt,other);
                checkPoseSample(k,live);
                CHECK(!branch.queue(k,9,7,true,true,false)&&k.stop==Stop::ok);
                CHECK(!branch.stopping&&branch.grant==1&&branch.serial==1&&k.pose.held);
            }
            for(U opposite:{19u,28u}){
                auto roll=branch;
                auto k=tick(20,2.,opposite);
                CHECK(!roll.queue(k,9,7,true,false,false)&&k.pose.transient&&!roll.stopping);
                CHECK(!ActionPoints::candidate(k,Settings{})&&!k.intent()&&!canStartPose(k));
                auto timeout=roll;
                k=tick(21,2.061,opposite);
                CHECK(timeout.queue(k,9,7,true,false,false)&&k.pose.leaving);
                k=tick(21,2.+dt,24);
                CHECK(!roll.queue(k,9,7,true,false,false)&&!roll.stopping&&roll.grant==1);
            }
            auto leave=tick(30,3.,16);
            CHECK(branch.queue(leave,9,7,true,false,false)&&branch.claim(leave,9,7,3.,false));
            branch.receipt(s,9,true,1,"stale",s.pose);
            CHECK(branch.busy&&branch.exits==0);
            branch.receipt(leave,9,true,1,"accepted",leave.pose);
            CHECK(!branch.busy&&branch.exits==1);
            auto again=tick(31,3.+dt,18);
            CHECK(!branch.queue(again,9,7,true,true,false)&&branch.stopping);
            again=tick(32,3.+2*dt,18,0);
            CHECK(!branch.queue(again,9,7,true,true,false)&&!branch.grant);
        }
    }
    for(U mask:{16u,17u,19u,28u,29u,30u,31u})
        CHECK(!virtualPoseAxes(tick(1,1.,mask,0)));
    return 0;
}
