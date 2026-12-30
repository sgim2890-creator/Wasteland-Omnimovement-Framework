#pragma once
#include "Core.h"
#include <array>

namespace wof {
// Observational only. Unknowns stay NaN. Neither collector supplies movement
// commands or certifies terrain, collision, equipment equivalence or Level 6.
struct RuntimeBaseline {
    struct Window { double value=0,end=0; };
    std::array<Window,12> windows{};
    unsigned used=0,count=0;
    double speed=nanf32,duration=0,acceptedAt=nanf32,slope=nanf32,yawRate=nanf32;
    const char* confidence="unavailable";
    const char* reason="awaitForward";
    double elapsed=0,first=0,second=0,height=0,yawTravel=0,errorTime=0;
    double warmup=0;
    float command=nanf32;
    bool valid()const{return speed>0&&std::isfinite(speed);}
    void clearBlock(){
        elapsed=first=second=height=yawTravel=errorTime=0;
    }
    void interrupt(const char* why){
        clearBlock();warmup=0;reason=why;slope=yawRate=nanf32;
    }
    void invalidate(const char* why){
        *this={};reason=why;
    }
    void summarize(){
        std::array<double,12> ordered{};
        for(unsigned i=0;i<used;++i)ordered[i]=windows[i].value;
        std::sort(ordered.begin(),ordered.begin()+used);
        const double middle=.5*(ordered[used/2]+ordered[(used-1)/2]);
        unsigned firstValid=0,lastValid=used;
        while(firstValid<used&&ordered[firstValid]<.9*middle)++firstValid;
        while(lastValid>firstValid&&ordered[lastValid-1]>1.1*middle)--lastValid;
        count=lastValid-firstValid;
        duration=count*.25;
        speed=acceptedAt=nanf32;confidence="unavailable";
        if(count<5||count*5<used*4)return;
        speed=.5*(ordered[firstValid+count/2]+ordered[firstValid+(count-1)/2]);
        confidence=count>=8?"high":"moderate";
        for(unsigned i=0;i<used;++i)
            if(windows[i].value>=.9*middle&&windows[i].value<=1.1*middle)
                acceptedAt=windows[i].end;
    }
    // Up to the last twelve disjoint 250ms windows, all at most 20s old.
    void age(double now){
        unsigned expired=0;
        while(expired<used&&now-windows[expired].end>20)++expired;
        if(!expired)return;
        for(unsigned i=expired;i<used;++i)windows[i-expired]=windows[i];
        used-=expired;
        if(used)summarize();
        else invalidate("expired");
    }
    void finish(double end){
        const double distance=first+second;
        slope=height/distance;
        yawRate=yawTravel*4;
        if(slope>.03)reason="slope";
        else if(yawRate>25)reason="cameraTurn";
        else if(errorTime*4>5)reason="headingError";
        else if(std::abs(first-second)>.12*distance)reason="speedChange";
        else{
            if(used==windows.size()){
                for(unsigned i=1;i<used;++i)windows[i-1]=windows[i];
                --used;
            }
            windows[used++]={distance*4,end};
            summarize();
            reason=count*5<used*4?"dispersion":valid()?"none":"collecting";
        }
        clearBlock();
    }
    void observe(const Snapshot& a,const Snapshot& b,const Result& r,bool same,
                 bool ok,bool linked,double dt,double dx,double dy,double distance){
        if(!std::isfinite(b.time)||dt<=0||dt>.125001||!std::isfinite(dt)||
           a.player!=b.player||a.cell!=b.cell||a.form!=b.form||a.weapon!=b.weapon||
           a.inCombat!=b.inCombat){
            invalidate("context");return;
        }
        age(b.time);
        if(!linked||!same){interrupt("transition");return;}
        if(!ok||!r.seen){interrupt("filter");return;}
        auto forward=[](const Snapshot& q){
            return q.move.dir==F&&q.vanilla&&q.run&&q.forward>=.95f&&
                   std::abs(q.right)<=.05f&&!(q.buttons&12);
        };
        if(!forward(a)||!forward(b)||r.applied){interrupt("awaitForward");return;}
        if(b.weapon==3&&!b.form){invalidate("unknownWeapon");return;}
        if(!(r.controllerSpeed>0&&std::isfinite(r.controllerSpeed))){
            interrupt("unknownCommand");return;
        }
        if(std::isfinite(command)&&std::abs(command-r.controllerSpeed)>.01f*command)
            invalidate("commandChanged");
        if(!std::isfinite(command))command=r.controllerSpeed;
        const double yaw=std::abs(wrap(b.yaw-a.yaw))*180./pi;
        const double dz=std::abs(double(b.pos.z)-a.pos.z);
        const double error=std::abs(std::remainder(std::atan2(dx,dy)-a.move.angle,2.*pi))*180./pi;
        if(!(distance>0&&std::isfinite(distance)&&std::isfinite(dz)&&
             std::isfinite(yaw)&&std::isfinite(error))){
            interrupt("invalidInterval");return;
        }
        if(warmup<.5-1e-8){warmup+=dt;reason="settling";return;}
        // Exclude isolated steps and flicks. A long gentle turn cannot discard
        // earlier good blocks and no samples are joined across a bad interval.
        if(dz>.1*distance||yaw>90*dt||error>30){
            clearBlock();reason=dz>.1*distance?"step":yaw>90*dt?"flick":"headingSpike";
            slope=dz/distance;yawRate=yaw/dt;return;
        }
        double left=dt;
        while(left>1e-9){
            const bool early=elapsed<.125;
            const double edge=early?.125:.25;
            const double part=std::min(left,edge-elapsed);
            (early?first:second)+=distance*part/dt;
            height+=dz*part/dt;yawTravel+=yaw*part/dt;errorTime+=error*part;
            elapsed+=part;left-=part;
            if(elapsed>=edge-1e-9){
                elapsed=edge;
                if(!early)finish(b.time-left);
            }
        }
    }
};

// Two adjacent 100ms averages, using displacement (not path length) for
// velocity so the derivative includes turns. Positive right is camera right.
struct MeasuredMotion {
    struct Piece {double dt=0,vx=0,vy=0;};
    std::array<Piece,42> history{};
    unsigned head=0,count=0;
    double speed=nanf32,acceleration=nanf32,forward=nanf32,right=nanf32;
    double turn=nanf32,ax=nanf32,ay=nanf32,dt=nanf32;
    const char* reason="initial";
    void clear(const char* why){
        speed=acceleration=forward=right=turn=ax=ay=dt=nanf32;
        reason=why;
    }
    void reset(){head=count=0;clear("gap");}
    void add(double elapsed,double dx,double dy,float cameraYaw){
        if(!(elapsed>=.005&&elapsed<=.125001&&std::isfinite(dx)&&std::isfinite(dy)&&
             std::isfinite(cameraYaw))){reset();return;}
        clear("warming");
        history[head]={elapsed,dx/elapsed,dy/elapsed};
        head=(head+1)%42;count=std::min(count+1,42u);
        double time=0,maxV=0,nextV=0,x[2]{},y[2]{};
        unsigned n=0;
        while(n<count&&time<.2-1e-8){
            const auto& p=history[(head+41-n++)%42];
            const double v2=p.vx*p.vx+p.vy*p.vy;
            if(v2>maxV){nextV=maxV;maxV=v2;}else nextV=std::max(nextV,v2);
            const double used=std::min(.2-time,p.dt);
            const double recent=std::clamp(.1-time,0.,used);
            x[0]+=p.vx*recent;y[0]+=p.vy*recent;
            x[1]+=p.vx*(used-recent);y[1]+=p.vy*(used-recent);
            time+=used;
        }
        if(time<.2-1e-8||n<3)return;
        // A single isolated impulse (including a teleport) cannot establish
        // a derivative. Suppress the estimate only; raw telemetry is untouched.
        if(maxV>9*nextV){reason="isolatedImpulse";return;}
        // A bad point immediately followed by a return can produce two
        // comparable, opposite spikes. Reject the derivative, not the raw XY.
        if(n>=4){
            const auto& a=history[(head+41)%42];
            const auto& b=history[(head+40)%42];
            const auto& c=history[(head+39)%42];
            if(std::min(std::hypot(a.vx,a.vy),std::hypot(b.vx,b.vy))>3*std::hypot(c.vx,c.vy)&&
               std::hypot(a.vx*a.dt+b.vx*b.dt,a.vy*a.dt+b.vy*b.dt)<.1*std::hypot(a.vx*a.dt,a.vy*a.dt)){
                reset();reason="returnImpulse";return;
            }
        }
        dt=.1;speed=std::hypot(x[0],y[0])/dt;
        ax=(x[0]-x[1])/(dt*dt);ay=(y[0]-y[1])/(dt*dt);
        acceleration=std::hypot(ax,ay);
        const auto f=axis(cameraYaw);
        forward=ax*f.x+ay*f.y;right=ax*f.y-ay*f.x;
        if(speed>1e-5&&std::hypot(x[1],y[1])>1e-6)
            turn=std::remainder(std::atan2(x[0],y[0])-std::atan2(x[1],y[1]),2.*pi)*180./pi;
        reason="none";
    }
};
}
