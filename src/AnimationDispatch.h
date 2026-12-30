#pragma once
#include "Animation.h"
namespace wof {
// One slot protected by the frame mutex. Calls run outside that mutex.
// No delayed job dereferences a stored address.
struct AnimationMail {
    enum class State { empty, queued, running, completed };
    State state=State::empty;
    U epoch=0, form=0, inputThread=0;
    uint64_t ticket=0;
    P player=0, cell=0, manager=0;
    double since=0;
    bool enter=false, revoked=false;
    Integration result{};
    void post(const Snapshot& s,P id,bool start,U generation,U tid){
        *this={};state=State::queued;
        ticket=s.frame;epoch=generation;since=s.time;inputThread=tid;
        player=s.player;cell=s.cell;form=s.form;manager=id;enter=start;
        result=s.e4;
    }
    bool matches(U generation,uint64_t id)const{
        return state!=State::empty&&epoch==generation&&ticket==id;
    }
    const char* check(const Snapshot& s,P id,double t)const{
        if(revoked)return "revoked";
        if(!std::isfinite(t-since)||t<since||t-since>.12)return "queueExpired";
        const auto& token=result.token;
        if(!s.frame||s.frame<ticket||s.player!=player||s.cell!=cell||s.form!=form||
           s.weapon!=3||s.camera!=8||!id||id!=manager||!token.id||token.generation!=epoch||
           token.id!=s.e4.token.id||s.e4.token.generation!=epoch)return "queueContext";
        if(enter){
            if(s.unifiedGraph||!startEligible(s)||!token.startRequest||token.id!=ticket||
               token.actorBefore!=0||token.graphBefore!=0)return "queueIntent";
            if(result.retries&&(!(t<result.retryDeadline)||s.frame!=ticket||
               s.move.dir!=F||!s.sector.session||s.sector.session!=token.intentSession||
               s.pose.graph==48||s.pose.blockNative||s.sector.virtualPose||
               !s.speed.active||!s.speed.permitted||!s.speed.virtualRun||s.motion.tail()))
                return "retryContext";
        }else{
            if((Animation::hold(s)&&std::strcmp(token.reason,"actorNotObserved"))||
               (token.recover&&s.sprint&&(s.buttons&15)&&s.move.dir!=None&&s.stop==Stop::ok&&
                !Animation::sameDirectionalHandoff(s,token)))
                return "renewedInput";
            if(!token.watchArmed||s.pose.graph==48||s.pose.held||!stopEligible(s,token))
                return "queueStopUnsafe";
        }
        return nullptr;
    }
    void watch(Snapshot& s,P id,bool lastWrite,Animation& bridge,const Snapshot* prior=nullptr){
        // Carry only the confirmed obligation. check() still revokes the old
        // cell's queued job and the next tick must validate a new request.
        if(prior&&!enter)bridge.followCell(s,*prior,id);
        bridge.observeQueued(s);
        auto& a=s.e4;
        a.token=bridge.token;a.token.previous=bridge.previous;
        a.token.startRequest=a.token.stopRequest=a.token.recover=a.token.confirmed=false;
        const char* reason=check(s,id,s.time);
        if(reason||(enter&&!lastWrite)){
            revoked=true;
            if(state==State::queued){
                result.queueAgeMs=float(1000*(s.time-since));
                refuse(reason?reason:"writeLost",false);
            }
        }
        a.stage=a.token.lifecycle=revoked?"TaskCancelled":enter?"StartRequested":"StopRequested";
        a.queueFrame=ticket;
        if(revoked)a.cancel="interveningInput";
        else if(enter)a.desired="ForwardSprint";
        else a.owner=externalAnimation(s)?"External":"WOF";
    }
    void refuse(const char* why,bool retry){
        result.gateReason=result.cancel=why;result.failed|=1;result.checked|=1;
        result.transient=retry;state=State::completed;
    }
    bool claim(const Snapshot& s,P id,U generation,U tid,U mainThread,double t,bool denied,
               bool currentWrite=false){
        if(state!=State::queued||generation!=epoch||!mainThread||mainThread!=tid)return false;
        result.thread=inputThread;result.taskThread=tid;result.dispatchFrame=s.frame;
        result.queueAgeMs=float(1000*(t-since));
        if(auto why=check(s,id,t)){refuse(why,false);return false;}
        if(enter&&(denied||(result.retries&&!currentWrite))){refuse("NoCurrentWrite",true);return false;}
        state=State::running;
        return true;
    }
    // Attach a receipt to the latest published sample, without overwriting
    // AP, combat, camera or motion observations with the queued snapshot.
    bool collect(Snapshot& prior,Animation& bridge,const Result* write=nullptr){
        if(state!=State::completed)return false;
        auto& a=prior.e4;
        const auto& x=result;
        a.queueFrame=ticket;a.dispatchFrame=x.dispatchFrame;a.queueAgeMs=x.queueAgeMs;
        a.thread=inputThread;a.taskThread=x.taskThread;a.phase=enter?"taskEntry":"taskExit";
        a.checked=x.checked;a.failed=x.failed;a.transient=x.transient;a.gateLine=x.gateLine;
        a.gateReason=x.gateReason;a.route=x.route;a.cancel=x.cancel;a.queued=true;
        a.attemptNo=x.attemptNo;a.retries=x.retries;a.ageMs=x.ageMs;
        if(enter&&!x.enter&&!std::strcmp(x.gateReason,"NoCurrentWrite")){
            a.noCurrentWriteReason=!write||!write->seen?"notObserved":write->speedSkip;
            // Never renew a non-speed dispatch failure or an external handoff.
            if(!prior.speed.active||!prior.speed.permitted||!prior.speed.virtualRun||
               prior.motion.tail()||!startEligible(prior)||!write||write->applied||write->unifiedWrite)
                a.transient=false;
        }
        a.attempt=enter;
        a.enter=x.enter;a.entered=x.entered;a.exit=x.exit;a.exited=x.exited;
        const auto previous=a.token.previous;
        const bool startEdge=a.token.startRequest,stopEdge=a.token.stopRequest,recover=a.token.recover;
        a.token=x.token;
        bridge.receipt(a,enter,x.enter?x.token.start*.001:prior.time,revoked);
        a.token.previous=previous;a.token.startRequest=startEdge;
        a.token.stopRequest=stopEdge;a.token.recover=recover;
        bridge.previous=a.token.owner;
        *this={};
        return true;
    }
};
}
