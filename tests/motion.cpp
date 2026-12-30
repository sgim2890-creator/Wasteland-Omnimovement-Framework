#include "ProceduralMotion.h"
#include "BoneTrial.h"
#include "SlideEntry.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <cstdlib>
using namespace wof;
using namespace wof::motion;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"motion check failed "<<__LINE__<<'\n';std::exit(1);}}while(0)
int main(){
    V overshoot{5,0,0},dv{8,2,0};bound(overshoot,dv,2.);
    REQUIRE(overshoot.x==2&&dv.x==0&&dv.y==2);
    Inertializer cross;
    Pose moving{{.03,0,0},{1,0,0},Q::exp({0,.04,0}),{1,-2,.3}};
    auto priorPose=cross.advance(moving,false,.01,.05,.08);
    for(int i=0;i<70;++i){
        moving.rot=Q::exp({.01*std::sin(i),0,-.02});
        moving.omega={.02,-.2,.5};
        const bool interrupt=i%2==0;
        auto now=cross.advance(moving,interrupt,.01,.05,.08);
        if(interrupt){
            REQUIRE((now.rot*priorPose.rot.inverse()).log().length()<1e-6);
            REQUIRE((now.omega-priorPose.omega).length()<1e-6);
        }
        priorPose=now;
    }
    REQUIRE(BodyMotion::responseTime(2)<BodyMotion::responseTime(3));
    REQUIRE(BodyMotion::responseTime(3)<BodyMotion::responseTime(6));
    for(double timeScale:{1.,.85})for(int hz:{30,60,90,120,144,165}){
        double dt=timeScale/hz;
        BodyMotion::Joint joint;const V goal{.017,-.01,.006};
        const double window=BodyMotion::responseTime(4);
        for(int i=0;i<hz/10;++i)joint.follow(goal,dt,window);
        V diff=goal*(-1),speed{};
        decay(diff,speed,window,dt*(hz/10));
        REQUIRE((joint.command-goal-diff).length()<1.e-10);
        joint.follow(goal,.125,window);
        REQUIRE(joint.command.length()==0);
        MotionOptions opt;opt.directBoneAllowed=opt.singleTest=true;opt.boneDegrees=-5;
        Snapshot player;player.camera=8;player.settingsEnabled=true;player.ground=1;player.stop=Stop::ok;
        BoneTrial trial;
        for(int i=0;i*dt<.40;++i){
            player.clock.simTime=i*dt;
            REQUIRE(!trial.plan(player,1,3,opt,true,0,1).enable);
        }
        for(int i=0;i*dt<=6.3;++i){
            const double t=i*dt;player.clock.simTime=t+.40;
            auto cmd=trial.plan(player,1,3,opt,true,0,1);
            REQUIRE((std::abs(t-6)<1e-8||cmd.enable==(t<6))&&cmd.degrees>=-5&&cmd.degrees<=0);
            if(t>=3&&t<=5)REQUIRE(cmd.degrees==-5);
            if(t<=2||t>=6)REQUIRE(cmd.degrees==0);
        }
        opt.singleTest=false;
        REQUIRE(!trial.plan(player,1,3,opt,true,0,1).enable);
        opt.singleTest=true;
        REQUIRE(!trial.plan(player,1,3,opt,true,0,1).enable); // must settle again
        REQUIRE(!trial.plan(player,1,4,opt,true,0,1).enable);
        REQUIRE(!trial.plan(player,1,3,opt,true,0,1).enable);
        opt.singleTest=false;opt.directBoneWrite=opt.enabled=true;
        REQUIRE(trial.plan(player,1,3,opt,true,-4,.5).degrees==-3);
        opt.emergency=true;
        REQUIRE(!trial.plan(player,1,3,opt,true,-2,.5).enable);
        Inertializer a;Pose input{{.8,0,0},{.7,0,0},Q::exp({0,0,3.12}),{.1,.2,.3}};
        a.advance(input,false,dt,.055,.062);
        Pose dest{{0,0,0},{},Q::exp({0,0,-3.12}),{.12,.23,.04}};
        Pose first=a.advance(dest,true,dt,.055,.062);
        REQUIRE((first.pos-input.pos).length()<1e-8&&(first.vel-input.vel).length()<1e-8);
        REQUIRE((first.rot*input.rot.inverse()).log().length()<1e-8);
        REQUIRE((first.omega-input.omega).length()<1e-8&&a.dr.length()<.05);
        for(int i=0;i<hz;++i)a.advance(dest,false,dt,.055,.062);
        V r{.8,0,0},v{.7,0,0};decay(r,v,.055,timeScale);
        REQUIRE((a.last.pos-r).length()<1e-8);
        for(int i=0;i<700;++i){
            dest.pos.y=i%2?60:-60;dest.rot.v=dest.rot.v*(-1);dest.rot.w*=-1;
            auto b=a.advance(dest,i%3==0,dt,.06,.08);
            REQUIRE(b.ok()&&(b.pos-dest.pos).length()<=3.00001&&a.dr.length()<=.12001);
        }
        for(double bad:{0.,-.01,.15,std::numeric_limits<double>::infinity(),std::nan("")}){
            REQUIRE(a.advance(input,false,bad,.08,.07).ok()&&!a.live);
        }
        input.rot.w=nanf32;REQUIRE(a.advance(input,false,dt,.04,.04).ok()&&!a.live);
        CameraSpring camera;
        for(int i=0;i<hz;++i)camera.sample({.2,0,.2},dt,1,1,false,true);
        REQUIRE(camera.offset.z>=camera.offset.x);
        REQUIRE(camera.sample({.5,0,0},dt,1,.01,false,true).length()<=.010001);
        REQUIRE(camera.sample({.5,0,0},dt,1,1,false,false).length()==0);
    }
    double x=1,v=0;decay(x,v,.08,.08);REQUIRE(std::abs(x-.5)<1e-10);
    for(int span:{100,280,320,500,600})for(int half:{15,64,140}){
        double last=0;
        for(int i=1;i<=2000;++i){
            const double b=layer(i/2000.,span*.001,half*.00135,half*.00075);
            REQUIRE(b>=last&&b-last<.0011);last=b;
        }
        REQUIRE(last==1);
    }
    for(bool rise:{false,true})for(int version:{0,1,2}){
        const bool live=version!=0;
        SlideSample z;z.inertial=live;z.entryMs=280;z.entryCurve=2;z.anticipationMs=70;z.exitMs=320;
        z.refinement=version==2?1.f:0.f;
        int start=-1,end=-1;float max=0,last=0;
        const int n=rise?320:280;
        for(int i=0;i<=n;++i){
            const auto t=rise?SlideEntry::rise(z,float(i)/n):SlideEntry::target(z,float(i));
            REQUIRE(t>=last&&t<=1.f);
            if(t>=.1f&&start<0)start=i;
            if(t>=.9f&&end<0)end=i;
            max=std::max(t-last,max);last=t;
        }
        std::cout<<"exit="<<rise<<" version="<<version<<" 10-90ms="<<end-start<<" max/s="<<max*1000<<"\n";
        REQUIRE(!live||end-start>=185);
        REQUIRE(version!=2||max<(rise?.00350f:.00396f));
    }
    MotionOptions o;o.enabled=o.cameraModel=o.diagnostics=true;
    Snapshot s;s.cell=1;s.form=35;s.player=1;s.clock.root=2;s.clock.manager=3;s.camera=8;s.ground=1;
    s.settingsEnabled=true;s.stop=Stop::ok;s.actor=.05f;s.pos={0,0,0};s.e4.driven=s.graphDriven=0;
    PoseProbeSample p;p.bones=0x7ffffff;
    for(auto& j:p.world)j={true,0,0,0,0,0,0,1};
    p.root=p.world[0];
    BodyMotion m;double checksum=0;
    using Clock=std::chrono::steady_clock;
    for(double scale:{.85,1.})for(int hz:{30,60,90,120,144,165}){
        std::vector<double> costs;costs.reserve(3000);double total=0;
        for(int i=0;i<3100;i++){
            ++s.frame;double dt=scale/hz;s.clock.simTime+=dt;
            s.pos.x+=float(dt*(i%240<120?355:-355));s.pos.y+=float(dt*240);
            s.actor+=float(dt*.6);s.sprint=i%60<30;s.slide.mask=i%113<22;
            p.world[2].z=float(50+2*std::sin(i*.1));s.gun=i%300<34?4:5;
            const auto start=Clock::now();const auto out=m.sample(s,1,p,o);
            const double cost=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            REQUIRE(out.joints==26&&m.joint[2].result.ok());
            checksum+=out.lean.x+out.compression+out.turn+m.joint[2].result.pos.z;
            if(i>=100){costs.push_back(cost);total+=cost;}
        }
        std::sort(costs.begin(),costs.end());
        std::cout<<"scale="<<scale<<" fps="<<hz<<" n=3000 meanUs="<<total/costs.size()
                 <<" p95Us="<<costs[2849]<<" p99Us="<<costs[2969]<<" maxUs="<<costs.back()<<'\n';
    }
    s.stop=Stop::menu;++s.frame;REQUIRE(!m.sample(s,1,p,o).joints&&!m.frame);
    s.stop=Stop::ok;
    for(int i=0;i<8;++i){
        s.clock.simTime+=.02;s.actor+=.8f;++s.frame;
        REQUIRE(m.sample(s,1,p,o).twist==0);
    }
    s.stop=Stop::armor;REQUIRE(!m.sample(s,1,p,o).joints&&!m.frame);
    std::cout<<"offline math only checksum="<<checksum<<'\n';
}
