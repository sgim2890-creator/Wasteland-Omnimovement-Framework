#pragma once
#include "VisualTransition.h"

namespace wof::motion {
// Never amplify the base springs or their response times. This gain applies
// once to the additive rotation, before projection to the graph channels.
inline constexpr double showGain(int preset) noexcept {
    // ID 16 is appended, preserving every existing MCM ordinal.
    // Use the exact Custom 430% conversion, independent of saved slider values.
    if(preset==16)return 430.*.01;
    return preset>=5&&preset<=13?1.+.5*(preset-5):preset==14?5.:preset==15?3.5:1.;
}
inline constexpr double expandedLimit(int j) noexcept {
    return (j==2?3.5:j==3?6.:j==4?5.:j==8?2.5:1.8)*radian;
}
// E66 bounds are local arcs, never independent allowances on three axes.
inline constexpr double extremeLimit(int j) noexcept {
    return (j==2?8.5:j==3?13.:j==4?11.:j==8?4.:4.5)*radian;
}
inline constexpr double labLimit(int j,double factor) noexcept {
    return expandedLimit(j)+(extremeLimit(j)-expandedLimit(j))*std::clamp((factor-2.)/3.,0.,1.);
}
inline constexpr int labIndex(int i) noexcept {
    return i==2?0:i==3?1:i==4?2:i==8?3:i==6?4:i==7?5:-1;
}
inline constexpr int labJoints[]{2,3,4,8,6,7};
inline constexpr double profileGain(int preset,int idx) noexcept {
    constexpr double dynamicGain[]{3.,5.,4.5,1.5,4.,4.};
    constexpr double tacticalGain[]{2.5,3.5,3.,1.25,3.,3.};
    return idx<0||idx>=6?0.:preset==14?dynamicGain[idx]:preset==15?tacticalGain[idx]:showGain(preset);
}
struct PlayCycle {
    unsigned revision{},epoch{};
    int preset=5;
    bool active=false;
    double last=0,elapsed=0;
    bool step(unsigned rev,unsigned gen,double sim,int period,bool enabled,bool eligible) noexcept {
        const bool changed=active!=enabled||revision!=rev||epoch!=gen;
        const auto dt=sim-last;
        if(changed||!enabled){preset=5;elapsed=0;}
        last=sim;revision=rev;epoch=gen;active=enabled;
        if(!enabled||changed)return changed&&enabled;
        if(!eligible||!clockOK(dt))return false;
        elapsed+=dt;
        const auto span=std::clamp(period,10,60);
        if(elapsed<span)return false;
        elapsed-=span;
        preset=preset>=13?5:preset+2;
        return true;
    }
};
struct GainRamp {
    double value=1.,from=1.,goal=1.,age=0;
    bool initialized=false;
    double update(double target,double dt) noexcept {
        if(!std::isfinite(target)||target<0.||target>5.)target=1.;
        if(!initialized||!clockOK(dt)){
            initialized=true;
            age=0;
            return from=goal=value=target;
        }
        if(target!=goal){from=value;age=0;goal=target;}
        age=std::min(.14,age+dt);
        const double t=age/.14;
        return value=std::lerp(from,goal,t*t*(3.-2.*t));
    }
};
// Stationary diagnostic. The caller must verify the expanded graph and all
// six bindings, regardless of the active gameplay isolation selection.
struct ComparePulse {
    int mode=0,trial=0,step=0,joint=-1,axis=-1;
    double gain=1.,curve=0,progress=0;
    double relative[6]{1,1,1,1,1,1};
    double jointGain(int j)const noexcept{
        const int n=labIndex(j);
        return n<0?0.:gain*relative[n];
    }
    const char* label="none";
    const char* cue="";
    bool isolated()const noexcept{return mode==1||mode==2;}
    int trials()const noexcept{return mode==2?18:mode==1||mode==5?1:mode==0?3:5;}
    int steps()const noexcept{return isolated()?5:mode==3?6:12;}
    int slot()const noexcept{return (trial-1)*steps()+step-1;}
    static constexpr double duration(int kind,double scale) noexcept {
        return !(scale>=.5&&scale<=2.)?0.:
            (kind==0?51.9:kind==1?5.8:kind==2?104.4:kind==3?48.:kind==4?86.5:kind==5?17.3:0.)*scale;
    }
    static double smooth(double u) noexcept {
        const auto t=std::clamp(u,0.,1.);
        return t*t*t*(10.+t*(-15.+6.*t));
    }
    static double wave(double t) noexcept {
        return smooth(std::min(t,.93-t)/.26);
    }
    static ComparePulse at(double elapsed,int kind,int pick,int coordinate,double scale,double current=1.) noexcept {
        ComparePulse p{};
        if(!(elapsed>=0&&elapsed<duration(kind,scale)))return p;
        const double time=elapsed/scale;
        p.mode=kind;
        const double period=p.isolated()?5.8:kind==3?9.6:17.3;
        p.trial=std::min(p.trials(),int((time+1.e-9)/period)+1);
        const double local=std::max(0.,time-period*(p.trial-1));
        constexpr double groupEnd[]{1.5,3.,3.8,5.3,6.8,8.3,9.8,11.3,12.8,14.3,16.3,17.3};
        constexpr double axisEnd[]{1.,2.5,3.3,4.8,5.8};
        constexpr double quickEnd[]{1.6,3.2,4.8,6.4,8.,9.6};
        const double* end=p.isolated()?axisEnd:kind==3?quickEnd:groupEnd;
        int k=0;
        while(k<p.steps()-1&&local+1.e-9>=end[k])++k;
        p.step=k+1;
        const double start=k?end[k-1]:0.;
        p.progress=std::clamp((local-start)/(end[k]-start),0.,1.);
        if(p.isolated()){
            if(kind==1&&(pick<1||pick>6||coordinate<0||coordinate>2))return {};
            constexpr int sequence[]{2,3,4,8,6,7};
            p.joint=sequence[kind==1?pick-1:(p.trial-1)/3];
            p.axis=kind==1?coordinate:(p.trial-1)%3;
            constexpr const char* proofNames[]{"baseline","positive","return","negative","restored"};
            constexpr const char* cues[]{"BASELINE","POSITIVE","RETURN","NEGATIVE","RESTORED"};
            p.label=proofNames[k];p.cue=cues[k];
            if(k==1||k==3)p.curve=wave(p.progress)*(k==1?1.:-1.);
        }else if(kind==3){
            constexpr const char* proofNames[]{"baseline","front","left","right","twistLeft","restored"};
            constexpr const char* cues[]{"BASELINE","FORWARD LEAN","LEFT LEAN","RIGHT LEAN","TWIST LEFT","RESTORED"};
            p.label=proofNames[k];p.cue=cues[k];p.gain=p.trial;
            if(k>0&&k<5)p.curve=wave(p.progress);
        }else{
            constexpr const char* proofNames[]{"baseline","front","return","left","right","twistLeft",
                "twistRight","leftCollar","rightCollar","neck","phase","restored"};
            constexpr const char* cues[]{"BASELINE","FORWARD LEAN","RETURN","LEFT LEAN","RIGHT LEAN",
                "TWIST LEFT","TWIST RIGHT","LEFT SHOULDER","RIGHT SHOULDER","NECK","PELVIS / SPINE","RESTORED"};
            p.label=proofNames[k];p.cue=cues[k];
            p.gain=kind==4?p.trial:kind==5?current:1.+.5*(p.trial-1);
            if(!(p.gain>=1.&&p.gain<=5.))return {};
            if(k!=0&&k!=2&&k!=11)p.curve=wave(p.progress);
        }
        return p;
    }
    // Delta expressed in actor space for the group test, local for isolation.
    V target(int j,double baseLimit,double strength)const noexcept {
        if(!trial||!(baseLimit>=1.&&baseLimit<=5.451&&strength>=.25&&strength<=1.))return {};
        const double scale=strength*jointGain(j)*radian;
        if(isolated()){
            if(j!=joint)return {};
            const double size=std::min(baseLimit,j==8?1.20:j==6||j==7?1.35:2.)*scale*curve;
            return axis==0?V{size,0,0}:axis==1?V{0,size,0}:V{0,0,size};
        }
        const int pose=mode==3&&step>=3?step+1:step;
        if(pose==8||pose==9||pose==10){
            if(step==8&&j==6)return {0,.88*scale*curve,0};
            if(step==9&&j==7)return {0,-.88*scale*curve,0};
            if(step==10&&j==8)return {1.1*scale*curve,0,0};
            return {};
        }
        if(!curve)return {};
        const double amount=std::min(baseLimit,pose==2?5.40:pose<=5?5.2:pose==11?4.7:5.);
        const V basis=pose==2||pose==11?V{-1.,0,0}:pose<=5?V{0,pose==4?-1.:1.,0}:V{0,0,pose==6?1.:-1.};
        // Pelvis and Spine1 are siblings. Only the two spine arcs add.
        const double share=j==2?std::min(1.69,amount*.32):j==3?.55*amount:
            j==4?.45*amount:j==8?-std::min(1.20,.23*amount):0.;
        double phase=curve;
        if(step==11){
            // 0/30/60/85 ms relative lags, entirely inside this 2 s step.
            const double shift=j==2?0:j==3?.015:j==4?.03:.0425;
            phase=wave((progress-shift)/.95);
        }
        return basis*(share*phase*scale);
    }
    unsigned expected()const noexcept {
        if(!trial||step==1||(step==3&&mode!=3)||step==steps())return 0;
        if(isolated())return 1u<<joint;
        unsigned mask=step==8?1u<<6:step==9?1u<<7:step==10?1u<<8:
            (1u<<2)|(1u<<3)|(1u<<4)|(1u<<8);
        if(mode==5)for(int j:labJoints)if(!jointGain(j))mask&=~(1u<<j);
        return mask;
    }
};
// Require consumption in the middle of every step, including neutral holds.
// Counts apply to the sent pulse, never a pulse calculated after a receipt.
struct ProofCoverage {
    unsigned char n[90]{};
    int verified=0;
    ComparePulse sent{};
    void accept(unsigned mask,double signedAxis=0.) noexcept {
        int id=sent.slot();
        if(!sent.trial||id<0||id>=90||sent.progress<.33||sent.progress>.63||
           mask!=sent.expected()||(sent.isolated()&&mask&&!(sent.curve*signedAxis>.02)))return;
        if(n[id]<3&&++n[id]==3)++verified;
    }
    bool complete(int mode)const noexcept{
        ComparePulse shape{};shape.mode=mode;
        return mode>=0&&mode<=5&&verified==shape.steps()*shape.trials();
    }
};
}
