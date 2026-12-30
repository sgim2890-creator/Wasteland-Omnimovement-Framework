#include "ProceduralMotion.h"
#include "MultiBone.h"
#include "VisualRun.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <vector>
using namespace wof;
using namespace wof::motion;
#define CHECK(test) do{ if(!(test)){std::fprintf(stderr,"E65 proof failed at line %d: %s\n",__LINE__,#test);std::exit(1);} }while(0)

struct Player {
    BodyMotion body;
    Snapshot s;
    MotionOptions o;
    PoseProbeSample p;
    MultiBone::Targets published{};
    MultiBone::Budget stats{};
    Output result{};
    Player(int preset){
        s.player=1;s.cell=2;s.form=3;s.clock.root=9;s.clock.manager=5;s.camera=8;
        s.ground=1;s.settingsEnabled=true;s.stop=Stop::ok;s.actor=s.yaw=0;s.pos={0,0,0};
        s.graphDriven=s.e4.driven=s.pose.graph=0;s.gun=5;s.slide.mask=0;
        s.dynamicsMass=weapon_dynamics::evaluate(7,7,true);
        o.enabled=o.fullBody=o.directBoneAllowed=o.directBoneWrite=o.expandedGraph=true;
        o.bodyPreset=preset;o.stage=4;
        p.rigSerial=1;p.bones=(1u<<PoseProbe::count)-1;p.poseLevel=3;
        for(int j=0;j<PoseProbe::count;++j)orient(j,Q::exp({.02*j,-1.38,-.43})*Q::exp({.12,.12*j,.03}));
        p.root=p.world[0];
    }
    void orient(int j,Q q){
        p.world[j]={true,float(j),float(2*j),float(3*j),float(q.v.x),float(q.v.y),float(q.v.z),float(q.w)};
    }
    void step(double dt,double vx=0,double vy=0){
        ++s.frame;s.clock.simTime+=dt;s.pos.x+=float(dt*vx);s.pos.y+=float(dt*vy);
        result=body.sample(s,1,p,o);
    }
    void emit(double scale,bool proof){
        MultiBone::Targets request{};
        request.fullBody=true;request.proofOnly=proof;
        request.expanded=o.expandedGraph;request.extreme=o.extremeGraph;request.factor=scale;
        request.torsoDegrees=o.torsoDegrees;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)request.degrees[j][k]=body.joint[j].localDegrees(k);
        stats={};
        CHECK(MultiBone::constrain(request,MultiBone::stageMask(5),published,&stats));
        for(int j:MultiBone::joints)CHECK(angle(j).length()<=labLimit(j,scale)+1.e-6);
        CHECK(torso()<=5.45*scale+1.e-3);
    }
    V angle(int j)const {
        const auto& q=published.degrees[j];
        return JointAxes::project(body.joint[j].axisFrame,V{q[0],q[1],q[2]}*radian);
    }
    double torso()const{return (Q::exp(angle(3))*Q::exp(angle(4))).log().length()/radian;}
};

static void comparison(double dt,int mode,double clock){
    Player player(7);
    player.step(dt);
    ProofCoverage coverage{};
    unsigned seen=0;
    double peaks[3]{};
    for(double t=0;t<ComparePulse::duration(mode,clock);t+=dt){
        auto sample=ComparePulse::at(t,mode,1,2,clock);
        CHECK(player.body.compare(sample,player.o));
        player.emit(sample.gain,true);
        unsigned mask=0;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k){
            const float a=player.published.degrees[j][k];
            if(mode&&(j!=sample.joint||k!=sample.axis))CHECK(a==0);
            if(std::abs(a)>.02){
                mask|=1u<<j;
                seen|=1u<<(BoneAccess::channel(j,k)-1);
            }
        }
        if(!mode&&sample.step==2)peaks[sample.trial-1]=std::max(peaks[sample.trial-1],player.torso());
        if(sample.expected()==0)CHECK(mask==0);
        coverage.sent=sample;
        coverage.accept(mask,mode?player.published.degrees[sample.joint][sample.axis]:0.);
    }
    CHECK(coverage.complete(mode));
    if(mode==2)CHECK(seen==0x3ffffu);
    if(mode==1)CHECK(seen==4u);
    if(!mode){
        for(int i=0;i<3;++i)CHECK(std::abs(peaks[i]-5.4*(1.+.5*i))<.005);
        std::printf("proof dt=%.5f scale=%.2f front=%.4f/%.4f/%.4f verified=%d\n",
            dt,clock,peaks[0],peaks[1],peaks[2],coverage.verified);
    }
    player.o.expandedGraph=false;
    CHECK(!player.body.compare(ComparePulse::at(2.,0,1,2,1.),player.o));
}
static void walking(double dt){
    double peak[3]{},jointPeak[3]{},half[3]{};
    for(int i=0;i<3;++i){
        Player p(5+i);
        for(int k=0;k<10;++k)p.step(dt);
        p.s.move.dir=F;p.s.sprint=true;p.s.run=true;
        for(double t=0;t<1.;t+=dt){
            p.step(dt,0,525);
            CHECK(p.result.appliedGain==1.+.5*i);
            p.emit(p.result.appliedGain,false);
            peak[i]=std::max(peak[i],p.torso());
            jointPeak[i]=std::max(jointPeak[i],p.angle(2).length()/radian);
            half[i]=p.body.joint[3].responseHalf;
        }
        p.s.secondaryHeld=true;p.step(dt,0,150);
        CHECK(p.result.appliedGain==1.);
        p.emit(1.,false);
        CHECK(p.torso()==0&&p.angle(6).length()==0);
        p.s.secondaryHeld=false;p.s.gun=4;p.step(dt,0,150);
        CHECK(p.result.appliedGain==1.);
        p.emit(1.,false);
        CHECK(p.torso()==0&&p.angle(2).length()==0);
        p.s.gun=5;p.s.slide.mask=1;p.step(dt);p.emit(1.,false);
        CHECK(p.torso()==0&&p.angle(2).length()==0);
    }
    CHECK(peak[0]>4.5&&peak[0]<=5.451);
    CHECK(std::abs(peak[1]-1.5*peak[0])<.02&&std::abs(peak[2]-2.*peak[0])<.02);
    CHECK(std::abs(jointPeak[2]-2.*jointPeak[0])<.005);
    CHECK(half[0]==half[1]&&half[0]==half[2]);
    std::printf("showcase dt=%.6f launch=%.4f/%.4f/%.4f pelvis=%.4f/%.4f/%.4f half=%.5f\n",
        dt,peak[0],peak[1],peak[2],jointPeak[0],jointPeak[1],jointPeak[2],half[0]);
}
static void gates(double fps,double scale){
    const double dt=scale/fps;
    VisualRun run{};
    using E=VisualRun::Event;
    double t=0;
    auto tick=[&](bool hot,bool permitted,unsigned serial=6){
        t+=dt;
        return run.update(1,2,serial,9,10,t/scale,t,false,permitted,51.9,-1.,hot,"movement",3);
    };
    CHECK(tick(true,false)==E::waiting);
    t+=14.23;
    for(int i=0;i<fps*.95;++i)CHECK(tick(false,false)==E::none&&run.pending);
    double at=t;
    while(!run.active&&t-at<4.)tick(false,true);
    CHECK(run.active&&t-at>=3.&&t-at<3.+2.1*dt);
    CHECK(tick(false,false)==E::cancel&&!run.pending&&!run.active);
    CHECK(tick(true,true)==E::waiting&&tick(true,true)==E::cancel);
    CHECK(tick(true,true)==E::waiting);
    for(int k=0;k<fps*4;++k)tick(false,true);
    CHECK(run.active&&tick(false,true,7)==E::cancel);
    CHECK(tick(true,true)==E::waiting);
    int completed=0;
    for(int k=0;k<fps*70;++k)completed+=tick(false,true)==E::complete;
    CHECK(completed==1&&!run.active&&!run.pending);
    GainRamp gain;
    CHECK(gain.update(1.,dt)==1.);
    CHECK(gain.update(2.,dt)>1.&&gain.value<2.);
    for(int k=0;k<fps;++k)gain.update(2.,dt);
    CHECK(gain.value==2.);
    CHECK(gain.update(1.,dt)<2.&&gain.value>1.);
}
static void safety(){
    MotionButton button;
    CHECK(BodyCompare::optionKey(1)==119&&BodyCompare::optionKey(2)==117);
    CHECK(!BodyCompare::optionKey(-1)&&!BodyCompare::optionKey(6));
    CHECK(!button.edge(1,117,true)&&!button.edge(1,117,false));
    CHECK(button.edge(1,117,true)&&!button.edge(1,117,true)&&!button.edge(2,117,true));
    CHECK(BodyCompare::nextPreset(5)==6&&BodyCompare::nextPreset(6)==7&&BodyCompare::nextPreset(7)==5);
    Player p(7);
    p.o.expandedGraph=false;
    p.step(.01);p.step(.01,0,525);
    CHECK(p.result.appliedGain==1.);
    MultiBone::Targets raw{},out{};
    raw.fullBody=true;raw.factor=2.;
    CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(5),out));
    raw.expanded=true;
    CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(4),out));
    raw.degrees[3][0]=22;raw.degrees[4][0]=22;
    MultiBone::Budget stats{};
    CHECK(MultiBone::constrain(raw,MultiBone::stageMask(5),out,&stats));
    CHECK(stats.torsoClamp&&stats.jointClamp&&stats.post<=10.901);
    raw.factor=2.1;CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(5),out));
    raw.factor=nanf32;CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(5),out));
    CHECK(!ComparePulse::at(0.,1,0,1,1.).trial&&!ComparePulse::at(0.,1,1,4,1.).trial);
    CHECK(!ComparePulse::at(51.9,0,1,1,1.).trial);
    CHECK(!ComparePulse::at(0.,2,1,1,nanf32).trial);
    ProofCoverage rejected{};
    rejected.sent=ComparePulse::at(1.8,1,1,1,1.);
    for(int k=0;k<10;++k)rejected.accept(4u,-1.);
    CHECK(rejected.verified==0);
    p.o.expandedGraph=true;p.s.pose.graph=48;p.s.pose.held=true;
    for(int k=0;k<15;++k)p.step(.01);
    p.s.pose.graph=0;p.s.pose.held=false;
    p.step(.01);
    const auto& prior=p.p.world[3];
    p.orient(3,Q{{prior.qx,prior.qy,prior.qz},prior.qw}*Q::exp({.06,0,0}));
    p.step(.01);
    CHECK(p.body.exitMatched&&p.body.joint[3].transitionLocal.x<0);
    for(int k=0;k<25;++k)p.step(.01);
    CHECK(!p.body.exitMatched&&p.body.joint[3].transitionLocal.length()<1.e-6);
}
// Exercise the production queue and its next-update acknowledgements with
// an in-memory mailbox. This models no Havok evaluation or rendering.
static void stream(int mode){
    Player player(7);
    player.o.extremeGraph=mode>2;
    auto& s=player.s;
    s.weapon=3;s.gun=1;s.actions=6|(1u<<14);s.flags=0;
    s.e4.weaponType=9;s.e4.graphAvailable=1;s.e4.sprinting=s.e4.sync=s.e4.camera=0;
    s.clock.loaded=11;
    MultiBone transport;
    MultiBone::Mail mail{};
    mail.slot=mail.single=0;
    ProofCoverage coverage;
    const auto tick=[&](const MultiBone::Targets& msg,bool enabled=true){
        s.time+=1./60.;
        return transport.cycle(s,s.clock.manager,1,s.time,[](U,uint64_t){return true;},
            player.p,enabled,enabled,5,msg,
            [&](U,MultiBone::Mail& packet)->const char*{packet=mail;return nullptr;},
            [&](int slot,U,const MultiBone::Targets& target,MultiBone::Batch& out)->const char*{
                mail.slot=float(slot);mail.input=target;
                out.sent=out.accepted=slot!=0;
                return nullptr;
            });
    };
    const auto advance=[&](){
        CHECK(mail.slot==105);
        mail.gates=MultiBone::stageMask(5);mail.latch=mail.input;mail.slot=0;mail.input={};
    };
    const double dt=.85/60.;
    for(double t=0;t<ComparePulse::duration(mode,1.);t+=dt){
        player.step(dt);
        auto pulse=ComparePulse::at(t,mode,5,2,1.);
        CHECK(player.body.compare(pulse,player.o));
        MultiBone::Targets msg;
        msg.fullBody=msg.proofOnly=msg.expanded=true;
        msg.factor=pulse.gain;msg.extreme=player.o.extremeGraph;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)
            msg.degrees[j][k]=player.body.joint[j].localDegrees(k);
        const auto receipt=tick(msg);
        CHECK(receipt.accepted&&receipt.stage==5);
        if(s.frame>1){
            CHECK(receipt.consumed);
            U mask=0;
            for(int j:MultiBone::joints)for(const auto& z:receipt.samples[j])
                if(std::abs(z.priorCommand)>.02)mask|=1u<<j;
            const auto& sent=coverage.sent;
            coverage.accept(mask,sent.isolated()?receipt.samples[sent.joint][sent.axis].priorCommand:0.);
        }
        coverage.sent=pulse;
        advance();
    }
    if(!coverage.complete(mode))std::fprintf(stderr,"proof stream mode %d verified %d\n",mode,coverage.verified);
    CHECK(coverage.complete(mode));
    for(int j:MultiBone::joints)for(const auto& z:mail.latch.degrees[j])CHECK(z==0.f);
    player.step(dt);
    CHECK(!tick({},false).sent&&!transport.outstanding());
}
static void labProof(double dt,int mode,double scale){
    Player p(13);
    p.o.extremeGraph=true;
    p.step(dt);
    ProofCoverage coverage;
    double tor[5]{},pel[5]{};
    for(double t=0;t<ComparePulse::duration(mode,scale);t+=dt){
        const auto pulse=ComparePulse::at(t,mode,1,1,scale,5.);
        CHECK(pulse.trial&&p.body.compare(pulse,p.o));
        p.emit(pulse.gain,true);
        unsigned mask=0;
        for(int j:labJoints){
            for(auto a:p.published.degrees[j])if(std::abs(a)>.02)mask|=1u<<j;
            if(pulse.expected()==0)CHECK(p.angle(j).length()==0);
            CHECK(p.angle(j).length()<=extremeLimit(j)+1.e-6);
        }
        if(pulse.step==2){
            auto n=pulse.trial-1;
            tor[n]=std::max(tor[n],p.torso());
            pel[n]=std::max(pel[n],p.angle(2).length()/radian);
        }
        coverage.sent=pulse;coverage.accept(mask);
    }
    CHECK(coverage.complete(mode));
    if(mode==5)CHECK(tor[0]>23.&&tor[0]<=24.001);
    else for(int n=0;n<5;++n){
        CHECK(tor[n]>(n?tor[n-1]:0.)&&tor[n]<=24.001);
        CHECK(pel[n]>(n?pel[n-1]:0.)&&pel[n]<=8.501);
    }
    if(mode==3)std::printf("E66 quick dt=%.5f front=%.3f/%.3f/%.3f/%.3f/%.3f pelvis500=%.3f\n",
        dt,tor[0],tor[1],tor[2],tor[3],tor[4],pel[4]);
}
static void labActions(double dt){
    Player p(13);
    p.o.extremeGraph=true;
    p.s.move.dir=F;p.s.run=p.s.sprint=true;
    p.o.actionPercent[2]=500;
    p.step(dt);
    p.step(dt,0,525);
    CHECK(p.result.actionIndex==2&&p.result.actionGain==5.);
    CHECK(p.result.appliedGain==5.);
    p.emit(5.,false);
    p.o.independentGain=true;
    p.o.jointPercent[0]=0;p.o.jointPercent[4]=350;p.o.jointPercent[5]=100;
    p.o.actionsEnabled=false;
    for(int k=0;k<60;++k)p.step(dt,0,525);
    CHECK(p.result.jointEffective[0]==0&&p.result.jointEffective[4]==3.5&&p.result.jointEffective[5]==3.5);
    p.emit(p.result.appliedGain,false);
    CHECK(p.angle(2).length()==0);
    p.o.syncCollars=false;
    for(int k=0;k<60;++k)p.step(dt,0,525);
    CHECK(p.result.jointEffective[5]==1.);
    p.o.independentGain=false;
    for(int mode:{14,15}){
        p.o.bodyPreset=mode;
        for(int k=0;k<60;++k)p.step(dt,0,525);
        for(int j=0;j<6;++j)CHECK(p.result.jointEffective[j]==profileGain(mode,j));
    }
    p.o.bodyPreset=4;p.o.labCustom=true;p.o.globalPercent=425;
    for(int k=0;k<60;++k)p.step(dt,0,525);
    CHECK(p.result.appliedGain==4.25);
    p.s.secondaryHeld=true;p.step(dt,0,200);p.emit(1.,false);
    CHECK(p.result.appliedGain==1.&&p.torso()==0&&p.angle(6).length()==0);
    p.s.secondaryHeld=false;p.s.e4.primary=true;p.step(dt,0,125);
    CHECK(p.result.actionIndex==12&&p.result.appliedGain==1.);
    p.s.e4.primary=false;p.s.gun=4;p.step(dt);
    CHECK(p.result.actionIndex==13&&p.result.appliedGain==1.);
    p.s.gun=5;p.s.slide.mask=1;p.step(dt);p.emit(1.,false);
    CHECK(p.result.appliedGain==1.&&p.torso()==0);
    p.s.slide.mask=0;p.o.bodyPreset=13;
    for(double d:{.5,1.,1.5})for(double h:{.5,1.,1.5}){
        p.o.timingFactor=float(h);p.o.dampingFactor=float(d);
        for(int k=0;k<90;++k){
            p.step(dt,525*std::sin(9.*k*dt),525*std::cos(9.*k*dt));
            p.emit(p.result.appliedGain,false);
            CHECK(p.torso()<=24.001);
        }
    }
}
static void labGates(){
    Player p(13);
    p.step(.01);
    CHECK(!p.body.compare(ComparePulse::at(42.,3,1,1,1.),p.o));
    CHECK(BodyMotion::effectiveTarget(p.o)==2.);
    p.o.extremeGraph=true;p.o.bodyPreset=14;p.o.proofMode=5;
    const auto current=BodyMotion::testPulse(2.,p.o);
    for(int n=0;n<6;++n)CHECK(std::abs(current.jointGain(labJoints[n])-profileGain(14,n))<1.e-9);
    const V maxLocal{.25,0,0};
    CHECK(JointAxes::decompose(maxLocal).length()==0.);
    CHECK(std::abs(JointAxes::decompose(maxLocal,true).x-.25)<1.e-9);
    CHECK(JointAxes::decompose({.28,0,0},true).length()==0.);
    MultiBone::Targets msg{},out{};
    msg.factor=5.;msg.expanded=msg.fullBody=true;
    CHECK(!MultiBone::constrain(msg,MultiBone::stageMask(5),out));
    msg.extreme=true;
    CHECK(MultiBone::constrain(msg,MultiBone::stageMask(5),out));
    msg.factor=5.001;CHECK(!MultiBone::constrain(msg,MultiBone::stageMask(5),out));
    PlayCycle cycle;
    CHECK(cycle.step(1,1,0,10,true,true)&&cycle.preset==5);
    for(int n=1;n<=4010;++n)cycle.step(1,1,.01*n,10,true,n>1000);
    CHECK(cycle.preset==11);
    cycle.step(1,1,90.,10,true,true);CHECK(cycle.preset==11);
    cycle.step(1,2,90.01,10,true,true);CHECK(cycle.preset==5);
    VisualRun v;
    using E=VisualRun::Event;
    double sim=0;
    auto tick=[&](bool ok,const char* why,bool hot=false,unsigned weapon=1){
        sim+=.01;
        return v.update(1,1,1,weapon,3,sim/.85,sim,false,ok,1.,-1.,hot,why,3,2);
    };
    // E65 F11048 -> F11221: otherCombatHeld only after a valid 2.66 s settle.
    CHECK(tick(true,"",true)==E::waiting);
    for(int i=0;i<266;++i)CHECK(tick(true,"")==E::none);
    CHECK(tick(false,"interact")==E::rearm&&v.pending&&!v.qualified&&v.steady==0);
    for(int i=0;i<100;++i)CHECK(tick(true,"")==E::none);
    CHECK(tick(true,"",false,2)==E::rearm&&v.pending&&!v.qualified);
    int repeats=0,complete=0;
    for(int i=0;i<600;++i){
        const auto ev=tick(true,"");
        repeats+=ev==E::repeat;complete+=ev==E::complete;
    }
    CHECK(repeats==1&&complete==1&&!v.active&&!v.pending);
    CHECK(tick(true,"",true)==E::waiting);
    for(int i=0;i<310;++i)tick(true,"");
    CHECK(v.active&&tick(false,"interact")==E::cancel);
}
// Compare identical samples through the original Custom, the saved Extreme 400
// and Signature. No percentage is ever inferred from a measured pose.
static void signature(double dt){
    Player prior(4),sig(16),saved(11);
    prior.o.labCustom=true;
    prior.o.globalPercent=430;
    sig.o.globalPercent=125; // stale Custom slider must never scale the preset
    for(auto* a:{&prior,&sig,&saved})a->o.extremeGraph=true;
    CHECK(BodyMotion::effectiveTarget(prior.o)==4.3&&BodyMotion::effectiveTarget(sig.o)==4.3);
    CHECK(BodyMotion::effectiveTarget(saved.o)==4.);
    double peak=0,savedPeak=0,zeroTime=-1;
    unsigned liveAxes=0;
    int samples=0;
    for(double t=0;t<8.;t+=dt){
        const bool stopped=t<.25||t>=5.;
        const bool ads=t>=3.&&t<3.25,fire=t>=3.15&&t<3.5,reload=t>=3.5&&t<3.75;
        const bool slide=t>=3.75&&t<4.25;
        const double speed=stopped?0.:t<.75?350.:t>=3.&&t<3.75?150.:525.;
        const double angle=t<1.4?0.:t<1.9?3.14159:t<3.?t*7.:0.;
        for(auto* a:{&prior,&sig,&saved}){
            a->s.move.dir=stopped?None:F;
            a->s.run=!stopped;
            a->s.sprint=!stopped&&speed>=525&&!slide;
            a->s.secondaryHeld=ads;
            a->s.e4.primary=fire;
            a->s.gun=reload?4:ads?fire?8:6:fire?7:5;
            a->s.slide.mask=slide?1:0;
            a->s.slide.rising=slide&&t>4.;
            const auto prev=a->published;
            a->step(dt,speed*std::sin(angle),speed*std::cos(angle));
            a->emit(a->result.appliedGain,false);
            if(a->result.appliedGain>2.)
                MultiBone::limitStep(a->published,prev,MultiBone::stageMask(5),dt);
        }
        ++samples;
        CHECK(sig.result.appliedGain==prior.result.appliedGain);
        CHECK(sig.stats.limit==prior.stats.limit&&sig.stats.post==prior.stats.post);
        CHECK(sig.stats.jointClamp==prior.stats.jointClamp&&sig.stats.torsoClamp==prior.stats.torsoClamp);
        if(ads||fire||reload||slide)CHECK(sig.result.appliedGain<=1.);
        bool rest=true;
        for(int j:labJoints){
            const auto& target=sig.body.joint[j];
            CHECK((target.targetAngle-prior.body.joint[j].targetAngle).length()<1.e-12);
            CHECK((target.command-prior.body.joint[j].command).length()<1.e-12);
            CHECK((target.command-saved.body.joint[j].command).length()<1.e-12);
            CHECK(target.responseHalf==saved.body.joint[j].responseHalf);
            CHECK(target.responseHalf==prior.body.joint[j].responseHalf);
            for(int k=0;k<3;++k){
                auto angleDeg=sig.published.degrees[j][k];
                CHECK(angleDeg==prior.published.degrees[j][k]);
                if(std::abs(angleDeg)>.01f){
                    liveAxes|=1u<<(BoneAccess::channel(j,k)-1);
                    rest=false;
                }
            }
        }
        if(t>=5.&&rest&&zeroTime<0.)zeroTime=t-5.;
        peak=std::max(peak,sig.torso());
        savedPeak=std::max(savedPeak,saved.torso());
    }
    CHECK(liveAxes==0x3ffff&&zeroTime>0&&peak>savedPeak&&peak<23.436);
    sig.o.independentGain=true;
    CHECK(BodyMotion::effectiveTarget(sig.o)==2.); // existing joint sliders are absolute
    sig.o.independentGain=false;
    sig.o.extremeGraph=false;
    CHECK(BodyMotion::effectiveTarget(sig.o)==2.);
    std::printf("Signature dt=%.6f n=%d Custom430 exact axes=18 saved400=%.4f new430=%.4f neutralBelow0.01=%.4f\n",
        dt,samples,savedPeak,peak,zeroTime);
}
static void slew66(){
    MultiBone::Targets a{},b{};
    b.degrees[2][0]=8;b.degrees[2][1]=3;
    CHECK(MultiBone::limitStep(b,a,MultiBone::stageMask(5),.01));
    CHECK(std::abs(b.degrees[2][0]+b.degrees[2][1]-2.2)<1.e-5);
    CHECK(!MultiBone::limitStep(a,b,MultiBone::stageMask(5),.01)&&a.degrees[2][0]==0);
}
int main(){
    slew66();
    safety();
    labGates();
    for(int mode=0;mode<=5;++mode)stream(mode);
    for(double fps:{30.,60.,90.,120.,144.,165.})for(double scale:{.85,1.}){
        signature(scale/fps);
        gates(fps,scale);
        walking(scale/fps);
        comparison(scale/fps,0,1.);
        comparison(scale/fps,1,1.);
        labActions(scale/fps);
        labProof(scale/fps,3,1.);
        labProof(scale/fps,4,.5);
        labProof(scale/fps,5,2.);
    }
    comparison(1./30.,2,.5);
    comparison(.85/165.,0,.5);
    comparison(1./60.,0,2.);
    for(int mode:{0,7,9,11,16,13}){
    Player p(mode);
    p.o.extremeGraph=true;
    p.o.enabled=mode!=0;
    std::vector<double> times;times.reserve(6000);
    for(int i=0;i<6000;++i){
        auto start=std::chrono::steady_clock::now();
        p.step(.008,525*std::sin(i*.02),525*std::cos(i*.02));
        if(mode)p.emit(p.result.appliedGain,false);
        times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
    }
    std::sort(times.begin(),times.end());
    double sum=0;for(auto v:times)sum+=v;
    std::printf("E66 preset=%d mathUs n=6000 mean=%.4f p50=%.4f p95=%.4f p99=%.4f max=%.4f\n",
        mode,sum/times.size(),times[2999],times[5699],times[5939],times.back());
    }
}
