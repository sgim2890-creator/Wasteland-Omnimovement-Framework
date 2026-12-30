#pragma once
#include "Core.h"
#include "Measurement.h"
#include <array>

namespace wof {
// No movement code reads these measurements. The clock is steady real time.
struct SpeedHistory {
    struct Piece { double dt=0,distance=0; uint64_t segment=0; };
    std::array<Piece,64> ring{};
    unsigned head=0,count=0;
    void clear(){head=count=0;}
    void push(double dt,double distance,uint64_t segment){
        ring[head]={dt,distance,segment};
        head=(head+1)%64;count=std::min(count+1,64u);
    }
    double average(double seconds,uint64_t segment,bool& mixed)const{
        double left=seconds,total=0; mixed=false;
        for(unsigned n=1;n<=count;++n){
            const Piece& p=ring[(head+64-n)%64];
            mixed|=p.segment!=segment;
            const double used=std::min(left,p.dt);
            total+=used*p.distance/p.dt;
            left-=used;
            if(left<1e-8)return total/seconds;
        }
        return nanf32;
    }
};

// Eight disjoint quarter-second path speeds form a two-second observation.
// Never salvage a bad block by dropping its low or high individual intervals.
struct ForwardBaseline {
    std::array<double,8> blocks{};
    int used=0,samples=0,acceptedSamples=0;
    double chunkTime=0,chunkDistance=0,errorTime=0,acceptedAt=0;
    float speed=nanf32,request=nanf32;
    U form=0;
    const char* reason="awaitForward";
    bool valid()const{return speed>0&&std::isfinite(speed);}
    double duration()const{return used*.25+chunkTime;}
    void interrupt(const char* why){
        used=samples=0;chunkTime=chunkDistance=errorTime=0;reason=why;
    }
    void invalidate(const char* why){
        speed=request=nanf32;acceptedSamples=0;form=0;interrupt(why);
    }
    void add(const Snapshot& s,double dt,double distance,double error,float raw){
        if(!(dt>=.005&&dt<=.125001&&distance>0&&std::isfinite(distance)&&
             std::isfinite(error)&&error<90&&raw>0&&std::isfinite(raw))){
            interrupt("invalidInterval");return;
        }
        if((valid()||samples)&&std::abs(raw-request)>.01f*request)
            invalidate("commandChanged");
        if(!samples)request=raw;
        ++samples;reason="collecting";
        double left=dt;
        while(left>1e-9){
            const double part=std::min(left,.25-chunkTime);
            chunkTime+=part;chunkDistance+=distance*part/dt;errorTime+=part*error;
            left-=part;
            if(chunkTime<.25-1e-9)break;
            blocks[used++]=chunkDistance/chunkTime;
            chunkTime=chunkDistance=0;
            if(used!=8)continue;
            auto sorted=blocks;
            std::sort(sorted.begin(),sorted.end());
            const double median=.5*(sorted[3]+sorted[4]);
            if(errorTime>10.)interrupt("headingError");
            else if(!(median>0&&std::isfinite(median))||sorted[0]<median*.9||sorted[7]>median*1.1)
                interrupt("unstableSpeed");
            else{
                speed=float(median);acceptedAt=s.time;form=s.form;acceptedSamples=samples;
                interrupt("none");
            }
            break;
        }
    }
};

struct Telemetry {
    Snapshot point{};
    SpeedHistory history{};
    ForwardBaseline reference{};
    RuntimeBaseline runtime{};
    MeasuredMotion motion{};
    double changed=0,origin=0,released=-1;
    float initialYaw=0,initialZ=0;
    uint64_t pointSegment=0,stableId=0;
    Dir current=None,previous=None,releaseDir=None;
    bool held=false,started=false,wasApplied=false;
    unsigned mask=0,mixed=0;
    double rolling[3]{nanf32,nanf32,nanf32};
    double stable=0;
    const char* excluded="initial";
    const char* restore="none";
    void invalidate(const char* why){
        reference.invalidate(why);mask=0;
        if(std::strcmp(why,"expired"))runtime.invalidate(why);
        if(!std::strcmp(why,"context")){history.clear();motion.reset();}
    }
    void input(const Snapshot& s,const Result& r){
        const Dir prior=current;
        if(!started||s.move.dir!=current){
            previous=current;changed=s.time;current=s.move.dir;started=true;
        }
        if(held&&!s.sprint&&wasApplied){
            released=s.time;releaseDir=prior;
            restore=current==None?"movementReleased":"checking";
        }
        if(released>=0){
            if(s.sprint||s.time-released>5){released=-1;restore="none";}
            else if(r.applied)restore=s.motion.tail()?"decelerating":"writeAfterRelease";
            else if(s.stop!=Stop::ok||current!=releaseDir||current==None){
                restore=current==None?"movementReleased":"interrupted";released=-1;
            }else if(r.seen)restore="writeStopped";
        }
        held=s.sprint;wasApplied=r.applied;
    }
    void sample(const Snapshot& s,const Result& r,uint64_t segment,bool ok,bool collect){
        const double dt=s.time-point.time;
        const bool ready=s.stop==Stop::ok&&s.camera==8&&s.ground==1&&s.external==Yield::none&&
                         !s.sneakEdge&&!s.jumpEdge&&s.graphDriven!=1&&s.player&&s.cell;
        const bool linked=pointSegment&&point.player==s.player&&point.cell==s.cell&&
            point.form==s.form&&point.weapon==s.weapon&&point.inCombat==s.inCombat&&
            point.camera==8&&s.camera==8&&point.stop==Stop::ok&&ready&&dt>=.005&&dt<=.125001;
        const double dx=double(s.pos.x)-point.pos.x,dy=double(s.pos.y)-point.pos.y;
        const double length=std::hypot(dx,dy);
        const bool same=pointSegment==segment;
        if(linked&&std::isfinite(length))history.push(dt,length,same?segment:0);
        else history.clear();
        mixed=0;
        for(unsigned i=0;i<3;++i){
            bool crosses=false;
            rolling[i]=history.average(i==0?.1:i==1?.25:.5,segment,crosses);
            if(crosses&&std::isfinite(rolling[i]))mixed|=1u<<i;
        }
        if(!collect)invalidate("disabled");
        else if(!ready||point.inCombat!=s.inCombat)invalidate("context");
        else if(reference.valid()&&s.time-reference.acceptedAt>60)invalidate("expired");
        if(linked)motion.add(dt,dx,dy,s.yaw);
        else motion.reset();
        if(collect&&ready)
            runtime.observe(point,s,r,same,ok,linked,dt,dx,dy,length);
        const bool straight=s.vanilla&&!r.applied&&current==F&&s.forward>=.95f&&
                            std::abs(s.right)<=.05f&&!(s.buttons&12);
        const char* reject=nullptr;
        if(!ready)reject="suspended";
        else if(!ok||!r.seen)reject="filter";
        else if(current==None||!s.run||s.move.magnitude<.95f)reject="notRunning";
        else if(!linked)reject="gap";
        else if(!same)reject="transition";
        else if(!(length>0&&std::isfinite(length)))reject="noDisplacement";
        else if(!(std::abs(wrap(s.yaw-initialYaw))<=pi/180))reject="cameraTurn";
        else if(!(std::abs(s.pos.z-initialZ)<=.25f))reject="heightChange";
        if(reject){
            origin=s.time;initialYaw=s.yaw;initialZ=s.pos.z;++stableId;
            stable=0;excluded=reject;
        }else{
            stable=std::max(0.,s.time-origin-.5);
            excluded=point.time-origin<.5-1e-8?"settling":"none";
        }
        if(collect){
            if(reject||!straight||std::strcmp(excluded,"none"))
                reference.interrupt(reject?reject:straight?"settling":"awaitForward");
            else if(!s.form&&s.weapon==3)reference.interrupt("unknownWeapon");
            else{
                const double err=std::abs(std::remainder(std::atan2(dx,dy)-point.move.angle,2.*pi))*180./pi;
                reference.add(s,dt,length,err,r.controllerSpeed);
            }
        }
        // Direction coverage is only a duration indicator, never a Level 6 pass.
        if(stable>=2&&current!=None&&(s.vanilla||r.applied)&&s.sprint)mask|=1u<<current;
        point=s;pointSegment=segment;
    }
};
}
