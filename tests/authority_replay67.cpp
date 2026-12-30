// Companion to replay_authority67.py. Evaluate the real manager on *recorded*
// successful candidate decisions. No re-simulation of unobserved game frames.
#include "Ownership/MovementDriver.h"
#include <iostream>
#include <string>

using namespace wof;
namespace ow=wof::ownership;

static unsigned pid=0;
static uint64_t frame=0;
static unsigned sessions=0,starts=0,writes=0,charges=0,dispatches=0,inputs=0;
static double worst=0;
#define CHECK(expr) do { if(!(expr)){ \
    std::cerr<<"PID "<<pid<<" F"<<frame<<" line "<<__LINE__<<" failed "<<#expr<<'\n'; \
    return false; } } while(0)

static bool replay(unsigned count){
    Settings cfg;
    cfg.enabled=cfg.speed.enabled=true;
    cfg.backOnly=false;
    cfg.mode=Backend::E2;
    cfg.forwardMode=ForwardMode::FullWOFForward;
    cfg.ownershipMode=3; // Managed Full
    ow::Driver d;
    Snapshot old{};
    Result last{};
    ow::Token sprint{},slide{};
    unsigned payments=0,attempted=0;
    for(unsigned index=0;index<count;++index){
        Snapshot s{};
        Result r{};
        auto& x=s.slide;
        auto& e=r.evidence;
        double movementMs=0;
        float debit=0,world=0,input=0,speed=0,angle=0;
        bool candidate=false;
        std::string state,guard;
        unsigned actor=0,rig=0,cell=0;
        CHECK(std::cin>>s.frame>>s.time>>s.gameDt>>s.dt>>s.revision>>s.e4.token.generation
            >>actor>>rig>>cell>>s.camera>>s.ground>>s.pos.x>>s.pos.y>>s.pos.z>>s.actor>>s.yaw
            >>s.buttons>>s.gun>>s.secondaryHeld>>s.vanilla>>s.toggled>>s.e4.driven
            >>s.e4.graphAvailable>>s.e4.sprinting>>s.e4.sync>>s.sector.session>>s.speed.native
            >>e.index>>e.update>>e.earlyCalls>>e.calls>>movementMs
            >>input>>speed>>angle>>guard>>state>>x.id>>x.mask>>x.authorized>>candidate);
        frame=s.frame;
        // Only identifier *equality* is tested. The source reports aliases,
        // never live addresses. Root + loaded handles are conditional on
        // verified binding continuity, not individually captured in E6.6a.
        s.player=actor;s.clock.manager=rig;s.cell=cell;
        s.clock.root=rig;s.clock.loaded=actor;
        s.guard=guard.c_str();
        s.e4.mode=AnimationMode::OwnedSprintDirectional;
        s.stop=Stop::ok;
        s.graphDriven=-1; // avoid manufacturing a legacy inactive result
        CHECK(!externalAnimation(s));
        r.seen=true;
        e.movementDt=float(movementMs*.001);
        const bool sliding=index!=0;
        if(sliding){
            CHECK(std::cin>>x.reserve>>x.dispatch>>x.off>>x.cleanupID>>debit>>world);
            x.state=state.c_str();
            x.mode="WOFControlled";x.lower=true;
            x.world=world*pi/180.f;
            CHECK(x.id&&x.reserve);
        }else{
            CHECK(!x.id&&candidate);
            s.speed.state=Pace::Sprint;
            s.speed.active=s.speed.ready=s.speed.permitted=true; // successful sprint receipt
        }
        d.begin(s,old,last,cfg,index&&old.player==s.player);
        CHECK(!d.reversal);
        if(std::isfinite(d.travel.angle))worst=std::max(worst,double(d.travel.angle));
        if(debit>0){
            CHECK(d.payment(true,s,old));
            CHECK(!d.manager.CanWrite(d.ticket,ow::AP,d.context));
            ++payments;
        }
        d.plan(s);
        CHECK(d.ticket&&d.manager.GetOwner(ow::Horizontal)==d.ticket);
        if(!index){
            CHECK(d.receipt.action==ow::Action::Sprint);
            sprint=d.ticket;
        }else{
            CHECK(d.receipt.action==ow::Action::Slide&&d.receipt.session==x.id);
            if(index==1){
                CHECK(d.ticket!=sprint&&!d.manager.Validate(sprint,d.context));
                CHECK(d.manager.stats().transfers==1);
                slide=d.ticket;
            }
            CHECK(d.ticket==slide&&d.manager.GetOwner(ow::Direction)==slide);
            CHECK(d.manager.GetOwner(ow::Lower)==slide&&d.manager.GetOwner(ow::AP)==slide);
            if(x.dispatch){CHECK(d.lower(s));++dispatches;}
        }
        // The previous CSV stored the outgoing local angle in incomingX/Y.
        // Unknown input angle is irrelevant at the final commit gate.
        CHECK(d.decide(s,r,sliding,candidate,candidate,input,nanf32,speed,angle,nullptr)==candidate);
        if(candidate){
            CHECK(d.receipt.allow==1&&d.receipt.write&&d.receipt.lastWrite==s.frame);
            CHECK(!d.manager.CanWrite(d.ticket,ow::Horizontal,d.context));
            if(sliding){x.write=true;++attempted;}
            else ++starts;
        }else{
            CHECK(d.receipt.allow==0&&!d.receipt.write);
        }
        // Names in the parsed line are non-owning. The next begin only
        // consumes numeric history, never the prior row's string storage.
        s.guard="none";x.state="historical";
        old=s;last=r;
        ++inputs;
    }
    CHECK(attempted&&payments==1);
    writes+=attempted;
    charges+=payments;
    ++sessions;
    return true;
}

int main(){
    unsigned count;
    while(std::cin>>pid>>count){
        if(count<2||!replay(count))return 1;
    }
    if(!std::cin.eof()||!sessions)return 2;
    std::cout<<"ManagedFull conditional capture: sessions="<<sessions<<" inputs="<<inputs
        <<" sprint="<<starts<<" writes="<<writes<<" debit="<<charges
        <<" dispatch="<<dispatches<<" worstXY="<<worst<<"deg\n";
    return 0;
}
