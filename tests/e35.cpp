#include "Inertia.h"
#include <cstdio>
#include <filesystem>
using namespace wof;
#define CHECK(v) do {if(!(v)){std::printf("E3.5 failure L%d %s\n",__LINE__,#v);return 1;}}while(0)
namespace {
Snapshot input(Dir dir,double t,bool held=true){
    Snapshot s;
    s.time=t;s.yaw=s.actor=0;s.player=1;s.cell=2;s.form=3;s.weapon=3;s.gun=5;
    s.sprint=held;s.run=true;s.camera=8;s.ground=1;s.ap=30;s.stop=Stop::ok;
    s.right=float((dir==FR||dir==R||dir==BR)-(dir==FL||dir==L||dir==BL));
    s.forward=float((dir==FL||dir==F||dir==FR)-(dir==BL||dir==B||dir==BR));
    s.buttons=(s.forward>0?1:0)|(s.forward<0?2:0)|(s.right<0?4:0)|(s.right>0?8:0)|(held?16:0);
    s.move=resolve(s.right,s.forward,0);
    return s;
}
struct Run {
    Settings cfg;
    Inertia inertia;
    Controller controller;
    Snapshot prior=input(None,0,false);
    Result last;
    float speed=0,local=0;
    explicit Run(ForwardMode mode){cfg.mode=Backend::E2;cfg.forwardMode=mode;}
    bool step(Snapshot s,float raw=320,float original=320){
        s.frame=prior.frame+1;s.forwardMode=cfg.forwardMode;
        inertia.update(s,prior,last,true,cfg);
        auto d=controller.update(s,cfg,false);
        Result r;
        speed=original;local=s.move.angle;
        observeE2Request(s,d,r,raw,cfg);
        adjust(s,d,r,speed,local,Backend::E2);
        const auto once=speed;
        adjust(s,d,r,speed,local,Backend::E2);
        prior=s;last=r;
        if(once!=speed||local!=s.move.angle)std::abort();
        return r.applied;
    }
};
}
int main(){
    using enum ForwardMode;
    auto s=input(F,.1);s.buttons|=32;s.toggled=true;s.forwardMode=FullWOFForward;
    CHECK(newForwardRequest(s,1,true));
    CHECK(!newForwardRequest(s,0,true)&&!newForwardRequest(s,1,false)&&!newForwardRequest(s,9,true));
    for(int i=0;i<15;++i){
        auto bad=s;
        switch(i){
            case 0:bad.camera=0;break;case 1:bad.stop=Stop::menu;break;
            case 2:bad.ap=0;break;case 3:bad.vanilla=true;break;case 4:bad.toggled=false;break;
            case 5:bad.graphDriven=1;break;case 6:bad.external=Yield::traversal;break;
            case 7:bad.buttons|=256;break;case 8:bad.buttons&=~32u;break;
            case 9:bad.forwardMode=UnifiedHybrid;break;case 10:bad.jumpEdge=true;break;
            case 11:bad.stop=Stop::combat;break;case 12:bad.move.dir=B;break;
            case 13:bad.stop=Stop::loading;break;case 14:bad.sneakEdge=true;break;
        }
        CHECK(!newForwardRequest(bad,1,true));
    }
    // 0.2.5 Full, frames 372->373. Same clean F, request clear then
    // pending, actor not sprinting. The old trace cannot tell dispatch order.
    auto prev=input(F,.08,false);prev.forwardMode=FullWOFForward;
    prev.frame=372;s.frame=373;
    for(bool wrapped:{false,true})for(int before:{0,1}){
        PressCheck pre{1,before,wrapped?"wrappedEntry":"stockEntry",wrapped};
        CHECK(!pressBlock(s,prev,pre,true,true));
        CHECK(pressBlock(s,prev,pre,false,true));
        if(!wrapped&&!before)continue;
        CHECK(pressBlock(s,prev,pre,true,false));
        for(int key=0;key<21;++key){
            auto oldRun=prev;auto press=s;
            switch(key){
                case 0:oldRun.frame--;break;
                case 1:oldRun.time=0;break;
                case 2:oldRun.player=0;break;
                case 3:oldRun.ap=0;break;
                case 4:oldRun.cell++;break;
                case 5:oldRun.form++;break;
                case 6:oldRun.weapon=0;break;
                case 7:oldRun.camera=0;break;
                case 8:oldRun.stop=Stop::menu;break;
                case 9:oldRun.toggled=true;break;
                case 10:oldRun.sprint=true;break;
                case 11:oldRun.vanilla=true;break;
                case 12:oldRun.external=Yield::slide;break;
                case 13:oldRun.ground=0;break;
                case 14:oldRun.move.dir=FR;break;
                case 15:oldRun.graphDriven=1;break;
                case 16:oldRun.buttons|=256;break;
                case 17:press.vanilla=true;break;
                case 18:press.toggled=false;break;
                case 19:press.ap=nanf32;break;
                case 20:press.stop=Stop::external;press.guard="inWater";break;
            }
            CHECK(pressBlock(press,oldRun,pre,true,true));
        }
    }
    CHECK(pressBlock(s,prev,{},true,true));
    std::puts("E3.5 Full: both dispatch orders, protected and stale edges checked");
    // Live 0.2.6 frame 708 and mirrored input. This changes admission
    // only; all other protections, including the 50 ms and stance guards, stay.
    PressCheck wrappedEdge{1,0,"wrappedEntry",true};
    // E4.1d 54 -> 55, 1219.33 ms gap. Fixture addresses deliberately
    // differ from the stale sample. Only this dispatch may own its edge.
    {
        auto stale=input(F,1,false);stale.frame=54;stale.forwardMode=FullWOFForward;
        stale.player=41;stale.cell=51;stale.form=61;stale.stop=Stop::loading;
        auto before=input(F,2.21933);before.forwardMode=FullWOFForward;
        before.buttons=49;before.actions=(5u<<14)|6u;
        before.e4.graphAvailable=1;before.e4.weaponType=9;
        before.e4.driven=before.e4.camera=before.e4.sprinting=before.e4.sync=0;
        CHECK(freshRun(before,Stop::ok));
        auto post=before;post.frame=55;post.stop=Stop::cell;post.toggled=true;
        auto edge=wrappedEdge;
        edge.freshCell=before.cell;edge.freshForm=before.form;edge.freshManager=15;
        edge.freshWindow=16;edge.captured=before.time;
        CHECK(freshDispatchCurrent(edge,15,before.time+.01,true,3,3));
        CHECK(!freshDispatchCurrent(edge,15,before.time+.06,true,3,3));
        CHECK(!freshDispatchCurrent(edge,15,before.time-.01,true,3,3));
        CHECK(!freshDispatchCurrent(edge,15,before.time,false,3,3));
        CHECK(!freshDispatchCurrent(edge,15,before.time,true,4,3));
        CHECK(!freshDispatchCurrent(edge,17,before.time,true,3,3));
        CHECK(pressBlock(post,stale,wrappedEdge,false,true));
        CHECK(!pressBlock(post,stale,edge,false,false));
        CHECK(!pressBlock(post,stale,edge,false,true));
        CHECK(!post.intent()&&!e2Direction(post,Settings{}));
        {
            auto live=post,prior=before;auto chk=edge;
            prior.time=live.time-.050103;prior.frame=6696;live.frame=6697;
            prior.buttons=1;prior.sprint=false;live.stop=Stop::ok;
            CHECK(pressBlock(live,prior,wrappedEdge,true,true));
            chk.adjacentExpired=true;
            CHECK(!pressBlock(live,prior,chk,true,true));
            for(auto d:{FL,FR}){
                auto x=live,y=prior;
                x.e4.mode=y.e4.mode=AnimationMode::OwnedSprintDirectional;
                y.time=x.time-.060;
                x.right=y.right=d==FL?-1.f:1.f;
                x.move=y.move=resolve(x.right,1,0);
                y.buttons=d==FL?5:9;x.buttons=y.buttons|48;
                CHECK(!pressBlock(x,y,chk,true,true));
                y.buttons^=12;CHECK(pressBlock(x,y,chk,true,true));
            }
            prior.vanilla=true;CHECK(pressBlock(live,prior,chk,true,true));
            prior.vanilla=false;prior.e4.sync=1;CHECK(pressBlock(live,prior,chk,true,true));
        }
        for(int i=0;i<32;++i){
            auto b=post;auto pre=edge;
            switch(i){
                case 0:b.stop=Stop::menu;break;
                case 1:b.stop=Stop::controls;break;
                case 2:b.stop=Stop::loading;break;
                case 3:b.stop=Stop::combat;break;
                case 4:b.external=Yield::slide;break;
                case 5:b.external=Yield::traversal;break;
                case 6:b.e4.driven=1;break;
                case 7:b.e4.driven=-1;break;
                case 8:b.graphDriven=1;break;
                case 9:b.e4.sprinting=1;break;
                case 10:b.e4.sync=1;break;
                case 11:b.e4.camera=1;break;
                case 12:b.e4.graphAvailable=0;break;
                case 13:b.camera=0;break;
                case 14:b.player++;break;
                case 15:b.form++;break;
                case 16:b.cell++;break;
                case 17:b.ap=0;break;
                case 18:b.ap=nanf32;break;
                case 19:b.ground=0;break;
                case 20:b.gun=4;b.actions=(4u<<14)|6u;break;
                case 21:b.otherCombatHeld=true;break;
                case 22:b.secondaryHeld=true;break;
                case 23:b.time+=.001;break;
                case 24:pre.pending=1;break;
                case 25:pre.freshWindow=0;break;
                case 26:pre.freshManager=0;break;
                case 27:b.toggled=false;break;
                case 28:b.vanilla=true;break;
                case 29:b.buttons=17;break;
                case 30:b.guard="inWater";break;
                case 31:b.forwardMode=UnifiedHybrid;break;
            }
            CHECK(pressBlock(b,stale,pre,false,false));
            CHECK(pressBlock(b,stale,pre,false,true));
        }
    }
    std::puts("E4.2: fresh mapped request after gap, no stale motion or protected state admitted");
    for(auto from:{FL,FR}){
        auto lead=input(from,1.,false),fresh=input(F,1.02275);
        lead.frame=707;fresh.frame=708;lead.forwardMode=fresh.forwardMode=FullWOFForward;
        fresh.buttons|=32;fresh.toggled=true;
        CHECK(!pressBlock(fresh,lead,wrappedEdge,true,true));
        CHECK(!pressBlock(fresh,lead,{1,0,"stockEntry",false},true,true));
        CHECK(pressBlock(fresh,lead,{1,1,"wrappedEntry",true},true,true));
        CHECK(pressBlock(fresh,lead,wrappedEdge,true,false));
        CHECK(pressBlock(fresh,lead,wrappedEdge,false,true));
        for(int n=0;n<19;++n){
            auto a=lead,b=fresh;
            switch(n){
                case 0:a.stop=Stop::stance;break; // 1630
                case 1:b.time=1.08702;break; // 606
                case 2:a.buttons&=~1u;break;
                case 3:a.buttons|=12;break;
                case 4:a.right=-a.right;break;
                case 5:a.right=nanf32;break;
                case 6:a.gun=6;break;
                case 7:b.vanilla=true;break;
                case 8:b.stop=Stop::external;break;
                case 9:a.camera=0;break;
                case 10:b.buttons|=64;break;
                case 11:b.buttons=48;break;
                case 12:a.external=Yield::slide;break;
                case 13:b.ap=0;break;
                case 14:a.sprint=true;break;
                case 15:a.toggled=true;break;
                case 16:b.buttons&=~32u;break;
                case 17:a.stop=Stop::combat;break;
                case 18:b.right=.6f;break;
            }
            CHECK(pressBlock(b,a,wrappedEdge,true,true));
        }
    }
    std::puts("E3.5 Full: diagonal release edge and mirrored guards checked");
    // 0.2.7 stance-exit regression. Three previous action words are
    // directly sampled. For the other three, the closest main sample
    // precedes the previous frame by one tick. No missing field is telemetry.
    // Current action word and the engine response below are fixture data.
    struct Edge { int frame; double dt; };
    for(auto [frame,dt]:{Edge{1443,.0212},Edge{1505,.0170},Edge{2189,.0186},
                         Edge{2394,.0173},Edge{8848,.0242},Edge{8953,.0161}}){
        auto lead=input(F,2.,false),fresh=input(F,2.+dt);
        lead.frame=frame-1;fresh.frame=frame;
        lead.forwardMode=fresh.forwardMode=FullWOFForward;
        lead.actions=0x114906;fresh.actions=0x114106;
        lead.flags=frame==2394?0x80000000:0x800000a6;
        auto gate=actorGate(lead.flags,lead.actions);
        lead.stop=gate.stop;lead.guard=gate.reason;
        fresh.buttons|=32;fresh.toggled=true;
        CHECK(lead.stop==Stop::stance&&exitedForwardStance(lead,fresh,wrappedEdge));
        CHECK(!pressBlock(fresh,lead,wrappedEdge,true,true));
        CHECK(pressBlock(fresh,lead,{1,1,"wrappedEntry",true},true,true));
        CHECK(pressBlock(fresh,lead,wrappedEdge,false,true));
        CHECK(pressBlock(fresh,lead,wrappedEdge,true,false));
        for(int n=0;n<26;++n){
            auto a=lead,b=fresh;
            switch(n){
                case 0:a.actions^=0x800;break;
                case 1:a.actions|=0x1000;break;
                case 2:a.actions|=0x2000;break;
                case 3:a.actions|=1;break;
                case 4:a.flags|=0x400;break;
                case 5:a.guard="other";break;
                case 6:b.actions|=0x800;break;
                case 7:b.stop=Stop::stance;break;
                case 8:b.stop=Stop::combat;break;
                case 9:b.vanilla=true;break;
                case 10:b.sneakEdge=true;break;
                case 11:a.sneakEdge=true;break;
                case 12:a.toggled=true;break;
                case 13:b.ap=0;break;
                case 14:b.external=Yield::slide;break;
                case 15:a.external=Yield::traversal;break;
                case 16:b.camera=0;break;
                case 17:b.frame++;break;
                case 18:a.time-=.06;break;
                case 19:a.buttons=5;break;
                case 20:b.buttons=48;break;
                case 21:b.gun=0;break;
                case 22:a.sprint=true;break;
                case 23:b.forwardMode=UnifiedHybrid;break;
                case 24:b.ground=0;break;
                case 25:b.right=.2f;break;
            }
            CHECK(pressBlock(b,a,wrappedEdge,true,true));
        }
        Run r(FullWOFForward);
        CHECK(!r.step(lead,209.66455f,209.66455f));
        fresh.toggled=false;fresh.suppressed=true;
        CHECK(!r.step(fresh,209.66455f,209.66455f));
        auto next=input(F,fresh.time+.020);
        CHECK(r.step(next)&&r.speed>320&&r.speed<400);
        next.time+=.14;next.stop=Stop::stance;next.guard="actorStance";
        CHECK(!r.step(next));
    }
    std::puts("E3.5 Full: cleared stance history, guarded restarts and first speed writes checked");
    // 0.2.7: separate a slow grounded input interval from a press before
    // contact. Only the fresh request is eligible, never movement in air.
    struct Landing {int frame; double dt1,dt2; float z1,z2,z3; bool air,contact; const char* label;};
    for(auto v:{
        Landing{12894,.06682,.07461,1581.91f,1581.89f,1581.89f,false,true,"withdrawnLongFrame"},
        Landing{13300,.02428,.03246,1509.13f,1493.34f,1477.57f,true,false,"withdrawnDescent"},
        Landing{13665,.01995,.02975,1483.65f,1473.46f,1466.06f,true,false,"withdrawnDescent"},
        Landing{14087,.01777,.01921,1482.32f,1474.01f,1475.10f,true,false,"withdrawnDescent"},
        Landing{15583,.02106,.02421,1418.21f,1409.89f,1404.76f,true,false,"withdrawnDescent"},
        Landing{22414,.021,.028,1028.6f,1022.4f,1014.8f,true,false,"withdrawnDescent"},
        Landing{2867,.019,.021384,741.83545f,736.86707f,731.63354f,true,false,"withdrawnDescent"},
        Landing{3,.020,.020,170,160,158,true,true,"withdrawnTouchdown"}}){
        auto create=[&](int n,double t,float z,bool air){
            auto a=input(F,t,n==2);a.frame=v.frame-2+n;a.pos.z=z;a.forwardMode=FullWOFForward;
            if(n==2){a.toggled=true;a.buttons|=32;}
            if(v.frame==2867&&n==2)a.gun=0;
            if(air){a.ground=0;a.stop=Stop::air;a.guard="offGround";}
            return a;
        };
        for(int test=0;test<23;++test){
            auto a=create(0,1,v.z1,v.air),b=create(1,1+v.dt1,v.z2,v.air);
            auto c=create(2,1+v.dt1+v.dt2,v.z3,!v.contact);
            auto pre=wrappedEdge;
            switch(test){
                case 1:a.frame=0;break;
                case 2:b.ap=0;break;
                case 3:c.ap=0;break;
                case 4:c.buttons|=256;break;
                case 5:b.jumpEdge=true;break;
                case 6:c.sneakEdge=true;break;
                case 7:c.graphDriven=1;break;
                case 8:c.camera=0;break;
                case 9:c.weapon=0;break;
                case 10:b.form=0;break;
                case 11:b.toggled=true;break;
                case 12:c.time=b.time+.101;break;
                case 13:pre.pending=1;break;
                case 14:c.external=Yield::traversal;break;
                case 15:c.stop=Stop::combat;break;
                case 16:c.vanilla=true;break;
                case 17:c.toggled=false;break;
                case 18:c.forwardMode=UnifiedHybrid;break;
                case 19:b.right=.3f;break;
                case 20:c.gun=6;break;
            }
            trackStraightRun(a,{},true,true,true);
            trackStraightRun(b,a,true,true,true);
            trackStraightRun(c,b,true,test!=21,test!=22);
            auto tag=specialForwardPress(c,b,pre);
            if(test){CHECK(!tag&&pressBlock(c,b,pre,true,true));continue;}
            CHECK(tag&&!std::strcmp(tag,v.label)&&!pressBlock(c,b,pre,true,true));
            CHECK(pressBlock(c,b,pre,true,false));
            CHECK(pressBlock(c,b,pre,false,true));
            if(v.air){
                auto rising=a;rising.pos.z=b.pos.z-5;
                auto climb=b,edge=c;
                trackStraightRun(climb,rising,true,true,true);
                trackStraightRun(edge,climb,true,true,true);
                CHECK(pressBlock(edge,climb,pre,true,true));
                edge=c;edge.pos.z=a.pos.z+3;
                trackStraightRun(edge,b,true,true,true);
                CHECK(pressBlock(edge,b,pre,true,true));
            }
            Run r(FullWOFForward);
            r.prior=b;
            c.toggled=false;c.suppressed=true;
            CHECK(!r.step(c));
            if(!v.contact){
                c.time+=.02;c.buttons=17;
                CHECK(!r.step(c)&&r.prior.stop==Stop::air);
                c.time+=.02;c.ground=1;c.stop=Stop::ok;c.guard="none";
                CHECK(!r.step(c));
            }
            c.time+=.02;c.buttons=17;
            CHECK(r.step(c)&&r.speed>320&&r.speed<400);
        }
    }
    std::puts("E3.5 Full: landing, slow frames, ascent protection and ground-only writes checked");
    for(bool immediate:{true,false})for(int test=0;test<=23;++test){
        // 20957/21724 and 21089/21176. The zoom tick has no equipment
        // sample. Its last verified form must match the newly captured one.
        auto aim=input(F,1,false);
        aim.frame=10;aim.forwardMode=FullWOFForward;aim.stop=Stop::combat;
        aim.guard="aim";aim.gun=6;aim.buttons=257;
        auto zoom=aim;zoom.frame++;zoom.time+=.022;
        zoom.stop=Stop::otherCamera;zoom.guard="zoomAnimationADS";
        zoom.form=0;zoom.move={};zoom.ground=-1;zoom.ap=nanf32;
        if(test==1)aim.form=7;
        if(test==2)zoom.guard="specialCamera";
        if(test==3)zoom.camera=0;
        if(test==4)zoom.weapon=0;
        if(test==5)zoom.toggled=true;
        if(test==6)zoom.sprint=true;
        if(test==7)zoom.stop=Stop::menu;
        if(test==8)zoom.external=Yield::slide;
        if(test==9)zoom.graphDriven=1;
        trackZoomExit(zoom,aim,true);
        auto ready=zoom;ready.frame++;ready.time+=.023;ready.gun=5;ready.buttons=1;
        if(test==10)ready.gun=6;
        if(test==11)ready.buttons=257;
        trackZoomExit(ready,zoom,true);
        auto boundary=input(F,ready.time+.029,immediate);
        boundary.frame=13;boundary.forwardMode=FullWOFForward;
        if(immediate){boundary.buttons|=32;boundary.toggled=true;}
        if(test==12)boundary.player=2;
        if(test==13)boundary.cell=5;
        if(test==14)boundary.gun=4;
        if(test==15)boundary.ap=0;
        if(test==16)boundary.ground=0;
        if(test==17)boundary.camera=0;
        trackZoomExit(boundary,ready,test!=18);
        boundary.stop=Stop::cell;
        auto next=input(F,boundary.time+.070);next.frame=14;next.buttons|=32;
        next.toggled=true;next.forwardMode=FullWOFForward;
        auto cur=immediate?boundary:next,lead=immediate?ready:boundary;
        if(test==19)cur.stop=Stop::combat;
        if(test==20)cur.buttons|=256;
        if(test==21)cur.vanilla=true;
        if(test==22)cur.graphDriven=1;
        if(test==23)cur.ap=0;
        CHECK(!postZoomPress(cur,lead,{1,1,"wrappedEntry",true},!immediate));
        CHECK(pressBlock(cur,lead,wrappedEdge,!immediate,false));
        if(test){CHECK(pressBlock(cur,lead,wrappedEdge,!immediate,true));continue;}
        CHECK(postZoomPress(cur,lead,wrappedEdge,!immediate));
        CHECK(!pressBlock(cur,lead,wrappedEdge,!immediate,true));
        CHECK(!e2Direction(boundary,Settings{}));
        Run r(FullWOFForward);r.prior=lead;
        cur.toggled=false;cur.suppressed=true;
        CHECK(!r.step(cur));
        cur.time+=.025;cur.stop=Stop::ok;cur.buttons=17;
        if(immediate){CHECK(!r.step(cur));cur.time+=.025;}
        CHECK(r.step(cur));
    }
    std::puts("E3.5 Full: ADS exit and first post-zoom tick, protected inputs and gear mismatch checked");
    // 0.3.2 ...24828: first zoom sample and a Sneak press coincided.
    // Replay recorded relative times and button/stance changes. Object IDs
    // are fixture identities. A passed check only permits the live recheck.
    {
        constexpr double offsetMs[]{
            -613.957,-597.344,-577.895,-543.708,-525.808,-504.126,-485.750,-470.218,
            -450.534,-427.985,-405.099,-389.698,-372.269,-351.873,-334.352,-316.294,
            -299.284,-279.191,-261.833,-237.772,-213.828,-195.142,-176.108,-152.291,
            -136.737,-118.214,-100.555,-82.467,-63.347,-40.663,-20.574,0.
        };
        auto at=[&](int frame){return 2.+offsetMs[frame-1504]/1000.;};
        auto prior=input(F,at(1504),false);
        prior.frame=1504;prior.forwardMode=FullWOFForward;prior.stop=Stop::combat;
        prior.guard="aim";prior.gun=6;prior.buttons=257;prior.secondaryHeld=true;
        prior.flags=0x800000a6u;prior.actions=0x118106;
        for(int frame=1505;frame<=1533;++frame){
            auto zoom=prior;zoom.frame=frame;zoom.time=at(frame);
            zoom.stop=Stop::otherCamera;zoom.guard="zoomAnimationADS";
            zoom.form=0;zoom.ground=-1;zoom.ap=nanf32;zoom.move={};
            zoom.sneakEdge=frame==1505||frame==1518;
            zoom.secondaryHeld=frame<1533;zoom.gun=frame<1533?6:5;
            zoom.buttons=zoom.sneakEdge?321:zoom.secondaryHeld?257:1;
            zoom.actions=frame==1533?0x114106:(frame>=1511&&frame<=1522)?0x118906:0x118106;
            trackZoomExit(zoom,prior,true);
            CHECK(zoom.zoomForm==3&&zoom.form==0&&!zoom.zoomExit&&!zoom.intent());
            if(frame==1505)for(int i=0;i<18;++i){
                auto a=prior,b=zoom;
                switch(i){
                    case 0:a.form=0;break;
                    case 1:a.sprint=true;break;
                    case 2:a.guard="combatInput";break;
                    case 3:a.stop=Stop::menu;break;
                    case 4:a.secondaryHeld=false;break;
                    case 5:a.otherCombatHeld=true;break;
                    case 6:a.buttons=273;break;
                    case 7:b.gun=7;break;
                    case 8:b.actions|=0x1000;break;
                    case 9:b.jumpEdge=true;break;
                    case 10:b.external=Yield::slide;break;
                    case 11:b.cell++;break;
                    case 12:b.time+=.1;break;
                    case 13:b.otherCombatHeld=true;break;
                    case 14:b.camera=0;break;
                    case 15:b.graphDriven=1;break;
                    case 16:b.buttons=305;break;
                    case 17:a.toggled=true;break;
                }
                trackZoomExit(b,a,true);
                CHECK(!b.zoomForm&&!b.zoomExit&&!b.intent());
            }
            prior=zoom;
        }
        auto boundary=input(F,at(1534),false);
        boundary.frame=1534;boundary.forwardMode=FullWOFForward;
        auto mismatch=boundary;++mismatch.form;trackZoomExit(mismatch,prior,true);
        CHECK(!mismatch.zoomExit);
        trackZoomExit(boundary,prior,true);
        CHECK(boundary.zoomExit);
        boundary.stop=Stop::cell;
        CHECK(!e2Direction(boundary,Settings{}));
        auto fresh=input(F,at(1535));
        fresh.frame=1535;fresh.forwardMode=FullWOFForward;fresh.buttons=49;fresh.toggled=true;
        trackZoomExit(fresh,boundary,true);
        CHECK(postZoomPress(fresh,boundary,wrappedEdge,true));
        CHECK(!pressBlock(fresh,boundary,wrappedEdge,true,true));
        CHECK(pressBlock(fresh,boundary,wrappedEdge,true,false));
        auto stale=boundary;stale.zoomExit=false;
        const auto blocked=pressBlock(fresh,stale,wrappedEdge,true,true);
        CHECK(blocked&&!std::strcmp(blocked,"noCleanEdge"));
        auto pending=wrappedEdge;pending.pending=1;
        CHECK(pressBlock(fresh,boundary,pending,true,true));
        ++fresh.form;CHECK(pressBlock(fresh,boundary,wrappedEdge,true,true));
    }
    std::puts("E4.1d Full: first zoom crouch 1505, second 1518, ADS exit and fresh 1535 request checked");
    {
        auto a=input(F,1);a.forwardMode=FullWOFForward;a.zk=true;
        Result r;r.seen=r.applied=true;r.before=250;r.after=400;
        CHECK(fullSlideSource(a,r,81));
        auto pending=a;pending.time+=.197;
        CHECK(awaitCrouch(pending,a,a.time+fullCrouchWindow));
        CHECK(!awaitCrouch(pending,a,a.time+.14));
        pending.stop=Stop::combat;CHECK(!awaitCrouch(pending,a,a.time+fullCrouchWindow));
        pending=a;pending.time+=.301;CHECK(!awaitCrouch(pending,a,a.time+fullCrouchWindow));
        for(auto buttons:{17,65,85,113,337})CHECK(!fullSlideSource(a,r,buttons));
        for(int i=0;i<13;++i){
            auto b=a;auto out=r;
            switch(i){
                case 0:b.stop=Stop::combat;break;
                case 1:b.camera=0;break;
                case 2:b.vanilla=true;break;
                case 3:b.ground=0;break;
                case 4:b.toggled=true;break;
                case 5:b.debit=b.ap;break;
                case 6:b.external=Yield::slide;break;
                case 7:b.move.dir=FR;break;
                case 8:out.applied=false;break;
                case 9:b.sprint=false;break;
                case 10:b.forwardMode=UnifiedHybrid;break;
                case 11:b.e4.driven=1;break;
                case 12:b.zk=false;break;
            }
            CHECK(!fullSlideSource(b,out,81));
        }
    }
    // 0.3.0 session ...2676. Only the recorded input patterns are
    // replayed here. A fresh 0 -> 1 bit on priority edges is a test input.
    {
        auto a=input(F,1,false);a.frame=1547;a.stop=Stop::combat;a.guard="aim";
        a.forwardMode=FullWOFForward;a.buttons=273;a.secondaryHeld=true;a.sprint=true;
        a.gun=6;a.actions=(6u<<14)|6u;
        for(int f=1548;f<=1582;++f){
            auto b=a;b.time+=.019;b.frame=f;b.stop=Stop::otherCamera;b.guard="zoomAnimationADS";
            b.form=0;b.ground=-1;b.ap=nanf32;b.move={};b.sprint=false;
            b.sneakEdge=f==1550||f==1565;b.buttons=b.sneakEdge?321:257;
            b.actions=(6u<<14)|6u|((f>=1554&&f<=1567)?0x800u:0);
            trackZoomExit(b,a,true);CHECK(b.zoomForm==3&&!b.zoomExit&&!b.intent());
            if(b.sneakEdge){
                auto bad=b;bad.otherCombatHeld=true;trackZoomExit(bad,a,true);CHECK(!bad.zoomForm);
                bad=b;bad.jumpEdge=true;trackZoomExit(bad,a,true);CHECK(!bad.zoomForm);
                bad=b;bad.toggled=true;trackZoomExit(bad,a,true);CHECK(!bad.zoomForm);
            }
            a=b;
        }
        auto b=a;b.time+=.020656;b.frame++;b.buttons=305;b.sprint=b.toggled=true;
        auto pre=wrappedEdge;pre.zoomProbe=true;
        CHECK(!pressBlock(b,a,pre,true,true));CHECK(!b.intent());
        b.actions|=0x800;CHECK(pressBlock(b,a,pre,true,true));
    }
    {
        auto a=input(F,2,false),b=input(F,2.018171);
        a.forwardMode=b.forwardMode=FullWOFForward;
        a.frame=3163;b.frame=3164;a.actions=0x114906;b.actions=0x104106;
        a.stop=Stop::stance;a.guard="actorStance";b.gun=1;b.buttons=49;b.toggled=true;
        CHECK(!pressBlock(b,a,wrappedEdge,true,true));
        ++a.form;CHECK(pressBlock(b,a,wrappedEdge,true,true));--a.form;
        b.gun=5;b.actions=0x114106;b.buttons=113;b.sneakEdge=true;b.stop=Stop::external;
        a.frame=11141;b.frame=11142;b.time=2.052339;
        auto pre=wrappedEdge;pre.stanceProbe=true;
        CHECK(!pressBlock(b,a,pre,true,true)&&!b.intent());
        CHECK(pressBlock(b,a,wrappedEdge,true,true));
        CHECK(pressBlock(b,a,pre,true,false));
        for(int i=0;i<14;++i){
            auto c=b;auto lead=a;auto check=pre;
            switch(i){
                case 0:c.actions|=0x800;break;
                case 1:lead.actions&=~0x800u;break;
                case 2:c.jumpEdge=true;break;
                case 3:check.pending=1;break;
                case 4:lead.toggled=true;break;
                case 5:c.otherCombatHeld=true;break;
                case 6:c.external=Yield::slide;break;
                case 7:c.stop=Stop::ok;break;
                case 8:c.time+=.09;break;
                case 9:c.e4.driven=1;break;
                case 10:c.camera=0;break;
                case 11:c.ap=0;break;
                case 12:c.form=4;break;
                case 13:c.vanilla=true;break;
            }
            CHECK(pressBlock(c,lead,check,true,true));
        }
    }
    std::puts("0.3.1 regression: ADS crouch history, drawn stance 5->1 and crouch edge (no motion).");
    // 0.2.8 frames 631, 788, 2365. Probe readers only know the pre-bit
    // and actual attack split starting in .9, so exercise both outcomes.
    for(int frame:{631,788,2365})for(int i=0;i<=22;++i){
        auto a=input(F,1,false);a.frame=frame-2;a.guard="aim";a.stop=Stop::combat;
        a.forwardMode=FullWOFForward;a.gun=6;a.actions=(6u<<14)|6u;a.buttons=257;
        a.secondaryHeld=true;
        auto b=a;b.frame++;b.time+=.021;b.stop=Stop::otherCamera;b.guard="zoomAnimationADS";
        b.form=0;b.ground=-1;b.move={};b.ap=nanf32;trackZoomExit(b,a,true);
        auto c=b;c.frame++;c.time+=.019;c.sprint=c.toggled=true;c.buttons=305;
        if(frame==631){c.buttons=49;c.gun=5;c.actions=(5u<<14)|6u;c.secondaryHeld=false;}
        trackZoomExit(c,b,true);
        auto pre=wrappedEdge;pre.zoomProbe=true;
        switch(i){
            case 1:c.otherCombatHeld=true;break;
            case 2:c.gun=7;break;
            case 3:b.zoomForm=0;break;
            case 4:c.actions|=0x800;break;
            case 5:c.flags|=0x400;break;
            case 6:c.jumpEdge=true;break;
            case 7:c.external=Yield::traversal;break;
            case 8:c.camera=0;break;
            case 9:c.cell++;break;
            case 10:c.vanilla=true;break;
            case 11:c.toggled=false;break;
            case 12:pre.pending=1;break;
            case 13:pre.pending=-1;break;
            case 14:c.forwardMode=UnifiedHybrid;break;
            case 15:b.otherCombatHeld=true;break;
            case 16:c.buttons|=8;break;
            case 17:c.guard="specialCamera";break;
            case 18:c.time+=.2;break;
            case 19:c.secondaryHeld=!c.secondaryHeld;break;
            case 20:c.graphDriven=1;break;
            case 21:c.stop=Stop::menu;break;
            case 22:c.weapon=0;break;
        }
        CHECK(pressBlock(c,b,pre,true,false));
        CHECK(pressBlock(c,b,pre,false,true));
        if(i){CHECK(pressBlock(c,b,pre,true,true));continue;}
        CHECK(!pressBlock(c,b,pre,true,true));
        Run r(FullWOFForward);r.prior=b;c.toggled=false;c.suppressed=true;
        CHECK(!r.step(c));
        auto after=input(F,c.time+.02);after.stop=Stop::cell;
        CHECK(!r.step(after));
        if(frame==2365){after.time+=.02;after.stop=Stop::air;after.ground=0;CHECK(!r.step(after));}
        after.stop=Stop::ok;after.ground=1;after.time+=.02;CHECK(!r.step(after));
        after.time+=.02;CHECK(r.step(after));
    }
    std::puts("E3.5 Full: ADS overlap, secondary-only guard and ground recovery checked");
    // 0.3.1 ...32988. Replay recorded boundaries, using fixture actor
    // identities and action bits reconstructed from recorded gun states.
    for(int i=0;i<=16;++i){
        auto a=input(F,1,false);
        a.forwardMode=FullWOFForward;a.frame=4458;a.gun=8;a.actions=(8u<<14)|6u;
        a.stop=Stop::otherCamera;a.guard="zoomAnimationADS";a.secondaryHeld=true;
        a.buttons=257;a.zoomForm=a.form;a.form=0;a.move={};a.ground=-1;a.ap=nanf32;
        auto b=a;++b.frame;b.time+=.0312;trackZoomExit(b,a,true);
        CHECK(b.zoomForm==a.zoomForm);
        auto c=b;++c.frame;c.time+=.0299117;c.gun=5;c.actions=(5u<<14)|6u;
        c.secondaryHeld=false;c.buttons=49;c.sprint=c.toggled=true;trackZoomExit(c,b,true);
        auto pre=wrappedEdge;pre.zoomProbe=true;
        switch(i){
            case 1:b.e4.primary=true;break;
            case 2:c.e4.primary=true;break;
            case 3:b.secondaryHeld=false;b.buttons=1;break;
            case 4:c.secondaryHeld=true;c.buttons=305;break;
            case 5:b.otherCombatHeld=true;break;
            case 6:c.otherCombatHeld=true;break;
            case 7:c.gun=8;c.actions=b.actions;break;
            case 8:b.actions|=0x800;break;
            case 9:c.actions|=0x800;break;
            case 10:b.zoomForm=0;break;
            case 11:pre.pending=1;break;
            case 12:c.external=Yield::slide;break;
            case 13:c.e4.driven=1;break;
            case 14:c.camera=0;break;
            case 15:c.time+=.2;break;
            case 16:c.cell++;break;
        }
        CHECK(pressBlock(c,b,pre,true,false)&&pressBlock(c,b,pre,false,true));
        CHECK(bool(pressBlock(c,b,pre,true,true))==bool(i));
        CHECK(!c.intent());
    }
    {
        auto lead=input(F,1,false);lead.frame=14626;lead.forwardMode=FullWOFForward;
        lead.stop=Stop::stance;lead.guard="actorStance";lead.actions=0x800|6|(5u<<14);
        lead.e4.driven=1;
        auto edge=lead;edge.frame++;edge.time+=.03417;edge.buttons=49;edge.sprint=edge.toggled=true;
        edge.stop=Stop::external;edge.guard="animationDriven";edge.actions&=~0x800u;
        edge.e4.sprinting=edge.e4.sync=0;
        edge.previousRequest=edge.beforeRequest=0;edge.afterRequest=1;
        edge.pressCheck=wrappedEdge.state;
        edge.stanceGraphEdge=stanceGraphHistory(lead,edge,wrappedEdge,true);
        edge.admission=pressBlock(edge,lead,wrappedEdge,true,true);
        CHECK(edge.admission&&stanceGraphCandidate(edge)&&!edge.intent());
        auto held=wrappedEdge;held.pending=1;
        auto after=input(F,edge.time+.02799);after.frame=edge.frame+1;after.gun=0;after.actions=6;
        after.toggled=true;after.forwardMode=FullWOFForward;after.e4.driven=0;
        CHECK(!pressBlock(after,edge,held,true,true));
        for(int i=0;i<9;++i){
            auto priorPress=edge,next=after;
            if(i==0)next.e4.driven=1;
            if(i==1)next.e4.driven=-1;
            if(i==2)next.external=Yield::slide;
            if(i==3)next.stop=Stop::external;
            if(i==4)priorPress.stanceGraphEdge=false;
            if(i==5)priorPress.guard="inWater";
            if(i==6)priorPress.external=Yield::traversal;
            if(i==7)next.vanilla=true;
            if(i==8)next.time+=.04;
            CHECK(pressBlock(next,priorPress,held,true,true));
        }
    }
    // E4.1b ...24184 frames 1377 -> 1378. W was already down; Sprint
    // was first pressed on the cleared sample. Reconstruct actor bits.
    for(int i=0;i<=30;++i){
        auto old=input(F,1,false);old.forwardMode=FullWOFForward;old.frame=1377;
        old.stop=Stop::combat;old.guard="reload";old.gun=4;old.actions=(4u<<14)|6u;
        old.e4.driven=old.e4.camera=old.e4.sprinting=old.e4.sync=0;
        auto fresh=input(F,old.time+.0344664);fresh.frame=1378;fresh.forwardMode=FullWOFForward;
        fresh.buttons=49;fresh.toggled=true;fresh.actions=(5u<<14)|6u;
        fresh.e4=old.e4;
        auto pre=wrappedEdge;
        switch(i){
            case 1:fresh.stop=Stop::combat;fresh.guard="reload";fresh.gun=4;fresh.actions=old.actions;break;
            case 2:fresh.stop=Stop::combat;fresh.guard="combatCooldown";break;
            case 3:fresh.actions=old.actions;break;
            case 4:fresh.gun=0;fresh.actions=6;break;
            case 5:old.guard="aim";break;
            case 6:old.actions=(6u<<14)|6u;break;
            case 7:old.otherCombatHeld=true;break;
            case 8:fresh.e4.primary=true;break;
            case 9:fresh.secondaryHeld=true;break;
            case 10:old.buttons=5;break;
            case 11:old.toggled=true;break;
            case 12:pre.pending=1;break;
            case 13:pre.pending=-1;break;
            case 14:fresh.toggled=false;break;
            case 15:fresh.form++;break;
            case 16:fresh.cell++;break;
            case 17:fresh.camera=0;break;
            case 18:fresh.ground=0;break;
            case 19:old.external=Yield::slide;break;
            case 20:fresh.external=Yield::traversal;break;
            case 21:fresh.e4.sync=1;break;
            case 22:old.e4.sprinting=1;break;
            case 23:fresh.e4.camera=1;break;
            case 24:fresh.e4.driven=-1;break;
            case 25:fresh.e4.driven=1;break;
            case 26:fresh.vanilla=true;break;
            case 27:fresh.time+=.02;break;
            case 28:fresh.frame++;break;
            case 29:fresh.ap=0;break;
            case 30:fresh.buttons=17;break;
        }
        CHECK(pressBlock(fresh,old,pre,false,true)&&pressBlock(fresh,old,pre,true,false));
        CHECK(bool(pressBlock(fresh,old,pre,true,true))==bool(i));
        CHECK(!old.intent());
    }
    std::puts("E4.1b 1378: fresh first clear press allowed, active reload and unsafe edges rejected");
    struct ReloadEdge{int frame;double elapsedMs;};
    for(auto edge:{ReloadEdge{3770,26.4858},ReloadEdge{4159,20.9651},ReloadEdge{6336,26.2732},
                   ReloadEdge{6948,22.8099},ReloadEdge{8697,17.1877}}){
        auto lead=input(F,1,false);lead.frame=edge.frame-1;lead.forwardMode=FullWOFForward;
        lead.stop=Stop::combat;lead.guard="reload";lead.gun=4;lead.actions=(4u<<14)|6u;
        auto press=lead;press.frame++;press.time+=.02;press.buttons=49;press.sprint=press.toggled=true;
        press.previousRequest=0;press.beforeRequest=0;press.afterRequest=1;
        press.pressCheck=wrappedEdge.state;press.admission=pressBlock(press,lead,wrappedEdge,true,true);
        CHECK(press.admission&&!std::strcmp(press.admission,"combat")&&!press.intent());
        CHECK(reloadBoundaryCandidate(press));
        for(int i=0;i<=35;++i){
            auto old=press,b=input(F,press.time+edge.elapsedMs*.001);b.frame=press.frame+1;
            b.forwardMode=FullWOFForward;b.toggled=true;b.gun=0;b.actions=6;
            auto pre=wrappedEdge;pre.pending=1;
            switch(i){
                case 1:old.previousRequest=1;break;
                case 2:old.beforeRequest=-1;break;
                case 3:old.beforeRequest=1;break;
                case 4:old.afterRequest=0;break;
                case 5:old.gun=6;break;
                case 6:old.admission="noCleanEdge";break;
                case 7:old.guard="aim";break;
                case 8:old.pressCheck="stockEntry";break;
                case 9:old.external=Yield::slide;break;
                case 10:old.buttons=17;break;
                case 11:old.e4.primary=true;break;
                case 12:b.stop=Stop::combat;break;
                case 13:b.gun=4;b.actions=old.actions;break;
                case 14:b.secondaryHeld=true;break;
                case 15:b.external=Yield::traversal;break;
                case 16:b.sneakEdge=true;break;
                case 17:b.ap=0;break;
                case 18:b.ap=nanf32;break;
                case 19:b.form++;break;
                case 20:b.cell++;break;
                case 21:b.player++;break;
                case 22:b.frame++;break;
                case 23:b.time+=.05;break;
                case 24:b.sprint=false;break;
                case 25:b.toggled=false;break;
                case 26:b.vanilla=true;break;
                case 27:b.camera=0;break;
                case 28:b.stop=Stop::menu;break;
                case 29:b.ground=0;break;
                case 30:pre.pending=0;break;
                case 31:pre.wrapped=false;break;
                case 32:pre.player++;break;
                case 33:b.e4.driven=1;break;
                case 34:b.move.dir=FR;break;
                case 35:b.actions|=0x800;break;
            }
            CHECK(pressBlock(b,old,pre,true,false)&&pressBlock(b,old,pre,false,true));
            CHECK(bool(pressBlock(b,old,pre,true,true))==bool(i));
            CHECK(completedBoundaryRequest(b,old,pre,true,true)==!i);
            CHECK(!reloadBoundaryCandidate(b));
        }
    }
    std::puts("E4.1d Full: released ADS shot and one-tick completed reload request checked");
    for(auto mode:{Legacy,UnifiedHybrid,FullWOFForward,Observation}){
        for(int rate:{30,60,90,120,144,165,0}){
            Run run(mode);double t=0;
            for(auto d:{F,FR,R,BR,B,BL,L,FL,F,B,F,R,F,L,F,FL,FR}){
                double begin=t;
                for(int i=0;t-begin<.36;++i){
                    t+=rate?1./rate:i%3==0?.007:i%3==1?.023:.015;
                    auto next=input(d,t);next.referenceCap=400;
                    next.vanilla=d==F&&mode!=FullWOFForward;
                    const bool applied=run.step(next);
                    if(next.vanilla||mode==Observation)CHECK(!applied);
                    if(mode!=Observation&&!next.vanilla&&t-begin>.22)CHECK(applied&&run.speed==400);
                    if(applied)CHECK(run.speed>320&&run.speed<=400);
                    if(mode!=Observation&&t>.4&&run.prior.motion.entry!=1){
                        std::printf("mode %d fps %d t %f dir %d phase %d cancel %s last %s %s\n",
                           int(mode),rate,t,int(d),int(run.prior.motion.phase),run.prior.motion.cancel,
                           run.last.failure,run.last.cancel);
                        CHECK(run.prior.motion.entry==1);
                    }
                }
            }
        }
    }
    Run full(FullWOFForward);
    for(int i=1;i<=25;++i)full.step(input(F,.01*i));
    CHECK(full.speed==400);
    CHECK(full.step(input(F,.26,false)));
    CHECK(full.step(input(F,.335,false))&&std::abs(full.speed-360)<.01);
    CHECK(!full.step(input(F,.410,false))&&full.speed==320);
    CHECK(full.prior.motion.phase==Phase::Idle&&!std::strcmp(full.prior.motion.cancel,"releaseComplete"));
    for(int i=1;i<=25;++i)full.step(input(F,.42+.01*i));
    auto block=input(F,.68);block.ap=0;
    CHECK(!full.step(block));
    block=input(F,.69);block.toggled=true;CHECK(!full.step(block));
    block=input(F,.70);block.vanilla=true;CHECK(!full.step(block));
    CHECK(!full.step(input(F,.71),320,500)&&full.speed==500);
    block=input(F,.72);block.sneakEdge=true;block.stop=Stop::external;CHECK(!full.step(block));
    block=input(F,.73);block.camera=0;CHECK(!full.step(block));
    block=input(F,.74);block.ap=nanf32;CHECK(!full.step(block));
    Run hybrid(UnifiedHybrid),old(Legacy);
    auto v=input(F,.01);v.vanilla=true;
    CHECK(!old.step(v)&&!hybrid.step(v));
    CHECK(old.prior.motion.entry==1&&hybrid.prior.motion.entry==0);
    auto lateral=input(R,.05);
    CHECK(old.step(lateral)&&hybrid.step(lateral));
    CHECK(hybrid.prior.motion.entry>0&&hybrid.prior.motion.entry<1&&hybrid.speed<old.speed);
    Run cap(FullWOFForward);
    for(int i=1;i<=25;++i){auto q=input(F,.01*i);q.referenceCap=411;cap.step(q);}
    CHECK(cap.speed==411);
    CHECK(!cap.step(input(None,.26))&&cap.prior.motion.amount==0);
    CHECK(!cap.step(input(F,.27,false)));
    std::puts("E3.5: four policies, seven clocks, 8-way turns, guarded F, release and ownership OK");
}
