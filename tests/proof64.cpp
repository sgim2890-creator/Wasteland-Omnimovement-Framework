#include "VisualRun.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace wof;
#define CHECK(x) do{if(!(x)){std::printf("Failure %d\n",__LINE__);return 1;}}while(false)
int main(){
    BodyCompare ab;
    CHECK(BodyCompare::key(1)==122&&BodyCompare::key(4)==115&&!BodyCompare::key(5));
    CHECK(!ab.update(1,1,true,true)&&!ab.muted);
    CHECK(!ab.update(1,1,false,true)&&ab.update(1,1,true,true)&&ab.muted);
    CHECK(!ab.update(1,1,true,true)&&ab.muted);
    CHECK(!ab.update(1,1,false,true)&&ab.update(1,1,true,true)&&!ab.muted);
    CHECK(!ab.update(1,1,false,true)&&!ab.update(1,1,true,false)&&!ab.update(1,1,true,true));
    CHECK(!ab.update(2,1,true,true)&&!ab.muted);
    CHECK(BodyCompare::proofKey(1)==121&&BodyCompare::proofKey(2)==117);
    CHECK(BodyCompare::proofKey(3)==118&&BodyCompare::proofKey(4)==119);
    CHECK(!BodyCompare::proofKey(5)&&!BodyCompare::proofKey(-1));
    CHECK(!ab.proofPress(1,true,true)&&!ab.proofPress(1,true,true));
    CHECK(!ab.proofPress(1,false,true)&&ab.proofPress(1,true,true));
    CHECK(!ab.proofPress(1,true,true)&&!ab.proofPress(2,true,true));
    CHECK(!ab.proofPress(2,false,true)&&!ab.proofPress(2,true,false)&&!ab.proofPress(2,true,true));
    CHECK(!ab.update(2,1,false,true)&&ab.update(2,1,true,true)&&ab.muted);
    CHECK(!ab.update(2,2,false,true,true)&&ab.muted);
    CHECK(!ab.update(3,2,false,true,true)&&!ab.muted);
    VisualRun check;
    check.active=true;
    for(int i=0;i<7;++i){
        check.receipt(3.1+4*i,false,3,1);
        check.receipt(3.2+4*i,false,3,3);
        check.receipt(3.3+4*i,false,3,3);
        CHECK(!check.covered(false));
        check.receipt(3.4+4*i,false,3,3);
        if(i==1)CHECK(check.covered(true));
    }
    CHECK(check.covered(false));
    using E=VisualRun::Event;
    // Session 21524 F2906 -> F3751: the recorded menu delta was 14.230 s.
    // No camera/pose callback ran during that interval.
    VisualRun menu;
    CHECK(menu.update(2,5,6,0xfe0d2800,1,74.678148,57.092274,true,true,32.,60.448148)==E::waiting);
    CHECK(menu.pending&&!menu.active&&menu.steady==0);
    // The player's subsequent real movement at F3761 interrupted settling.
    // It must cancel safely, independently of the expired MCM wall clock.
    VisualRun interrupted=menu;
    CHECK(interrupted.update(2,5,6,0xfe0d2800,1,74.703216,57.113524,false,true,32.)==E::none);
    CHECK(interrupted.update(2,5,6,0xfe0d2800,1,74.917289,57.295,false,false,32.,-1.,false,"moving")==E::cancel);
    CHECK(!std::strcmp(interrupted.reason,"moving"));
    menu.keepPending(3,5);
    CHECK(menu.update(3,5,6,0xfe0d2800,1,90.,57.092274,false,false,32.)==E::none);
    CHECK(menu.pending&&!menu.active&&menu.steady==0&&menu.eligible==0);
    CHECK(menu.update(3,6,7,0xfe0d2800,2,90.02,57.10,false,true,32.)==E::cancel);
    CHECK(!menu.pending&&!menu.active&&!std::strcmp(menu.reason,"load"));
    for(int hz:{30,60,90,120,144,165})for(double scale:{.85,1.}){
        VisualRun v;
        double wall=0,sim=0;
        auto tick=[&](int rev,bool request,bool ok,unsigned epoch=1,unsigned rig=9,unsigned form=12,unsigned mass=3){
            wall+=1./hz;sim+=scale/hz;
            return v.update(rev,epoch,rig,form,mass,wall,sim,request,ok,32);
        };
        CHECK(tick(1,false,true)==E::none);
        CHECK(tick(2,true,false)==E::waiting);
        int starts=0,ends=0;
        for(int i=0;i<hz*42;++i){
            const auto e=tick(2,true,i>hz);
            if(e==E::start){++starts;CHECK(wall>1.6&&v.steady>=.65&&v.steady<.65+1.01/hz);}
            if(e==E::complete){++ends;CHECK(sim-v.started>=32&&sim-v.started<32+1.01/hz);}
        }
        CHECK(starts==1&&ends==1&&!v.active&&!v.pending);
        for(int r=3;r<=8;++r){
            CHECK(tick(r,true,true)==E::waiting);
            for(int i=0;i<hz;++i)tick(r,true,true);
            CHECK(v.active);
            if(r==3)sim+=.13;
            CHECK(tick(r,true,r!=4,r==5?2:1,r==6?10:9,r==7?22:12,r==8?4:3)==E::cancel);
            CHECK(tick(r,true,true)==E::none&&!v.active&&!v.pending);
        }
        CHECK(tick(9,true,false)==E::waiting);
        wall+=90;
        CHECK(tick(9,true,true)==E::none&&v.pending&&!v.active&&v.steady==0);
        for(int i=0;i<hz;++i)tick(9,true,true);
        CHECK(v.active&&!v.pending);
        auto key=[&](bool safe=true){
            wall+=1./hz;sim+=scale/hz;
            return v.update(9,1,9,12,3,wall,sim,false,safe,12.,-1.,true);
        };
        CHECK(key()==E::cancel&&!v.active&&!v.pending&&!std::strcmp(v.reason,"hotkey"));
        CHECK(key()==E::waiting&&key()==E::cancel&&!v.pending);
        for(int n=0;n<4;++n){
            CHECK(key()==E::waiting);
            for(int i=0;i<hz;++i)tick(9,false,true);
            CHECK(v.active&&!v.pending);
            CHECK(tick(9,false,false)==E::cancel&&!v.active);
        }
        CHECK(key()==E::waiting);
        for(int i=0;i<hz*8;++i)tick(9,false,true,1,i%2?9:10);
        CHECK(!v.active&&!v.pending&&!std::strcmp(v.reason,"unstable"));
    }
    std::puts("E64a Visual Proof clock, cancellation, bounded arming and A/B edges passed.");
}
