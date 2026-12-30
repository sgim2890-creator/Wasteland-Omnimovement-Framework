#include "CameraStudio72.h"
#include "FireEvidence75.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <cstdlib>
using namespace wof::camera7;
#define TEST(e) do { if(!(e)){ std::fprintf(stderr,"gun75: %d %s\n",__LINE__,#e); std::exit(1); } } while(0)
int main(){
    Sample s{};
    s.weaponForm=443;s.stack=12;s.valid=s.gun=s.drawn=s.shooting=true;
    s.fov=100;s.distance=170;s.boom=155;s.mass=7;s.wall=1.;s.pitch=.028;
    s.spent=1;s.weaponClass=1;
    Options c{};
    c.legacy=false;c.composition=2;c.preset=7;c.gunPreset=5;
    StudioRig rig;
    rig.step(c,s);
    s.wall+=.018;
    auto d=rig.step(c,s);
    TEST(d.gun.count==1&&d.gun.rise>0&&d.gun.back>0);
    gun75::History h;
    auto hit=[&](){return h.step(c,s,.012,1.);};
    auto p=hit();
    TEST(p.active&&p.count==1);
    auto q=gun75::project(p,-220,.45,std::sqrt(1-.45*.45));
    TEST(q.lift>24&&q.lift<=26&&q.y<0&&q.z>q.lift);
    TEST(!gun75::project(p,-220,NAN,1).z);
    s.spent=0;s.shooting=false;
    TEST(hit().active);
    ++s.stack;TEST(!hit().active);
    s.shooting=true;
    TEST(!hit().active);
    s.spent=1;TEST(hit().count);
    s.reload=true;TEST(!hit().active);s.reload=false;
    c.gunEnable=false;TEST(!hit().active);c.gunEnable=true;
    c.gunPreset=7;TEST(!hit().active);c.gunPreset=5;
    s.pitch=NAN;TEST(!hit().active);s.pitch=0;
    s.spent=9;TEST(!hit().active);s.spent=8;TEST(hit().count==8);
    s.spent=0;TEST(!h.step(c,s,.13,1).active);
    // The nominal charge and pitch do not depend on mass, damping time does.
    auto recoil=[&](double mass){
        h={};s.mass=mass;s.spent=1;hit();s.spent=0;
        for(int i=0;i<5;++i)hit();
        return hit().rise;
    };
    TEST(recoil(25)>recoil(3));
    c.weight=false;
    TEST(recoil(25)==recoil(3));c.weight=true;
    using Clock=std::chrono::steady_clock;
    std::printf("fps,profile,ads,shots,maxBack,maxRise,maxSide,maxLift,meanUs,p99Us,maxUs\n");
    for(int fps:{30,45,60,90,120,144,165,0})for(int k=0;k<12;++k)for(bool ads:{false,true}){
        std::vector<double> costs;costs.reserve(3600);
        s.weaponClass=k;s.ads=ads;s.mass=3+k*1.9;
        h={};double clock=0,next=0,back=0,up=0,side=0,lift=0,sum=0;unsigned count=0;
        const double period=k==11?.017:k==6?.067:k==4?.55:.096;
        for(int i=0;i<3600;++i){
            const auto dt=fps?1./fps:.014+.009*std::sin(i*.58);
            s.wall+=dt;clock+=dt;s.clockRate=i%125<50?.85:1.;
            s.spent=0;s.shooting=i<3400;
            if(s.shooting)while(next<=clock){++s.spent;next+=period;}
            const auto start=Clock::now();
            auto shot=h.step(c,s,dt,2.);
            auto delta=gun75::project(shot,-220.,.24,std::sqrt(1.-.24*.24));
            const auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            sum+=us;costs.push_back(us);count+=shot.count;
            TEST(shot.count==s.spent&&h.used<=16);
            TEST(std::isfinite(delta.x+delta.y+delta.z));
            TEST(shot.rise>=0&&shot.rise<=6&&shot.back>=0&&shot.back<=13);
            TEST(std::abs(shot.side)<=1.85&&(!ads||shot.roll==0)&&delta.lift<=26.);
            if(i==3599)TEST(!shot.active&&delta.z==0&&!h.used);
            back=std::max(back,shot.back);up=std::max(up,shot.rise);
            side=std::max(side,std::abs(shot.side));lift=std::max(lift,delta.lift);
        }
        TEST(count>0&&back>0&&up>0&&lift>0);
        std::sort(costs.begin(),costs.end());
        std::printf("%d,%d,%d,%u,%.5f,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f\n",
            fps,k,int(ads),count,back,up,side,lift,sum/3600,costs[3564],costs.back());
    }
}
