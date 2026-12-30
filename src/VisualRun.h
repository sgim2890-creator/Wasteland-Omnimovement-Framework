#pragma once
#include <cmath>
#include <cstdint>

namespace wof {
// An explicit request binds to one load generation. MCM can stay open for
// arbitrary wall time. Only verified, unpaused game ticks qualify for start.
struct VisualRun {
    enum class Event { none, waiting, start, cancel, complete, rearm, repeat };
    unsigned revision{},generation{},rig{},form{};
    std::uint64_t mass{};
    double requested{},started{},previous{},steady{},eligible{},lastWall{},waitTicks{};
    bool pending{},active{},qualified{};
    int iteration=1;
    const char* label="";
    const char* reason="idle";
    unsigned verified{};
    unsigned counts[7]{};
    void receipt(double elapsed,bool isolated,unsigned expected,unsigned consumed){
        if(!active||!expected||!(elapsed>=2&&elapsed<(isolated?10.:30.)))return;
        const int pulse=int((elapsed-2.)/4.);
        const double local=elapsed-2.-pulse*4.;
        if(local>=1&&local<2.6&&(consumed&expected)==expected&&++counts[pulse]>=3)
            verified|=1u<<pulse;
    }
    bool covered(bool single)const{return verified==(single?3u:127u);}
    Event reset(const char* why="reset"){
        const bool interrupted=pending||active;
        pending=active=qualified=false;
        steady=eligible=0;
        reason=why;
        return interrupted?Event::cancel:Event::none;
    }
    void keepPending(unsigned rev,unsigned epoch){
        if(pending&&generation==epoch&&revision!=rev){
            revision=rev;
            qualified=false;steady=0;
        }
    }
    Event update(unsigned rev,unsigned epoch,unsigned binding,unsigned weapon,std::uint64_t instance,
                 double wall,double sim,bool request,bool allowed,double duration,double triggered=-1.,
                 bool hotEdge=false,const char* blockReason="unsafe",int countdown=0,int repeats=1){
        const bool changed=rev!=revision;
        revision=rev;
        if(hotEdge&&(active||pending))return reset("hotkey");
        if(changed||hotEdge){
            const auto prior=reset("revision");
            generation=epoch;
            if(!hotEdge&&!request)return prior;
            pending=true;waitTicks=0;iteration=1;verified=0;for(auto& n:counts)n=0;
            requested=hotEdge||triggered<0?wall:triggered;
            if(!epoch||!std::isfinite(sim)||!std::isfinite(wall)||!std::isfinite(requested)||
               wall<requested)return reset("requestClock");
            lastWall=wall;previous=sim;label="";reason="pending";
            return Event::waiting;
        }
        if(!active&&!pending)return Event::none;
        if(epoch!=generation)return reset("load");
        if(!std::isfinite(sim)||!std::isfinite(wall)||wall<lastWall||sim<previous||
           !std::isfinite(duration)||duration<=0)return reset("clock");
        const bool same=rig==binding&&form==weapon&&mass==instance;
        const auto dt=sim-previous;
        const bool step=dt>0&&dt<=.12&&wall-lastWall<=.25;
        previous=sim;lastWall=wall;
        if(pending){
            if(countdown&&step){
                waitTicks+=dt;
                if(waitTicks>45.)return reset("preparationTimeout");
            }
            // A jump across menu time can never satisfy the settling window.
            // A transient unavailable pose before arming leaves the edge intact.
            if(!allowed||!binding){
                steady=0;
                if(qualified&&!countdown)return reset(binding?blockReason:"rigLost");
                const bool lost=qualified;
                qualified=false;
                if(countdown&&step){
                    eligible+=dt;
                    if(eligible>30.)return reset(binding?blockReason:"rigLost");
                }
                reason=blockReason;
                if(lost)return Event::rearm;
                return Event::none;
            }
            if(countdown&&qualified&&(!same||!step)){
                qualified=false;steady=0;
                reason=!step?"tickGap":rig!=binding?"rigChanged":"weaponChanged";
                return Event::rearm;
            }
            if(!qualified&&countdown)eligible=0;
            if(qualified&&(!same||!step))steady=0;
            if(qualified&&step){
                eligible+=dt;
                if(eligible>6.+countdown)return reset("unstable");
                if(same)steady+=dt;
            }
            qualified=true;rig=binding;form=weapon;mass=instance;reason="stabilizing";
            if(steady<(countdown?double(countdown):.65))return Event::none;
            pending=false;active=true;started=sim;reason="active";
            return Event::start;
        }
        if(!allowed)return reset(blockReason);
        if(!same)return reset(rig!=binding?"rigChanged":"weaponChanged");
        if(!step)return reset("tickGap");
        if(sim-started<duration)return Event::none;
        if(iteration<repeats&&iteration<5){
            started=sim;++iteration;reason="repeat";return Event::repeat;
        }
        reset("sequenceEnd");return Event::complete;
    }
};
struct BodyCompare {
    bool muted=false,down=false,proofDown=false;
    unsigned epoch{},revision{},proofEpoch{};
    bool update(unsigned gen,unsigned rev,bool press,bool allow,bool keepMute=false){
        const bool edge=epoch==gen&&revision==rev&&press&&!down&&allow;
        if(epoch!=gen||(revision!=rev&&!keepMute))muted=false;
        epoch=gen;revision=rev;down=press;
        if(edge)muted=!muted;
        return edge;
    }
    bool proofPress(unsigned gen,bool press,bool allow){
        const bool edge=gen&&gen==proofEpoch&&press&&!proofDown&&allow;
        proofEpoch=gen;proofDown=press;
        return edge;
    }
    static int key(int index){
        constexpr int keys[]{0,122,113,114,115}; // F11, F2, F3, F4
        return index>=1&&index<=4?keys[index]:0;
    }
    static int proofKey(int index){
        constexpr int keys[]{0,121,117,118,119}; // F10, F6, F7, F8
        return index>=1&&index<=4?keys[index]:0;
    }
    static int optionKey(int index){
        constexpr int keys[]{0,119,117,113,114,115}; // F8, F6, F2, F3, F4
        return index>=1&&index<=5?keys[index]:0;
    }
    static constexpr int nextPreset(int current){
        return current==5?6:current==6?7:5;
    }
};
struct MotionButton {
    unsigned epoch{};
    int vk{};
    bool down=false;
    bool edge(unsigned load,int key,bool pressed) noexcept{
        const bool rise=key&&epoch==load&&vk==key&&!down&&pressed;
        epoch=load;vk=key;down=pressed;
        return rise;
    }
};
}
