#pragma once
#include "Core.h"
#include "MotionMath.h"

namespace wof {
// The private hkbLayer has a short native fade and a REAL gain. Both run
// concurrently. The curve describes the desired contribution of the whole
// masked pose. The engine's actual post-blend weight is not a readable REAL.
struct SlideEntry {
    static float unit(float t){return std::clamp(t,0.f,1.f);}
    static const char* label(int curve){
        switch(curve){
        case 0:return "Linear";
        case 1:return "SmoothStep";
        case 2:return "SmootherStep";
        default:return "Native";
        }
    }
    static void configure(SlideSample& x,const SlideOptions& opt){
        if(!x.lower||!x.id)return;
        x.inertial=opt.inertial&&opt.smoothEntry&&opt.entryCurve==2;
        x.halfMs=opt.halfMs;
        x.refinement=opt.refinement;
        x.entryMs=std::clamp(opt.entryMs,100,500);
        // Physics and graph share the same plan (including inherited speed).
        x.totalMs=x.plannedMs>0?x.plannedMs:opt.spanMs(x.tacticalSlide);
        x.exitMs=std::clamp(opt.exitMs,100,600);
        x.glideMs=x.totalMs-x.entryMs-x.exitMs;
        // The installed once-only clip contains 96 samples at 60 Hz.
        // Fit it to this mask lifetime, never change the weapon or actor.
        x.clipRate=(95000.f/60.f)/float(x.totalMs);
        x.timer=x.totalMs*.001f+.085f;
        if(x.mask==1){
            const float ms=1000*x.elapsed;
            x.rising=ms>=x.totalMs-x.exitMs;
            x.poseStage=x.rising?"Exit":ms<x.entryMs?"Entry":"Glide";
            if(x.rising)x.riseTarget=rise(x,unit((ms-x.totalMs+x.exitMs)/x.exitMs));
        }
        x.anticipationMs=opt.smoothEntry?std::clamp(opt.anticipationMs,0,std::min(100,x.entryMs/2)):0;
        x.entryCurve=opt.smoothEntry?std::clamp(opt.entryCurve,0,2):-1;
        // Set the layer fade before its ON. Never postpone the event.
        x.entryFade=opt.smoothEntry?float(x.entryMs)*.0007f:.12f;
    }
    static float smoother(float t){
        // Symmetric evaluation avoids cancellation near the last sample.
        const float u=std::min(t,1.f-t);
        const float v=u*u*u*(10+u*(-15+6*u));
        return t>.5f?1-v:v;
    }
    static float rise(const SlideSample& x,float t){
        if(x.inertial)return float(motion::envelope(t,x.exitMs*.001,x.halfMs*.00135,x.halfMs*.00075,x.refinement,true));
        // E5f A/B option. Same total duration and release protection.
        constexpr float cue=.375f;
        constexpr float warp=(cue-.3266f)/(cue*(1-cue)*(1-cue));
        return smoother(t-warp*t*(1-t)*(1-t));
    }
    static float target(const SlideSample& x,float ms){
        const float t=unit(ms/std::max(1,x.entryMs));
        if(x.entryCurve<0)return t;
        // Cubic time warp reduces the starting slope, joins the unwarped
        // clock with unit slope and remains monotone for a <= 1/2.
        const float a=float(x.anticipationMs)/std::max(1,x.entryMs);
        const float u=t-a*t*(1-t)*(1-t);
        if(x.entryCurve==1)return unit(u*u*(3-2*u));
        if(x.inertial)return float(motion::envelope(t,x.entryMs*.001,x.halfMs*.001*(.65+1.4*a),x.halfMs*.00085,x.refinement,false));
        if(x.entryCurve==2)return smoother(u);
        return unit(u);
    }
    static float gain(const SlideSample& x,float ms){
        if(x.entryCurve<0||ms>=x.entryMs)return 1;
        // Divide out the nominal native fade, rather than starting a second
        // ramp after it. Keep a small nonzero contribution during evaluation.
        const float native=unit(ms/std::max(1.f,1000*x.entryFade));
        return std::clamp(target(x,ms)/std::max(.0001f,native),.06f,1.f);
    }
    static void plan(Snapshot& s,const Snapshot& old,bool same,const SlideOptions& opt){
        auto& x=s.slide;
        configure(x,opt);
        if(!x.lower||!x.reserve||!x.id||!same||s.revision!=old.revision)return;
        if(x.mask==0&&x.dispatch&&!x.off){
            // Seed before ON. The first evaluated pose can precede our mask
            // receipt, so sending unity then lowering it can cause a rebound.
            x.entryCommand=gain(x,1.f);
            return;
        }
        const auto& prev=old.slide;
        if(!prev.entryArmed||prev.id!=x.id||!prev.lower||!prev.reserve||prev.off||
           s.frame!=old.frame+1||!s.clock.manager||s.clock.manager!=old.clock.manager||
           !s.clock.root||s.clock.root!=old.clock.root||
           externalAnimation(s)||s.ground!=1||s.camera!=8||x.watchdog||x.off||
           s.vanilla||s.e4.driven!=0||s.e4.sprinting!=0||s.e4.sync!=0)return;
        if(x.mask==0){
            x.entryArmed=prev.mask==0&&!std::strcmp(x.state,"Entering");
            return;
        }
        if(x.mask!=1||std::strcmp(x.animation,"WOFLower")||
           (std::strcmp(x.state,"Sliding")&&std::strcmp(x.state,"Braking")))return;
        // Controller clock starts at the private marker. It accumulates
        // only validated simulation steps, including when a pump was skipped.
        if(!(x.elapsed>=0&&1000*x.elapsed<=x.totalMs+1))return;
        x.entryClockMs=1000*x.elapsed;
        x.entryArmed=true;
        x.entryTarget=target(x,x.entryClockMs);
        if(!(s.gameDt>0&&s.gameDt<=.166f))return;
        const float next=x.entryClockMs+std::min(1000*s.gameDt,16.f);
        if(x.rising){
            // Blend towards the LIVE underlying locomotion/weapon tree
            // before OFF, retaining a small nonzero gain for the marker.
            const float u=unit((next-x.totalMs+x.exitMs)/x.exitMs);
            x.entryCommand=1.f-.99f*rise(x,u);
            return;
        }
        if(x.entryCurve<0)return;
        // A main-loop submission affects the following graph evaluation.
        // Use a bounded one-step lookahead, not wall time or a frame counter.
        x.entryDone=prev.entryDone;
        if(x.entryDone)return;
        // Continue trying to restore unity after a temporary weapon guard,
        // only on the same active, owned layer. Never replay ON.
        x.entryCommand=gain(x,next);
    }
};
}
