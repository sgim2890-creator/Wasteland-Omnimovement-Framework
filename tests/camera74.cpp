#include "CameraStudio72.h"
#include "FireEvidence75.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace wof::camera7;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"E74 %d %s\n",__LINE__,#x);std::exit(1);}}while(0)
using Clock=std::chrono::steady_clock;
static Sample sample(){
    Sample s{};
    s.drawn=s.gun=s.valid=true;s.distance=190;s.boom=150;s.fov=100;s.aspect=2560./1080;
    s.weaponClass=3;s.mass=11;return s;
}
static void pose(Sample& s){
    auto& f=s.bones;f.time=s.wall;f.skeleton=42;f.weapon=11;f.footValid=true;
    const auto phase=s.wall*11.7;
    f.feet[0]=5*std::max(0.,std::sin(phase));
    f.feet[1]=5*std::max(0.,-std::sin(phase));
    for(int i=0;i<6;++i){
        auto& j=f.j[i];
        j.valid=true;
        const auto w=phase+.21*i;
        j.p={.56*std::sin(w),.44*std::cos(w),(i?.58:2.2)*std::cos(2*w)};
        const double r=.1*std::sin(w);
        j.axis[0]={std::cos(r),std::sin(r),0};j.axis[1]={-std::sin(r),std::cos(r),0};j.axis[2]={0,0,1};
    }
}
static void joints(){
    Sample s=sample();
    Options c;c.bonePreset=5;
    bones74::Filter filter;
    auto observe=[&](){return filter.step(c,s.bones,.01,0,350,false,false,false,false,false);};
    for(int i=0;i<100;++i){
        s.wall+=.01;pose(s);
        auto out=observe();
        CHECK(out.mask==(i?63u:0u));
        CHECK(out.shift.sq()<=9.);
        if(i==99)CHECK(out.shift.sq()>.001);
    }
    s.bones.time+=.01;s.bones.j[3].p.x=NAN;
    CHECK(observe().mask==55);
    s.bones.time+=.01;s.bones.j[0].p.x+=80;
    CHECK(!(observe().mask&1));
    s.bones.skeleton++;
    CHECK(!observe().mask);
    c.bonePreset=0;CHECK(!observe().shift.sq());
    struct Pose{double rot[3][3],x,y,z;};
    const Pose parent{{{0,-1,0},{1,0,0},{0,0,1}},42,55,33};
    auto child=parent;child.x+=5;
    auto local=bones74::read(child,parent,{},1.57,false);
    CHECK(local.p.x==0&&local.p.y==5&&local.axis[0].x==1);
}
static void replay(){
    unsigned frame;int profile,aim,release,sprint,slide;
    double t,vx,vy,yaw,fov,progress,ax,ay,arm,side,eye,gap;
    StudioRig rig;
    std::puts("frame,aim,release,nativeGap,priorSide,priorEye,rayEligible,newSide,newUp,newDepth");
    double last=-5;int count=0;
    while(std::cin>>frame>>profile>>aim>>release>>t>>vx>>vy>>yaw>>fov>>sprint>>slide>>progress>>ax>>ay>>arm>>side>>eye>>gap){
        auto s=sample();Options o;o.composition=profile;
        s.wall=t;s.yaw=yaw;s.vx=vx;s.vy=vy;s.ax=ax;s.ay=ay;s.mass=7;
        s.ads=aim!=0;s.returning=release!=0;s.sprint=sprint!=0;s.sliding=slide!=0;s.progress=progress;
        if(t-last>.1)rig.reset();
        last=t;
        const auto d=rig.step(o,s);
        const bool eligible=composition::onShoulderRay(side,eye,arm,gap);
        if(!(aim||release)||!d.ready)continue;
        const auto m=composition::resolve(d.framing,0,0,0,fov);
        CHECK(m.valid&&d.framing.continuous);
        ++count;
        std::printf("%u,%d,%d,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f\n",frame,aim,release,gap,side,eye,int(eligible),m.x,m.z,-m.y);
    }
    CHECK(count>0);
}
// Read linked prior observations supplied by diagnostics/ads8.py. Only the
// pre-collision proposal can be replayed. The recorded eye is never moved.
static void shoulderReplay(){
    unsigned frame;int side;
    double pivot,gap,arm,base,wanted,fade,depth;
    std::puts("frame,legacyX,candidateX");
    while(std::cin>>frame>>side>>pivot>>gap>>arm>>base>>wanted>>fade>>depth){
        const composition::ShoulderReceipt path{pivot,gap,arm,side};
        const auto x=path.protect(side,base,wanted,fade,depth);
        CHECK(std::isfinite(x)&&std::abs(x)<=std::abs(wanted)+1.e-6);
        std::printf("%u,%.6f,%.6f\n",frame,wanted*fade,x);
    }
    CHECK(std::cin.eof());
}
static void transitions8(){
    // A zeroed receipt can coexist with a live successful boom adjustment.
    // Check the actual solver on rapid enter, release, re-press and swaps.
    for(int hz:{30,45,60,90,120,144,165})for(int side:{1,2})for(int kind:{1,3,4,6}){
        Options opt;opt.composition=8;opt.look74=5;opt.shoulder=side;
        StudioRig rig;
        auto s=sample();
        s.weaponClass=kind;s.weaponForm=5;s.stack=3;s.mass=2.5*kind;
        const int sign=side==1?1:-1;
        for(int i=0;i<7*hz;++i){
            const double t=double(i)/hz;
            s.wall+=1./hz;s.clockRate=t<1.?1.:.85;
            const bool pressed=s.ads;
            s.ads=(t>=.5&&t<.8)||(t>=1.2&&t<1.6)||(t>=2.4&&t<3.)||
                (t>=3.2&&t<5.5&&(i%8<4))||t>=5.8;
            s.returning=!s.ads&&t>=.8;
            s.handoff=s.ads&&!pressed;s.eyeX=0;s.eyeArm=121;s.eyeZ=2;
            s.sprint=t>=1.6&&t<2.4;
            s.vx=t<1?0:t<1.6?90:t<2.1?525:t<2.45?-525:0;
            s.vy=t>=2.45&&t<5?300.:0.;
            s.sliding=t>=3.2&&t<5.28;s.progress=std::clamp((t-3.2)/2.08,0.,1.);
            s.shooting=s.ads&&t>2.5&&i%6==0;s.spent=s.shooting?1u:0u;
            s.reload=t>=3.&&t<3.2;
            if(t>=6.)opt.shoulder=3-side;
            const auto d=rig.step(opt,s);
            if(!i)continue;
            CHECK(d.ready&&std::isfinite(d.x+d.y+d.z));
            if(!s.ads&&!s.returning)continue;
            CHECK(d.framing.valid&&d.framing.depth>=60.);
            if(t<6.)CHECK(sign*d.framing.right>8.);
            if(t>.49&&t<.55&&s.handoff)CHECK(sign*d.framing.right>20.);
            if(t>6.55)CHECK(sign*d.framing.right<-20.);
        }
    }
}
static void test(){
    Magazine75 start{1,2,3,4,5,6,7,8,45,.25};
    for(int i=0;i<13;++i){
        auto last=start,r=start;r.frame=2;r.rounds=42;r.time=.27;
        switch(i){
        case 1: ++r.cell;break; case 2: ++r.player;break; case 3: ++r.stack;break;
        case 4: ++r.epoch;break; case 5: ++r.loaded;break; case 6: ++r.weapon;break;
        case 7: ++r.ammo;break; case 8: r.rounds=0;break; case 9: r.time+=1;break;
        case 10: r.frame=1;break; case 11: r.time=NAN;break;
        }
        CHECK(last.observe(r,i!=12)==(i==0?3:0));
        CHECK(last.observe(r,true)==0);
    }
    joints();
    transitions8();
    for(int side:{-1,1}){
        const composition::ShoulderReceipt path{12.*side,0,110,side};
        CHECK(path.protect(side,0,38.*side,0,110)==28.*side);
        CHECK(path.protect(-side,0,38.*side,0,110)==0);
        CHECK(path.protect(side,0,-38.*side,0,110)==0);
        CHECK(path.protect(side,0,38.*side,1,110)==38.*side);
        CHECK(path.translated(side,28.*side,12.*side,32.*side,110,32,31));
        CHECK(!path.translated(side,28.*side,12.*side,-32.*side,110,32,31));
        CHECK(!path.translated(side,28.*side,12.*side,32.*side,110,32,10));
        CHECK(!path.translated(side,28.*side,20.*side,32.*side,110,32,31));
        auto blocked=path;blocked.gap=104;
        CHECK(blocked.protect(side,0,38.*side,0,110)==0);
        blocked=path;blocked.pivot=NAN;
        CHECK(blocked.protect(side,0,38.*side,0,110)==0);
    }
    for(int layout:{2,8}){
        Options ref,other;
        ref.composition=other.composition=layout;
        ref.look74=layout==2?4:1;other.look74=layout==2?2:5;
        const auto fit=lab74::fit(other,1.,1.,0.);
        CHECK(!fit.side&&!fit.rise&&fit.depth==1.);
        CHECK(lab74::style(ref,1.).turn!=lab74::style(other,1.).turn);
        StudioRig a,b;
        auto p=sample();
        for(int i=0;i<250;++i){
            p.wall+=.01;p.vy=350;
            const auto x=a.step(ref,p),y=b.step(other,p);
            if(i)CHECK(x.baseX==y.baseX&&x.baseY==y.baseY&&x.baseZ==y.baseZ);
        }
        other.composition=layout==2?8:2;
        CHECK(lab74::fit(other,1.,1.,0.).depth!=1.);
    }
    for(double sign:{1.,-1.}){
        const auto turn=composition::roomForAim(30.*sign,8.36*sign,sign);
        CHECK(turn*sign>20.39&&turn*sign<21.);
        CHECK(composition::roomForAim(30.*sign,42.*sign,sign)==42.*sign);
        CHECK(composition::roomForAim(30.*sign,8.*sign,0.)==8.*sign);
        composition::Goal g{};
        g.valid=g.guard=g.aim=g.continuous=true;
        g.minimum=100.;g.depth=111.6647;g.aspect=2560./1080;
        g.right=37.7647*sign;g.alpha=1.;
        auto old=composition::resolve(g,2.43,0,0,50);
        g.slideReserve=1.;
        auto shifted=composition::resolve(g,2.43,0,0,50);
        CHECK(old.valid&&shifted.valid&&shifted.y==old.y&&shifted.z==old.z);
        CHECK(shifted.x*sign<=45.241&&shifted.x*sign>45.23);
        CHECK((shifted.x-old.x)*sign*(1.-87.373/std::hypot(221.12,37.765))>3.96);
        CHECK(composition::resolve(g,150,0,0,50).x==g.right);
        g.continuous=false;
        CHECK(composition::resolve(g,2.43,0,0,50).x==old.x);
    }
    CHECK(composition::onShoulderRay(36.13,28.9,157.05,32.78));
    CHECK(!composition::onShoulderRay(36.,-20.,150.,50.));
    CHECK(!composition::onShoulderRay(36.,12.,150.,142.));
    for(int side:{1,2})for(int hz:{30,45,60,90,120,144,165}){
        Options c;c.shoulder=side;c.bonePreset=4;
        StudioRig rig;auto s=sample();
        for(int i=0;i<6*hz;++i){
            s.wall+=1./hz;pose(s);
            s.ads=i>hz&&(i<2*hz||(i<5*hz&&i%6<3));s.returning=!s.ads&&i>=2*hz&&i<5.3*hz;
            s.sliding=i>=hz&&i<3*hz;s.progress=(i-hz)/(2.*hz);
            auto d=rig.step(c,s);if(!i)continue;
            CHECK(d.ready);
            if(s.ads||s.returning)CHECK(d.framing.right*(side==1?1:-1)>8);
            if(s.ads)CHECK(!d.skeletal.shift.sq());
        }
    }
    // OFF and bone-only must preserve composition, while cancellation
    // also works for a previous sprint with a non-zero spring velocity.
    StudioRig base,bone,combined;
    Options o;auto s=sample();s.vy=350;
    bool seen=false;
    for(int i=0;i<200;++i){
        s.wall+=.01;pose(s);o.preset=10;o.bonePreset=4;
        o.boneMode=0;auto a=base.step(o,s);
        o.boneMode=2;auto b=bone.step(o,s);
        o.boneMode=3;o.preset=7;auto d=combined.step(o,s);
        if(i){
            CHECK(a.ready&&b.ready&&d.ready);
            CHECK(a.baseX==b.baseX&&a.baseZ==d.baseZ);
            CHECK(!a.microZ&&!b.microZ&&!a.skeletal.shift.sq()&&!a.lateral&&!b.lateral);
            seen|=std::abs(b.z-a.z)>.01&&std::abs(d.microZ)>.02;
        }
    }
    CHECK(seen);
}
static void simulation(){
    std::puts("look,pct,mode,bone,hz,mass,peakX,peakY,peakZ,microRms,boneRms,meanUs,p99Us");
    for(int hz:{30,45,60,90,120,144,165})
    for(int look=1;look<=7;++look)
    for(int pct:{0,100,200,300,500,750,1000})
    for(int mode:{0,1,2,3})for(int bone:{0,10,35})for(int mass:{3,11,35}){
        if((mode<2&&bone)||(mode>1&&!bone)||((mode!=1||mass!=11)&&(pct!=500||hz!=120)))continue;
        Options c;c.boneMode=mode;c.bonePreset=bone==10?2:bone==35?4:0;c.look74=look;
        c.composition=look>=4&&look<=6?2:8;c.preset=pct?6:10;c.custom=pct;c.shotImpulse=100;
        auto s=sample();s.mass=mass;
        StudioRig rig;
        std::vector<double> times;
        double x=0,y=0,z=0,m=0,b=0,cost=0;
        for(int i=0;i<10*hz;++i){
            const double t=double(i)/hz,dt=(1.+.17*std::sin(i*.8))/hz;
            s.wall+=dt;pose(s);s.clockRate=t>3&&t<8?.85:1.;
            auto vx=s.vx,vy=s.vy;
            s.sprint=t>2&&t<5;
            s.vx=t<2?0:t<3?525:t<4?-525:0;
            s.vy=t<1?0:t<2?325:t<4?0:t<5?525:0;
            s.ax=(s.vx-vx)/dt;s.ay=(s.vy-vy)/dt;
            s.heading=t>3&&t<3.16?6:0;
            s.brake=t>=5&&t<5.16?1:0;
            s.sliding=t>=5.5&&t<7.58;s.progress=(t-5.5)/2.08;
            s.ads=t>6&&t<6.5;s.returning=t>=6.5&&t<6.8;
            s.shooting=t>6&&t<6.3;s.ammoSpent=s.shooting&&i%6==0;
            s.reload=t>=7.2&&t<8;
            s.air=t>8&&t<8.5;s.climb=s.air?-240:0;
            const auto start=Clock::now();
            auto d=rig.step(c,s);
            const double us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            cost+=us;times.push_back(us);
            if(!i)continue;
            CHECK(d.ready&&std::isfinite(d.x+d.y+d.z));
            if(!d.framing.valid){
                x=std::max(x,std::abs(d.x-d.baseX));y=std::max(y,std::abs(d.y-d.baseY));
                z=std::max(z,std::abs(d.z-d.baseZ));
            }
            m+=d.microX*d.microX+d.microZ*d.microZ;b+=d.skeletal.shift.sq();
        }
        std::sort(times.begin(),times.end());
        const double n=double(times.size());
        std::printf("%d,%d,%d,%d,%d,%d,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f,%.6f\n",
            look,pct,mode,bone,hz,mass,x,y,z,std::sqrt(m/n),std::sqrt(b/n),cost/n,times[times.size()*99/100]);
    }
}
int main(int argc,char** argv){
    if(argc>1&&argv[1][0]=='a')shoulderReplay();
    else if(argc>1&&argv[1][0]=='r')replay();
    else{test();simulation();}
}
