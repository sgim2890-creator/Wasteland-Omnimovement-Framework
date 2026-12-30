#pragma once
namespace fullbody {
// Synthetic rotation fixtures exercise the production actor projection,
// critical springs and channel limits. No simulated Havok receipts here.
struct Actor {
    Snapshot s{};
    MotionOptions o{};
    PoseProbeSample p{};
    BodyMotion b{};
    double dt{};
    MultiBone::Targets sent{};
    Output response{};
    Actor(double step,int preset):dt(step){
        s.player=1;s.cell=2;s.form=3;s.clock.root=9;s.clock.manager=5;s.camera=8;
        s.ground=1;s.settingsEnabled=true;s.stop=Stop::ok;s.actor=0;s.pos={0,0,0};
        s.graphDriven=s.e4.driven=s.pose.graph=0;s.gun=5;s.slide.mask=0;
        s.dynamicsMass=weapon_dynamics::evaluate(7,7,true);
        o.enabled=o.fullBody=o.directBoneAllowed=o.directBoneWrite=true;
        o.bodyPreset=preset;o.stage=4;
        p.rigSerial=1;p.bones=(1u<<PoseProbe::count)-1;p.poseLevel=3;
        for(int i=0;i<PoseProbe::count;++i){
            const Q q=Q::exp({.02*i,-1.38,-.43})*Q::exp({.12,.12*i,.03});
            place(i,q);
        }
        p.root=p.world[0];
    }
    void place(int i,Q q){
        p.world[i]={true,0,0,0,float(q.v.x),float(q.v.y),float(q.v.z),float(q.w)};
    }
    void step(double vx=0,double vy=0){
        ++s.frame;s.clock.simTime+=dt;s.pos.x+=float(dt*vx);s.pos.y+=float(dt*vy);
        sample();
    }
    void sample(){
        response=b.sample(s,1,p,o);
        MultiBone::Targets raw{};
        raw.fullBody=o.fullBody&&o.stage>=2&&o.xyzCalibration;
        raw.torsoDegrees=o.torsoDegrees;
        raw.beforeMask=BodyMotion::anticipate(s,o);
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)
            raw.degrees[j][k]=b.joint[j].localDegrees(k);
        CHECK(MultiBone::constrain(raw,MultiBone::stageMask(o.stage+1),sent));
    }
    V contribution(int j)const {
        const auto& v=sent.degrees[j];
        return JointAxes::project(b.joint[j].axisFrame,V{v[0],v[1],v[2]}*radian);
    }
    V spine()const {return (Q::exp(contribution(3))*Q::exp(contribution(4))).log()*(1./radian);}
};
void checks(){
    for(double hz:{30.,60.,90.,120.,144.,165.})for(double timeScale:{.85,1.}){
        const double dt=timeScale/hz;
        double prior=0;
        for(int preset:{1,2,3,5}){
            Actor r(dt,preset);
            for(double t=0;t<.2;t+=dt){
                r.s.actor+=.14f;r.step();
                CHECK(r.spine().length()==0&&r.response.turnMs<=35.);
            }
            r.s.actor=0;r.s.move.dir=F;r.s.sprint=true;
            double accel=0,brake=0,lateral=0,neck=0,shoulder=0,settled=0;
            int firstPelvis=-1,firstSpine=-1,firstUpper=-1;
            for(int i=0;i*dt<1.1;++i){
                r.step(0,525);
                CHECK(r.response.joints==6);
                auto torso=r.spine();
                CHECK(std::abs(torso.y)<.002&&std::abs(torso.z)<.002);
                accel=std::max(accel,-torso.x);
                const auto arc=[&](int j){return -r.contribution(j).x/radian;};
                for(int j:MultiBone::joints){
                    CHECK(r.contribution(j).length()<=fullBodyLimit(j)+3e-6);
                    CHECK(r.b.joint[j].axisReady);
                }
                if(arc(2)>.20&&firstPelvis<0)firstPelvis=i;
                if(arc(3)*.28/.55>.20&&firstSpine<0)firstSpine=i;
                if(arc(4)*.28/.45>.20&&firstUpper<0)firstUpper=i;
                neck=std::max(neck,-arc(8));
                shoulder=std::max(shoulder,-arc(6));
                settled=-torso.x;
            }
            CHECK(firstPelvis>=0&&firstPelvis<=firstSpine&&firstSpine<=firstUpper&&firstUpper>=0);
            CHECK(neck>.05&&shoulder>.05&&settled<accel);
            CHECK(accel>prior+.01&&accel<5.451);
            prior=accel;
            r.s.move.dir=None;r.s.sprint=false;
            for(double t=0;t<2.5;t+=dt){
                r.step();
                brake=std::max(brake,-r.spine().x);
            }
            CHECK(brake>.4&&r.spine().length()<.01);
            r.s.move.dir=R;r.s.run=true;
            for(double t=0;t<1.;t+=dt){
                r.step(350);
                lateral=std::max(lateral,r.spine().y);
            }
            CHECK(lateral>.6&&lateral<5.451);
            int directional=0;
            for(double t=0;t<1.;t+=dt){
                r.step(-350);
                directional+=r.response.directionTransition;
            }
            CHECK(directional==1&&r.spine().y<-.2);
            auto c=r.spine().y;
            r.s.secondaryHeld=true;
            r.step(-350);CHECK(!r.spine().length());
            r.s.secondaryHeld=false;r.s.slide.mask=1;
            r.step(-350);CHECK(!r.spine().length());
            r.s.slide.mask=0;r.step(-350);CHECK(r.spine().length()<std::abs(c));
            std::printf("StageE dt=%.6f p=%d accel=%.4f brake=%.4f side=%.4f steady=%.4f neck=%.4f shoulder=%.4f t20=%d,%d,%d\n",
                dt,preset,accel,brake,lateral,settled,neck,shoulder,firstPelvis,firstSpine,firstUpper);
        }
        Actor cam(dt,3);
        for(int i=0;i<10;++i)cam.step();
        CHECK(cam.b.demo(1.,cam.o)&&cam.b.joint[3].localCommand.length()==0);
        CHECK(cam.b.demo(4.,cam.o)&&cam.b.joint[3].projected.x<-.04);
        CHECK(cam.b.demo(8.,cam.o)&&cam.b.joint[3].projected.y<-.04);
        CHECK(cam.b.demo(12.,cam.o)&&cam.b.joint[3].projected.y>.04);
        CHECK(!cam.b.demo(cam.b.proofDuration(cam.o),cam.o)&&!cam.b.demo(-1.,cam.o));
        cam.o.emergency=true;CHECK(!cam.b.demo(4.,cam.o));cam.o.emergency=false;
        for(int choice=1;choice<=6;++choice){
            Actor r(dt,3);r.o.jointSet=choice;
            for(int i=0;i<10;++i)r.step();
            for(int i=0;i<12;++i)r.step(300,300);
            const int joint[]{0,2,3,4,8,6,7};
            for(int j:MultiBone::joints)CHECK((j==joint[choice])==(r.contribution(j).length()>0));
        }
        for(bool detail:{false,true}){
            Actor r(dt,3);r.o.detail=r.o.diagnostics=detail;
            std::vector<double> us;us.reserve(1500);
            double sum=0,check=0;
            int edges=0;
            for(int i=0;i<1500;++i){
                const double x=525*std::sin(i*dt*5),y=525*std::cos(i*dt*5);
                const auto start=std::chrono::steady_clock::now();
                r.step(x,y);
                auto timing=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
                us.push_back(timing);sum+=timing;
                check+=r.spine().length();
                edges+=r.response.directionTransition;
                CHECK(r.spine().length()<5.451);
            }
            CHECK(edges<=1&&check>100.);
            std::sort(us.begin(),us.end());
            std::printf("StageEMathUs dt=%.6f detail=%d n=1500 mean=%.4f p50=%.4f p95=%.4f p99=%.4f max=%.4f check=%.4f\n",
                dt,int(detail),sum/1500,us[749],us[1424],us[1484],us.back(),check);
        }
    }
}
int replay(int preset=3){
    Actor r(.01,preset);
    // No measured native pose at every movement frame. Springs advance
    // only from XY, and reports use the logged orientations exclusively.
    r.o.transitions=false;
    int state=0,valid=0;
    r.p.root=r.p.world[0]={true,0,0,0,0,0,0,1};
    auto& s=r.s;
    while(std::cin>>s.frame>>s.clock.simTime>>s.pos.x>>s.pos.y>>s.actor>>state>>valid){
        s.move.dir=state?F:None;s.run=state==1;s.sprint=state==2;
        if(valid){
            for(int j:{1,2,3,4,5,6,7,8}){
                Q q;
                CHECK(std::cin>>q.v.x>>q.v.y>>q.v.z>>q.w);
                CHECK(q.valid());
                r.place(j,q);
            }
        }
        r.sample();
        if(!valid)continue;
        CHECK(r.response.joints==6);
        const V torso=r.spine();
        std::cout<<s.frame<<" "<<r.response.speed<<" "<<r.response.accel<<" "<<r.response.brake
                 <<" "<<r.response.turnMs<<" "<<torso.x<<" "<<torso.y<<" "<<torso.z;
        for(int j:MultiBone::joints)std::cout<<" "<<r.contribution(j).length()/radian;
        std::cout<<"\n";
    }
    return s.frame?0:1;
}
}
