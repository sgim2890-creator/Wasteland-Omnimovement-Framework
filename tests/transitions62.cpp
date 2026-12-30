#include "ProceduralMotion.h"
#include "BoneTrial.h"
#include "MultiBone.h"
#include <chrono>
#include <vector>
#include <cstdio>
#include <iostream>
#include <string_view>
#include <cstdlib>
using namespace wof;
using namespace wof::motion;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"E6.2 transition failure line %d\n",__LINE__);std::exit(1);}}while(0)
// Replay time-aligned E5h samples through the production motion and trial
// math. This does not emulate Havok, reconstruct the upper body or send mail.
int replay(int stage=0){
    Snapshot s;s.player=10;s.cell=12;s.clock.root=9;s.clock.manager=5;s.camera=8;
    s.ground=1;s.settingsEnabled=true;s.stop=Stop::ok;s.graphDriven=s.e4.driven=0;
    MotionOptions opt;opt.enabled=opt.directBoneAllowed=opt.directBoneWrite=true;opt.bodyPreset=2;
    opt.stage=stage;
    if(stage){
        // 29924 has Spine1 snapshots only. Do not synthesize pelvis data
        // or match unobserved local steps across gaps.
        opt.transitions=false;
        opt.xyzCalibration=true;s.gun=5;
        s.dynamicsMass=weapon_dynamics::evaluate(7,7,true);
    }
    PoseProbeSample pose;pose.bones=11;pose.rigSerial=1;
    pose.root=pose.world[0]={true,0,0,0,0,0,0,1};
    BoneTrial trial;BodyMotion model;
    auto& bone=pose.world[3];
    bone={true,0,0,0,0,0,0,1};
    int moving=0;
    Q q;
    while(std::cin>>s.frame>>s.clock.simTime>>s.pos.x>>s.pos.y>>s.actor>>moving>>
        bone.qx>>bone.qy>>bone.qz>>bone.qw>>q.v.x>>q.v.y>>q.v.z>>q.w){
        auto parent=Q{{bone.qx,bone.qy,bone.qz},bone.qw}.shortest()*q.shortest().inverse();
        pose.world[1]={true,0,0,0,float(parent.v.x),float(parent.v.y),float(parent.v.z),float(parent.w)};
        s.move.dir=moving?F:None;s.run=moving==1;s.sprint=moving==2;
        const auto out=model.sample(s,1,pose,opt);
        CHECK(out.joints==1);
        auto trialOutput=trial.plan(s,1,1,opt,true,model.joint[3].localDegrees(0),1.);
        CHECK(trialOutput.enable&&std::abs(trialOutput.degrees)<=3.f);
        if(stage){
            MultiBone::Targets raw{},safe{};
            for(int k=0;k<3;k++)raw.degrees[3][k]=model.joint[3].localDegrees(k);
            CHECK(MultiBone::constrain(raw,MultiBone::stageMask(2),safe));
            const auto& q3=model.joint[3];
            V local{safe.degrees[3][0],safe.degrees[3][1],safe.degrees[3][2]};
            V expected=JointAxes::project(q3.axisFrame,local*radian)*(1./radian);
            std::cout<<s.frame<<" "<<local.x<<" "<<local.y<<" "<<local.z<<" "<<expected.x<<" "
                <<expected.y<<" "<<expected.z<<" "<<out.speed<<" "<<out.accel<<" "<<out.brake<<" "<<out.turnMs<<"\n";
            continue;
        }
        std::cout<<s.frame<<" "<<trialOutput.degrees<<" "<<model.joint[3].localDegrees(1)
            <<" "<<model.joint[3].localDegrees(2)<<" "<<out.speed<<"\n";
    }
    return s.frame?0:1;
}
void calibrate(){
    // Actual bind COM frame and Spine1's small rotation relative to COM.
    const auto com=Q::exp({0,-90*radian,0});
    for(double yaw:{-180.,-179.99,-90.,0.,90.,179.99,180.}){
        const auto actor=Q::exp({0,0,-yaw*radian});
        const auto world=actor*com*Q::exp({0,0,7.04*radian});
        for(auto sign:{1.,-1.}){
            const auto q=(actor.inverse()*Q{world.v*sign,world.w*sign}).shortest();
            CHECK(q.rotate({1,0,0}).z>.99);
            const auto forward=JointAxes::decompose(q.inverse().rotate({-2*radian,0,0}));
            CHECK(std::abs(forward.z/radian-2)<1e-7);
            for(V u:{V{2,-1,.5},V{-2,1,-.5},V{0,-2,0},V{0,0,2}}){
                V desired=u*radian;
                auto local=JointAxes::decompose(q.inverse().rotate(desired));
                auto predicted=JointAxes::project(q,local);
                CHECK((predicted-desired).length()<1e-9);
                // Pre-multiply in actor space, post-multiply in joint space.
                auto a=Q::exp(desired)*q;
                auto b=q*JointAxes::compose(local);
                CHECK((a*b.inverse()).log().length()<1e-9);
            }
        }
    }
}
void bodyTests(double dt,int preset,bool diag){
    Snapshot s;s.player=10;s.cell=12;s.clock.root=9;s.clock.manager=5;s.camera=8;
    s.ground=1;s.settingsEnabled=true;s.stop=Stop::ok;s.actor=0;s.pos={0,0,0};
    s.graphDriven=s.e4.driven=0;s.gun=5;s.dynamicsMass=weapon_dynamics::evaluate(7,7,true);
    MotionOptions o;o.enabled=true;o.stage=1;o.bodyPreset=preset;o.diagnostics=diag;o.xyzCalibration=true;
    PoseProbeSample p;p.bones=0x7ffffff;p.rigSerial=23;
    for(auto& j:p.world)j={true,0,0,0,0,0,0,1};
    p.root=p.world[0];
    const Q com=Q::exp({0,-90*radian,0});
    auto bind=[&](int j,Q q){
        p.world[j]={true,0,0,0,float(q.v.x),float(q.v.y),float(q.v.z),float(q.w)};
    };
    bind(1,com);bind(2,com);bind(3,com*Q::exp({0,0,.123}));
    BodyMotion b;
    auto& pelvis=b.joint[2];
    auto& spine=b.joint[3];
    auto tick=[&](double dx,double dy){
        s.clock.simTime+=dt;s.frame++;
        s.pos.x+=float(dx*dt);s.pos.y+=float(dy*dt);
        auto result=b.sample(s,1,p,o);
        CHECK(pelvis.axisReady&&spine.axisReady);
        CHECK(pelvis.localCommand.length()<=jointLimit(2)+1.e-6);
        CHECK(spine.localCommand.length()<=jointLimit(3)+1.e-6);
        return result;
    };
    for(double t=0;t<.2;t+=dt){s.actor+=.07f;tick(0,0);CHECK(spine.localCommand.length()==0);}
    s.actor=0;
    double peak=0,stop=0,lateral=0;
    for(double t=0;t<.7;t+=dt){
        tick(0,525);
        peak=std::max(peak,spine.localCommand.z/radian);
        CHECK(std::abs(spine.localCommand.x)<1.e-5&&std::abs(spine.localCommand.y)<1.e-5);
        CHECK(pelvis.responseHalf<spine.responseHalf);
    }
    CHECK(peak>.6&&peak<=3.00001);
    for(double t=0;t<.9;t+=dt){
        tick(0,0);stop=std::max(stop,spine.localCommand.z/radian);
    }
    CHECK(stop>.4&&stop<=3.00001&&spine.localCommand.length()<.0001);
    for(double t=0;t<1;t+=dt){
        tick(525,0);
        lateral=std::max(lateral,spine.projected.y/radian);
    }
    CHECK(lateral>.6&&lateral<=3.00001);
    o.jointSet=1;tick(525,0);CHECK(spine.localCommand.length()==0&&pelvis.localCommand.length()>0);
    o.jointSet=2;tick(525,0);CHECK(pelvis.localCommand.length()==0&&spine.localCommand.length()>0);
    o.jointSet=0;
    s.sprint=true;s.e4.sprinting=1;s.pose.graph=0;
    CHECK(tick(0,525).transition);
    s.e4.sprinting=0;s.pose.graph=48;s.pose.held=true;
    CHECK(tick(525,0).transition);
    CHECK(!tick(525,0).transition);
    s.sprint=false;s.pose.graph=0;s.pose.held=false;
    CHECK(tick(525,0).transition);
    bind(3,{{},0});s.clock.simTime+=dt;s.frame++;b.sample(s,1,p,o);
    CHECK(!spine.axisReady&&spine.localCommand.length()==0);
    bind(3,com);
    s.clock.simTime+=.2;tick(500,0);CHECK(spine.localCommand.length()==0);
    for(double t=0;t<.5;t+=dt)tick(-500,0);
    CHECK(spine.projected.y<0);
    for(double t=0;t<.5;t+=dt)tick(0,-500);
    CHECK(spine.projected.x>0);
    o.stage=0;
    ++s.frame;s.clock.simTime+=dt;
    b.sample(s,1,p,o);
    CHECK(b.routeStage==0&&spine.localCommand.length()==0&&spine.command.length()==0);
    o.stage=1;
    tick(500,0);CHECK(b.routeStage==1&&spine.localCommand.length()==0);
    ++p.rigSerial;tick(500,0);CHECK(spine.localCommand.length()==0);
    // Direction changes in world space should mirror left/right even
    // under continuous input, without an eight-sector transition trigger.
    TravelReaction left,right;
    for(double t=0;t<1.;t+=dt){
        double x=525*std::sin(t*3.),y=525*std::cos(t*3.);
        auto l=left.sample({-x,y,0},dt,{});
        auto r=right.sample({ x,y,0},dt,{});
        CHECK(std::abs(l.bend+r.bend)<1.e-7);
        CHECK(std::abs(l.lateral.x+r.lateral.x)<1.e-7);
        CHECK(std::abs(l.lateral.y-r.lateral.y)<1.e-7);
        CHECK(r.acceleration==0&&r.braking==0);
    }
    // At constant world speed a small alternating stride offset should
    // not be rectified into continued acceleration or braking.
    TurnResponse tracker;
    TravelReaction noise;
    tracker.filtered={0,525,0};
    noise.sample(tracker.filtered,dt,{});
    for(int i=0;i<120;++i){
        tracker.advance({0,525+(i%2?1.:-1.)*1.5/dt,0},dt);
        auto r=noise.sample(tracker.filtered,dt,{});
        if(i>10)CHECK(r.acceleration==0&&r.braking==0);
    }
    std::printf("StageB dt=%.6f preset=%d diag=%d start=%.4f brake=%.4f strafe=%.4f\n",
                dt,preset,int(diag),peak,stop,lateral);
    if(preset!=2)return;
    std::vector<double> costs;costs.reserve(1200);
    double sum=0,checksum=0;
    using Clock=std::chrono::steady_clock;
    for(int i=0;i<1200;i++){
        const double dx=525*std::sin(i*dt*4),dy=525*std::cos(i*dt*4);
        auto start=Clock::now();auto result=tick(dx,dy);
        MultiBone::Targets raw{},safe{};
        for(int j:{2,3})for(int k=0;k<3;k++)raw.degrees[j][k]=b.joint[j].localDegrees(k);
        CHECK(MultiBone::constrain(raw,MultiBone::stageMask(2),safe));
        const auto cost=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        costs.push_back(cost);sum+=cost;
        checksum+=result.joints+safe.degrees[2][2]+safe.degrees[3][0];
    }
    std::sort(costs.begin(),costs.end());
    std::printf("BodyMathUs dt=%.6f diag=%d mean=%.4f p95=%.4f p99=%.4f max=%.4f check=%.4f\n",
                dt,int(diag),sum/1200,costs[1139],costs[1187],costs.back(),checksum);
}
#include "fullbody63.h"
#include "fullbody64.h"
int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="--replay-spine")return replay();
    if(argc==2&&std::string_view(argv[1])=="--replay-xyz")return replay(1);
    if(argc==2&&std::string_view(argv[1])=="--body63")return fullbody::replay();
    if(argc==2&&std::string_view(argv[1])=="--showcase64")return fullbody::replay(5);
    fullbody::checks();
    fullbody::checks64();
    calibrate();
    for(double scale:{1.,.85})for(double hz:{30.,60.,90.,120.,144.,165.}){
        double dt=scale/hz;
        for(int preset:{1,2,3})bodyTests(dt,preset,false);
        bodyTests(dt,2,true);
        for(double deg:{45.,90.,135.,180.}){
            TurnResponse a,b;
            a.advance({0,500,0},dt);b=a;
            double x=500*std::sin(deg*radian),y=500*std::cos(deg*radian);
            a.advance({x,y,0},dt);b.advance({-x,y,0},dt);
            CHECK(std::abs(a.turnMs-b.turnMs)<.001&&std::abs(a.turnMs-(35.+150*deg/180))<.001);
            CHECK(std::abs(a.filtered.x+b.filtered.x)<.001);
        }
        TurnResponse wrap;
        wrap.advance({1,-500,0},dt);wrap.advance({-1,-500,0},dt);
        CHECK(wrap.turnMs<36);
        VisualResidual r;
        for(int i=0;i<100;i++)r.sample(Q{},false,dt,.06,.01);
        auto cut=Q::exp({.15,0,0});
        CHECK(r.sample(cut,true,dt,.06,.01).x<-.009);
        for(int i=0;i<20;++i)CHECK(r.sample(i%2?Q{}:cut,true,dt,.06,.01).length()<.010001);
        for(int i=0;i<hz*2;++i)r.sample(Q{},false,dt,.06,.01);
        CHECK(r.rot.length()<1e-6);
        MotionOptions opt;opt.enabled=opt.directBoneAllowed=opt.directBoneWrite=true;
        opt.bodyPreset=2;opt.stage=4;
        Snapshot s;s.player=10;s.cell=12;s.clock.root=9;s.clock.manager=5;s.camera=8;
        s.ground=1;s.settingsEnabled=true;s.stop=Stop::ok;s.actor=0;s.pos={0,0,0};s.graphDriven=s.e4.driven=0;
        PoseProbeSample p;p.bones=0x7ffffff;p.rigSerial=23;
        for(auto& j:p.world)j={true,0,0,0,0,0,0,1};
        p.root=p.world[0];
        BodyMotion body;
        auto tick=[&](double dx,double dy){
            ++s.frame;s.clock.simTime+=dt;s.pos.x+=float(dt*dx);s.pos.y+=float(dt*dy);
            auto out=body.sample(s,1,p,opt);
            for(int j:{2,3,4,6,7,8})CHECK(body.joint[j].localCommand.length()<=jointLimit(j)+1e-6);
            return out;
        };
        for(int i=0;i<hz;++i)CHECK(tick(0,525).joints==6);
        CHECK(body.joint[3].localDegrees(0)<-.3f);
        s.sprint=true;CHECK(tick(0,525).transition);
        for(int i=0;i<3*hz;++i){
            double angle=6*i*dt;
            auto sample=tick(525*std::sin(angle),525*std::cos(angle));
            CHECK(!sample.transition&&sample.turnMs<=185.);
        }
        ++p.rigSerial;tick(0,0);CHECK(body.joint[3].localDegrees(0)==0);
        p.world[7].valid=false;CHECK(tick(0,0).joints==5);
        opt.stage=0;CHECK(tick(0,0).joints==1);
        s.camera=0;CHECK(!tick(0,0).joints&&!body.frame);
        s.camera=8;opt.singleTest=true;
        BoneTrial trial;
        auto plan=[&](bool ready=true){
            s.clock.simTime+=dt;return trial.plan(s,1,p.rigSerial,opt,ready,0,1);
        };
        auto settle=[&](){for(int i=0;i*dt<.55;++i)plan();CHECK(trial.running);};
        settle();opt.paused=true;CHECK(!plan().enable&&!trial.running);
        opt.paused=false;settle();opt.boneAxis=2;CHECK(!plan().enable);settle();
        for(int i=0;i<3;++i){
            s.clock.simTime+=.2;CHECK(!plan().enable);
            if(i<2)settle();
        }
        CHECK(trial.latched&&!plan().enable);
        ++opt.trialSerial;settle();
        opt.emergency=true;CHECK(!plan().enable);
    }
    std::puts("E6.2 local motion, interrupted gait, wrap, caps, trial, rig, 12 clocks OK");
}
